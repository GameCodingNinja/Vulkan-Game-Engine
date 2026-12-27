
//
//  FILE:  pest01_ai.as
//  DESC:  pest01's AI: the swarm group that the members flock around
//

//
//  DESC: Register the pest01 AI scripts and load its tree
//
void Pest01_RegisterAI()
{
    AIMgr.registerGroup( "AI_Pest01_Group" );
    AIMgr.registerLeaf( "AI_Pest01_Spawn" );
    AIMgr.registerLeaf( "AI_Pest01_Flock" );
    AIMgr.registerLeaf( "AI_Pest01_Scatter" );
    AIMgr.registerLeaf( "AI_Pest01_Regroup" );
    AIMgr.registerLeaf( "AI_Pest01_Shoot" );
    AIMgr.registerCondition( "AI_Pest01_Calm" );

    AIMgr.loadFromXML( "data/objects/ai/pest01.ai" );
}

//
//  DESC: Per-member state shared by its AI leaves (the JavaScript game
//        keeps these as fields on the sprite)
//
class CPest01Data
{
    int slot = 0;
    bool swarmAlive = false;    // Cleared when it dies
    bool regrouped = false;
    float vx = 0;               // Velocity (px/s)
    float vy = 0;
    float faceAngle = 0;        // Where the nose points (radians)
    float wiggleAngle = 0;
    float wiggleRate = 0;
    float fireTime = 0;
}

array<CPest01Data @> gPest01Data;
array<uint> gPest01Ids;

CPest01Data @Pest01Data( CSprite @sprite, bool create = false )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gPest01Ids.length(); ++i )
        if( gPest01Ids[i] == id )
            return gPest01Data[i];

    if( !create )
        return null;

    CPest01Data @data = CPest01Data();
    gPest01Ids.insertLast( id );
    gPest01Data.insertLast( data );

    return data;
}

void ClearPest01Data()
{
    gPest01Data.resize( 0 );
    gPest01Ids.resize( 0 );
}

//
//  DESC: The pest01 group: the swarm (one at a time), shared by its members.
//        The AI manager runs update() once a frame, before the members'
//        trees: it moves the swarm center the flock follows.
//
class AI_Pest01_Group : IAIGroup
{
    CEasing mEasingY;
    bool descending = false;

    // The flock's members (null for a dead one)
    array<CSprite @> members;

    float x = 0;
    float y = 0;
    float heading = 0;
    float speed = 0;

    // Velocity of the swarm center (px/s), which the flock follows
    float vx = 0;
    float vy = 0;

    float wayX = 0;
    float wayY = 0;
    bool needWaypoint = true;

    float age = 0;

    bool disturbed = false;     // Shot, rammed or the docile time passed: it turns angry and hunts
    bool skipScatter = false;    // The docile time passed: no scatter or regroup, it attacks as it is
    bool regroupPicked = false;  // The regroup point has been picked
    bool regrouping = false;    // The swarm center waits at the regroup point
    float regroupTime = 0;

    // Hunting
    bool attackRun = false;
    bool passed = false;
    int runDir = 1;
    float runOffsetY = 0;
    float modeTime = 0;
    float avoidTime = 0;

    // Docile or avoiding
    bool roaming = false;
    float roamTime = 0;
    float chaseTime = 0;
    float evadeTime = 0;
    float lastShipX = 0;

    // Fleeing
    float jinkTime = 0;
    int jinkUp = 1;
    float jinkAngle = 0;

    // This frame's steering, set by huntTarget and the roam
    float dx = 0;
    float dy = 0;
    float turnRate = 0;
    float jink = 0;
    float shipDx = 0;
    bool chased = false;

    //
    //  DESC: Constructor: six member slots
    //
    AI_Pest01_Group()
    {
        members.resize( NGameDefs::PEST01_MEMBERS );
        for( uint i = 0; i < members.length(); ++i )
            @members[i] = null;
    }

    //
    //  DESC: Clear the swarm (on restart)
    //
    void clear()
    {
        disturbed = false;
        skipScatter = false;
        regroupPicked = false;
        regrouping = false;

        for( uint i = 0; i < members.length(); ++i )
            @members[i] = null;
    }

