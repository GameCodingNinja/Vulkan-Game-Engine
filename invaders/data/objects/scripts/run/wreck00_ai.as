
//
//  FILE:  wreck00_ai.as
//  DESC:  The wreck00 enemy's AI: descend, roam, shoot, lock onto a
//         building, attack and destroy it
//

// The shapes of a roam leg's path
const int WRECK00_PATH_STRAIGHT = 0;
const int WRECK00_PATH_DIP = 1;
const int WRECK00_PATH_CLIMB = 2;
const int WRECK00_PATH_S = 3;

// Added to each building attack shake step's time
const float WRECK00_SHAKE_STEP_EXTRA_MS = 25;

//
//  DESC: Per-enemy state shared by its AI leaves (the JavaScript engine
//        keeps these as fields on the sprite)
//
class CWreck00Data
{
    CNode @building;            // The building it locked onto
    bool shaking = false;       // Attacking the building
    float buildingBaseX = 0;     // The building's resting position
    float buildingBaseY = 0;
    float shootTime = 0;
    float shootPlayerTime = NGameDefs::PASSIVE_SHOOTER_TIME;
    float ramTime = 0;
    int hitCount = 0;
}

array<CWreck00Data @> gWreckData;
array<uint> gWreckIds;

//
//  DESC: An enemy's shared state, made on first use
//
CWreck00Data @WreckData( CSprite @sprite, bool create = false )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gWreckIds.length(); ++i )
        if( gWreckIds[i] == id )
            return gWreckData[i];

    if( !create )
        return null;

    CWreck00Data @data = CWreck00Data();
    gWreckIds.insertLast( id );
    gWreckData.insertLast( data );

    return data;
}

void RemoveWreckData( CSprite @sprite )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gWreckIds.length(); ++i )
    {
        if( gWreckIds[i] == id )
        {
            gWreckData.removeAt( i );
            gWreckIds.removeAt( i );
            break;
        }
    }
}

void ClearWreckData()
{
    gWreckData.resize( 0 );
    gWreckIds.resize( 0 );
}

//
//  DESC: The wreck00 group (one for every wreck00, updated once a frame):
//        the building lock cap. Once WRECK00_MAX_LOCKS are locked, no new
//        lock until all of them have cleared, then a cooldown.
//
class AI_Wreck00_Group : IAIGroup
{
    bool capReached = false;
    float lockCooldown = 0;

    //
    //  DESC: Once a frame: when all the capped locks have cleared, start
    //        the cooldown
    //
    void update()
    {
        if( capReached )
        {
            if( CountLocks() == 0 )
            {
                capReached = false;
                lockCooldown = NGameDefs::WRECK00_LOCK_COOLDOWN;
            }
        }
        else if( lockCooldown > 0 )
        {
            lockCooldown -= HighResTimer.getElapsedTime();
        }
    }

    //
    //  DESC: Clear the cap and cooldown (on restart)
    //
    void clear()
    {
        capReached = false;
        lockCooldown = 0;
    }

    //
    //  DESC: The living wreck00 with a building locked
    //
    int CountLocks()
    {
        int count = 0;

        if( gAIData.enemyStrategy !is null )
        {
            for( uint i = 0; i < gAIData.enemyStrategy.getActiveCount(); ++i )
            {
                CSprite @sprite = gAIData.enemyStrategy.getActiveNode( i ).getSprite();
                CWreck00Data @data = (sprite !is null) ? WreckData( sprite ) : null;

                if( (data !is null) && (data.building !is null) && sprite.isCollisionEnabled() )
                    count++;
            }
        }

        return count;
    }

    //
    //  DESC: Can a wreck00 lock onto a building?
    //
    bool canLock()
    {
        return !capReached && (lockCooldown <= 0) && (CountLocks() < NGameDefs::WRECK00_MAX_LOCKS);
    }
}

//
//  DESC: What every wreck00 AI leaf needs: the node data, the head, the
//        sprite, and the enemy's shared state
//
class CWreck00Node
{
    AINodeData @nodeData;
    AIHead @head;
    CSprite @sprite;
    CWreck00Data @data;
    AI_Wreck00_Group @group;

    void setup( AINodeData @inNodeData, AIHead @inHead, CSprite @inSprite )
    {
        @nodeData = inNodeData;
        @head = inHead;
        @sprite = inSprite;
        @data = WreckData( sprite, true );
        @group = cast<AI_Wreck00_Group>( head.getGroup() );
    }
}

