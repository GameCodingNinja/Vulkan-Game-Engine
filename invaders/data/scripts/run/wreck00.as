//
//  FILE:  wreck00.as
//  DESC:  The wreck00 enemy and its shot's sprite scripts. Ported from the
//         JavaScript game's wreck00scripts.js.
//

const float WRECK00_SHOT_SPEED = 0.25;
const float WRECK00_SHOT_ROT_SPEED = 0.5;

//
//  DESC: Run the wreck00 AI tree
//  PARAM: CSprite &sprite - the wreck00 ship
//
void AI_Wreck00( CSprite &sprite )
{
    RunAIScript( sprite, "AI_Wreck00" );
}

//
//  DESC: Script for a wreck00 projectile: home in on the player ship and
//        fly until it leaves the view or hits something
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

    const float wrapSpan = GAMEPLAY_LOOPING_WRAP_DIST * 2;
    const float deltaX = WrapDelta( playerShipSprite.getPos().x - enemySprite.getPos().x, wrapSpan );
    const float deltaY = playerShipSprite.getPos().y - enemySprite.getPos().y;
    const float length = sqrt( (deltaX * deltaX) + (deltaY * deltaY) );

    const float moveX = deltaX / length;
    const float moveY = deltaY / length;

    float projectileRotSpeed = -WRECK00_SHOT_ROT_SPEED;
    if( moveX < 0.0 )
        projectileRotSpeed = WRECK00_SHOT_ROT_SPEED;

    sprite.transform();

    float distTraveled = 0;

    while( true )
    {
        if( camera.inViewY( sprite.getTransPos(), sprite.getNode().getRadius() ) )
        {
            const float moveInc = HighResTimer.getElapsedTime() * WRECK00_SHOT_SPEED;
            sprite.incPos( moveX * moveInc, moveY * moveInc );
            sprite.incRot( 0, 0, projectileRotSpeed * HighResTimer.getElapsedTime() );

            // Wrap the projectile position at the map boundary
            if( sprite.getPos().x < -GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( wrapSpan );
            else if( sprite.getPos().x > GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( -wrapSpan );

            // The shield is a child of the player ship; check the children
            // while it's up, the ship alone otherwise
            bool checkChildren = false;
            CNode @shieldNode = playerStrategy.getNode( "player_ship" ).findChild( "player_shield" );
            if( shieldNode !is null )
                checkChildren = shieldNode.getSprite().isVisible();

            sprite.checkForCollision( playerStrategy, checkChildren );

            distTraveled += moveInc;
            if( distTraveled < Settings.getDeviceSize().w )
            {
                Suspend();
                continue;
            }
        }

        // We are done with this sprite, take it off the run
        shotStrategy.destroy( sprite.getNode() );
        break;
    }
}

//
//  DESC: Script for a wreck00 shot hitting the player: hide it and let
//        its shoot script free it when it leaves the view
//  PARAM: CSprite &sprite - the shot sprite
//
void Wreck00Shot_Hit( CSprite &sprite )
{
    sprite.setVisible( false );
}

//
//  DESC: Script for a wreck00 getting hit: show the explosion and hide the
//        player's shot
//  PARAM: CSprite &sprite - the wreck00 ship
//         CSprite &projectileSprite - what hit it
//
void Wreck00Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    // Create an explode graphic node and translate it to the projectile
    if( projectileSprite.getNode().getId() != PLAYER_SHIP_ID )
    {
        CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
        CNode @explodeNode = enemyStrategy.create( "explode" );
        if( explodeNode !is null )
            explodeNode.getSprite().prepare( "explode", projectileSprite, sprite );
    }

    // Hide the projectile and allow it to be recycled from the script moving it
    if( projectileSprite.getNode().getId() == PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );
}

//
//  DESC: Is this wreck00 currently attacking (shaking) a building?
//  PARAM: int nodeId - the wreck00 node's unique id
//  RET: bool - true when its AI is in the building attack
//
bool Wreck00_IsShaking( int nodeId )
{
    const uint id = uint(nodeId);

    for( uint i = 0; i < gWreckIds.length(); ++i )
    {
        if( gWreckIds[i] == id )
        {
            return gWreckData[i].shakingBuilding && (gWreckData[i].targetBuilding !is null);
        }
    }

    return false;
}

//
//  DESC: Script for a wreck00 ship dying: restore a building caught
//        mid-attack, let go of the lock, fall off screen, then free the node
//  PARAM: CSprite &sprite - the wreck00 ship
//         CSprite &projectileSprite - what killed it
//
void Wreck00Ship_Die( CSprite &sprite, CSprite &projectileSprite )
{
    CWreck00Data @data = WreckData( sprite );

    // Remove the AI since the enemy is to die
    RemoveAIHead( sprite );

    if( data !is null )
    {
        // Restore a building that was caught mid-attack (shaking)
        if( data.shakingBuilding && (data.targetBuilding !is null) )
        {
            data.targetBuilding.getObject().setPos( data.buildingBaseX, data.buildingBaseY );
            data.shakingBuilding = false;
        }

        // Release its lock on the building while the enemy falls
        @data.targetBuilding = null;
    }

    CNode @shipNode = sprite.getNode();
    const float dest = -(Settings.getDeviceSizeHalf().h + shipNode.getRadius());
    const float offsetY = abs( sprite.getPos().y - dest );

    CEasing easingY;
    easingY.init( sprite.getPos().y, dest, offsetY / 250, NEasing::inSine, 0, 0, true );

    // The sprite's distance from the projectile (sprite.pos - projectile.pos)
    const float distY = sprite.getPos().y - projectileSprite.getPos().y;

    float rotate = abs( distY * 0.004 );
    float rotateVelocity = 0.00004;

    // Rotate the enemy as it falls based on where it was hit. A positive y
    // vs a negative y and the side it is hit from determines the spin.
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
