
//
//  FILE:  pest00_ai.as
//  DESC:  pest00's AI: roam away from the player, charge in, spin attack
//         (a ring of homing missiles) and flee, dodging shots
//

//
//  DESC: Register the pest00 AI scripts and load its tree
//
void Pest00_RegisterAI()
{
    AIMgr.registerLeaf( "AI_Pest00_Descend" );
    AIMgr.registerLeaf( "AI_Pest00_Roam" );
    AIMgr.registerLeaf( "AI_Pest00_Charge" );
    AIMgr.registerLeaf( "AI_Pest00_Spin" );
    AIMgr.registerLeaf( "AI_Pest00_Flee" );
    AIMgr.registerLeaf( "AI_Pest00_SpinControl" );
    AIMgr.registerLeaf( "AI_Pest00_Volley" );
    AIMgr.registerCondition( "AI_Pest00_CaughtUp" );
    AIMgr.registerCondition( "AI_Pest00_NotCaughtUp" );
    AIMgr.registerCondition( "AI_Pest00_NotKnockedOut" );

    AIMgr.loadFromXML( "data/objects/ai/pest00.ai" );
}

//
//  DESC: Per-pest00 state shared by its AI leaves (the JavaScript game
//        keeps these as fields on the sprite)
//
class CPest00Data
{
    int hitCount = 0;
    double ramTime = 0;         // Time of the last ram on the player (ms)
    float speed = 0;            // px/s, along the heading
    float heading = 0;          // radians
    float wavePhase = 0;
    bool caughtUp = false;      // The player caught up while it roamed: skip the charge
    bool spinning = false;      // Spin attack and flee: player shots slow it, not count as hits
    float spinAngle = 0;        // Added to the heading for the rotation (0 - 2PI)
    float spinRate = 0;         // radians/ms
    int spinHitCount = 0;       // Shots that hit the spin, each slows it
    bool knockedOut = false;    // Enough spin hits: the flee stops the spin
    float volleyTime = 0;       // Time since the last missile volley while spinning
    int attackSide = 0;         // Side of the ship it charged from (-1/1), 0 to attack where it is
}

array<CPest00Data @> gPest00Data;
array<uint> gPest00Ids;

CPest00Data @Pest00Data( CSprite @sprite, bool create = false )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gPest00Ids.length(); ++i )
        if( gPest00Ids[i] == id )
            return gPest00Data[i];

    if( !create )
        return null;

    CPest00Data @data = CPest00Data();
    gPest00Ids.insertLast( id );
    gPest00Data.insertLast( data );

    return data;
}

//
//  DESC: A pest00's state by node unique id. When requested and not created
//        yet (before its AI's first update), create it from the active node.
//
CPest00Data @Pest00DataById( uint id, bool createIfMissing = false )
{
    for( uint i = 0; i < gPest00Ids.length(); ++i )
        if( gPest00Ids[i] == id )
            return gPest00Data[i];

    if( !createIfMissing )
        return null;

    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
    if( enemyStrategy !is null )
    {
        for( uint i = 0; i < enemyStrategy.getActiveCount(); ++i )
        {
            CNode @node = enemyStrategy.getActiveNode( i );
            if( (node.getUniqueId() == id) && (node.getId() == NGameDefs::PEST00_SHIP_ID) )
                return Pest00Data( node.getSprite(), true );
        }
    }

    return null;
}

void RemovePest00Data( CSprite @sprite )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gPest00Ids.length(); ++i )
    {
        if( gPest00Ids[i] == id )
        {
            gPest00Data.removeAt( i );
            gPest00Ids.removeAt( i );
            break;
        }
    }
}

void ClearPest00Data()
{
    gPest00Data.resize( 0 );
    gPest00Ids.resize( 0 );
}

//
//  DESC: What every pest00 AI leaf needs: the node data, the head, the
//        sprite, and the shared state, plus its flight helpers
//
class CPest00Node
{
    AINodeData @nodeData;
    AIHead @head;
    CSprite @sprite;
    CPest00Data @data;

    // Where the charge is told to go
    float _dist = 0;

    void setup( AINodeData @inNodeData, AIHead @inHead, CSprite @inSprite )
    {
        @nodeData = inNodeData;
        @head = inHead;
        @sprite = inSprite;
        @data = Pest00Data( sprite, true );
    }

