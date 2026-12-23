
//
//  FILE:  wreck00.as
//  DESC:  The wreck00 enemy and its shot's sprite scripts
//

const float WRECK00_SHOT_SPEED = 0.25;
const float WRECK00_SHOT_ROT_SPEED = 0.5;

//
//  DESC: Run the wreck00 AI tree
//
void AI_Wreck00( CSprite &sprite )
{
    RunAIScript( sprite, "AI_Wreck00" );
}

//
//  DESC: Check the enemy against the player ship. Its collision data has
//        collisionSignal set, so the hit calls the game's collision signal.
//
void EnemyShip_CheckForCollideWithPlayer( CSprite &sprite )
{
    while( true )
    {
        // A wreck00's AI descend places it; until then it sits at 0,0. Other
        // sprites with this script (the health character) are placed at once.
        CWreck00Data @data = WreckData( sprite );
        const bool placed = (data is null) || data.aiReady;

        CStrategy @playerStrategy = gAIData.playerShipStrategy;
        if( playerStrategy is null )
            @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );

        if( placed && (playerStrategy !is null) &&
            playerStrategy.getCamera().inView( sprite.getTransPos(), sprite.getNode().getRadius() ) )
        {
            bool checkChildren = false;

            CNode @shieldNode = playerStrategy.getNode( "player_ship" ).findChild( "player_shield" );
            if( shieldNode !is null )
                checkChildren = shieldNode.getSprite().isVisible();

            sprite.checkForCollision( playerStrategy, checkChildren );

            // Shot down: the ship let go of the enemy
            if( !sprite.isCollisionEnabled() )
                break;
        }

        Suspend();
    }
}

//
//  DESC: The wreck00 shot: home in on the player ship and fly until it
//        leaves the view or hits something
//  PARAM: CSprite &sprite - the shot sprite
//         CSprite &enemySprite - the ship that fired it
//
void Wreck00Ship_Shoot( CSprite &sprite, CSprite &enemySprite )
{
    CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    CStrategy @shotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
    CCamera @camera = playerStrategy.getCamera();

    sprite.setPos( enemySprite.getPos() );
    sprite.setRot();
    sprite.setFrame( enemySprite.getCurrentFrame() );

    CSprite @playerShipSprite = playerStrategy.getNode( "player_ship" ).getSprite();

    const float wrapSpan = NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;
    const float deltaX = WrapDelta( playerShipSprite.getPos().x - enemySprite.getPos().x, wrapSpan );
    const float deltaY = playerShipSprite.getPos().y - enemySprite.getPos().y;
    const float length = sqrt( (deltaX * deltaX) + (deltaY * deltaY) );

    const float moveX = deltaX / length;
    const float moveY = deltaY / length;
    const float rotSpeed = (moveX < 0) ? WRECK00_SHOT_ROT_SPEED : -WRECK00_SHOT_ROT_SPEED;

    sprite.transform();

    float distTraveled = 0;

    while( true )
    {
        if( camera.inViewY( sprite.getTransPos(), sprite.getNode().getRadius() ) )
        {
            const float moveInc = HighResTimer.getElapsedTime() * WRECK00_SHOT_SPEED;
            sprite.incPos( moveX * moveInc, moveY * moveInc );
            sprite.incRot( 0, 0, rotSpeed * HighResTimer.getElapsedTime() );

            if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( wrapSpan );
            else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( -wrapSpan );

            SpriteCollisionCheck( sprite, playerStrategy );

            distTraveled += moveInc;
            if( distTraveled < 1280 )
            {
                Suspend();
                continue;
            }
        }

        // Done with the shot
        shotStrategy.destroy( sprite.getNode() );
        break;
    }
}

//
//  DESC: Check a shot against a strategy's nodes
//
void SpriteCollisionCheck( CSprite &sprite, CStrategy &strategy )
{
    sprite.checkForCollision( strategy, true );
}

//
//  DESC: The wreck00 shot hit the player. Hide it and let its shoot script
//        free it when it leaves the view: the hit's explosion (and the
//        ship's hit script) still read it this frame, and the JavaScript
//        engine's recycled sprites stay valid for them.
//
void Wreck00Shot_Hit( CSprite &sprite )
{
    sprite.setVisible( false );
}

//
//  DESC: The wreck00 was hit by a shot: show the explosion and hide the shot
//  PARAM: CSprite &sprite - the wreck00
//         CSprite &projectileSprite - what hit it
//
void Wreck00Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    if( projectileSprite.getNode().getId() != NGameDefs::PLAYER_SHIP_ID )
    {
        CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
        CNode @explodeNode = enemyStrategy.create( "explode" );
        if( explodeNode !is null )
            explodeNode.getSprite().prepare( "explode", projectileSprite, sprite, enemyStrategy );
    }

    // Hide the player shot; its script frees it when it leaves the view
    if( projectileSprite.getNode().getId() == NGameDefs::PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );

    // Passive (frame 0) dies in one hit; aggressive (frame 1) takes 3
    CWreck00Data @data = WreckData( sprite, true );
    data.hitCount++;

    if( (sprite.getCurrentFrame() == 0) || (data.hitCount >= 3) )
    {
        sprite.setCollisionEnable( false );
        sprite.prepare( "die", projectileSprite );
    }
}

//
//  DESC: The wreck00 was shot down: fall off screen, then free its node
//  PARAM: CSprite &sprite - the wreck00
//         CSprite &projectileSprite - what killed it
//
void Wreck00Ship_Die( CSprite &sprite, CSprite &projectileSprite )
{
    CWreck00Data @data = WreckData( sprite );

    // Score for the kill: a passive wreck00 (frame 0) is worth 1, an
    // aggressive one 2
    DispatchEvent( NGameDefs::EGE_ENEMY_KILLED, (sprite.getCurrentFrame() == 0) ? 1 : 2 );

    // Killed while attacking a building: the save heals the player and scores
    if( (data !is null) && data.shaking && (data.building !is null) )
        DispatchEvent( NGameDefs::EGE_BUILDING_SAVED );

    // The AI goes, and a building caught mid-attack is put back
    RemoveAIHead( sprite );

    if( data !is null )
    {
        if( data.shaking && (data.building !is null) )
        {
            data.building.getObject().setPos( data.buildingBaseX, data.buildingBaseY );
            data.shaking = false;
        }

        @data.building = null;
    }

    CNode @shipNode = sprite.getNode();
    const float dest = -(Settings.getDeviceSizeHalf().h + shipNode.getRadius());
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

    RemoveWreckData( sprite );
    StrategyMgr.getStrategy( "_enemy_" ).destroy( shipNode );
}
