
//
//  FILE:  pest01_leaves.as
//  DESC:  pest01's member AI leaves: spawn, flock, scatter, regroup, shoot
//

//
//  DESC: What every pest01 AI leaf needs, plus its flocking helpers
//
class CPest01Node
{
    AINodeData @nodeData;
    AIHead @head;
    CSprite @sprite;
    CPest01Data @data;
    AI_Pest01_Group @group;

    // This frame's wanted acceleration
    float _wantX = 0;
    float _wantY = 0;

    void setup( AINodeData @inNodeData, AIHead @inHead, CSprite @inSprite )
    {
        @nodeData = inNodeData;
        @head = inHead;
        @sprite = inSprite;
        @data = Pest01Data( sprite, true );
        @group = cast<AI_Pest01_Group>( head.getGroup() );
    }

    float shipDeltaX()
    {
        return WrapDelta( gAIData.playerShipSprite.getPos().x - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
    }

    bool inView()
    {
        return gAIData.camera.inViewWrapped( sprite.getTransPos(), sprite.getNode().getRadius(), NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
    }

    //
    //  DESC: Turn the nose toward the way it's flying (it may fly upside down)
    //
    void face()
    {
        if( ((data.vx * data.vx) + (data.vy * data.vy)) > 400 )
            faceToward( atan2( data.vy, data.vx ) );
        else
            sprite.setRot( 0, 0, data.faceAngle, false );
    }

    //
    //  DESC: Turn the nose toward an angle, limited by the pest turn rate
    //
    void faceToward( float angle )
    {
        float turn = angle - data.faceAngle;
        if( turn > MATH_PI )
            turn -= MATH_TWO_PI;
        else if( turn < -MATH_PI )
            turn += MATH_TWO_PI;

        const float maxTurn = DegPerSecToRadPerMs( NGameDefs::PEST01_TURN_RATE ) * HighResTimer.getElapsedTime();
        data.faceAngle += MinF( MaxF( turn, -maxTurn ), maxTurn );

        if( data.faceAngle > MATH_PI )
            data.faceAngle -= MATH_TWO_PI;
        else if( data.faceAngle < -MATH_PI )
            data.faceAngle += MATH_TWO_PI;

        sprite.setRot( 0, 0, data.faceAngle, false );
    }

    //
    //  DESC: Move by its velocity and wrap at the map boundary
    //
    void moveByVelocity()
    {
        sprite.incPos( data.vx * HighResTimer.getElapsedTime() / 1000, data.vy * HighResTimer.getElapsedTime() / 1000 );
        wrapX();
    }

    //
    //  DESC: Pull back into the cruise band when out of it
    //
    void turnIntoBand()
    {
        const float elapsed = HighResTimer.getElapsedTime() / 1000;

        if( sprite.getPos().y > NGameDefs::PEST00_MAX_Y )
            data.vy -= (((sprite.getPos().y - NGameDefs::PEST00_MAX_Y) * NGameDefs::PEST01_BAND_PULL) +
                (MaxF( 0, data.vy ) * NGameDefs::PEST01_BAND_DAMP)) * elapsed;
        else if( sprite.getPos().y < NGameDefs::PEST00_MIN_Y )
            data.vy += (((NGameDefs::PEST00_MIN_Y - sprite.getPos().y) * NGameDefs::PEST01_BAND_PULL) +
                (MaxF( 0, -data.vy ) * NGameDefs::PEST01_BAND_DAMP)) * elapsed;
    }

    void wrapX()
    {
        if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
        else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );
    }

    //
    //  DESC: Push away from the other members inside a distance
    //
    void separate( float dist, float speed )
    {
        for( uint i = 0; i < group.members.length(); ++i )
        {
            CSprite @member = group.members[i];
            if( (member is null) || (member is sprite) )
                continue;

            CPest01Data @other = Pest01Data( member );
            if( (other is null) || !other.swarmAlive )
                continue;

            const float ox = WrapDelta( sprite.getPos().x - member.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            const float oy = sprite.getPos().y - member.getPos().y;
            const float d = sqrt( (ox * ox) + (oy * oy) );

            if( (d < dist) && (d > 0.5) )
            {
                const float push = (1 - (d / dist)) * speed / d;
                _wantX += ox * push;
                _wantY += oy * push;
            }
        }
    }

    //
    //  DESC: Push away from the player ship inside a distance
    //
    void avoidShip( float dist, float amount )
    {
        const float ox = -shipDeltaX();
        const float oy = sprite.getPos().y - gAIData.playerShipSprite.getPos().y;
        const float d = sqrt( (ox * ox) + (oy * oy) );

        if( (d < dist) && (d > 0.5) )
        {
            const float push = (1 - (d / dist)) * amount / d;
            _wantX += ox * push;
            _wantY += oy * push;
        }
    }

    //
    //  DESC: Change the velocity toward the wanted one, limited by an acceleration
    //
    void steerVelocity( float accel )
    {
        float dvx = _wantX - data.vx;
        float dvy = _wantY - data.vy;
        const float dv = sqrt( (dvx * dvx) + (dvy * dvy) );
        const float maxDv = accel * HighResTimer.getElapsedTime() / 1000;

        if( dv > maxDv )
        {
            dvx *= maxDv / dv;
            dvy *= maxDv / dv;
        }

        data.vx += dvx;
        data.vy += dvy;
    }

    //
    //  DESC: Set the wanted velocity toward a point, slowing down near it
    //
    void arriveAt( float dx, float dy, float speed, float arriveRate )
    {
        const float dist = sqrt( (dx * dx) + (dy * dy) );
        _wantX = 0;
        _wantY = 0;

        if( dist > 1 )
        {
            const float wantedSpeed = MinF( speed, dist * arriveRate );
            _wantX = dx / dist * wantedSpeed;
            _wantY = dy / dist * wantedSpeed;
        }
    }

    //
    //  DESC: Shoot at the player every so often while in view
    //
    void shoot()
    {
        data.fireTime -= HighResTimer.getElapsedTime();
        if( data.fireTime > 0 )
            return;

        if( !gAIData.playerShipSprite.isCollisionEnabled() || !inView() )
        {
            // Not in view: shoot soon after it comes into view (staggered)
            data.fireTime = randomInt( 200, 800 );
            return;
        }

        const float angle = atan2( gAIData.playerShipSprite.getPos().y - sprite.getPos().y, shipDeltaX() );

        CNode @shotNode = gAIData.enemyShotStrategy.create( "pest01_shot" );
        if( shotNode !is null )
            shotNode.getSprite().prepare( "shoot", sprite, angle );

        SoundMgr.play( "(run)", "pest01_shot" );

        data.fireTime = randomInt( int(NGameDefs::PEST01_FIRE_INTERVAL_MIN), int(NGameDefs::PEST01_FIRE_INTERVAL_MAX) );
    }

    //
    //  DESC: Fly with the flock (boids) around the swarm center
    //
    void flock()
    {
        const float wrapSpan = NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;

        // Middle and average velocity of the other members
        int n = 0;
        float cx = 0, cy = 0, avx = 0, avy = 0;

        for( uint i = 0; i < group.members.length(); ++i )
        {
            CSprite @member = group.members[i];
            if( (member is null) || (member is sprite) )
                continue;

            CPest01Data @other = Pest01Data( member );
            if( (other is null) || !other.swarmAlive )
                continue;

            n++;
            cx += WrapDelta( member.getPos().x - sprite.getPos().x, wrapSpan );
            cy += member.getPos().y - sprite.getPos().y;
            avx += other.vx;
            avy += other.vy;
        }

        _wantX = 0;
        _wantY = 0;

        if( n > 0 )
        {
            _wantX += (cx / n) * NGameDefs::PEST01_FLOCK_COHESION;
            _wantY += (cy / n) * NGameDefs::PEST01_FLOCK_COHESION;
            _wantX += ((avx / n) - data.vx) * NGameDefs::PEST01_FLOCK_ALIGNMENT;
            _wantY += ((avy / n) - data.vy) * NGameDefs::PEST01_FLOCK_ALIGNMENT;
        }

        // Follow the swarm center
        _wantX += (WrapDelta( group.x - sprite.getPos().x, wrapSpan ) * NGameDefs::PEST01_FLOCK_LEADER) +
            ((group.vx - data.vx) * NGameDefs::PEST01_FLOCK_LEADER_ALIGN);
        _wantY += ((group.y - sprite.getPos().y) * NGameDefs::PEST01_FLOCK_LEADER) +
            ((group.vy - data.vy) * NGameDefs::PEST01_FLOCK_LEADER_ALIGN);

        separate( NGameDefs::PEST01_FLOCK_SEPARATION_DIST, NGameDefs::PEST01_FLOCK_SEPARATION );

        // Part around the player ship
        avoidShip( NGameDefs::PEST01_FLOCK_SHIP_CLEAR_DIST, NGameDefs::PEST01_FLOCK_SHIP_CLEAR );

        // Wiggle
        data.wiggleAngle += data.wiggleRate * HighResTimer.getElapsedTime();
        _wantX += cos( data.wiggleAngle ) * NGameDefs::PEST01_FLOCK_WIGGLE;
        _wantY += sin( data.wiggleAngle ) * NGameDefs::PEST01_FLOCK_WIGGLE;

        // Limit the acceleration, apply it, and keep the speed in range
        const float accel = sqrt( (_wantX * _wantX) + (_wantY * _wantY) );
        if( accel > NGameDefs::PEST01_FLOCK_ACCEL )
        {
            _wantX *= NGameDefs::PEST01_FLOCK_ACCEL / accel;
            _wantY *= NGameDefs::PEST01_FLOCK_ACCEL / accel;
        }

        data.vx += _wantX * HighResTimer.getElapsedTime() / 1000;
        data.vy += _wantY * HighResTimer.getElapsedTime() / 1000;

        float speed = sqrt( (data.vx * data.vx) + (data.vy * data.vy) );
        const float maxSpeed = (group.speed > NGameDefs::PEST01_WANDER_SPEED) ? NGameDefs::PEST01_FAST_FLOCK_MAX_SPEED : NGameDefs::PEST01_FLOCK_MAX_SPEED;

        if( speed > maxSpeed )
        {
            data.vx *= maxSpeed / speed;
            data.vy *= maxSpeed / speed;
        }
        else if( (speed < NGameDefs::PEST01_FLOCK_MIN_SPEED) && (speed > 0.01) )
        {
            data.vx *= NGameDefs::PEST01_FLOCK_MIN_SPEED / speed;
            data.vy *= NGameDefs::PEST01_FLOCK_MIN_SPEED / speed;
        }

        // Once the swarm has descended, turn back into the cruise band
        if( !group.descending )
            turnIntoBand();

        sprite.incPos( data.vx * HighResTimer.getElapsedTime() / 1000, data.vy * HighResTimer.getElapsedTime() / 1000 );
        wrapX();
    }
}

//
//  DESC: Set up the member when it spawns (passive art, nose down, its wiggle)
//
class AI_Pest01_Spawn
{
    CPest01Node mNode;

    AI_Pest01_Spawn( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CPest01Data @data = mNode.data;

        sprite.setFrame( 0 );
        data.faceAngle = -(MATH_PI / 2);
        data.wiggleAngle = RandomArbitrary( 0, MATH_TWO_PI );
        data.wiggleRate = (NGameDefs::PEST01_FLOCK_WIGGLE_RATE_MIN +
            (RandomArbitrary( 0, 1 ) * (NGameDefs::PEST01_FLOCK_WIGGLE_RATE_MAX - NGameDefs::PEST01_FLOCK_WIGGLE_RATE_MIN))) *
            MATH_DEG_TO_RAD / 1000 * ((RandomArbitrary( 0, 1 ) < 0.5) ? -1 : 1);

        return EAIS_SUCCESS;
    }
}

//
//  DESC: Fly as a flock around the swarm center
//
class AI_Pest01_Flock
{
    CPest01Node mNode;
    int mState = EAIS_ACTIVE;

    AI_Pest01_Flock( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        mNode.flock();
        mNode.face();

        mState = EAIS_ACTIVE;
        return mState;
    }
}

//
//  DESC: Disturbed: burst out from the swarm center
//
class AI_Pest01_Scatter
{
    CPest01Node mNode;
    int mState = EAIS_INIT;

    AI_Pest01_Scatter( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CPest01Data @data = mNode.data;
        AI_Pest01_Group @group = mNode.group;

        if( mState == EAIS_INIT )
        {
            sprite.setFrame( 1 );
            data.regrouped = false;

            // The first shot, staggered
            data.fireTime = randomInt( int(NGameDefs::PEST01_FIRST_SHOT_MIN), int(NGameDefs::PEST01_FIRST_SHOT_MAX) );

            // The docile time ran out: no scatter, it stays with the flock
            if( group.skipScatter )
            {
                data.regrouped = true;
                mState = EAIS_SUCCESS;
                return mState;
            }

            // Out from the swarm center, give or take a bit
            const float ddx = WrapDelta( sprite.getPos().x - group.x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            const float ddy = sprite.getPos().y - group.y;

            float angle = ((abs( ddx ) + abs( ddy )) > 15) ? atan2( ddy, ddx ) : RandomArbitrary( 0, MATH_TWO_PI );
            angle += (RandomArbitrary( 0, 1 ) - 0.5) * 0.6;

            data.vx = cos( angle ) * NGameDefs::PEST01_SCATTER_SPEED;
            data.vy = sin( angle ) * NGameDefs::PEST01_SCATTER_SPEED;
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            mNode.turnIntoBand();
            mNode.moveByVelocity();
            mNode.face();
        }

        return mState;
    }
}

//
//  DESC: After the scatter, fly on its own to the regroup point
//
class AI_Pest01_Regroup
{
    CPest01Node mNode;
    int mState = EAIS_INIT;

    AI_Pest01_Regroup( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CPest01Data @data = mNode.data;
        AI_Pest01_Group @group = mNode.group;

        if( mState == EAIS_INIT )
        {
            // The docile time ran out: already with the flock
            if( data.regrouped )
            {
                mState = EAIS_SUCCESS;
                return mState;
            }

            if( !group.regroupPicked )
                group.pickRegroupPoint();

            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            // Close enough: it joins the flock
            const float ddx = WrapDelta( group.x - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            const float ddy = group.y - sprite.getPos().y;

            if( ((ddx * ddx) + (ddy * ddy)) < (NGameDefs::PEST01_REGROUP_JOIN_DIST * NGameDefs::PEST01_REGROUP_JOIN_DIST) )
            {
                data.regrouped = true;
                mState = EAIS_SUCCESS;
                return mState;
            }

            mNode.arriveAt( ddx, ddy, NGameDefs::PEST01_REGROUP_SPEED, NGameDefs::PEST01_ARRIVE_RATE );
            mNode.separate( NGameDefs::PEST01_SEPARATION_DIST, NGameDefs::PEST01_SEPARATION_SPEED );
            mNode.avoidShip( NGameDefs::PEST01_SHIP_CLEAR_DIST, NGameDefs::PEST01_SHIP_CLEAR_SPEED );
            mNode.steerVelocity( NGameDefs::PEST01_REGROUP_ACCEL );
            mNode.turnIntoBand();
            mNode.moveByVelocity();
            mNode.face();
        }

        return mState;
    }
}

//
//  DESC: Angry: shoot at the player every so often while in view. Never ends.
//
class AI_Pest01_Shoot
{
    CPest01Node mNode;
    int mState = EAIS_ACTIVE;

    AI_Pest01_Shoot( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    int evaluate()
    {
        mNode.shoot();

        mState = EAIS_ACTIVE;
        return mState;
    }
}

//
//  DESC: AI condition: the swarm hasn't been disturbed
//
class AI_Pest01_Calm
{
    CPest01Node mNode;

    AI_Pest01_Calm( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    bool check()
    {
        return (mNode.group !is null) && !mNode.group.disturbed;
    }
}