    //
    //  DESC: Wrap-aware X delta from this enemy to the player
    //
    float shipDeltaX()
    {
        return WrapDelta( gAIData.playerShipSprite.getPos().x - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
    }

    //
    //  DESC: Turn the heading toward an angle, limited by a turn rate (radians/ms)
    //
    void faceAngle( float angle, float turnRate )
    {
        float turn = normalizeAngle( angle - data.heading );
        const float maxTurn = turnRate * HighResTimer.getElapsedTime();

        if( turn > maxTurn )
            turn = maxTurn;
        else if( turn < -maxTurn )
            turn = -maxTurn;

        data.heading = normalizeAngle( data.heading + turn );
    }

    //
    //  DESC: Change the speed toward a target by up to accel (px/s/s)
    //
    void approachSpeed( float target, float accel )
    {
        const float dv = accel * HighResTimer.getElapsedTime() / 1000;

        if( data.speed < target )
            data.speed = MinF( data.speed + dv, target );
        else
            data.speed = MaxF( data.speed - dv, target );
    }

    //
    //  DESC: Fly forward along the heading, wrap at the map boundary, and
    //        stay above the ground and below the HUD strip
    //
    void moveForward()
    {
        const float step = data.speed * HighResTimer.getElapsedTime() / 1000;
        sprite.incPos( cos( data.heading ) * step, sin( data.heading ) * step );

        if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
        else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );

        const float radius = sprite.getNode().getRadius();
        const float topY = NGameDefs::PEST00_VIEW_TOP - radius;
        const float bottomY = -(Settings.getDeviceSizeHalf().h - radius);

        if( sprite.getPos().y > topY )
            sprite.setPos( sprite.getPos().x, topY );
        else if( sprite.getPos().y < bottomY )
            sprite.setPos( sprite.getPos().x, bottomY );
    }

    //
    //  DESC: Limit the climb or dive so the cruise band is kept a lookahead
    //        ahead, and stay clear of the player ship
    //
    float bandAngle( float angle )
    {
        // Every wanted heading comes through here: keep clear of the ship first
        angle = avoidShip( angle );

        const float reach = MaxF( data.speed * NGameDefs::PEST00_BAND_LOOKAHEAD, 1 );
        float maxSin = (NGameDefs::PEST00_MAX_Y - sprite.getPos().y) / reach;
        float minSin = (NGameDefs::PEST00_MIN_Y - sprite.getPos().y) / reach;
        float sinAngle = sin( angle );

        if( sinAngle > maxSin )
            sinAngle = MaxF( maxSin, -0.5 );
        else if( sinAngle < minSin )
            sinAngle = MinF( minSin, 0.5 );
        else
            return angle;

        sinAngle = MinF( MaxF( sinAngle, -1 ), 1 );

        return atan2( sinAngle, ((cos( angle ) < 0) ? -1 : 1) * sqrt( 1 - (sinAngle * sinAngle) ) );
    }

    //
    //  DESC: Bend a wanted heading away from the player ship when it's close,
    //        harder the closer it is
    //
    float avoidShip( float angle )
    {
        const float shipDX = shipDeltaX();
        const float shipDY = gAIData.playerShipSprite.getPos().y - sprite.getPos().y;
        const float shipDist = sqrt( (shipDX * shipDX) + (shipDY * shipDY) );

        if( (shipDist >= NGameDefs::PEST00_SHIP_CLEAR_DIST) || (shipDist < 1) )
            return angle;

        const float push = 2 * (1 - (shipDist / NGameDefs::PEST00_SHIP_CLEAR_DIST)) / shipDist;

        return atan2( sin( angle ) - (push * shipDY), cos( angle ) - (push * shipDX) );
    }

    //
    //  DESC: Add a wave to a wanted heading so it weaves. Once a frame.
    //
    float weave( float angle, float amp )
    {
        data.wavePhase += HighResTimer.getElapsedTime() * (MATH_TWO_PI / NGameDefs::PEST00_WAVE_PERIOD);
        if( data.wavePhase > MATH_TWO_PI )
            data.wavePhase -= MATH_TWO_PI;

        return angle + (amp * sin( data.wavePhase ));
    }

    //
    //  DESC: Point the nose (the art points right) along the heading plus the spin
    //
    void applyRot()
    {
        sprite.setRot( 0, 0, data.heading + data.spinAngle, false );
    }

