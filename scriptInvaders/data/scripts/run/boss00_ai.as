
//
//  FILE:  boss00_ai.as
//  DESC:  boss00's AI: descend onto a far building, attack it with a beam
//         (interruptible by shooting the hit bar), move on, hold over empty
//         spots, firing missiles the whole time
//

//
//  DESC: Register the boss00 AI scripts and load its tree
//
void Boss00_RegisterAI()
{
    AIMgr.registerLeaf( "AI_Boss00_Descend" );
    AIMgr.registerLeaf( "AI_Boss00_PickAndMoveToBuilding" );
    AIMgr.registerLeaf( "AI_Boss00_StartAttack" );
    AIMgr.registerLeaf( "AI_Boss00_GrowBeam" );
    AIMgr.registerLeaf( "AI_Boss00_Destroy" );
    AIMgr.registerLeaf( "AI_Boss00_Shoot" );
    AIMgr.registerLeaf( "AI_Boss00_RetractBeam" );
    AIMgr.registerLeaf( "AI_Boss00_SaveBuilding" );
    AIMgr.registerLeaf( "AI_Boss00_EndAttack" );
    AIMgr.registerLeaf( "AI_Boss00_StartHold" );
    AIMgr.registerCondition( "AI_Boss00_OverBuilding" );
    AIMgr.registerCondition( "AI_Boss00_Interrupted" );

    AIMgr.loadFromXML( "data/objects/ai/boss00.ai" );
}

//
//  DESC: Per-boss state shared by its AI leaves and ship scripts (the
//        JavaScript game keeps these as fields on the sprite)
//
class CBossData
{
    float shootTime = 0;
    float fireInterval = NGameDefs::BOSS00_FIRE_INTERVAL;

    bool vulnerable = false;
    bool interrupted = false;

    CSprite @beamSprite = null;
    CNode @targetBuilding = null;
    float buildingBaseX = 0;
    float buildingBaseY = 0;

    int bossHealth = NGameDefs::BOSS00_HEALTH_MAX;
    int bossHitBar = NGameDefs::BOSS00_HIT_BAR_MAX;
    uiControl @healthBarCtrl = null;
    uiControl @hitBarCtrl = null;
}

array<CBossData @> gBossData;
array<uint> gBossIds;

CBossData @BossData( CSprite @sprite, bool create = false )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gBossIds.length(); ++i )
        if( gBossIds[i] == id )
            return gBossData[i];

    if( !create )
        return null;

    CBossData @data = CBossData();
    gBossIds.insertLast( id );
    gBossData.insertLast( data );

    return data;
}

CBossData @BossDataById( uint id )
{
    for( uint i = 0; i < gBossIds.length(); ++i )
        if( gBossIds[i] == id )
            return gBossData[i];

    return null;
}

void RemoveBossData( CSprite @sprite )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gBossIds.length(); ++i )
    {
        if( gBossIds[i] == id )
        {
            gBossData.removeAt( i );
            gBossIds.removeAt( i );
            break;
        }
    }
}

void ClearBossData()
{
    gBossData.resize( 0 );
    gBossIds.resize( 0 );
}

//
//  DESC: Set the boss's vulnerable state (the run state queries it through
//        Boss00_IsVulnerable, like the JavaScript game reads sprite.vulnerable)
//
void SetBossVulnerable( CBossData @data, bool value )
{
    data.vulnerable = value;
}

//
//  DESC: What every boss00 AI leaf needs: the node data, the head, the
//        sprite, the shared state, and its helpers
//
class CBoss00Node
{
    AINodeData @nodeData;
    AIHead @head;
    CSprite @sprite;
    CBossData @data;

    // Building selection scratch
    array<CNode @> _candAry;
    int freeCount = 0;
    bool onlyNearTargets = false;

    void setup( AINodeData @inNodeData, AIHead @inHead, CSprite @inSprite )
    {
        @nodeData = inNodeData;
        @head = inHead;
        @sprite = inSprite;
        @data = BossData( sprite, true );
    }

