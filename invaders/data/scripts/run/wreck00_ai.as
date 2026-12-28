//
//  FILE:  wreck00_ai.as
//  DESC:  The wreck00 enemy's AI: descend, roam, shoot, lock onto a
//         building, attack and destroy it. Ported from the JavaScript
//         game's wreck00aiscripts.js.
//

//
//  DESC: Register the wreck00 AI scripts and load its tree
//
void Wreck00_RegisterAI()
{
    AIMgr.registerGroup( "AI_Wreck00_Group" );
    AIMgr.registerLeaf( "AI_Wreck00_Shoot" );
    AIMgr.registerLeaf( "AI_Wreck00_Descend" );
    AIMgr.registerLeaf( "AI_Wreck00_Roam" );
    AIMgr.registerLeaf( "AI_Wreck00_DescendToBuilding" );
    AIMgr.registerLeaf( "AI_Wreck00_DestroyBuilding" );

    AIMgr.loadFromXML( "data/objects/ai/wreck00.ai" );
}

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
    CNode @targetBuilding;          // The building it locked onto
    bool shakingBuilding = false;   // Attacking the building
    float buildingBaseX = 0;        // The building's resting position
    float buildingBaseY = 0;
    float shootTime = 0;
    float shoot_player_time = PASSIVE_SHOOTER_TIME;
}

array<CWreck00Data @> gWreckData;
array<uint> gWreckIds;

