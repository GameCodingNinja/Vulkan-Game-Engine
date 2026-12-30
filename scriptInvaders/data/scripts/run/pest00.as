
//
//  FILE:  pest00.as
//  DESC:  pest00's sprite scripts: the AI entry, the die, and its homing
//         missile
//

//
//  DESC: Run the pest00 AI tree
//
void AI_Pest00( CSprite &sprite )
{
    RunAIScript( sprite, "AI_Pest00" );
}

//
//  DESC: Apply a player shot to a pest00's hit state (called synchronously
//        by the run state's collision callback). While spinning the hit
//        slows the spin (one missile fewer); enough of them knock it out,
//        one hit from death. Otherwise it counts toward its hit count.
//  PARAM: int nodeId - the pest00 node's unique id
//  RET: bool - true when this shot kills it
//
bool Pest00_ApplyShotHit( int nodeId )
{
    CPest00Data @data = Pest00DataById( uint( nodeId ), true );

    if( data is null )
        return false;

    if( data.spinning )
    {
        data.spinHitCount++;
        if( data.spinHitCount >= NGameDefs::PEST00_MISSILES_MAX )
        {
            data.spinning = false;
            data.knockedOut = true;

            // The shot its spin to a stop: one more hit kills it
            data.hitCount = NGameDefs::PEST00_SHIP_HIT_COUNT - 1;
        }

        return false;
    }

    data.hitCount++;
    return data.hitCount >= NGameDefs::PEST00_SHIP_HIT_COUNT;
}

//
//  DESC: Can this pest00 ram the player now? Updates its ramTime when it
//        can, like the JavaScript collision callback.
//
bool Pest00_TryRam( int nodeId )
{
    CPest00Data @data = Pest00DataById( uint( nodeId ), true );

    if( data is null )
        return true;

    const double now = HighResTimer.getTime();
    if( (now - data.ramTime) > NGameDefs::PEST00_RAM_COOLDOWN )
    {
        data.ramTime = now;
        return true;
    }

    return false;
}

//
//  DESC: The die script was prepared on this pest00: remove its AI now, as
//        the JavaScript Pest00Ship_Die constructor does
//
bool Pest00_PrepareDie( int nodeId )
{
    CSprite @sprite = FindActiveSpriteByUniqueId(
        StrategyMgr.getStrategy( "_enemy_" ), uint( nodeId ) );

    if( sprite is null )
        return false;

    RemoveAIHead( sprite );
    return true;
}

//
//  DESC: Shot down: fall off the bottom of the screen spinning. Its AI is
//        removed in Pest00_PrepareDie() when the die script is prepared.
//  PARAM: CSprite &sprite - the pest00
//         CSprite &projectileSprite - what killed it
//
void Pest00Ship_Die( CSprite &sprite, CSprite &projectileSprite )
{
    const float dest = -(Settings.getDeviceSizeHalf().h + sprite.getNode().getRadius());
    const float offsetY = abs( sprite.getPos().y - dest );

    CEasing easingY;
    easingY.init( sprite.getPos().y, dest, offsetY / 250, NEasing::inSine, 0, 0, true );

    // JS getDistanceNoGC is sprite.pos - projectile.pos
    const float distY = sprite.getPos().y - projectileSprite.getPos().y;

    float rotate = abs( distY * 0.004 );
    float rotateVelocity = 0.00004;

    const float projectileRotY = projectileSprite.getRot().y;
    if( ((projectileRotY > 1) && (distY > 0)) || ((projectileRotY < 1) && (distY < 0)) )
    {
        rotate = -abs( distY * 0.004 );
        rotateVelocity = -0.00004;
    }

    while( true )
    {
        easingY.execute();
        sprite.setPos( sprite.getPos().x, easingY.getValue() );
        sprite.incRot( 0, 0, rotate * HighResTimer.getElapsedTime() );
        rotate += rotateVelocity * HighResTimer.getElapsedTime();

        if( easingY.isFinished() )
            break;

        Suspend();
    }

    RemovePest00Data( sprite );
    StrategyMgr.getStrategy( "_enemy_" ).destroy( sprite.getNode() );
}