//
//  DESC: Shoot at the player while in view: slowly while roaming, faster
//        once locked onto a building, fastest while shaking it
//
class AI_Wreck00_Shoot
{
    CWreck00Node mNode;
    int mState = EAIS_ACTIVE;

    AI_Wreck00_Shoot( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CWreck00Data @data = mNode.data;

        if( gAIData.playerShipSprite !is null && gAIData.playerShipSprite.isCollisionEnabled() &&
            (sprite.getPos().y + sprite.getNode().getRadius()) < Settings.getDeviceSizeHalf().h )
        {
            data.shootTime -= HighResTimer.getElapsedTime();

            if( data.shootTime < 0 )
            {
                if( gAIData.camera.inViewWrapped( sprite.getTransPos(), sprite.getNode().getRadius(), NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) )
                {
                    // Skip a shot now and then
                    if( RandomInt( 0, 10 ) > 3 )
                    {
                        CNode @shotNode = gAIData.enemyShotStrategy.create( "wreck00_shot" );
                        if( shotNode !is null )
                        {
                            shotNode.getSprite().prepare( "shoot", sprite );
                            SoundMgr.play( "(run)", "wreck00_gun" );
                        }
                    }

                    data.shootTime = HighResTimer.getElapsedTime() +
                        (data.shaking ? NGameDefs::DESTROY_BUILDING_SHOOTER_TIME : data.shootPlayerTime);
                }
            }
        }

        return mState;
    }
}

//
//  DESC: Descend into the game from above the screen
//
class AI_Wreck00_Descend
{
    CWreck00Node mNode;
    CEasing mEasingY;
    int mState = EAIS_INIT;

    AI_Wreck00_Descend( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void init()
    {
        CSprite @sprite = mNode.sprite;
        CWreck00Data @data = mNode.data;

        data.shootPlayerTime = NGameDefs::PASSIVE_SHOOTER_TIME;
        @data.building = null;
        data.shaking = false;
        data.hitCount = 0;
        data.ramTime = 0;
        data.shootTime = RandomInt( 0, 5000 );

        sprite.setPos( RandomInt( int(gAIData.minX), int(gAIData.maxX) ),
            Settings.getDeviceSizeHalf().h + sprite.getNode().getRadius() + RandomInt( 0, 200 ) );
        sprite.setFrame( 0 );

        const float offsetY = RandomInt( int(-Settings.getDeviceSizeHalf().h * 0.15), int(Settings.getDeviceSizeHalf().h * 0.5) );
        mEasingY.init( sprite.getPos().y, offsetY, abs(sprite.getPos().y - offsetY) / NGameDefs::PIXEL_PER_SEC_100, NEasing::outSine );
    }

    void reset()
    {
        mState = EAIS_INIT;
        mEasingY.clear();
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;

        if( mState == EAIS_INIT )
        {
            init();
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            mEasingY.execute();
            sprite.setPos( sprite.getPos().x, mEasingY.getValue() );

            if( mEasingY.isFinished() )
                mState = EAIS_SUCCESS;
        }

        return mState;
    }
}

//
//  DESC: Roam around the play area, locking onto buildings now and then
//
class AI_Wreck00_Roam
{
    CWreck00Node mNode;
    CEasing mEasingX;
    CEasing mEasingY;
    int mState = EAIS_ACTIVE;
    float mTime = 0;
    float mElapsed = 0;
    float mBaseY = 0;
    float mHoverTime = 0;
    float mHoverRamp = 0;
    float mHoverOffset = 0;
    int mPathShape = WRECK00_PATH_STRAIGHT;
    float mPathAmp = 0;
    float mSettleDX = 0;

    AI_Wreck00_Roam( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mEasingX.clear( true );
        mEasingY.clear( true );
        mElapsed = 0;
        if( mNode.data !is null )
            @mNode.data.building = null;
        mState = EAIS_ACTIVE;

        mHoverTime = RandomInt( 0, int(NGameDefs::WRECK00_HOVER_PERIOD) );
        mHoverRamp = 0;
        mHoverOffset = 0;
        mPathShape = WRECK00_PATH_STRAIGHT;
        mPathAmp = 0;
        mSettleDX = 0;
    }