//
//  DESC: An enemy's shared state, made on first use
//
CWreck00Data @WreckData( CSprite @sprite, bool create = false )
{
    if( sprite is null )
        return null;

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
    if( sprite is null )
        return;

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
            if( countLocks() == 0 )
            {
                capReached = false;
                lockCooldown = WRECK00_LOCK_COOLDOWN;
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
    int countLocks()
    {
        int count = 0;

        if( gAIData.enemyStrategy !is null )
        {
            for( uint i = 0; i < gAIData.enemyStrategy.getActiveCount(); ++i )
            {
                CNode @node = gAIData.enemyStrategy.getActiveNode( i );
                if( node is null )
                    continue;

                CSprite @sprite = node.getSprite();
                if( (sprite !is null) &&
                    (node.getId() == WRECK00_SHIP_ID) &&
                    sprite.isCollisionEnabled() )
                {
                    CWreck00Data @data = WreckData( sprite );
                    if( (data !is null) && (data.targetBuilding !is null) )
                        count++;
                }
            }
        }

        return count;
    }

    //
    //  DESC: Can a wreck00 lock onto a building?
    //
    bool canLock()
    {
        return !capReached && (lockCooldown <= 0) && (countLocks() < WRECK00_MAX_LOCKS);
    }
}

//
//  DESC: What every wreck00 AI leaf needs: the node data, the head, the
//        sprite, and the enemy's shared state
//
class AI_Wreck00_base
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
    AI_Wreck00_base mBase;
    int mState = EAIS_ACTIVE;

    AI_Wreck00_Shoot( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mBase.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
    }

    int evaluate()
    {
        CSprite @sprite = mBase.sprite;
        CWreck00Data @data = mBase.data;

        if( (gAIData.playerShipSprite !is null) &&
            gAIData.playerShipSprite.isCollisionEnabled() &&
            ((sprite.getPos().y + sprite.getNode().getRadius()) < Settings.getDeviceSizeHalf().h) )
        {
            data.shootTime -= HighResTimer.getElapsedTime();

            if( data.shootTime < 0 )
            {
                if( gAIData.camera.inViewWrapped(
                        sprite.getTransPos(), sprite.getNode().getRadius(), GAMEPLAY_LOOPING_WRAP_DIST * 2 ) )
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
                        (data.shakingBuilding ? DESTROY_BUILDING_SHOOTER_TIME : data.shoot_player_time);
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
    AI_Wreck00_base mBase;
    CEasing mEasingY;
    int mState = EAIS_INIT;

    AI_Wreck00_Descend( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mBase.setup( nodeData, head, sprite );
    }

    void init()
    {
        CSprite @sprite = mBase.sprite;
        CWreck00Data @data = mBase.data;

        data.shoot_player_time = PASSIVE_SHOOTER_TIME;
        @data.targetBuilding = null;
        data.shakingBuilding = false;
        data.shootTime = RandomInt( 0, 5000 );

        sprite.setPos(
            RandomInt( int(gAIData.minX), int(gAIData.maxX) ),
            Settings.getDeviceSizeHalf().h + sprite.getNode().getRadius() + RandomInt( 0, 200 ) );
        sprite.setFrame( 0 );

        const float offsetY = RandomInt(
            int(-Settings.getDeviceSizeHalf().h * 0.15),
            int(Settings.getDeviceSizeHalf().h * 0.5) );

        // Calculated to move in pixels per second
        mEasingY.init(
            sprite.getPos().y, offsetY,
            abs( sprite.getPos().y - offsetY ) / PIXEL_PER_SEC_100, NEasing::outSine );
    }

    void reset()
    {
        mState = EAIS_INIT;
        mEasingY.clear();
    }

    //
    //  DESC: Handle the descend
    //
    int evaluate()
    {
        CSprite @sprite = mBase.sprite;

        // Do first time inits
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
    AI_Wreck00_base mBase;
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
        mBase.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mEasingX.clear( true );
        mEasingY.clear( true );
        mElapsed = 0;
        if( mBase.data !is null )
            @mBase.data.targetBuilding = null;
        mState = EAIS_ACTIVE;

        // Hover bob, eased in from 0 so it doesn't jump
        mHoverTime = RandomInt( 0, int(WRECK00_HOVER_PERIOD) );
        mHoverRamp = 0;
        mHoverOffset = 0;

        // Path shape of the current leg and the settle back after an overshoot
        mPathShape = WRECK00_PATH_STRAIGHT;
        mPathAmp = 0;
        mSettleDX = 0;
    }

    //
    //  DESC: Start a leg of the roam to an X (unwrapped, from the shortest
    //        path), at a random speed, and to a random Y
    //
    void startLeg( float targetX, float speedMin, float speedMax )
    {
        CSprite @sprite = mBase.sprite;

        const float deltaX = targetX - sprite.getPos().x;
        mTime = abs( deltaX ) / (PIXEL_PER_SEC_100 * (speedMin + (RandomArbitrary( 0, 1 ) * (speedMax - speedMin))));
        mElapsed = 0;

        mSettleDX = 0;
        if( (abs( deltaX ) > WRECK00_OVERSHOOT_MIN_LEG) &&
            (RandomArbitrary( 0, 1 ) < WRECK00_OVERSHOOT_CHANCE) )
        {
            mSettleDX = -((deltaX < 0) ? -1 : 1) *
                RandomInt( int(WRECK00_OVERSHOOT_MIN), int(WRECK00_OVERSHOOT_MAX) );
        }

        mEasingX.init( sprite.getPos().x, targetX - mSettleDX, mTime, NEasing::inOutSine );

        // Force an initialization to start the movement on first time execution
        mEasingY.init( mBaseY, mBaseY, 0, NEasing::inOutSine );
        mPathShape = WRECK00_PATH_STRAIGHT;

        // Only set the Y easing if not the same building position as we are now
        if( abs( deltaX ) > 100 )
        {
            // Generate the Y range in which the enemy will travel
            const float offsetY = RandomInt(
                int(-Settings.getDeviceSizeHalf().h * 0.15),
                int(Settings.getDeviceSizeHalf().h * 0.5) );
            mEasingY.init( mBaseY, offsetY, mTime, NEasing::inOutSine );
            pickPathShape( mBaseY, offsetY );
        }
    }

    //
    //  DESC: Pick the shape of a leg's path at random: straight, a dip, a
    //        climb or an S curve
    //
    void pickPathShape( float startY, float endY )
    {
        mPathShape = RandomInt( WRECK00_PATH_STRAIGHT, WRECK00_PATH_S );
        mPathAmp = RandomInt( int(WRECK00_PATH_AMP_MIN), int(WRECK00_PATH_AMP_MAX) );

        const float minY = (startY < endY) ? startY : endY;
        const float maxY = (startY > endY) ? startY : endY;
        const float roomDown = minY - WRECK00_PATH_MIN_Y;
        const float roomUp = WRECK00_PATH_MAX_Y - maxY;
        if( mPathShape == WRECK00_PATH_DIP )
            mPathAmp = (roomDown < mPathAmp) ? roomDown : mPathAmp;
        else if( mPathShape == WRECK00_PATH_CLIMB )
            mPathAmp = (roomUp < mPathAmp) ? roomUp : mPathAmp;
        else if( mPathShape == WRECK00_PATH_S )
        {
            mPathAmp = (roomDown < mPathAmp) ? roomDown : mPathAmp;
            mPathAmp = (roomUp < mPathAmp) ? roomUp : mPathAmp;
        }

        // Not enough room for it: straight
        if( mPathAmp < WRECK00_PATH_AMP_MIN / 2 )
            mPathShape = WRECK00_PATH_STRAIGHT;
    }

    //
    //  DESC: Y offset of the leg's path shape (added to the eased Y), 0 at
    //        both ends of the leg
    //
    float pathOffset( float t )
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
    //  DESC: Hover bob offset (added to the eased Y)
    //
    float hover()
    {
        const float elapsed = HighResTimer.getElapsedTime();

        mHoverTime += elapsed;
        mHoverRamp += elapsed / WRECK00_HOVER_RAMP;
        if( mHoverRamp > 1 )
            mHoverRamp = 1;

        mHoverOffset = sin( mHoverTime * (3.14159265 * 2) / WRECK00_HOVER_PERIOD ) *
            WRECK00_HOVER_AMP * mHoverRamp;

        return mHoverOffset;
    }

    //
    //  DESC: How far along the current leg is, 0 to 1
    //
    float getLegT()
    {
        return mEasingX.isFinished() ? 1 : ((mTime > 0) ? (mElapsed / (mTime * 1000)) : 0);
    }

    //
    //  DESC: Handle the roam until a target lock
    //
    int evaluate()
    {
        CSprite @sprite = mBase.sprite;
        CWreck00Data @data = mBase.data;

        if( (mState == EAIS_ACTIVE) && (gAIData.buildings.length() > 0) )
        {
            mElapsed += HighResTimer.getElapsedTime();
            mEasingY.execute();
            mEasingX.execute();

            // First iteration, the easing is uninitialized so don't use the value which is 0,0
            if( mEasingY.isInitialized() )
            {
                sprite.setPos( mEasingX.getValue(), mEasingY.getValue() + hover() + pathOffset( getLegT() ) );

                // Wrap the sprite position when crossing the map boundary
                if( sprite.getPos().x < -GAMEPLAY_LOOPING_WRAP_DIST )
                    sprite.incPos( GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                else if( sprite.getPos().x > GAMEPLAY_LOOPING_WRAP_DIST )
                    sprite.incPos( -(GAMEPLAY_LOOPING_WRAP_DIST * 2) );
            }

            if( mEasingX.isFinished() && mEasingY.isFinished() )
            {
                // Start the next move from the Y without the hover bob, so
                // the bob carries on smoothly
                mBaseY = sprite.getPos().y - mHoverOffset;
                mElapsed = 0;

                // Overshot the end of the leg: settle back to it
                if( mSettleDX != 0 )
                {
                    mEasingX.init( sprite.getPos().x, sprite.getPos().x + mSettleDX,
                        WRECK00_SETTLE_TIME, NEasing::inOutSine );
                    mEasingY.init( mBaseY, mBaseY, 0, NEasing::inOutSine );
                    mPathShape = WRECK00_PATH_STRAIGHT;
                    mSettleDX = 0;
                }
                else if( data.targetBuilding is null )
                {
                    // Randomly pick a building to target
                    const int index = RandomInt( 0, int(gAIData.buildings.length()) - 1 );
                    CNode @targetBuilding = gAIData.buildings[index];

                    // Find a building that's not already targeted
                    const bool freeBuildingFound = !IsBuildingTargeted( targetBuilding );

                    if( !Building_IsDestroyedById( int(targetBuilding.getUniqueId()) ) &&
                        freeBuildingFound && (mBase.group !is null) &&
                        mBase.group.canLock() && (RandomArbitrary( 0, 1 ) < WRECK00_LOCK_CHANCE) )
                    {
                        // Set the target building
                        @data.targetBuilding = targetBuilding;

                        // Reached the cap: no more locks until they've all cleared
                        if( mBase.group.countLocks() >= WRECK00_MAX_LOCKS )
                            mBase.group.capReached = true;

                        // Use shortest path considering map wrapping
                        const float deltaX = WrapDelta(
                            targetBuilding.getObject().getPos().x - sprite.getPos().x,
                            GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                        startLeg( sprite.getPos().x + deltaX,
                            WRECK00_LOCK_SPEED_MIN, WRECK00_LOCK_SPEED_MAX );
                    }

                    // If a building is not targeted, go after the player
                    // unless there are more enemies than buildings
                    if( data.targetBuilding is null )
                    {
                        float offsetX = gAIData.playerShipSprite.getPos().x;

                        if( int(gAIData.buildings.length()) >= int(gAIData.enemyStrategy.getActiveCount()) )
                        {
                            offsetX = RandomInt( int(gAIData.minX), int(gAIData.maxX) );
                        }
                        else
                        {
                            // Use shortest path considering map wrapping
                            const float deltaX = WrapDelta(
                                offsetX - sprite.getPos().x, GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                            offsetX = sprite.getPos().x + deltaX;
                        }

                        startLeg( offsetX, WRECK00_LEG_SPEED_MIN, WRECK00_LEG_SPEED_MAX );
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
}

//
//  DESC: Descend onto the locked building
//
class AI_Wreck00_DescendToBuilding
{
    AI_Wreck00_base mBase;
    CEasing mEasingY;
    int mState = EAIS_ACTIVE;

    AI_Wreck00_DescendToBuilding( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mBase.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
        mEasingY.clear( true );
    }

    //
    //  DESC: Handle the descend onto the target
    //
    int evaluate()
    {
        CSprite @sprite = mBase.sprite;
        CWreck00Data @data = mBase.data;
        CNode @building = data.targetBuilding;

        // Shot down: the die script let go of the building
        if( !sprite.isCollisionEnabled() || (building is null) )
            return mState;

        if( mState == EAIS_ACTIVE )
        {
            // First iteration, init the easing
            if( !mEasingY.isInitialized() )
            {
                const float offsetY = building.getObject().getPos().y +
                    (building.getSprite().getSize().h / 2) + (sprite.getSize().h / 2) - 20;
                mEasingY.init( sprite.getPos().y, offsetY,
                    abs( sprite.getPos().y - offsetY ) / PIXEL_PER_SEC_100, NEasing::inOutSine );
            }

            mEasingY.execute();
            sprite.setPos( sprite.getPos().x, mEasingY.getValue() );

            // Shoot at the player faster from here on
            data.shoot_player_time = AGGRESSIVE_SHOOTER_TIME;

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
    AI_Wreck00_base mBase;
    int mState = EAIS_ACTIVE;
    float mShakeTime = 0;
    int mShakeTimeout = 40;
    int mIndexX = 0;
    int mIndexY = 2;
    array<array<int>> mShakeLevel;
    array<int> @mOffset;

    AI_Wreck00_DestroyBuilding( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mBase.setup( nodeData, head, sprite );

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

    //
    //  DESC: Handle the attack on the building
    //
    int evaluate()
    {
        CSprite @sprite = mBase.sprite;
        CWreck00Data @data = mBase.data;
        CNode @building = data.targetBuilding;

        // Shot down: the die script let go of the building
        if( !sprite.isCollisionEnabled() || (building is null) )
            return mState;

        if( mState == EAIS_ACTIVE )
        {
            mShakeTime -= HighResTimer.getElapsedTime();

            // Cache the building's resting position before shaking it
            if( !data.shakingBuilding )
            {
                data.shakingBuilding = true;
                data.buildingBaseX = building.getObject().getPos().x;
                data.buildingBaseY = building.getObject().getPos().y;
            }

            // Shake the enemy to simulate it attacking the building. The
            // steps are timed by the clock, not by frames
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
                        data.shakingBuilding = false;

                        CNode @deadBuilding = building;
                        @data.targetBuilding = null;

                        // The building's die script falls off screen; mark it
                        // destroyed now, as the JavaScript constructor does
                        deadBuilding.getSprite().prepare( "die" );
                        Building_MarkDestroyed( deadBuilding.getSprite() );

                        if( gAIData.buildings.length() == 1 )
                            mState = EAIS_FAILURE;
                        else
                            mState = EAIS_SUCCESS;
                    }
                }
            }
        }

        return mState;
    }
}