    //
    //  DESC: Show/hide the boss health and hit bars (only while it can take damage)
    //
    void setBarsVisible( bool visible )
    {
        if( data.healthBarCtrl !is null )
            data.healthBarCtrl.setVisible( visible );

        if( data.hitBarCtrl !is null )
            data.hitBarCtrl.setVisible( visible );
    }

    //
    //  DESC: Fire a missile at the player about once a second while in view
    //
    void shootPlayer()
    {
        if( gAIData.playerShipSprite.isCollisionEnabled() )
        {
            data.shootTime -= HighResTimer.getElapsedTime();

            if( data.shootTime < 0 )
            {
                if( gAIData.camera.inViewWrapped( sprite.getTransPos(), sprite.getNode().getRadius(), NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) )
                {
                    CNode @shotNode = gAIData.enemyShotStrategy.create( "boss00_shot" );
                    if( shotNode !is null )
                        shotNode.getSprite().prepare( "shoot", sprite );

                    SoundMgr.play( "(run)", "boss_rocket_launch" );

                    data.shootTime = data.fireInterval;
                }
            }
        }
    }

    //
    //  DESC: Restore the target building to its resting position
    //
    void restoreBuilding()
    {
        if( data.targetBuilding !is null )
            data.targetBuilding.getObject().setPos( data.buildingBaseX, data.buildingBaseY );
    }

    //
    //  DESC: Wrap-aware distance between two world X positions
    //
    float wrapDistX( float x1, float x2 )
    {
        return abs( WrapDelta( x1 - x2, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) );
    }

    //
    //  DESC: Wrap-aware shortest delta from the boss to a world X
    //
    float wrapDeltaX( float targetX )
    {
        return WrapDelta( targetX - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
    }

    //
    //  DESC: Gather the buildings the boss can target. Returns the count.
    //
    int gatherTargets()
    {
        _candAry.resize( 0 );

        for( uint i = 0; i < gAIData.buildings.length(); ++i )
        {
            CNode @building = gAIData.buildings[i];

            // Skip destroyed buildings and ones already targeted
            if( !IsBuildingDestroyed( building ) && !IsBuildingTargeted( building ) )
                _candAry.insertLast( building );
        }

        return int(_candAry.length());
    }

    //
    //  DESC: Select the building for the first descent: far from the player
    //
    CNode @selectDescendBuilding()
    {
        if( gatherTargets() == 0 )
            return null;

        const float playerX = gAIData.playerShipSprite.getPos().x;

        float maxDist = 0;
        for( uint i = 0; i < _candAry.length(); ++i )
            maxDist = MaxF( maxDist, wrapDistX( _candAry[i].getObject().getPos().x, playerX ) );

        // Collect the far half by compacting in place
        int farCount = 0;
        for( uint i = 0; i < _candAry.length(); ++i )
        {
            if( wrapDistX( _candAry[i].getObject().getPos().x, playerX ) >= maxDist * 0.5 )
            {
                @_candAry[farCount] = _candAry[i];
                ++farCount;
            }
        }

        return _candAry[ randomInt( 0, farCount - 1 ) ];
    }

    //
    //  DESC: Select the next building to move to, a good distance from the boss
    //
    CNode @selectNextBuilding()
    {
        freeCount = gatherTargets();
        onlyNearTargets = false;

        if( freeCount == 0 )
            return null;

        // Keep only buildings a good distance from the boss
        int farCount = 0;
        for( uint i = 0; i < _candAry.length(); ++i )
        {
            if( wrapDistX( _candAry[i].getObject().getPos().x, sprite.getPos().x ) >= NGameDefs::BOSS00_MIN_TARGET_DIST )
            {
                @_candAry[farCount] = _candAry[i];
                ++farCount;
            }
        }

        // Only nearby buildings left - pick from all of them
        onlyNearTargets = (farCount == 0);
        if( onlyNearTargets )
            farCount = int(_candAry.length());

        return _candAry[ randomInt( 0, farCount - 1 ) ];
    }

    //
    //  DESC: Pick an empty spot on the map, far from fromX and clear of buildings
    //
    float pickSpotX( float fromX )
    {
        float spotX = 0;
        bool hasFarX = false;
        float farX = 0;

        for( int i = 0; i < NGameDefs::BOSS00_SPOT_TRIES; ++i )
        {
            const float x = RandomArbitrary( -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST );
            spotX = x;

            if( wrapDistX( x, fromX ) >= NGameDefs::BOSS00_MIN_TARGET_DIST )
            {
                farX = x;
                hasFarX = true;

                if( isSpotClear( x ) )
                    return x;
            }
        }

        return hasFarX ? farX : spotX;
    }

    //
    //  DESC: Is no standing building within BOSS00_SPOT_CLEAR_DIST of this X?
    //
    bool isSpotClear( float x )
    {
        for( uint i = 0; i < gAIData.buildings.length(); ++i )
        {
            CNode @building = gAIData.buildings[i];
            if( !IsBuildingDestroyed( building ) && (wrapDistX( building.getObject().getPos().x, x ) < NGameDefs::BOSS00_SPOT_CLEAR_DIST) )
                return false;
        }

        return true;
    }
}

//
//  DESC: Descend directly onto a far building and start destroying. No
//        building free: descend on an empty spot (the tree holds there).
//
class AI_Boss00_Descend
{
    CBoss00Node mNode;
    CEasing mEasingY;
    int mState = EAIS_INIT;