    //
    //  DESC: Start a leg of the roam to an X (unwrapped, shortest path),
    //        at a random speed, and to a random Y
    //
    void startLeg( float targetX, float speedMin, float speedMax )
    {
        CSprite @sprite = mNode.sprite;

        const float deltaX = targetX - sprite.getPos().x;
        mTime = abs(deltaX) / (NGameDefs::PIXEL_PER_SEC_100 * (speedMin + (RandomArbitrary( 0, 1 ) * (speedMax - speedMin))));

        mSettleDX = 0;
        if( (abs(deltaX) > NGameDefs::WRECK00_OVERSHOOT_MIN_LEG) && (RandomArbitrary( 0, 1 ) < NGameDefs::WRECK00_OVERSHOOT_CHANCE) )
            mSettleDX = -((deltaX < 0) ? -1 : 1) * RandomInt( int(NGameDefs::WRECK00_OVERSHOOT_MIN), int(NGameDefs::WRECK00_OVERSHOOT_MAX) );

        mEasingX.init( sprite.getPos().x, targetX - mSettleDX, mTime, NEasing::inOutSine );

        mEasingY.init( mBaseY, mBaseY, 0, NEasing::inOutSine );
        mPathShape = WRECK00_PATH_STRAIGHT;

        if( abs(deltaX) > 100 )
        {
            const float offsetY = RandomInt( int(-Settings.getDeviceSizeHalf().h * 0.15), int(Settings.getDeviceSizeHalf().h * 0.5) );
            mEasingY.init( mBaseY, offsetY, mTime, NEasing::inOutSine );
            PickPathShape( mBaseY, offsetY );
        }
    }

    void PickPathShape( float startY, float endY )
    {
        mPathShape = RandomInt( WRECK00_PATH_STRAIGHT, WRECK00_PATH_S );
        mPathAmp = RandomInt( int(NGameDefs::WRECK00_PATH_AMP_MIN), int(NGameDefs::WRECK00_PATH_AMP_MAX) );

        const float minY = (startY < endY) ? startY : endY;
        const float maxY = (startY > endY) ? startY : endY;
        const float roomDown = minY - NGameDefs::WRECK00_PATH_MIN_Y;
        const float roomUp = NGameDefs::WRECK00_PATH_MAX_Y - maxY;

        if( mPathShape == WRECK00_PATH_DIP )
            mPathAmp = (roomDown < mPathAmp) ? roomDown : mPathAmp;
        else if( mPathShape == WRECK00_PATH_CLIMB )
            mPathAmp = (roomUp < mPathAmp) ? roomUp : mPathAmp;
        else if( mPathShape == WRECK00_PATH_S )
        {
            mPathAmp = (roomDown < mPathAmp) ? roomDown : mPathAmp;
            mPathAmp = (roomUp < mPathAmp) ? roomUp : mPathAmp;
        }

        if( mPathAmp < NGameDefs::WRECK00_PATH_AMP_MIN / 2 )
            mPathShape = WRECK00_PATH_STRAIGHT;
    }

    //
    //  DESC: Y offset of the leg's path shape, 0 at both ends of the leg
    //
    float PathOffset( float t )
    {
        if( (mPathShape == WRECK00_PATH_STRAIGHT) || (mTime <= 0) )
            return 0;

        if( t > 1 )
            t = 1;

        if( mPathShape == WRECK00_PATH_DIP )
            return -sin( t * 3.14159265 ) * mPathAmp;
        else if( mPathShape == WRECK00_PATH_CLIMB )
            return sin( t * 3.14159265 ) * mPathAmp;

        return sin( t * 3.14159265 * 2 ) * mPathAmp;
    }

