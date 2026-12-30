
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

    float distTraveled = 0;

    sprite.transform();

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

        // Done with the shot
        shotStrategy.destroy( sprite.getNode() );
        break;
    }
}

//
//  DESC: The wreck00 shot hit the player. Hide it and let its shoot script
//        free it when it leaves the view: the hit's explosion (and the
//        ship's hit script) still read it this frame, and the JavaScript
//        engine's recycled sprites stay valid for them.
//  NOTE: PORT: JS's hit recycle removes the shot node at once; the engine
//        has no node pool, so the shot stays hidden until its shoot script
//        destroys it out of view or at its lifetime end.
//
void Wreck00Shot_Hit( CSprite &sprite )
{
    sprite.setVisible( false );
}

//
//  DESC: The wreck00 was hit by a shot: show the explosion and hide the shot.
//        Hit counting, death and scoring are handled by the run state's
//        collision callback, as in the JavaScript game.
//  PARAM: CSprite &sprite - the wreck00
//         CSprite &projectileSprite - what hit it
//
void Wreck00Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    if( projectileSprite.getNode().getId() != NGameDefs::PLAYER_SHIP_ID )
    {
        CNode @explodeNode = enemyStrategy.create( "explode" );
        if( explodeNode !is null )
            explodeNode.getSprite().prepare( "explode", projectileSprite, sprite );
    }

    // Hide the player shot; its script frees it when it leaves the view
    if( projectileSprite.getNode().getId() == NGameDefs::PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );
}

//
//  DESC: Is this wreck00 currently attacking (shaking) a building?
//  PARAM: int nodeId - the wreck00 node's unique id
//
bool Wreck00_IsShaking( int nodeId )
{
    CWreck00Data @data = WreckDataById( uint( nodeId ) );
    return (data !is null) && data.shakingBuilding && (data.targetBuilding !is null);
}

//
//  DESC: Count a hit on this wreck00 (its hitCount lives in its data, like
//        the JavaScript sprite field). Returns true when an aggressive
//        wreck00's hit count reaches the kill count.
//  PARAM: int nodeId - the wreck00 node's unique id
//
bool Wreck00_ApplyHit( int nodeId )
{
    const uint id = uint( nodeId );
    CSprite @sprite = FindActiveSpriteByUniqueId( StrategyMgr.getStrategy( "_enemy_" ), id );
    CWreck00Data @data = WreckDataById( id );

    if( (data is null) && (sprite !is null) )
        @data = WreckData( sprite, true );

    if( data is null )
        return false;

    data.hitCount++;
    return data.hitCount == NGameDefs::WRECK00_SHIP_HIT_COUNT;
}

//
//  DESC: Can this wreck00 ram the player now? Updates its ramTime when it
//        can, like the JavaScript collision callback.
//
bool Wreck00_TryRam( int nodeId )
{
    const uint id = uint( nodeId );
    CSprite @sprite = FindActiveSpriteByUniqueId( StrategyMgr.getStrategy( "_enemy_" ), id );
    CWreck00Data @data = WreckDataById( id );

    if( (data is null) && (sprite !is null) )
        @data = WreckData( sprite, true );

    if( data is null )
        return true;

    const double now = HighResTimer.getTime();
    if( (now - data.ramTime) > NGameDefs::WRECK00_RAM_COOLDOWN )
    {
        data.ramTime = now;
        return true;
    }

    return false;
}

//
//  DESC: The die script was prepared on this wreck00: remove its AI, put
//        back a building caught mid-attack, and release its building lock
//        now, as the JavaScript Wreck00Ship_Die constructor/recycle does.
//
bool Wreck00_PrepareDie( int nodeId )
{
    const uint id = uint( nodeId );
    CSprite @sprite = FindActiveSpriteByUniqueId( StrategyMgr.getStrategy( "_enemy_" ), id );

    if( sprite !is null )
        RemoveAIHead( sprite );

    CWreck00Data @data = WreckDataById( id );
    if( data !is null )
    {
        // Restore a building that was caught mid-attack (shaking)
        if( data.shakingBuilding )
        {
            if( data.targetBuilding !is null )
                data.targetBuilding.getObject().setPos( data.buildingBaseX, data.buildingBaseY );

            data.shakingBuilding = false;
        }

        // Release its lock on the building, so the building is free while it falls
        @data.targetBuilding = null;
    }

    return true;
}

//
//  DESC: The wreck00 was shot down: fall off screen, then free its node.
//        Its AI removal, building restore, and lock release run in
//        Wreck00_PrepareDie() when the die script is prepared.
//  PARAM: CSprite &sprite - the wreck00
//         CSprite &projectileSprite - what killed it
//
void Wreck00Ship_Die( CSprite &sprite, CSprite &projectileSprite )
{
    CNode @shipNode = sprite.getNode();
    const float dest = -(Settings.getDeviceSizeHalf().h + shipNode.getRadius());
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

    RemoveWreckData( sprite );
    StrategyMgr.getStrategy( "_enemy_" ).destroy( shipNode );
}
