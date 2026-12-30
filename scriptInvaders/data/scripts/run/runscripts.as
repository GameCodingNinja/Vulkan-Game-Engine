
//
//  FILE:  runscripts.as
//  DESC:  Level sprite scripts: the animation timer, explosions, and
//         falling buildings
//

//
//  DESC: Play the frames of a sprite animation. A timer and a counter,
//        not a coroutine per frame, as in the JavaScript engine, so
//        starting one allocates nothing.
//
class PlayAnim
{
    CSprite @sprite = null;
    int frameCount = 0;
    float time = 0;
    float fps = 0;
    int counter = 0;
    bool loop = false;

    //
    //  DESC: Construct the timer, optionally for a sprite (JS constructor)
    //
    PlayAnim( CSprite @inSprite = null )
    {
        if( inSprite !is null )
            @sprite = inSprite;
    }

    //
    //  DESC: Start the animation on a sprite
    //  PARAM: float inFps - frames per second
    //         bool inLoop - start over at the end (default false)
    //         CSprite @inSprite - the animated sprite (null keeps the old one)
    //
    void init( float inFps, bool inLoop = false, CSprite @inSprite = null )
    {
        if( inSprite !is null )
            @sprite = inSprite;

        frameCount = int(sprite.getFrameCount());
        fps = inFps;
        time = 1000.0 / fps;
        loop = inLoop;
        counter = 0;
    }

    //
    //  DESC: Play the next frame when its time is up
    //  RET: bool - true when a non-looping animation is done
    //
    bool execute()
    {
        if( counter >= frameCount )
            return true;

        time -= HighResTimer.getElapsedTime();

        if( time < 0 )
        {
            time = 1000.0 / fps;
            counter++;

            if( counter < frameCount )
            {
                sprite.setFrame( uint(counter) );
            }
            else if( loop )
            {
                counter = 0;
                sprite.setFrame( 0 );
            }
            else
                return true;
        }

        return false;
    }
}

//
//  DESC: Find a strategy's active head sprite by its node unique id
//  PARAM: CStrategy @strategy - the strategy to search
//         uint uniqueId - the node's unique id
//  RET: the sprite, or null when its node is gone
//
CSprite @FindActiveSpriteByUniqueId( CStrategy @strategy, uint uniqueId )
{
    CSprite @pResult = null;

    if( strategy !is null )
    {
        for( uint i = 0; i < strategy.getActiveCount(); ++i )
        {
            CNode @node = strategy.getActiveNode( i );
            if( (node !is null) && (node.getUniqueId() == uniqueId) )
            {
                @pResult = node.getSprite();
                break;
            }
        }
    }

    return pResult;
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
    const uint shipUniqueId = shipSprite.getNode().getUniqueId();

    if( shipId == NGameDefs::PLAYER_SHIP_ID )
    {
        if( (projectileId == NGameDefs::WRECK00_SHIP_ID) ||
            (projectileId == NGameDefs::PEST00_SHIP_ID) )
        {
            xPos += (shipPos.x - projectileSprite.getPos().x) * 0.3;
            yPos += (shipPos.y - projectileSprite.getPos().y) * 0.6;
        }
        else if( (projectileId == NGameDefs::MINI_BOSS_00_SHIP_ID) ||
                 (projectileId == NGameDefs::MINI_BOSS_01_SHIP_ID) ||
                 (projectileId == NGameDefs::BOSS00_SHIP_ID) )
        {
            // Center the explosion on the ship, then shift it a little toward
            // the enemy, the side of the collision (X and Y separately)
            const float dx = WrapDelta( projectileSprite.getPos().x - shipPos.x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

            xPos = shipPos.x + ((dx < 0) ? -NGameDefs::RAM_EXPLODE_SHIFT_X : NGameDefs::RAM_EXPLODE_SHIFT_X);
            yPos = shipPos.y + ((projectileSprite.getPos().y < shipPos.y) ? -NGameDefs::RAM_EXPLODE_SHIFT_Y : NGameDefs::RAM_EXPLODE_SHIFT_Y);
        }
    }
    else if( (projectileId == NGameDefs::PLAYER_SHOT_ID) &&
             ((shipId == NGameDefs::WRECK00_SHIP_ID) ||
              (shipId == NGameDefs::PEST00_SHIP_ID)) )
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
    dif.x = WrapDelta( dif.x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

    // The explosion lives in the player's strategy for a player hit and the
    // enemy's for every enemy.
    CStrategy @ownerStrategy = StrategyMgr.getStrategy(
        (shipId == NGameDefs::PLAYER_SHIP_ID) ? "_player_ship_" : "_enemy_" );

    // PORT: forceUpdate runs this setup immediately, as the JavaScript
    // constructor/recycle does; the first animation step runs on the
    // explosion's next update.
    Suspend();

    while( true )
    {
        // PORT: JS keeps the ship sprite reference; the engine looks the ship
        // node up each frame by unique id so a freed ship can't leave a stale
        // handle. It stays at its last position if it's gone.
        CSprite @pShip = FindActiveSpriteByUniqueId( ownerStrategy, shipUniqueId );

        if( pShip !is null )
            sprite.setPos( pShip.getPos().x - dif.x, pShip.getPos().y - dif.y );

        if( anim.execute() )
            break;

        Suspend();
    }

    // PORT: JS recycles the node into the strategy pool; the engine destroys it.
    ownerStrategy.destroy( sprite.getNode() );
}

//
//  DESC: A building was destroyed: fall off the bottom of the screen, then
//        free its node
//  PARAM: CSprite &sprite - the building sprite
//
void Building_Die( CSprite &sprite )
{
    // The destroyed flag and fall spin direction were set when the die
    // script was prepared, as the JavaScript Building_Die constructor does
    const float rotDir = Building_GetRotDir( sprite.getNode() );

    while( (sprite.getPos().y + sprite.getNode().getRadius()) > -Settings.getDeviceSizeHalf().h )
    {
        sprite.incPos( 0, -(0.05 * HighResTimer.getElapsedTime()) );
        sprite.incRot( 0, 0, rotDir * HighResTimer.getElapsedTime() );
        Suspend();
    }

    // Done with this sprite: queue its node for deletion, as JS recycles it
    Building_MarkToBeDeleted( sprite.getNode() );
    StrategyMgr.getStrategy( "_buildings_" ).destroy( sprite.getNode() );

    // Send a message to keep track of buildings being destroyed (the state
    // checks them all, like the JavaScript game)
    DispatchEvent( NGameDefs::EGE_BUILDING_DESTROYED );

    // Its node is gone from the buildings list after this frame
    removeBuildingData( sprite.getNode() );
}