    //
    //  DESC: Hover bob offset
    //
    float Hover()
    {
        const float elapsed = HighResTimer.getElapsedTime();

        mHoverTime += elapsed;
        mHoverRamp += elapsed / NGameDefs::WRECK00_HOVER_RAMP;
        if( mHoverRamp > 1 )
            mHoverRamp = 1;

        mHoverOffset = sin( mHoverTime * (3.14159265 * 2) / NGameDefs::WRECK00_HOVER_PERIOD ) * NGameDefs::WRECK00_HOVER_AMP * mHoverRamp;

        return mHoverOffset;
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CWreck00Data @data = mNode.data;

        if( (mState == EAIS_ACTIVE) && (gAIData.buildings.length() > 0) )
        {
            mElapsed += HighResTimer.getElapsedTime();
            mEasingY.execute();
            mEasingX.execute();

            if( mEasingY.isInitialized() )
            {
                sprite.setPos( mEasingX.getValue(), mEasingY.getValue() + Hover() + PathOffset( GetLegT() ) );

                if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                    sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                    sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );
            }

            if( mEasingX.isFinished() && mEasingY.isFinished() )
            {
                mBaseY = sprite.getPos().y - mHoverOffset;
                mElapsed = 0;

                if( mSettleDX != 0 )
                {
                    mEasingX.init( sprite.getPos().x, sprite.getPos().x + mSettleDX, NGameDefs::WRECK00_SETTLE_TIME, NEasing::inOutSine );
                    mEasingY.init( mBaseY, mBaseY, 0, NEasing::inOutSine );
                    mPathShape = WRECK00_PATH_STRAIGHT;
                    mSettleDX = 0;
                }
                else if( data.building is null )
                {
                    // Pick a free, living building
                    const int index = RandomInt( 0, int(gAIData.buildings.length()) - 1 );
                    CNode @targetBuilding = gAIData.buildings[index];

                    bool freeBuildingFound = true;
                    for( uint i = 0; i < gAIData.enemyStrategy.getActiveCount(); ++i )
                    {
                        CSprite @other = gAIData.enemyStrategy.getActiveNode( i ).getSprite();
                        CWreck00Data @otherData = (other !is null) ? WreckData( other ) : null;
                        if( (otherData !is null) && (otherData.building is targetBuilding) )
                        {
                            freeBuildingFound = false;
                            break;
                        }
                    }

                    if( freeBuildingFound && (mNode.group !is null) && mNode.group.canLock() && (RandomArbitrary( 0, 1 ) < NGameDefs::WRECK00_LOCK_CHANCE) )
                    {
                        @data.building = targetBuilding;

                        if( mNode.group.CountLocks() >= NGameDefs::WRECK00_MAX_LOCKS )
                            mNode.group.capReached = true;

                        const float deltaX = WrapDelta( targetBuilding.getObject().getPos().x - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                        startLeg( sprite.getPos().x + deltaX, NGameDefs::WRECK00_LOCK_SPEED_MIN, NGameDefs::WRECK00_LOCK_SPEED_MAX );
                    }

                    if( data.building is null )
                    {
                        float offsetX = gAIData.playerShipSprite.getPos().x;

                        if( int(gAIData.buildings.length()) >= int(gAIData.enemyStrategy.getActiveCount()) )
                        {
                            offsetX = RandomInt( int(gAIData.minX), int(gAIData.maxX) );
                        }
                        else
                        {
                            const float deltaX = WrapDelta( offsetX - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                            offsetX = sprite.getPos().x + deltaX;
                        }

                        startLeg( offsetX, NGameDefs::WRECK00_LEG_SPEED_MIN, NGameDefs::WRECK00_LEG_SPEED_MAX );
                    }
                }
                else
                {
                    mState = EAIS_SUCCESS;
                }
            }
        }

        return mState;
    }

    //
    //  DESC: How far along the current leg is, 0 to 1. The easing's elapsed
    //        time over its total.
    //
    float GetLegT()
    {
        return mEasingX.isFinished() ? 1 : ((mTime > 0) ? (mElapsed / (mTime * 1000)) : 0);
    }
}

//
//  DESC: Descend onto the locked building
//
class AI_Wreck00_DescendToBuilding
{
    CWreck00Node mNode;
    CEasing mEasingY;
    int mState = EAIS_ACTIVE;

    AI_Wreck00_DescendToBuilding( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
        mEasingY.clear( true );
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CWreck00Data @data = mNode.data;
        CNode @building = data.building;

        // Shot down: the die script let go of the building
        if( !sprite.isCollisionEnabled() || building is null )
            return mState;

        if( mState == EAIS_ACTIVE )
        {
            if( !mEasingY.isInitialized() )
            {
                const float offsetY = building.getObject().getPos().y + (building.getSprite().getSize().h / 2) +
                    (sprite.getSize().h / 2) - 20;
                mEasingY.init( sprite.getPos().y, offsetY, abs(sprite.getPos().y - offsetY) / NGameDefs::PIXEL_PER_SEC_100, NEasing::inOutSine );
            }

            mEasingY.execute();
            sprite.setPos( sprite.getPos().x, mEasingY.getValue() );

            // Shoot at the player faster from here on
            data.shootPlayerTime = NGameDefs::AGGRESSIVE_SHOOTER_TIME;

            if( mEasingY.isFinished() )
            {
                mState = EAIS_SUCCESS;
                SoundMgr.play( "(run)", "wreck00_attack_building" );
                sprite.setFrame( 1 );
            }
        }

        return mState;
    }
}

//
//  DESC: Shake the building until it falls
//
class AI_Wreck00_DestroyBuilding
{
    CWreck00Node mNode;
    int mState = EAIS_ACTIVE;
    float mShakeTime = 0;
    int mShakeTimeout = 40;
    int mIndexX = 0;
    int mIndexY = 2;
    array<array<int>> mShakeLevel;
    array<int> @mOffset;