    AI_Boss00_Descend( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void init()
    {
        CSprite @sprite = mNode.sprite;
        CBossData @data = mNode.data;

        // Cache the progress bar controls and init the boss state
        CNode @healthNode = sprite.getNode().findChild( "UIBossHealthBar" );
        CNode @hitNode = sprite.getNode().findChild( "UIBossHitBar" );

        @data.healthBarCtrl = (healthNode !is null) ? healthNode.getControl() : null;
        @data.hitBarCtrl = (hitNode !is null) ? hitNode.getControl() : null;

        if( data.healthBarCtrl !is null )
        {
            data.healthBarCtrl.setProgressBarMaxValue( NGameDefs::BOSS00_HEALTH_MAX );
            data.healthBarCtrl.setProgressBarValue( NGameDefs::BOSS00_HEALTH_MAX );
        }

        if( data.hitBarCtrl !is null )
        {
            data.hitBarCtrl.setProgressBarMaxValue( NGameDefs::BOSS00_HIT_BAR_MAX );
            data.hitBarCtrl.setProgressBarValue( NGameDefs::BOSS00_HIT_BAR_MAX );
        }

        data.bossHealth = NGameDefs::BOSS00_HEALTH_MAX;
        data.bossHitBar = NGameDefs::BOSS00_HIT_BAR_MAX;
        data.fireInterval = NGameDefs::BOSS00_FIRE_INTERVAL;
        SetBossVulnerable( data, false );
        data.interrupted = false;
        @data.targetBuilding = null;

        // Not hittable while descending - hide the bars
        sprite.setCollisionEnable( false );
        mNode.setBarsVisible( false );

        // Select a far building and descend onto it, or onto an empty spot
        @data.targetBuilding = mNode.selectDescendBuilding();
        if( data.targetBuilding !is null )
            sprite.setPos( data.targetBuilding.getObject().getPos().x, sprite.getPos().y );
        else
            sprite.setPos( mNode.pickSpotX( gAIData.playerShipSprite.getPos().x ), sprite.getPos().y );

        // Ease down to the attack height over the building
        const float time = abs( sprite.getPos().y - NGameDefs::BOSS00_RESTING_Y ) / NGameDefs::BOSS00_DESCEND_PIXELS_PER_SEC;
        mEasingY.init( sprite.getPos().y, NGameDefs::BOSS00_RESTING_Y, time, NEasing::outSine );
    }

    void reset()
    {
        mState = EAIS_INIT;
        mEasingY.clear();
    }

    int evaluate()
    {
        if( mState == EAIS_INIT )
        {
            init();
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            mEasingY.execute();
            mNode.sprite.setPos( mNode.sprite.getPos().x, mEasingY.getValue() );

            if( mEasingY.isFinished() )
            {
                // Arrived - now hittable, show the bars (not over an empty spot)
                mNode.sprite.setCollisionEnable( true );

                if( mNode.data.targetBuilding !is null )
                {
                    SetBossVulnerable( mNode.data, true );
                    mNode.setBarsVisible( true );
                }

                mState = EAIS_SUCCESS;
            }
        }

        return mState;
    }
}

//
//  DESC: Pick a far building and fast-move to it (or to an empty spot)
//
class AI_Boss00_PickAndMoveToBuilding
{
    CBoss00Node mNode;
    CEasing mEasingX;
    int mState = EAIS_ACTIVE;
    bool mSelected = false;

