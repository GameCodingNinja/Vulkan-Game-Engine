
//
//  FILE:  pest01.as
//  DESC:  pest01's sprite scripts: the AI entry, the hit, the die, and its bolt
//

//
//  DESC: Run the pest01 AI tree
//
void AI_Pest01( CSprite &sprite )
{
    RunAIScript( sprite, "AI_Pest01" );
}

//
//  DESC: Start a swarm of members above the screen, away from the player.
//        Runs in the (run) group, since the group and its members live there.
//
void Run_SpawnPest01Swarm()
{
    // The AI data may not be filled yet (no enemy AI has run)
    if( gAIData.playerShipSprite is null )
        InitAIData();

    // Away from the player, either side, off the screen
    const float x = WrapDelta( gAIData.playerShipSprite.getPos().x +
        (((RandomArbitrary( 0, 1 ) < 0.5) ? -1 : 1) * RandomInt( int(NGameDefs::PEST01_SPAWN_DIST_MIN), int(NGameDefs::PEST01_SPAWN_DIST_MAX) )),
        NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

    AI_Pest01_Group @swarm = cast<AI_Pest01_Group>( AIMgr.getGroup( "AI_Pest01" ) );
    if( swarm is null )
        return;

    swarm.startSwarm( x );

    for( int i = 0; i < NGameDefs::PEST01_MEMBERS; ++i )
    {
        CNode @node = gAIData.enemyStrategy.create( "pest01_ship" );
        if( node !is null )
            swarm.addMember( i, node.getSprite() );
    }
}

//
//  DESC: A swarm member was hit by a player shot: explosion, then it dies
//  PARAM: CSprite &sprite - the member
//         CSprite &projectileSprite - the player shot
//
void Pest01Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    CNode @explodeNode = enemyStrategy.create( "explode" );
    if ( explodeNode !is null )
        explodeNode.getSprite().prepare( "explode", projectileSprite, sprite, enemyStrategy );

    // Hide the player shot; its script frees it when it leaves the view
    if( projectileSprite.getNode().getId() == NGameDefs::PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );

    sprite.setCollisionEnable( false );
    sprite.prepare( "die", projectileSprite );
}

//
//  DESC: A swarm member died (shot or rammed): score it, and the last one
//        gives the swarm bonus. Falls off the bottom of the screen spinning.
//  PARAM: CSprite &sprite - the member
//         CSprite &projectileSprite - what killed it
//
void Pest01Ship_Die( CSprite &sprite, CSprite &projectileSprite )
{
    CPest01Data @data = Pest01Data( sprite );

    // No longer part of the swarm
    if( data !is null )
    {
        data.swarmAlive = false;

        AI_Pest01_Group @swarm = cast<AI_Pest01_Group>( AIMgr.getGroup( "AI_Pest01" ) );
        if( swarm !is null )
        {
            swarm.disturbSwarm();
            swarm.memberDied( data.slot );
        }
    }

    // Shot or rammed: the angry art as it falls
    sprite.setFrame( 1 );

    // The members still alive (not counting this one)
    int remaining = 0;
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
    for( uint i = 0; i < enemyStrategy.getActiveCount(); ++i )
    {
        CNode @node = enemyStrategy.getActiveNode( i );
        if( (node.getId() == NGameDefs::PEST01_SHIP_ID) && node.getSprite().isCollisionEnabled() )
            remaining++;
    }

    // The last member resets the Pest spawn timer, as killing a pest00 does.
    // Other kills only score.
    const int score = NGameDefs::PEST01_SHIP_HIT_VALUE + ((remaining == 0) ? NGameDefs::PEST01_SWARM_BONUS : 0);
    if( remaining == 0 )
        DispatchEvent( NGameDefs::EGE_PEST_KILLED, score );
    else
        DispatchEvent( NGameDefs::EGE_ENEMY_KILLED, score );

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

    StrategyMgr.getStrategy( "_enemy_" ).destroy( sprite.getNode() );
}

//
//  DESC: A pest01 bolt: fired at the player from the member, straight ahead
//  PARAM: CSprite &sprite - the bolt
//         CSprite &enemySprite - the member that fired it
//         float angle - its flight angle
//
void Pest01Shot_Fire( CSprite &sprite, CSprite &enemySprite, float angle )
{
    CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    CStrategy @shotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
    CSprite @playerShipSprite = playerStrategy.getNode( "player_ship" ).getSprite();
    CCamera @camera = playerStrategy.getCamera();

    const float moveX = cos( angle );
    const float moveY = sin( angle );

    // Plus the shooter's speed toward the player, so a member flying at the
    // player doesn't keep up with its own bolt
    CPest01Data @shooterData = Pest01Data( enemySprite );
    const float shooterSpeed = (shooterData !is null) ? MaxF( 0, (shooterData.vx * moveX) + (shooterData.vy * moveY) ) : 0;
    const float speed = NGameDefs::PEST01_SHOT_SPEED + (shooterSpeed / 1000);

    sprite.setPos( enemySprite.getPos() );
    sprite.incPos( moveX * NGameDefs::PEST01_SHOT_OFFSET, moveY * NGameDefs::PEST01_SHOT_OFFSET );
    sprite.setRot( 0, 0, angle, false );

    // Distance flown, not from the start (the strategy can shift when it wraps)
    float distTraveled = 0;

    sprite.transform();

    while( true )
    {
        if( camera.inViewY( sprite.getTransPos(), sprite.getNode().getRadius() ) )
        {
            const float moveInc = HighResTimer.getElapsedTime() * speed;
            sprite.incPos( moveX * moveInc, moveY * moveInc );

            // Wrap the bolt at the map boundary
            if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );

            CNode @shieldNode = playerStrategy.getNode( "player_ship" ).findChild( "player_shield" );
            const bool checkChildren = (shieldNode !is null) && shieldNode.getSprite().isVisible();

            sprite.checkForCollision( playerStrategy, checkChildren );

            distTraveled += moveInc;
            if( distTraveled < Settings.getDeviceSize().w )
            {
                Suspend();
                continue;
            }
        }

        // Done with the bolt
        shotStrategy.destroy( sprite.getNode() );
        break;
    }
}
