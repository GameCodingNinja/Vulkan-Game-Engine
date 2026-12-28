//
//  FILE:  runscripts.as
//  DESC:  Run helper scripts: explosions, building fall and the enemy
//         collision check. Ported from the JavaScript game's runscripts.js.
//

// Buildings that have started falling, by node unique id. A node's unique
// id isn't reused, so entries from an old run never match a new building.
array<uint> gDestroyedBuildingIds;

//
//  DESC: Is the building already destroyed (falling)? Used by the enemy AI
//        so it won't pick a falling building. Kept keyed by unique id, as
//        the JavaScript game keeps a destroyed member on the sprite.
//  PARAM: CSprite &sprite - the building sprite
//  RET: bool - true when its die script has started
//
bool Building_IsDestroyed( CSprite &sprite )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gDestroyedBuildingIds.length(); ++i )
    {
        if( gDestroyedBuildingIds[i] == id )
            return true;
    }

    return false;
}

//
//  DESC: An explosion on a hit. Follows the ship it hit, offset where the
//        hit was detected, then frees its node when the animation ends.
//  PARAM: CSprite &sprite - the explosion sprite
//         CSprite &projectileSprite - what hit the ship
//         CSprite &shipSprite - the ship that was hit
//         float offsetX - optional shift from the computed position
//         float offsetY
//
void Explode_animation( CSprite &sprite, CSprite &projectileSprite, CSprite &shipSprite,
                        float offsetX = 0, float offsetY = 0 )
{
    PlayAnim anim;
    anim.init( 24, false, sprite );

    // The ship's position at its last transform, where its collision shape
    // was when the hit was detected
    const CPoint shipPos = shipSprite.getTransPos();

    float xPos = projectileSprite.getPos().x;
    float yPos = projectileSprite.getPos().y;

    const int shipId = shipSprite.getNode().getId();
    const int projectileId = projectileSprite.getNode().getId();

    if( shipId == PLAYER_SHIP_ID )
    {
        if( (projectileId == WRECK00_SHIP_ID) || (projectileId == PEST00_SHIP_ID) )
        {
            xPos += (shipPos.x - projectileSprite.getPos().x) * 0.3;
            yPos += (shipPos.y - projectileSprite.getPos().y) * 0.6;
        }
        else if( (projectileId == MINI_BOSS_00_SHIP_ID) ||
                 (projectileId == MINI_BOSS_01_SHIP_ID) ||
                 (projectileId == BOSS00_SHIP_ID) )
        {
            // Center the explosion on the player ship, then shift it a
            // little toward the enemy, the side of the collision
            const float dx = WrapDelta( projectileSprite.getPos().x - shipPos.x, GAMEPLAY_LOOPING_WRAP_DIST * 2 );

            xPos = shipPos.x + ((dx < 0) ? -RAM_EXPLODE_SHIFT_X : RAM_EXPLODE_SHIFT_X);
            yPos = shipPos.y + ((projectileSprite.getPos().y < shipPos.y) ? -RAM_EXPLODE_SHIFT_Y : RAM_EXPLODE_SHIFT_Y);
        }
    }
    else if( (projectileId == PLAYER_SHOT_ID) &&
             ((shipId == WRECK00_SHIP_ID) || (shipId == PEST00_SHIP_ID)) )
    {
        xPos = shipPos.x;

        // Offset a bit relative to where the projectile hit
        if( projectileSprite.getRot().y > 1.0 )
            xPos += 10;
        else
            xPos -= 10;
    }

    xPos += offsetX;
    yPos += offsetY;

    sprite.setPos( xPos, yPos );
    sprite.transform();

    // Its offset from the ship, measured where the hit was detected, so it
    // stays on that spot as the ship moves. Wrapped, because the ship's pos
    // and transPos are a map span apart on the frame it wraps.
    CPoint dif( shipPos.x - sprite.getPos().x, shipPos.y - sprite.getPos().y );
    dif.x = WrapDelta( dif.x, GAMEPLAY_LOOPING_WRAP_DIST * 2 );

    // The explosion lives in the player's strategy for a player hit and the
    // enemy's for every enemy. The health character's node is freed on the
    // hit, so its explosion stays where the hit was.
    CStrategy @ownerStrategy = StrategyMgr.getStrategy(
        (shipId == PLAYER_SHIP_ID) ? "_player_ship_" : "_enemy_" );
    const bool followShip = (shipId != HEALTH_CHARACTER);

    while( true )
    {
        if( followShip )
            sprite.setPos( shipSprite.getPos().x - dif.x, shipSprite.getPos().y - dif.y );

        if( anim.execute() )
            break;

        Suspend();
    }

    ownerStrategy.destroy( sprite.getNode() );
}

//
//  DESC: A building was destroyed: fall off the bottom of the screen, then
//        free its node and report it.
//  PARAM: CSprite &sprite - the building sprite
//
void Building_Die( CSprite &sprite )
{
    // Mark it destroyed at the start of the fall, so no enemy or health
    // character picks it while it falls
    gDestroyedBuildingIds.insertLast( sprite.getNode().getUniqueId() );

    float rotDir = (RandInt( 0, 1 ) == 0) ? -0.005 : 0.005;

    while( (sprite.getPos().y + sprite.getNode().getRadius()) > -Settings.getDeviceSizeHalf().h )
    {
        sprite.incPos( 0, -(0.05 * HighResTimer.getElapsedTime()) );
        sprite.incRot( 0, 0, rotDir * HighResTimer.getElapsedTime() );
        Suspend();
    }

    StrategyMgr.getStrategy( "_buildings_" ).destroy( sprite.getNode() );

    DispatchEvent( EGE_BUILDING_DESTROYED );
}

//
//  DESC: An enemy ship checks for a collision with the player ship each
//        frame. Its object data has collisionSignal set, so the hit calls
//        the game's collision signal callback.
//  PARAM: CSprite &sprite - the enemy (or health character) sprite
//
void EnemyShip_CheckForCollideWithPlayer( CSprite &sprite )
{
    CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );

    // The player strategy's camera is the run camera
    CCamera @camera = playerStrategy.getCamera();

    while( true )
    {
        if( sprite.isCollisionEnabled() )
        {
            // The enemy only needs to be in view to possibly collide with
            // the player
            if( camera.inView( sprite.getTransPos(), sprite.getNode().getRadius() ) )
            {
                // The shield is a child of the player ship; check the
                // children while it's up, the ship alone otherwise
                bool checkChildren = false;

                CNode @shieldNode = playerStrategy.getNode( "player_ship" ).findChild( "player_shield" );
                if( shieldNode !is null )
                    checkChildren = shieldNode.getSprite().isVisible();

                if( sprite.checkForCollision( playerStrategy, checkChildren ) !is null )
                {
                    if( !sprite.isCollisionEnabled() )
                        break;
                }
            }
        }

        Suspend();
    }
}