    AI_Wreck00_DestroyBuilding( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );

        mShakeLevel.insertLast( CreateShakeLevel( 1 ) );
        mShakeLevel.insertLast( CreateShakeLevel( 2 ) );
        mShakeLevel.insertLast( CreateShakeLevel( 3 ) );
        mShakeLevel.insertLast( CreateShakeLevel( 4 ) );
        mShakeLevel.insertLast( CreateShakeLevel( 5 ) );
    }

    array<int> CreateShakeLevel( int amp )
    {
        array<int> level = { -amp, amp, 0, amp, -amp };
        return level;
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
        mShakeTime = 0;
        mShakeTimeout = 40;
        mIndexX = 0;
        mIndexY = 2;
        @mOffset = mShakeLevel[0];
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CWreck00Data @data = mNode.data;
        CNode @building = data.building;

        // Shot down: the die script let go of the building
        if( !sprite.isCollisionEnabled() || building is null )
            return mState;

        if( mState == EAIS_ACTIVE )
        {
            mShakeTime -= HighResTimer.getElapsedTime();

            // Cache the building's resting position before shaking it
            if( !data.shaking )
            {
                data.shaking = true;
                data.buildingBaseX = building.getObject().getPos().x;
                data.buildingBaseY = building.getObject().getPos().y;
            }

            // The steps are timed by the clock, not by frames
            while( (mState == EAIS_ACTIVE) && (mShakeTime < 0) )
            {
                mShakeTime += mShakeTimeout + WRECK00_SHAKE_STEP_EXTRA_MS;
                sprite.incPos( mOffset[mIndexX], mOffset[mIndexY] );

                // Shake the building with it, jittering downward only
                const int amp = mOffset[1];
                building.getObject().setPos(
                    data.buildingBaseX + RandomInt( -amp, amp ),
                    data.buildingBaseY + RandomInt( -amp, 0 ) );

                mIndexX = (mIndexX + 1) % int(mOffset.length());
                mIndexY = (mIndexY + 1) % int(mOffset.length());

                if( mIndexX == 0 )
                {
                    mShakeTimeout--;

                    if( mShakeTimeout == 30 )
                        @mOffset = mShakeLevel[1];
                    else if( mShakeTimeout == 20 )
                        @mOffset = mShakeLevel[2];
                    else if( mShakeTimeout == 10 )
                        @mOffset = mShakeLevel[3];
                    else if( mShakeTimeout == 0 )
                        @mOffset = mShakeLevel[4];
                    else if( mShakeTimeout == -10 )
                    {
                        building.getObject().setPos( data.buildingBaseX, data.buildingBaseY );
                        data.shaking = false;

                        CNode @deadBuilding = building;
                        @data.building = null;

                        // The building's die script falls off screen
                        deadBuilding.getSprite().prepare( "die" );

                        mState = (gAIData.buildings.length() == 1) ? EAIS_FAILURE : EAIS_SUCCESS;
                    }
                }
            }
        }

        return mState;
    }
}

//
//  DESC: Register the AI scripts and load the enemy trees. Runs in the
//        (run) script group, so the classes resolve there, on the main
//        thread at level start.
//
void Run_RegisterAndLoadAI()
{
    AIMgr.registerHead( "AI_Enemy_Head" );

    AIMgr.registerGroup( "AI_Wreck00_Group" );
    AIMgr.registerLeaf( "AI_Wreck00_Shoot" );
    AIMgr.registerLeaf( "AI_Wreck00_Descend" );
    AIMgr.registerLeaf( "AI_Wreck00_Roam" );
    AIMgr.registerLeaf( "AI_Wreck00_DescendToBuilding" );
    AIMgr.registerLeaf( "AI_Wreck00_DestroyBuilding" );

    AIMgr.registerLeaf( "AI_MiniBoss00_Descend" );
    AIMgr.registerLeaf( "AI_MiniBoss00_Go" );
    AIMgr.registerLeaf( "AI_MiniBoss00_DropMines" );
    AIMgr.registerLeaf( "AI_MiniBoss01_Descend" );
    AIMgr.registerLeaf( "AI_MiniBoss01_Seek_and_Destroy" );

    AIMgr.loadFromXML( "data/objects/ai/wreck00.ai" );
    AIMgr.loadFromXML( "data/objects/ai/mini_boss_00.ai" );
    AIMgr.loadFromXML( "data/objects/ai/mini_boss_01.ai" );

    // The run state in (main) calls this at restart, before the strategies
    // reload: a separate script group can't call it directly
    scriptCleanupCallback.set( @Run_ClearRunAI );
}
