
//
//  FILE:  runscripts.as
//  DESC:  Level sprite scripts: the explosion animation and the
//         placeholder enemy until the real enemies are ported
//

//
//  DESC: Play the frames of a sprite animation. A timer and a counter,
//        not a coroutine per frame, as in the JavaScript engine, so
//        starting one allocates nothing.
//
class PlayAnim
{
    CSprite @mSprite;
    int mFrameCount = 0;
    float mTime = 0;
    float mFps = 0;
    int mCounter = 0;
    bool mLoop = false;

    //
    //  DESC: Start the animation on a sprite
    //  PARAM: float fps - frames per second
    //         bool loop - start over at the end
    //         CSprite @sprite - the animated sprite
    //
    void init( float fps, bool loop, CSprite @sprite )
    {
        @mSprite = sprite;
        mFrameCount = int(sprite.getFrameCount());
        mFps = fps;
        mTime = 1000.0 / fps;
        mLoop = loop;
        mCounter = 0;
    }

    //
    //  DESC: Play the next frame when its time is up
    //  RET: bool - true when a non-looping animation is done
    //
    bool execute()
    {
        if( mCounter >= mFrameCount )
            return true;

        mTime -= HighResTimer.getElapsedTime();

        if( mTime < 0 )
        {
            mTime = 1000.0 / mFps;
            mCounter++;

            if( mCounter < mFrameCount )
            {
                mSprite.setFrame( uint(mCounter) );
            }
            else if( mLoop )
            {
                mCounter = 0;
                mSprite.setFrame( 0 );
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
    else if( shipId == NGameDefs::HEALTH_CHARACTER )
    {
        // Center the explosion on the character, keeping the hit's Y
        xPos = shipPos.x;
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
    // enemy's for every enemy. The health character's node is freed on the
    // hit, so its explosion stays where the hit was.
    CStrategy @ownerStrategy = StrategyMgr.getStrategy(
        (shipId == NGameDefs::PLAYER_SHIP_ID) ? "_player_ship_" : "_enemy_" );
    bool followShip = (shipId != NGameDefs::HEALTH_CHARACTER);

    while( true )
    {
        if( followShip )
        {
            // Look the ship up each frame so a freed ship can't leave a
            // stale handle (the health character is freed on its hit)
            CSprite @pShip = FindActiveSpriteByUniqueId( ownerStrategy, shipUniqueId );

            if( pShip !is null )
                sprite.setPos( pShip.getPos().x - dif.x, pShip.getPos().y - dif.y );
            else
                followShip = false;
        }

        if( anim.execute() )
            break;

        Suspend();
    }

    ownerStrategy.destroy( sprite.getNode() );
}

//
//  DESC: The placeholder enemy checks for a collision with the player ship
//        each frame. Its object data has collisionSignal set, so the hit
//        calls the game's collision signal callback.
//
void PlaceholderEnemy_CheckForCollideWithPlayer( CSprite &sprite )
{
    while( true )
    {
        CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
        if( playerStrategy !is null )
            sprite.checkForCollision( playerStrategy, true );

        Suspend();
    }
}

//
//  DESC: A building was destroyed: fall off the bottom of the screen, then
//        free its node
//  PARAM: CSprite &sprite - the building sprite
//
void Building_Die( CSprite &sprite )
{
    // Out of the AI's list at once, so no enemy or health character picks
    // it while it falls (the JavaScript game's destroyed flag)
    RemoveBuildingData( sprite.getNode() );
    ++gBuildingsFallingCount;

    float rotDir = (RandomArbitrary( 0, 2 ) < 1 ) ? -0.005 : 0.005;

    while( (sprite.getPos().y + sprite.getNode().getRadius()) > -Settings.getDeviceSizeHalf().h )
    {
        sprite.incPos( 0, -(0.05 * HighResTimer.getElapsedTime()) );
        sprite.incRot( 0, 0, rotDir * HighResTimer.getElapsedTime() );
        Suspend();
    }

    StrategyMgr.getStrategy( "_buildings_" ).destroy( sprite.getNode() );
    --gBuildingsFallingCount;

    // Standing + still falling buildings left tells the state when every
    // building has finished falling
    DispatchEvent( NGameDefs::EGE_BUILDING_DESTROYED,
        int(gAIData.buildings.length()) + gBuildingsFallingCount );
}