    AI_Boss00_PickAndMoveToBuilding( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
        mSelected = false;
        mEasingX.clear( true );
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CBossData @data = mNode.data;

        if( mState == EAIS_ACTIVE )
        {
            if( !mSelected )
            {
                @data.targetBuilding = mNode.selectNextBuilding();

                float destX;
                if( (data.targetBuilding is null) ||
                    (((mNode.freeCount <= NGameDefs::BOSS00_SPOT_FEW_BUILDINGS) || mNode.onlyNearTargets) &&
                     (RandomArbitrary( 0, 1 ) < NGameDefs::BOSS00_SPOT_CHANCE)) )
                {
                    @data.targetBuilding = null;
                    mNode.onlyNearTargets = false;
                    destX = mNode.pickSpotX( sprite.getPos().x );
                }
                else
                {
                    destX = data.targetBuilding.getObject().getPos().x;
                }

                // Traveling - not vulnerable, hide the bars
                SetBossVulnerable( data, false );
                data.interrupted = false;
                mNode.setBarsVisible( false );

                // Fast move to the target (wrap-aware shortest path)
                float moveX = mNode.wrapDeltaX( destX );

                // Only nearby buildings left - always go the long way around
                if( mNode.onlyNearTargets )
                {
                    moveX -= ((moveX < 0) ? -1 : 1) * NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;
                }
                // Randomly charge: travel toward the player instead
                else if( gAIData.playerShipSprite.isCollisionEnabled() &&
                    (RandomArbitrary( 0, 1 ) < NGameDefs::BOSS00_CHARGE_CHANCE) &&
                    gAIData.camera.inViewWrapped( sprite.getTransPos(), sprite.getNode().getRadius(), NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) )
                {
                    const int playerDir = (mNode.wrapDeltaX( gAIData.playerShipSprite.getPos().x ) < 0) ? -1 : 1;
                    if( ((moveX < 0) ? -1 : 1) != playerDir )
                        moveX += playerDir * NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;
                }

                const float targetX = sprite.getPos().x + moveX;
                const float time = abs( moveX ) / NGameDefs::BOSS00_MOVE_PIXELS_PER_SEC;
                mEasingX.init( sprite.getPos().x, targetX, time, NEasing::inOutSine );

                mSelected = true;
            }
            else
            {
                mEasingX.execute();
                sprite.setPos( mEasingX.getValue(), sprite.getPos().y );

                // Wrap at the map boundary
                if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                    sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                    sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );

                if( mEasingX.isFinished() )
                {
                    // Arrived over a building - refill the hit bar, hittable again, show the bars
                    if( data.targetBuilding !is null )
                    {
                        data.bossHitBar = NGameDefs::BOSS00_HIT_BAR_MAX;
                        if( data.hitBarCtrl !is null )
                            data.hitBarCtrl.setProgressBarValue( NGameDefs::BOSS00_HIT_BAR_MAX );

                        SetBossVulnerable( data, true );
                        mNode.setBarsVisible( true );
                    }

                    mState = EAIS_SUCCESS;
                }
            }
        }