    //
    //  DESC: The spin speed for its spin hit count, in radians/ms
    //
    float spinTargetRate()
    {
        const float spinRate = NGameDefs::PEST00_SPIN_RATE * MATH_TWO_PI / 1000;
        const float spinRateMin = NGameDefs::PEST00_SPIN_RATE_MIN * MATH_TWO_PI / 1000;
        const int missiles = NGameDefs::PEST00_MISSILES_MAX - data.spinHitCount;

        if( missiles > 0 )
            return spinRateMin + ((spinRate - spinRateMin) * (missiles - 1) / (NGameDefs::PEST00_MISSILES_MAX - 1));

        return 0;
    }

    //
    //  DESC: Speed the spin up or down to the speed for its spin hit count,
    //        and advance it
    //
    void spinStep()
    {
        const float spinTarget = spinTargetRate();
        const float spinAccel = (NGameDefs::PEST00_SPIN_RATE * MATH_TWO_PI / 1000) / (NGameDefs::PEST00_SPIN_UP_SEC * 1000);

        if( data.spinRate < spinTarget )
            data.spinRate = MinF( data.spinRate + (spinAccel * HighResTimer.getElapsedTime()), spinTarget );
        else
            data.spinRate = MaxF( data.spinRate - (spinAccel * HighResTimer.getElapsedTime()), spinTarget );

        data.spinAngle += data.spinRate * HighResTimer.getElapsedTime();
        if( data.spinAngle > MATH_TWO_PI )
            data.spinAngle -= MATH_TWO_PI;
    }

    //
    //  DESC: Fling a volley of missiles out at the same time, evenly spaced
    //        around the enemy, starting at its spin angle
    //
    void fireMissiles()
    {
        if( gAIData.playerShipSprite.isCollisionEnabled() && inView() )
        {
            int count;
            float angle;

            if( data.spinning )
            {
                count = NGameDefs::PEST00_MISSILES_MAX - data.spinHitCount;
                angle = data.heading + data.spinAngle;
            }
            else
            {
                count = 1;
                angle = atan2( gAIData.playerShipSprite.getPos().y - sprite.getPos().y, shipDeltaX() );
            }

            const float step = MATH_TWO_PI / count;

            for( int i = 0; i < count; ++i )
            {
                CNode @shotNode = gAIData.enemyShotStrategy.create( "pest00_shot" );
                if( shotNode !is null )
                    shotNode.getSprite().prepare( "shoot", sprite, angle + (i * step) );
            }

            SoundMgr.play( "(run)", "pest00_rocket_launch" );
        }
    }

