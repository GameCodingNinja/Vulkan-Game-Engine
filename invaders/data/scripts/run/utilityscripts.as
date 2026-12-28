//
//  FILE:  utilityscripts.as
//  DESC:  Run-group utility scripts ported from the JavaScript game's
//         utilityscripts.js: PlayAnim.
//

//
//  DESC: Play the frames of a sprite animation. A timer and a counter,
//        not a coroutine per frame, as in the JavaScript engine, so
//        starting one allocates nothing.
//
class PlayAnim
{
    CSprite @mSprite;
    uint mFrameCount = 0;
    float mTime = 0;
    float mFps = 0;
    uint mCounter = 0;
    bool mLoop = false;

    //
    //  DESC: Init the animation for use
    //  PARAM: float fps - frames per second
    //         bool loop - start over at the end
    //         CSprite @sprite - the animated sprite
    //
    void init( float fps, bool loop, CSprite @sprite )
    {
        @mSprite = sprite;
        mFrameCount = mSprite.getFrameCount();
        mFps = fps;
        mTime = 1000.0 / mFps;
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
            ++mCounter;

            if( mCounter < mFrameCount )
            {
                mSprite.setFrame( mCounter );
            }
            else if( mLoop )
            {
                mCounter = 0;
                mSprite.setFrame( 0 );
            }
            else
            {
                return true;
            }
        }

        return false;
    }
}