    //
    //  DESC: Start a new swarm above the screen at this X
    //
    void startSwarm( float inX )
    {
        x = inX;
        y = Settings.getDeviceSizeHalf().h + NGameDefs::PEST01_FLOCK_RADIUS + 60;
        vx = 0;
        vy = 0;
        descending = true;
        heading = -(MATH_PI / 2);
        speed = NGameDefs::PEST01_WANDER_SPEED;

        const float centerMinY = NGameDefs::PEST00_MIN_Y + NGameDefs::PEST01_FLOCK_RADIUS;
        const float centerMaxY = NGameDefs::PEST00_MAX_Y - NGameDefs::PEST01_FLOCK_RADIUS;

        wayY = RandomInt( int(centerMinY), int(centerMaxY) );
        mEasingY.init( y, wayY, (y - wayY) / NGameDefs::PEST01_DESCEND_SPEED, NEasing::outSine );

        needWaypoint = true;
        age = 0;

        SetRoamMode( RandomArbitrary( 0, 1 ) >= NGameDefs::PEST01_HOVER_CHANCE );

        disturbed = false;
        skipScatter = false;
        regroupPicked = false;
        regrouping = false;

        for( uint i = 0; i < members.length(); ++i )
            @members[i] = null;
    }

    //
    //  DESC: Start roaming far or hovering around the player's area
    //
    void SetRoamMode( bool roam )
    {
        roaming = roam;
        roamTime = roam ?
            RandomInt( int(NGameDefs::PEST01_ROAM_TIME_MIN), int(NGameDefs::PEST01_ROAM_TIME_MAX) ) :
            RandomInt( int(NGameDefs::PEST01_HOVER_TIME_MIN), int(NGameDefs::PEST01_HOVER_TIME_MAX) );
    }

    //
    //  DESC: Add a member to the swarm, at a random point around the center
    //
    void addMember( int slot, CSprite @sprite )
    {
        @members[slot] = sprite;

        CPest01Data @data = Pest01Data( sprite, true );
        data.slot = slot;
        data.swarmAlive = true;
        data.regrouped = false;
        data.vx = 0;
        data.vy = 0;

        const float spawnR = NGameDefs::PEST01_FLOCK_RADIUS * sqrt( RandomArbitrary( 0, 1 ) );
        const float spawnA = RandomArbitrary( 0, MATH_TWO_PI );

        sprite.setPos( x + (cos( spawnA ) * spawnR), y + (sin( spawnA ) * spawnR) );
    }

    //
    //  DESC: A member died: its slot goes
    //
    void memberDied( int slot )
    {
        if( (slot >= 0) && (slot < int(members.length())) )
            @members[slot] = null;
    }

    //
    //  DESC: A player shot or the ship hit a member: the swarm scatters and
    //        regroups elsewhere (only the first time)
    //
    void disturbSwarm()
    {
        if( disturbed )
            return;

        disturbed = true;
        regrouping = true;
        regroupTime = 0;
    }