        return mState;
    }
}

//
//  DESC: Start the attack on the target building: cache its resting position,
//        show the beam thin, and set the first missile about a second away.
//
class AI_Boss00_StartAttack
{
    CBoss00Node mNode;

    AI_Boss00_StartAttack( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CBossData @data = mNode.data;

        data.buildingBaseX = data.targetBuilding.getObject().getPos().x;
        data.buildingBaseY = data.targetBuilding.getObject().getPos().y;

        CNode @beamNode = sprite.getNode().findChild( "boss00_beam" );
        @data.beamSprite = (beamNode !is null) ? beamNode.getSprite() : null;

        if( data.beamSprite !is null )
        {
            data.beamSprite.setScale( 1, 1 );
            data.beamSprite.setVisible( true );
        }

        // First missile about a second after the beam appears
        data.shootTime = data.fireInterval;

        return EAIS_SUCCESS;
    }
}

//
//  DESC: Widen the beam to full width
//
class AI_Boss00_GrowBeam
{
    CBoss00Node mNode;
    CEasing mBeamEasing;
    int mState = EAIS_INIT;

    AI_Boss00_GrowBeam( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_INIT;
    }

    int evaluate()
    {
        CSprite @beamSprite = mNode.data.beamSprite;

        if( mState == EAIS_INIT )
        {
            if( beamSprite is null )
            {
                mState = EAIS_SUCCESS;
                return mState;
            }

            mBeamEasing.init( 1, NGameDefs::BOSS00_BEAM_WIDTH / beamSprite.getSize().w, NGameDefs::BOSS00_BEAM_GROW_SEC, NEasing::outSine );
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            // PORT: JS's stepBeam() helper cannot take a CEasing value-type
            // reference in AS; inline its execute + scale step here.
            mBeamEasing.execute();

            if( mNode.data.beamSprite !is null )
                mNode.data.beamSprite.setScale( mBeamEasing.getValue(), 1 );

            if( mBeamEasing.isFinished() )
                mState = EAIS_SUCCESS;
        }

        return mState;
    }
}

//
//  DESC: The destroy countdown: shake the target building, faster over time,
//        then destroy it
//
class AI_Boss00_Destroy
{
    CBoss00Node mNode;
    int mState = EAIS_INIT;
    float mDestroyTime = 0;
    float mShakeTime = 0;

    AI_Boss00_Destroy( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_INIT;
    }

    void shakeBuilding()
    {
        // Wait for the initial delay (while the beam forms) before shaking
        const float shakeWindow = NGameDefs::BOSS00_DESTROY_TIME - NGameDefs::BOSS00_SHAKE_DELAY;
        if( mDestroyTime > shakeWindow )
            return;

        const float progress = (shakeWindow - mDestroyTime) / shakeWindow;

        mShakeTime -= HighResTimer.getElapsedTime();
        if( mShakeTime <= 0 )
        {
            const float interval = NGameDefs::BOSS00_SHAKE_INTERVAL_START +
                (NGameDefs::BOSS00_SHAKE_INTERVAL_END - NGameDefs::BOSS00_SHAKE_INTERVAL_START) * progress;
            mShakeTime = interval;

            const int amp = int( (NGameDefs::BOSS00_SHAKE_AMP_START +
                (NGameDefs::BOSS00_SHAKE_AMP_END - NGameDefs::BOSS00_SHAKE_AMP_START) * progress) + 0.5 );

            // Only jitter downward
            mNode.data.targetBuilding.getObject().setPos(
                mNode.data.buildingBaseX + randomInt( -amp, amp ),
                mNode.data.buildingBaseY + randomInt( -amp, 0 ) );
        }
    }