//
//  DESC: A pest00 missile: flung out from the spinning enemy, then homing on
//        the player. Commits to a straight final run once close and lined up.
//  PARAM: CSprite &sprite - the missile
//         CSprite &enemySprite - the pest00 that fired it
//         float angle - its launch angle
//
void Pest00Shot_Fire( CSprite &sprite, CSprite &enemySprite, float angle )
{
    CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    CStrategy @shotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
    CSprite @playerShipSprite = playerStrategy.getNode( "player_ship" ).getSprite();
    CCamera @camera = playerStrategy.getCamera();

    float heading = angle;

    // Start on the rim of the enemy, heading straight out
    sprite.setPos( enemySprite.getPos() );
    sprite.incPos( cos( angle ) * NGameDefs::PEST00_MISSILE_SPAWN_OFFSET, sin( angle ) * NGameDefs::PEST00_MISSILE_SPAWN_OFFSET );
    sprite.setRot( 0, 0, heading, false );

    float age = 0;
    bool homing = true;

    sprite.transform();

    while( true )
    {
        if( camera.inViewY( sprite.getTransPos(), sprite.getNode().getRadius() ) )
        {
            float speed;

            // Launch: fly straight out, slowing down to the cruise speed
            if( age < NGameDefs::PEST00_MISSILE_LAUNCH_TIME )
            {
                speed = NGameDefs::PEST00_MISSILE_LAUNCH_SPEED +
                    ((NGameDefs::PEST00_MISSILE_SPEED - NGameDefs::PEST00_MISSILE_LAUNCH_SPEED) *
                     NEasing::ease( NEasing::inSine, age / NGameDefs::PEST00_MISSILE_LAUNCH_TIME ));
            }
            else
            {
                speed = NGameDefs::PEST00_MISSILE_SPEED;

                // Home in on the player until it commits to the final run
                if( homing )
                {
                    const float deltaX = WrapDelta( playerShipSprite.getPos().x - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                    const float deltaY = playerShipSprite.getPos().y - sprite.getPos().y;
                    const float distSq = (deltaX * deltaX) + (deltaY * deltaY);

                    // Shortest angular difference (-PI..PI) from the heading to the player
                    float turn = atan2( deltaY, deltaX ) - heading;
                    if( turn > MATH_PI )
                        turn -= MATH_TWO_PI;
                    else if( turn < -MATH_PI )
                        turn += MATH_TWO_PI;

                    // Close and lined up: commit to a straight final run
                    if( (distSq < (NGameDefs::PEST00_MISSILE_LOCK_DIST * NGameDefs::PEST00_MISSILE_LOCK_DIST)) &&
                        (abs( turn ) < (NGameDefs::PEST00_MISSILE_LOCK_ALIGN * MATH_DEG_TO_RAD)) )
                    {
                        homing = false;
                    }
                    else
                    {
                        // Curve toward the player, limited by the turn rate
                        const float maxTurn = DegPerSecToRadPerMs( NGameDefs::PEST00_MISSILE_TURN_RATE ) * HighResTimer.getElapsedTime();
                        if( turn > maxTurn )
                            turn = maxTurn;
                        else if( turn < -maxTurn )
                            turn = -maxTurn;

                        heading += turn;
                        heading = normalizeAngle( heading );
                    }
                }
            }

            // Fly along the heading with the nose facing the flight direction
            const float moveInc = HighResTimer.getElapsedTime() * speed;
            sprite.incPos( cos( heading ) * moveInc, sin( heading ) * moveInc );
            sprite.setRot( 0, 0, heading, false );

            // Wrap the missile at the map boundary
            if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );

            CNode @shieldNode = playerStrategy.getNode( "player_ship" ).findChild( "player_shield" );
            const bool checkChildren = (shieldNode !is null) && shieldNode.getSprite().isVisible();

            sprite.checkForCollision( playerStrategy, checkChildren );

            age += HighResTimer.getElapsedTime();
            if( age < NGameDefs::PEST00_MISSILE_LIFETIME )
            {
                Suspend();
                continue;
            }
        }

        // Done with the missile
        shotStrategy.destroy( sprite.getNode() );
        break;
    }
}