    //
    //  DESC: Pick the next waypoint for the swarm center
    //
    void pickWaypoint()
    {
        float dir;

        if( chased || roaming )
        {
            dir = chased ? ((shipDx < 0) ? 1 : -1) : ((cos( heading ) < 0) ? -1 : 1);
            wayX = x + (dir * RandomInt( int(NGameDefs::PEST01_ROAM_STEP_MIN), int(NGameDefs::PEST01_ROAM_STEP_MAX) ));
        }
        else
        {
            wayX = gAIData.playerShipSprite.getPos().x + RandomInt( int(-NGameDefs::PEST01_WANDER_RANGE), int(NGameDefs::PEST01_WANDER_RANGE) );
        }

        wayX = WrapDelta( wayX, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
        wayY = RandomInt( int(NGameDefs::PEST00_MIN_Y + NGameDefs::PEST01_FLOCK_RADIUS), int(NGameDefs::PEST00_MAX_Y - NGameDefs::PEST01_FLOCK_RADIUS) );
        needWaypoint = false;
    }

    //
    //  DESC: Pick the regroup point after a scatter, somewhere else on the map
    //
    void pickRegroupPoint()
    {
        const float centerMinY = NGameDefs::PEST00_MIN_Y + NGameDefs::PEST01_FLOCK_RADIUS;
        const float centerMaxY = NGameDefs::PEST00_MAX_Y - NGameDefs::PEST01_FLOCK_RADIUS;
        const int side = (WrapDelta( x - gAIData.playerShipSprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) < 0) ? -1 : 1;

        x = gAIData.playerShipSprite.getPos().x +
            (side * RandomInt( int(NGameDefs::PEST01_REGROUP_DIST_MIN), int(NGameDefs::PEST01_REGROUP_DIST_MAX) ));

        if( x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            x += NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;
        else if( x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            x -= NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;

        y = RandomInt( int(centerMinY), int(centerMaxY) );
        vx = 0;
        vy = 0;
        descending = false;
        heading = (side > 0) ? 0 : MATH_PI;
        regroupTime = 0;
        regroupPicked = true;
    }

    //
    //  DESC: Switch between hovering and roaming
    //
    void updateRoamMode()
    {
        roamTime -= HighResTimer.getElapsedTime();
        if( roamTime <= 0 )
        {
            SetRoamMode( !roaming || (RandomArbitrary( 0, 1 ) >= NGameDefs::PEST01_HOVER_CHANCE) );
            needWaypoint = true;
        }
    }

    //
    //  DESC: The angry flock keeps away from the player for a while
    //
    void startAvoid()
    {
        attackRun = false;
        modeTime = 0;
        avoidTime = RandomInt( int(NGameDefs::PEST01_AVOID_TIME_MIN), int(NGameDefs::PEST01_AVOID_TIME_MAX) );
        chaseTime = 0;
        lastShipX = gAIData.playerShipSprite.getPos().x;
        evadeTime = RandomInt( int(NGameDefs::PEST01_EVADE_TIME_MIN), int(NGameDefs::PEST01_EVADE_TIME_MAX) );
        speed = NGameDefs::PEST01_WANDER_SPEED;
        needWaypoint = true;
    }

    //
    //  DESC: The angry flock makes an attack run past the player
    //
    void startRun()
    {
        attackRun = true;
        passed = false;
        modeTime = 0;
        runDir = (WrapDelta( gAIData.playerShipSprite.getPos().x - x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) < 0) ? -1 : 1;
        runOffsetY = (RandomArbitrary( 0, 1 ) < 0.5) ? -NGameDefs::PEST01_RUN_OFFSET_Y : NGameDefs::PEST01_RUN_OFFSET_Y;
        speed = NGameDefs::PEST01_RUN_SPEED;
    }

    //
    //  DESC: Where the angry swarm center heads and its turn rate
    //
    void huntTarget()
    {
        const float centerMinY = NGameDefs::PEST00_MIN_Y + NGameDefs::PEST01_FLOCK_RADIUS;
        const float centerMaxY = NGameDefs::PEST00_MAX_Y - NGameDefs::PEST01_FLOCK_RADIUS;
        const float elapsed = HighResTimer.getElapsedTime();

        modeTime += elapsed;
        shipDx = WrapDelta( gAIData.playerShipSprite.getPos().x - x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

        // The player ship's X speed toward the swarm (px/s, wrap-aware)
        const float shipMoveX = WrapDelta( gAIData.playerShipSprite.getPos().x - lastShipX, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
        const float shipToward = ((shipDx < 0) ? shipMoveX : -shipMoveX) * 1000 / MaxF( 1, elapsed );
        lastShipX = gAIData.playerShipSprite.getPos().x;

        if( attackRun )
        {
            turnRate = DegPerSecToRadPerMs( NGameDefs::PEST01_RUN_TURN_RATE );

            if( !passed && ((shipDx * runDir) <= 0) )
                passed = true;

            if( passed )
            {
                speed = NGameDefs::PEST01_FLEE_SPEED;
                dx = runDir;
                dy = 0;
                evade();

                if( abs( shipDx ) > NGameDefs::PEST01_RUN_PAST_DIST )
                    startAvoid();
            }
            else
            {
                dx = shipDx;
                dy = MinF( MaxF( gAIData.playerShipSprite.getPos().y + runOffsetY, centerMinY ), centerMaxY ) - y;
            }

            if( modeTime > NGameDefs::PEST01_RUN_MAX_TIME )
                startAvoid();

            return;
        }

        turnRate = DegPerSecToRadPerMs( NGameDefs::PEST01_WANDER_TURN_RATE );

        // The player chasing it
        chased = (abs( shipDx ) < NGameDefs::PEST01_CHASE_DIST && shipToward > NGameDefs::PEST01_CHASE_MIN_SPEED);
        chaseTime = chased ? (chaseTime + elapsed) : 0;

        // Avoided long enough, chased for a while, or caught: attack run
        if( (modeTime > avoidTime) || (chaseTime > evadeTime) ||
            ((modeTime > NGameDefs::PEST01_AVOID_GRACE) && (abs( shipDx ) < NGameDefs::PEST01_CATCH_DIST)) )
        {
            startRun();
            huntTarget();
            return;
        }

        updateRoamMode();

        if( needWaypoint )
            pickWaypoint();

        // The player coming after it: flee faster, to a waypoint farther away
        if( chased )
        {
            speed = NGameDefs::PEST01_FLEE_SPEED;

            if( abs( WrapDelta( wayX - gAIData.playerShipSprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) ) < abs( shipDx ) )
                pickWaypoint();
        }
        else
        {
            speed = NGameDefs::PEST01_WANDER_SPEED;
        }

        dx = WrapDelta( wayX - x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
        dy = wayY - y;

        if( ((dx * dx) + (dy * dy)) < (NGameDefs::PEST01_WAYPOINT_DIST * NGameDefs::PEST01_WAYPOINT_DIST) )
            pickWaypoint();

        if( chased )
            evade();
    }

    //
    //  DESC: Fleeing from the player: zigzag, jinking up or down off its course
    //
    void evade()
    {
        jinkTime -= HighResTimer.getElapsedTime();

        const float centerMinY = NGameDefs::PEST00_MIN_Y + NGameDefs::PEST01_FLOCK_RADIUS;
        const float centerMaxY = NGameDefs::PEST00_MAX_Y - NGameDefs::PEST01_FLOCK_RADIUS;

        // Reached the edge of the band: jink the other way now
        if( ((jinkUp > 0) && (y >= centerMaxY)) || ((jinkUp < 0) && (y <= centerMinY)) )
            jinkTime = 0;

        if( jinkTime <= 0 )
        {
            jinkTime = RandomInt( int(NGameDefs::PEST01_JINK_TIME_MIN), int(NGameDefs::PEST01_JINK_TIME_MAX) );
            jinkAngle = RandomInt( int(NGameDefs::PEST01_JINK_ANGLE_MIN), int(NGameDefs::PEST01_JINK_ANGLE_MAX) ) * MATH_DEG_TO_RAD;

            if( y > centerMaxY - NGameDefs::PEST01_JINK_EDGE )
                jinkUp = -1;
            else if( y < centerMinY + NGameDefs::PEST01_JINK_EDGE )
                jinkUp = 1;
            else if( RandomArbitrary( 0, 1 ) < NGameDefs::PEST01_JINK_FLIP_CHANCE )
                jinkUp = -jinkUp;
        }

        // A positive angle turns up going right and down going left
        jink = jinkUp * jinkAngle * ((dx < 0) ? -1 : 1);
        turnRate = DegPerSecToRadPerMs( NGameDefs::PEST01_FLEE_TURN_RATE );
    }

    //
    //  DESC: Have all the living members joined the regrouped flock?
    //
    bool allRegrouped()
    {
        for( uint i = 0; i < members.length(); ++i )
        {
            CSprite @member = members[i];
            if( member !is null )
            {
                CPest01Data @data = Pest01Data( member );
                if( (data !is null) && data.swarmAlive && !data.regrouped )
                    return false;
            }
        }

        return true;
    }

    //
    //  DESC: Once a frame: move the swarm center in smooth curves
    //
    void update()
    {
        const float elapsed = HighResTimer.getElapsedTime();
        const float centerMinY = NGameDefs::PEST00_MIN_Y + NGameDefs::PEST01_FLOCK_RADIUS;
        const float centerMaxY = NGameDefs::PEST00_MAX_Y - NGameDefs::PEST01_FLOCK_RADIUS;

        if( regrouping )
        {
            regroupTime += elapsed;
            if( allRegrouped() || (regroupTime > NGameDefs::PEST01_REGROUP_MAX_TIME) )
            {
                regrouping = false;
                startAvoid();
            }

            return;
        }

        age += elapsed;

        // Drop in from above the screen, then wander off to the side
        if( descending )
        {
            mEasingY.execute();
            vx = 0;

            if( elapsed > 0 )
                vy = (mEasingY.getValue() - y) * 1000 / elapsed;

            y = mEasingY.getValue();

            if( mEasingY.isFinished() )
            {
                descending = false;
                heading = (RandomArbitrary( 0, 1 ) < 0.5) ? 0 : MATH_PI;
                needWaypoint = true;
            }

            return;
        }

        jink = 0;
        chased = false;

        if( disturbed )
        {
            huntTarget();
        }
        else
        {
            updateRoamMode();

            if( needWaypoint )
                pickWaypoint();

            dx = WrapDelta( wayX - x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            dy = wayY - y;

            if( ((dx * dx) + (dy * dy)) < (NGameDefs::PEST01_WAYPOINT_DIST * NGameDefs::PEST01_WAYPOINT_DIST) )
                pickWaypoint();

            turnRate = DegPerSecToRadPerMs( NGameDefs::PEST01_WANDER_TURN_RATE );

            // Undisturbed long enough: turns angry and attacks
            if( age > NGameDefs::PEST01_ATTACK_TIME )
            {
                disturbed = true;
                skipScatter = true;
                regroupPicked = true;
                startAvoid();
                startRun();
            }
        }

        // Turn toward where it's heading (plus a jink when fleeing)
        float turn = atan2( dy, dx ) + jink - heading;
        if( turn > MATH_PI )
            turn -= MATH_TWO_PI;
        else if( turn < -MATH_PI )
            turn += MATH_TWO_PI;

        const float maxTurn = turnRate * elapsed;
        heading += MinF( MaxF( turn, -maxTurn ), maxTurn );

        vx = cos( heading ) * speed;
        vy = sin( heading ) * speed;

        const float step = speed * elapsed / 1000;
        x += cos( heading ) * step;
        y = MinF( MaxF( y + (sin( heading ) * step), centerMinY ), centerMaxY );

        if( x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            x += NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;
        else if( x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            x -= NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;
    }
}
