
//
//  FILE:  pest00.as
//  DESC:  pest00's sprite scripts: the AI entry, the hit (spin hits), the
//         die, and its homing missile
//

//
//  DESC: Run the pest00 AI tree
//
void AI_Pest00( CSprite &sprite )
{
    RunAIScript( sprite, "AI_Pest00" );
}

//
//  DESC: Hit by a player shot. While spinning the hit slows the spin (one
//        missile fewer); enough of them knock it out, one hit from death.
//        Otherwise it counts to its hit count, then it dies.
//  PARAM: CSprite &sprite - the pest00
//         CSprite &projectileSprite - the player shot
//
void Pest00Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    CNode @explodeNode = enemyStrategy.create( "explode" );
    if( explodeNode !is null )
        explodeNode.getSprite().prepare( "explode", projectileSprite, sprite, enemyStrategy );

    // Hide the player shot; its script frees it when it leaves the view
    if( projectileSprite.getNode().getId() == NGameDefs::PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );

    CPest00Data @data = Pest00Data( sprite, true );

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
    }
    else
    {
        data.hitCount++;
        if( data.hitCount >= NGameDefs::PEST00_SHIP_HIT_COUNT )
        {
            sprite.setCollisionEnable( false );
            sprite.prepare( "die", projectileSprite );
        }
    }
}

//
//  DESC: Shot down: fall off the bottom of the screen spinning
//  PARAM: CSprite &sprite - the pest00
//         CSprite &projectileSprite - what killed it
//
void Pest00Ship_Die( CSprite &sprite, CSprite &projectileSprite )
{
    // Score for the kill, and the spawn timer for the next pest starts over
    DispatchEvent( NGameDefs::EGE_PEST_KILLED, NGameDefs::PEST00_SHIP_HIT_VALUE );

    RemoveAIHead( sprite );

    const float dest = -(Settings.getDeviceSizeHalf().h + sprite.getNode().getRadius());
    const float offsetY = abs( sprite.getPos().y - dest );

    CEasing easingY;
    easingY.init( sprite.getPos().y, dest, offsetY / 250, NEasing::inSine, 0, 0, true );

    const float distY = projectileSprite.getPos().y - sprite.getPos().y;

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
                        heading = NormalizeAngle( heading );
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