    //
    //  DESC: Fly to the attack stop point beside the ship and brake there
    //
    void steerToStopPoint()
    {
        // Screen X (a camera stores its position negated) of the ship and this enemy
        const float camX = gAIData.camera.getPos().x;
        const float shipScreenX = WrapDelta( gAIData.playerShipSprite.getPos().x + camX, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
        const float screenX = WrapDelta( sprite.getPos().x + camX, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

        // The stop point beside the ship, kept in view
        const float limitX = Settings.getDeviceSizeHalf().w - NGameDefs::PEST00_CHARGE_SCREEN_MARGIN;
        float aimX = MinF( MaxF( shipScreenX + (data.attackSide * NGameDefs::PEST00_CHARGE_STOP_DIST), -limitX ), limitX );
        const float shipY = gAIData.playerShipSprite.getPos().y;
        float aimY = shipY;

        // Not enough room beside the ship: above or below it, whichever has more room
        const float besideX = abs( aimX - shipScreenX );
        if( besideX < NGameDefs::PEST00_CHARGE_STOP_DIST )
        {
            const float offsetY = sqrt( (NGameDefs::PEST00_CHARGE_STOP_DIST * NGameDefs::PEST00_CHARGE_STOP_DIST) - (besideX * besideX) );
            aimY += ((NGameDefs::PEST00_MAX_Y - shipY) > (shipY - NGameDefs::PEST00_MIN_Y)) ? offsetY : -offsetY;
        }

        aimY = MinF( MaxF( aimY, NGameDefs::PEST00_MIN_Y ), NGameDefs::PEST00_MAX_Y );

        const float dx = WrapDelta( aimX - screenX, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
        const float dy = aimY - sprite.getPos().y;
        _dist = sqrt( (dx * dx) + (dy * dy) );

        // Full speed, then brake to stop at the stop point
        const float targetSpeed = MinF( NGameDefs::PEST00_CHARGE_SPEED, sqrt( 2 * NGameDefs::PEST00_CHARGE_BRAKE * _dist ) );

        faceAngle( bandAngle( atan2( dy, dx ) ), DegPerSecToRadPerMs( NGameDefs::PEST00_CHARGE_TURN_RATE ) );
        approachSpeed( targetSpeed, (targetSpeed < data.speed) ? NGameDefs::PEST00_CHARGE_BRAKE * 2 : NGameDefs::PEST00_CHARGE_ACCEL );
        moveForward();
    }

    //
    //  DESC: Is this enemy in view?
    //
    bool inView()
    {
        return gAIData.camera.inViewWrapped( sprite.getTransPos(), sprite.getNode().getRadius(), NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
    }
}

//
//  DESC: Descend into the game from above the screen
//
class AI_Pest00_Descend
{
    CPest00Node mNode;
    CEasing mEasingY;
    int mState = EAIS_INIT;

    AI_Pest00_Descend( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    //
    //  DESC: Init the per-enemy state (every spawn) and start the descent
    //
    void init()
    {
        CSprite @sprite = mNode.sprite;
        CPest00Data @data = mNode.data;

        data.hitCount = 0;
        data.ramTime = 0;
        data.speed = 0;
        data.caughtUp = false;
        data.spinning = false;
        data.spinAngle = 0;
        data.spinRate = 0;
        data.spinHitCount = 0;
        data.knockedOut = false;
        data.volleyTime = 0;
        data.attackSide = 0;
        data.wavePhase = RandomArbitrary( 0, MATH_TWO_PI );
        data.heading = -(MATH_PI / 2);
        mNode.applyRot();

        // Away from the player, either side, off the screen
        float x = gAIData.playerShipSprite.getPos().x +
            (((RandomArbitrary( 0, 1 ) < 0.5) ? -1 : 1) * randomInt( int(NGameDefs::PEST00_SPAWN_DIST_MIN), int(NGameDefs::PEST00_SPAWN_DIST_MAX) ));

        if( x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            x += NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;
        else if( x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            x -= NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;

        sprite.setPos( x, Settings.getDeviceSizeHalf().h + sprite.getNode().getRadius() + randomInt( 0, 200 ) );

        const float offsetY = randomInt( int(-Settings.getDeviceSizeHalf().h * 0.15), int(Settings.getDeviceSizeHalf().h * 0.5) );
        mEasingY.init( sprite.getPos().y, offsetY, abs( sprite.getPos().y - offsetY ) / NGameDefs::PEST00_DESCEND_PIXELS_PER_SEC, NEasing::outSine );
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
                mState = EAIS_SUCCESS;

            // The player came over while it drops in: once below the HUD strip,
            // spin attack right away
            else if( (mNode.sprite.getPos().y < (NGameDefs::PEST00_VIEW_TOP - mNode.sprite.getNode().getRadius())) && mNode.inView() )
            {
                mNode.data.caughtUp = true;
                mState = EAIS_SUCCESS;
            }
        }

        return mState;
    }
}

//
//  DESC: Fly around away from the player in wide smooth curves between
//        waypoints, weaving, with a full loop every so often
//
class AI_Pest00_Roam
{
    CPest00Node mNode;
    int mState = EAIS_INIT;
    bool mAvoiding = false;
    float mWaypointX = 0;
    float mWaypointY = 0;
    int mSide = 1;
    float mLoopTime = 0;
    float mLoopLeft = 0;
    float mLoopDir = 1;
    float mRoamAge = 0;

    AI_Pest00_Roam( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_INIT;
    }

    //
    //  DESC: Pick a waypoint on this enemy's side of the player, away from it
    //
    void pickWaypoint()
    {
        const float dx = -mNode.shipDeltaX();
        mSide = (dx < 0) ? -1 : 1;

        mWaypointX = gAIData.playerShipSprite.getPos().x + (mSide * randomInt( int(NGameDefs::PEST00_ROAM_DIST_MIN), int(NGameDefs::PEST00_ROAM_DIST_MAX) ));
        mWaypointY = randomInt( int(NGameDefs::PEST00_MIN_Y + 60), int(NGameDefs::PEST00_MAX_Y - 40) );
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;

        if( mState == EAIS_INIT )
        {
            pickWaypoint();
            mAvoiding = false;
            mLoopTime = randomInt( int(NGameDefs::PEST00_LOOP_TIME_MIN), int(NGameDefs::PEST00_LOOP_TIME_MAX) );
            mLoopLeft = 0;
            mRoamAge = 0;
            mState = EAIS_ACTIVE;
        }

        // The player caught up with it (it's in view): the tree aborts the roam
        // and it spin attacks where it is, then flees
        if( mState == EAIS_ACTIVE )
        {
            mRoamAge += HighResTimer.getElapsedTime();
            if( (mRoamAge > NGameDefs::PEST00_CATCH_GRACE) && mNode.inView() )
                mNode.data.caughtUp = true;
        }

        if( (mState == EAIS_ACTIVE) && avoidPlayer() )
        {
            mAvoiding = true;
            mLoopLeft = 0;
        }
        else if( (mState == EAIS_ACTIVE) && (mLoopLeft > 0) )
        {
            // Flying a loop
            const float turn = DegPerSecToRadPerMs( NGameDefs::PEST00_LOOP_TURN_RATE ) * HighResTimer.getElapsedTime();
            mNode.data.heading = normalizeAngle( mNode.data.heading + (mLoopDir * turn) );
            mLoopLeft -= turn;
            mNode.approachSpeed( NGameDefs::PEST00_ROAM_SPEED, NGameDefs::PEST00_ROAM_ACCEL );
        }
        else if( mState == EAIS_ACTIVE )
        {
            // Done avoiding: carry on to a new waypoint away from the player
            if( mAvoiding )
            {
                mAvoiding = false;
                pickWaypoint();
            }

            float wpDX = WrapDelta( mWaypointX - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            float wpDY = mWaypointY - sprite.getPos().y;

            // Reached the waypoint, or the player got close to it: pick another
            if( ((abs( wpDX ) + abs( wpDY )) < 150) ||
                (abs( WrapDelta( mWaypointX - gAIData.playerShipSprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) ) < NGameDefs::PEST00_ROAM_KEEP_AWAY) )
            {
                pickWaypoint();
                wpDX = WrapDelta( mWaypointX - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                wpDY = mWaypointY - sprite.getPos().y;
            }

            mNode.faceAngle( mNode.bandAngle( mNode.weave( atan2( wpDY, wpDX ), NGameDefs::PEST00_WAVE_AMP * MATH_DEG_TO_RAD ) ),
                DegPerSecToRadPerMs( NGameDefs::PEST00_ROAM_TURN_RATE ) );
            mNode.approachSpeed( NGameDefs::PEST00_ROAM_SPEED, NGameDefs::PEST00_ROAM_ACCEL );

            // Time for a loop
            mLoopTime -= HighResTimer.getElapsedTime();
            if( mLoopTime <= 0 )
            {
                mLoopTime = randomInt( int(NGameDefs::PEST00_LOOP_TIME_MIN), int(NGameDefs::PEST00_LOOP_TIME_MAX) );
                mLoopLeft = MATH_TWO_PI;
                mLoopDir = ((cos( mNode.data.heading ) >= 0) ? 1 : -1) *
                    ((sprite.getPos().y < ((NGameDefs::PEST00_MIN_Y + NGameDefs::PEST00_MAX_Y) / 2)) ? 1 : -1);
            }
        }

        if( mState == EAIS_ACTIVE )
        {
            mNode.moveForward();
            mNode.applyRot();
        }

        return mState;
    }

    //
    //  DESC: Run from the player when it gets close. Returns false when the
    //        player isn't close.
    //
    bool avoidPlayer()
    {
        const float awayX = -mNode.shipDeltaX();
        if( abs( awayX ) >= NGameDefs::PEST00_AVOID_DIST )
            return false;

        const float awayY = mNode.sprite.getPos().y - gAIData.playerShipSprite.getPos().y;
        float vy = ((awayY < 0) ? -1 : 1) * ((abs( awayY ) < 200) ? 0.8 : 0.25);

        // Near the edge of the cruise band: run straight sideways
        if( ((vy < 0) && (mNode.sprite.getPos().y < (NGameDefs::PEST00_MIN_Y + 60))) ||
            ((vy > 0) && (mNode.sprite.getPos().y > (NGameDefs::PEST00_MAX_Y - 60))) )
            vy = 0;

        mNode.faceAngle( mNode.bandAngle( mNode.weave( atan2( vy, (awayX < 0) ? -1 : 1 ), NGameDefs::PEST00_AVOID_WAVE_AMP * MATH_DEG_TO_RAD ) ),
            DegPerSecToRadPerMs( NGameDefs::PEST00_AVOID_TURN_RATE ) );
        mNode.approachSpeed( NGameDefs::PEST00_AVOID_SPEED, NGameDefs::PEST00_AVOID_ACCEL );

        return true;
    }
}

//
//  DESC: Charge in at the player and brake to a stop near it, in view
//
class AI_Pest00_Charge
{
    CPest00Node mNode;
    int mState = EAIS_INIT;
    float mChargeViewTime = 0;

    AI_Pest00_Charge( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_INIT;
    }

    int evaluate()
    {
        if( mState == EAIS_INIT )
        {
            mChargeViewTime = 0;
            mNode.data.attackSide = (mNode.shipDeltaX() > 0) ? -1 : 1;
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            mNode.steerToStopPoint();
            mNode.applyRot();

            if( mNode.inView() )
                mChargeViewTime += HighResTimer.getElapsedTime();

            if( (mNode._dist < NGameDefs::PEST00_CHARGE_ARRIVE_DIST) ||
                (mChargeViewTime > NGameDefs::PEST00_CHARGE_VIEW_TIME) )
                mState = EAIS_SUCCESS;
        }

        return mState;
    }
}

//
//  DESC: Spin attack: spin up, fling the first volley at full spin, then flee
//
class AI_Pest00_Spin
{
    CPest00Node mNode;
    int mState = EAIS_INIT;
    float mWaitTime = 0;

    AI_Pest00_Spin( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_INIT;
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CPest00Data @data = mNode.data;

        if( mState == EAIS_INIT )
        {
            data.spinning = true;
            data.spinHitCount = 0;
            data.volleyTime = NGameDefs::PEST00_VOLLEY_INTERVAL - NGameDefs::PEST00_FLEE_VOLLEY_DELAY;
            mWaitTime = 0;
            mState = EAIS_ACTIVE;

            // The player caught up while roaming: the attack is where it is
            if( data.caughtUp )
            {
                data.caughtUp = false;
                data.attackSide = 0;
            }
        }

        if( mState == EAIS_ACTIVE )
        {
            // Caught up: coast to a stop where it is, unless the ship comes within
            // the stop distance: then back off to the stop point on its side
            if( (data.attackSide == 0) &&
                (abs( mNode.shipDeltaX() ) < NGameDefs::PEST00_CHARGE_STOP_DIST) &&
                (abs( gAIData.playerShipSprite.getPos().y - sprite.getPos().y ) < NGameDefs::PEST00_CHARGE_STOP_DIST) )
                data.attackSide = (mNode.shipDeltaX() > 0) ? -1 : 1;

            if( data.attackSide != 0 )
                mNode.steerToStopPoint();
            else
            {
                mNode.approachSpeed( 0, NGameDefs::PEST00_CHARGE_BRAKE );
                mNode.moveForward();
            }

            const float spinTarget = mNode.spinTargetRate();
            if( data.spinRate >= spinTarget )
                mWaitTime += HighResTimer.getElapsedTime();

            if( (data.spinRate >= spinTarget) && (mNode.inView() || (mWaitTime > NGameDefs::PEST00_SPIN_WAIT_MAX)) )
            {
                mNode.fireMissiles();
                data.volleyTime = NGameDefs::PEST00_VOLLEY_INTERVAL - NGameDefs::PEST00_FLEE_VOLLEY_DELAY;
                mState = EAIS_SUCCESS;
            }
        }

        return mState;
    }
}

//
//  DESC: Run off away from the player, swooping up and down and dodging shots
//
class AI_Pest00_Flee
{
    CPest00Node mNode;
    int mState = EAIS_INIT;
    bool mSwoopUp = true;
    float mSwoopAngle = 0;
    float mSwoopTime = 0;
    int mFleeDir = 1;
    float mDodgeTime = 0;
    float mDodgeCooldown = 0;
    bool mDodgeUp = true;
    CSprite @mShot = null;

    AI_Pest00_Flee( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_INIT;
    }

    //
    //  DESC: Start a new swoop: up or down, at a random angle for a random time
    //
    void newSwoop()
    {
        if( mNode.sprite.getPos().y > (NGameDefs::PEST00_MAX_Y - 60) )
            mSwoopUp = false;
        else if( mNode.sprite.getPos().y < (NGameDefs::PEST00_MIN_Y + 60) )
            mSwoopUp = true;
        else if( RandomArbitrary( 0, 1 ) < NGameDefs::PEST00_SWOOP_FLIP_CHANCE )
            mSwoopUp = !mSwoopUp;

        mSwoopAngle = (mSwoopUp ? 1 : -1) * randomInt( int(NGameDefs::PEST00_SWOOP_ANGLE_MIN), int(NGameDefs::PEST00_SWOOP_ANGLE_MAX) ) * MATH_DEG_TO_RAD;

        if( RandomArbitrary( 0, 1 ) < NGameDefs::PEST00_SWOOP_LONG_CHANCE )
            mSwoopTime = randomInt( int(NGameDefs::PEST00_SWOOP_LONG_MIN), int(NGameDefs::PEST00_SWOOP_LONG_MAX) );
        else
            mSwoopTime = randomInt( int(NGameDefs::PEST00_SWOOP_SHORT_MIN), int(NGameDefs::PEST00_SWOOP_SHORT_MAX) );
    }

    //
    //  DESC: Find a player shot heading at this enemy, close and lined up
    //
    CSprite @findShot()
    {
        CStrategy @playerStrategy = gAIData.playerShipStrategy;

        for( uint i = 0; i < playerStrategy.getActiveCount(); ++i )
        {
            CNode @node = playerStrategy.getActiveNode( i );
            if( node.getId() != NGameDefs::PLAYER_SHOT_ID )
                continue;

            CSprite @shot = node.getSprite();
            if( !shot.isCollisionEnabled() )
                continue;

            // A shot flipped like the ship flies left
            const float dx = WrapDelta( mNode.sprite.getPos().x - shot.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) *
                ((shot.getRot().y > 1) ? -1 : 1);

            if( (dx > 0) && (dx < NGameDefs::PEST00_DODGE_DIST) &&
                (abs( shot.getPos().y - mNode.sprite.getPos().y ) < NGameDefs::PEST00_DODGE_Y) )
                return shot;
        }

        return null;
    }

    //
    //  DESC: The wanted heading for a climb (+) or dive (-) angle, flying in the flee direction
    //
    float fleeHeading( float angle )
    {
        return (mFleeDir > 0) ? angle : (MATH_PI - angle);
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CPest00Data @data = mNode.data;

        if( mState == EAIS_INIT )
        {
            mFleeDir = (mNode.shipDeltaX() > 0) ? -1 : 1;
            mSwoopUp = (sprite.getPos().y < gAIData.playerShipSprite.getPos().y);
            newSwoop();
            mDodgeTime = 0;
            mDodgeCooldown = 0;
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            mDodgeCooldown -= HighResTimer.getElapsedTime();

            if( mDodgeTime > 0 )
            {
                // Dodging: a quick jink up or down
                mDodgeTime -= HighResTimer.getElapsedTime();
                mNode.faceAngle( mNode.bandAngle( fleeHeading( mDodgeUp ? NGameDefs::PEST00_DODGE_ANGLE * MATH_DEG_TO_RAD : -NGameDefs::PEST00_DODGE_ANGLE * MATH_DEG_TO_RAD ) ),
                    data.spinning ? DegPerSecToRadPerMs( NGameDefs::PEST00_DODGE_TURN_RATE ) : DegPerSecToRadPerMs( NGameDefs::PEST00_FLEE_TURN_RATE ) );
            }
            else
            {
                @mShot = null;
                if( mDodgeCooldown <= 0 )
                    @mShot = findShot();

                // A player shot heading at it: maybe dodge, away from the shot
                if( (mDodgeCooldown <= 0) && (mShot !is null) )
                {
                    mDodgeCooldown = NGameDefs::PEST00_DODGE_COOLDOWN;
                    if( RandomArbitrary( 0, 1 ) < NGameDefs::PEST00_DODGE_CHANCE )
                    {
                        mDodgeTime = NGameDefs::PEST00_DODGE_TIME;
                        mDodgeUp = (sprite.getPos().y >= mShot.getPos().y);
                        if( sprite.getPos().y > (NGameDefs::PEST00_MAX_Y - 60) )
                            mDodgeUp = false;
                        else if( sprite.getPos().y < (NGameDefs::PEST00_MIN_Y + 60) )
                            mDodgeUp = true;

                        // Carry on swooping the way it dodged
                        mSwoopUp = !mDodgeUp;
                    }
                }

                // Swooping up and down
                mSwoopTime -= HighResTimer.getElapsedTime();
                if( mSwoopTime <= 0 )
                    newSwoop();

                mNode.faceAngle( mNode.bandAngle( fleeHeading( mSwoopAngle ) ), DegPerSecToRadPerMs( NGameDefs::PEST00_FLEE_TURN_RATE ) );
            }

            mNode.approachSpeed( NGameDefs::PEST00_FLEE_SPEED, NGameDefs::PEST00_FLEE_ACCEL );
            mNode.moveForward();

            // Far enough away: stop spinning, hit count starts over
            if( abs( mNode.shipDeltaX() ) > NGameDefs::PEST00_FLEE_DIST )
            {
                data.hitCount = 0;
                data.spinning = false;
                data.knockedOut = false;
                data.spinRate = 0;
                data.spinAngle = 0;
                mNode.applyRot();
                mState = EAIS_SUCCESS;
            }
        }

        return mState;
    }
}

//
//  DESC: Spin it while it spin attacks and flees, and ease the spin to a stop
//        when knocked out
//
class AI_Pest00_SpinControl
{
    CPest00Node mNode;
    int mState = EAIS_ACTIVE;
    CEasing mSpinStopEasing;
    bool mStopping = false;

    AI_Pest00_SpinControl( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
        mStopping = false;
    }

    int evaluate()
    {
        CPest00Data @data = mNode.data;

        if( data.knockedOut && !mStopping )
        {
            float target = ceil( data.spinAngle / MATH_TWO_PI ) * MATH_TWO_PI;
            if( (target - data.spinAngle) < 1 )
                target += MATH_TWO_PI;

            const float time = (MATH_PI / 2) * (target - data.spinAngle) / MaxF( data.spinRate * 1000, 0.001 );
            mSpinStopEasing.init( data.spinAngle, target, MinF( MaxF( time, 0.3 ), 1.5 ), NEasing::outSine );
            data.spinRate = 0;
            mStopping = true;
        }

        if( mStopping )
        {
            mSpinStopEasing.execute();
            data.spinAngle = mSpinStopEasing.getValue();

            if( mSpinStopEasing.isFinished() )
            {
                data.spinAngle = 0;
                data.knockedOut = false;
                mStopping = false;
            }
        }
        else
            mNode.spinStep();

        mNode.applyRot();

        return mState;
    }
}

//
//  DESC: While it flees, fire a volley every interval while in view
//
class AI_Pest00_Volley
{
    CPest00Node mNode;
    int mState = EAIS_ACTIVE;

    AI_Pest00_Volley( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
    }

    int evaluate()
    {
        mNode.data.volleyTime += HighResTimer.getElapsedTime();
        if( mNode.data.volleyTime >= NGameDefs::PEST00_VOLLEY_INTERVAL )
        {
            mNode.fireMissiles();
            mNode.data.volleyTime = 0;
        }

        return mState;
    }
}

//
//  DESC: AI conditions: the player caught up, and the spin was knocked out
//
class AI_Pest00_CaughtUp
{
    CPest00Node mNode;

    AI_Pest00_CaughtUp( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    bool check()
    {
        return mNode.data.caughtUp;
    }
}

class AI_Pest00_NotCaughtUp
{
    CPest00Node mNode;

    AI_Pest00_NotCaughtUp( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    bool check()
    {
        return !mNode.data.caughtUp;
    }
}

class AI_Pest00_NotKnockedOut
{
    CPest00Node mNode;

    AI_Pest00_NotKnockedOut( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    bool check()
    {
        return !mNode.data.knockedOut;
    }
}
