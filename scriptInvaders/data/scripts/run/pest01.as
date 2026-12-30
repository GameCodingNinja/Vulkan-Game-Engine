
//
//  FILE:  pest01.as
//  DESC:  pest01's sprite scripts: the AI entry, the die, and its bolt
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
//  NOTE: PORT: JS RunState.spawnSwarm() creates the members and calls the
//        group's startSwarm()/addMember(); the group and its data classes are
//        in the (run) group, so the main state calls this synchronously.
//
void Run_SpawnPest01Swarm()
{
    // The AI data may not be filled yet (no enemy AI has run)
    if( gAIData.playerShipSprite is null )
        initAIData();

    // Away from the player, either side, off the screen
    const float x = WrapDelta( gAIData.playerShipSprite.getPos().x +
        (((RandomArbitrary( 0, 1 ) < 0.5) ? -1 : 1) * randomInt( int(NGameDefs::PEST01_SPAWN_DIST_MIN), int(NGameDefs::PEST01_SPAWN_DIST_MAX) )),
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
//  DESC: A pest01 swarm member was killed (by a shot or a ram), called
//        synchronously by the run state's collision callback: disturb the
//        swarm and take the member out of it, as the JavaScript die script
//        constructor does
//  PARAM: int nodeId - the member node's unique id
//
bool Pest01_Killed( int nodeId )
{
    const uint id = uint( nodeId );
    AI_Pest01_Group @swarm = cast<AI_Pest01_Group>( AIMgr.getGroup( "AI_Pest01" ) );
    if( swarm !is null )
        swarm.disturbSwarm();

    CSprite @sprite = FindActiveSpriteByUniqueId(
        StrategyMgr.getStrategy( "_enemy_" ), id );

    // Prepare-time side effects of the die script, as the JavaScript
    // Pest01Ship_Die constructor/recycle does: no longer part of the swarm,
    // the angry art as it falls, and its AI removed now
    if( sprite !is null )
    {
        CPest01Data @data = Pest01Data( sprite );
        if( data !is null )
        {
            data.swarmAlive = false;

            if( swarm !is null )
                swarm.memberDied( data.slot );
        }

        sprite.setFrame( 1 );
        RemoveAIHead( sprite );
    }

    return true;
}

//
//  DESC: A swarm member died (shot or rammed): falls off the bottom of
//        the screen spinning. The swarm flag/frame/AI removal run in
//        Pest01_Killed() when the die script is prepared, and the score is
//        handled by the collision callback.
//  PARAM: CSprite &sprite - the member
//         CSprite &projectileSprite - what killed it
//
void Pest01Ship_Die( CSprite &sprite, CSprite &projectileSprite )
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

    RemovePest01Data( sprite );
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
