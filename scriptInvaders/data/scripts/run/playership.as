
//
//  FILE:  playership.as
//  DESC:  The player ship's sprite scripts: its shots, being hit, and dying
//

//
//  DESC: Animate the player ship's fire tail, looping at 24 fps while
//        the tail is visible.
//  PARAM: CSprite &sprite - the fire tail sprite
//  NOTE: PORT: JS stores a `pause` flag initialized true in recycle and
//        toggled by run state together with the sprite's visibility. The
//        engine has no script instance fields here, so visibility is the
//        equivalent state and gates the animation directly.
//
void PlayerShip_FireTailAnim( CSprite &sprite )
{
    PlayAnim anim;
    anim.init( 24, true, sprite );

    while( true )
    {
        if( sprite.isVisible() )
            anim.execute();

        Suspend();
    }
}

// The shot's collision is checked along its move in steps of at most this
const float PLAYER_SHOT_SWEEP_STEP = 10;

// Within this of the wrap point the shot also checks across it
const float PLAYER_SHOT_WRAP_CHECK = 500;

//
//  DESC: Move a player shot, checking its collision along the way and
//        across the wrap point. Frees its node when it leaves the view.
//  PARAM: CSprite &sprite - the shot sprite
//         float shipVelocity - the ship's X velocity when it fired
//
void PlayerShip_ShootLazer( CSprite &sprite, float shipVelocity )
{
    const float PROJECTILE_SPEED = 1.5;

    CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    CNode @shipNode = playerStrategy.getNode( "player_ship" );
    CSprite @shipSprite = shipNode.getSprite();
    CNode @shipObjectNode = shipNode.findChild( "playerShip_object" );
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
    CCamera @camera = playerStrategy.getCamera();

    // Is the ship facing left (its object is turned)?
    const bool facingLeft = (shipObjectNode !is null) && (shipObjectNode.getObject().getRot().y > 1);

    // The shot starts at the ship's gun offset, mirrored when facing left
    float offsetX = sprite.getPos().x;
    const float offsetY = sprite.getPos().y;
    float speed = PROJECTILE_SPEED;
    if( facingLeft )
    {
        offsetX = -offsetX;
        speed = -speed;
    }

    // The shot faces the way the ship's body does (already in radians)
    if( shipObjectNode !is null )
        sprite.setRot( shipObjectNode.getObject().getRot(), false );

    sprite.setPos( shipSprite.getPos() );
    sprite.incPos( offsetX, offsetY );

    // Transform once up front so the camera check has the shot's transPos
    sprite.transform();

    while( true )
    {
        if( camera.inViewX( sprite.getTransPos(), sprite.getNode().getRadius() ) )
        {
            const float moveX = (speed * HighResTimer.getElapsedTime()) +
                (shipVelocity * HighResTimer.getTimeScale());

            sprite.incPos( moveX );
            sprite.sweepForCollision( enemyStrategy, moveX, 0, PLAYER_SHOT_SWEEP_STEP );

            // Near the wrap point, also check the enemies across it
            if( sprite.getPos().x < -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST - PLAYER_SHOT_WRAP_CHECK) )
            {
                sprite.offsetCollision( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                sprite.sweepForCollision( enemyStrategy, moveX, 0, PLAYER_SHOT_SWEEP_STEP );
            }
            else if( sprite.getPos().x > (NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST - PLAYER_SHOT_WRAP_CHECK) )
            {
                sprite.offsetCollision( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );
                sprite.sweepForCollision( enemyStrategy, moveX, 0, PLAYER_SHOT_SWEEP_STEP );
            }

            Suspend();
        }
        else
        {
            // Done: no more collision, and the node goes
            // PORT: JS recycles the shot node; the engine destroys it.
            sprite.setCollisionEnable( false );
            playerStrategy.destroy( sprite.getNode() );
            break;
        }
    }
}

//
//  DESC: The player ship died: fall off the screen, then show the game over menu
//  PARAM: CSprite &sprite - the ship sprite
//
void PlayerShip_Die( CSprite &sprite )
{
    CNode @shipNode = sprite.getNode();
    CNode @shipObjectNode = shipNode.findChild( "playerShip_object" );

    // Is the ship facing left (its object is turned)?
    const bool facingLeft = (shipObjectNode !is null) && (shipObjectNode.getObject().getRot().y > 1);

    // Fall to below the screen's bottom edge
    const float dest = -(Settings.getDeviceSizeHalf().h + shipNode.getRadius());
    const float offsetY = abs(sprite.getPos().y - dest);

    CEasing easingY;
    easingY.init( sprite.getPos().y, dest, offsetY / 250, NEasing::inSine );

    float rotateVelocity = facingLeft ? 0.00005 : -0.00005;
    float rotate = facingLeft ? 0.05 : -0.05;

    while( true )
    {
        easingY.execute();
        sprite.setPos( sprite.getPos().x, easingY.getValue() );
        sprite.incRot( 0, 0, rotate * HighResTimer.getElapsedTime() );
        rotate += rotateVelocity * HighResTimer.getElapsedTime();

        if( easingY.isFinished() )
        {
            SoundMgr.play( "(run)", "player_explode" );
            DispatchEvent( NStateDefs::ESE_SHOW_GAME_OVER_MENU );
            break;
        }

        Suspend();
    }
}

//
//  DESC: The player ship was hit: show an explosion where the projectile hit
//  PARAM: CSprite &sprite - the ship sprite
//         CSprite &projectileSprite - what hit it
//
void PlayerShip_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );

    CNode @explodeNode = playerStrategy.create( "explode" );
    if( explodeNode !is null )
        explodeNode.getSprite().prepare( "explode", projectileSprite, sprite );
}