    int evaluate()
    {
        CBossData @data = mNode.data;

        if( mState == EAIS_INIT )
        {
            mDestroyTime = NGameDefs::BOSS00_DESTROY_TIME;
            mShakeTime = 0;
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            shakeBuilding();

            mDestroyTime -= HighResTimer.getElapsedTime();
            if( mDestroyTime <= 0 )
            {
                // Destroy the building (reuses the building death animation)
                mNode.restoreBuilding();

                if( data.targetBuilding !is null )
                {
                    // Its destroyed flag/spin are set at prepare, as in JS
                    Building_PrepareDie( data.targetBuilding );
                    data.targetBuilding.getSprite().prepare( "die" );
                }

                SetBossVulnerable( data, false );
                mState = EAIS_SUCCESS;
            }
        }

        return mState;
    }
}

//
//  DESC: Fire a missile at the player about once a second while in view.
//        Runs in the background next to the beam attack; never ends.
//
class AI_Boss00_Shoot
{
    CBoss00Node mNode;
    int mState = EAIS_ACTIVE;

    AI_Boss00_Shoot( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
    }

    int evaluate()
    {
        mNode.shootPlayer();

        return mState;
    }
}

//
//  DESC: Narrow the beam back to thin
//
class AI_Boss00_RetractBeam
{
    CBoss00Node mNode;
    CEasing mBeamEasing;
    int mState = EAIS_INIT;

    AI_Boss00_RetractBeam( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_INIT;
    }

    int evaluate()
    {
        CSprite @beamSprite = mNode.data.beamSprite;

        if( mState == EAIS_INIT )
        {
            if( beamSprite is null )
            {
                mState = EAIS_SUCCESS;
                return mState;
            }

            mBeamEasing.init( beamSprite.getScale().x, 1, NGameDefs::BOSS00_BEAM_RETRACT_SEC, NEasing::inSine );
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            // PORT: JS's stepBeam() helper cannot take a CEasing value-type
            // reference in AS; inline its execute + scale step here.
            mBeamEasing.execute();

            if( mNode.data.beamSprite !is null )
                mNode.data.beamSprite.setScale( mBeamEasing.getValue(), 1 );

            if( mBeamEasing.isFinished() )
                mState = EAIS_SUCCESS;
        }

        return mState;
    }
}

//
//  DESC: The player emptied the hit bar: the building is saved
//
class AI_Boss00_SaveBuilding
{
    CBoss00Node mNode;

    AI_Boss00_SaveBuilding( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        mNode.restoreBuilding();

        return EAIS_SUCCESS;
    }
}

//
//  DESC: The attack is over: hide the beam and let go of the building
//
class AI_Boss00_EndAttack
{
    CBoss00Node mNode;

    AI_Boss00_EndAttack( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        CBossData @data = mNode.data;

        if( data.beamSprite !is null )
        {
            data.beamSprite.setVisible( false );
            data.beamSprite.setScale( 1, 1 );
        }

        @data.targetBuilding = null;
        data.interrupted = false;

        return EAIS_SUCCESS;
    }
}

//
//  DESC: Over an empty spot: set the first missile about a second away
//
class AI_Boss00_StartHold
{
    CBoss00Node mNode;

    AI_Boss00_StartHold( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        mNode.data.shootTime = mNode.data.fireInterval;

        return EAIS_SUCCESS;
    }
}

//
//  DESC: AI condition: it's over a building (not an empty spot)
//
class AI_Boss00_OverBuilding
{
    CBoss00Node mNode;

    AI_Boss00_OverBuilding( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    bool check()
    {
        return mNode.data.targetBuilding !is null;
    }
}

//
//  DESC: AI condition: the player interrupted the attack
//
class AI_Boss00_Interrupted
{
    CBoss00Node mNode;

    AI_Boss00_Interrupted( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    bool check()
    {
        return mNode.data.interrupted;
    }
}
