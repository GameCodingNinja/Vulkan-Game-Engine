
//
//  FILE:  levelscripts.as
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
//  DESC: An explosion on a hit. Follows the ship it hit, offset where the
//        hit was detected, then frees its node when the animation ends.
//  PARAM: CSprite &sprite - the explosion sprite
//         CSprite &projectileSprite - what hit the ship
//         CSprite &shipSprite - the ship that was hit
//
void Explode_animation( CSprite &sprite, CSprite &projectileSprite, CSprite &shipSprite )
{
    PlayAnim anim;
    anim.init( 24, false, sprite );

    // The ship's position at its last transform, where its collision shape
    // was when the hit was detected
    const CPoint shipPos = shipSprite.getTransPos();

    float xPos = projectileSprite.getPos().x;
    float yPos = projectileSprite.getPos().y;

    if( shipSprite.getNode().getId() == NGameDefs::PLAYER_SHIP_ID )
    {
        if( projectileSprite.getNode().getId() == NGameDefs::WRECK00_SHIP_ID )
        {
            xPos += (shipPos.x - projectileSprite.getPos().x) * 0.3;
            yPos += (shipPos.y - projectileSprite.getPos().y) * 0.6;
        }
    }
    else if( (projectileSprite.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
             (shipSprite.getNode().getId() == NGameDefs::WRECK00_SHIP_ID) )
    {
        xPos = shipPos.x;

        // Offset a bit relative to where the projectile hit
        if( projectileSprite.getRot().y > 1.0 )
            xPos += 10;
        else
            xPos -= 10;
    }

    sprite.setPos( xPos, yPos );
    sprite.transform();

    // Its offset from the ship, measured where the hit was detected, so it
    // stays on that spot as the ship moves. Wrapped, because the ship's pos
    // and transPos are a map span apart on the frame it wraps.
    CPoint dif( shipPos.x - sprite.getPos().x, shipPos.y - sprite.getPos().y );
    dif.x = WrapDelta( dif.x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

    while( !anim.execute() )
    {
        sprite.setPos( shipSprite.getPos().x - dif.x, shipSprite.getPos().y - dif.y );
        Suspend();
    }

    StrategyMgr.getStrategy( "_player_ship_" ).destroy( sprite.getNode() );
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
    float rotDir = (RandomArbitrary( 0, 2 ) < 1 ) ? -0.005 : 0.005;

    while( (sprite.getPos().y + sprite.getNode().getRadius()) > -Settings.getDeviceSizeHalf().h )
    {
        sprite.incPos( 0, -(0.05 * HighResTimer.getElapsedTime()) );
        sprite.incRot( 0, 0, rotDir * HighResTimer.getElapsedTime() );
        Suspend();
    }

    StrategyMgr.getStrategy( "_buildings_" ).destroy( sprite.getNode() );
    DispatchEvent( NGameDefs::EGE_BUILDING_DESTROYED );
}
