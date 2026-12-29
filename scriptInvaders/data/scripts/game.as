
//
//  FILE:  game.as
//  DESC:  CGame class. Runs the game states.
//

class CGame
{
    // The current state
    iGameState @mGameState;

    // Game running flag
    bool mGameRunning = true;

    // Restart the frame timing on the next frame: the first frame and the
    // first one after a state change follow an asset load, which would
    // otherwise count as one long frame
    bool mRestartTimer = true;

    //
    //  DESC: Create the startup state
    //
    void init()
    {
        @mGameState = CStartUpState();
        mGameState.init();
    }

    //
    //  DESC: Free the state. The C++ host frees the managers after
    //        main() returns.
    //
    void destroy()
    {
        mGameState.destroy();
        @mGameState = null;
    }

    //
    //  DESC: Handle the state change
    //  RET: bool - true when a state changed and this frame should end
    //
    bool doStateChange()
    {
        if( mGameState.doStateChange() )
        {
            iGameState @nextState = mGameState.getNextState();

            mGameState.destroy();

            @mGameState = nextState;
            mGameState.init();
            mRestartTimer = true;

            return true;
        }

        return false;
    }

    //
    //  DESC: Handle the frame's events
    //
    void handleEvents()
    {
        PollEvents();

        CEvent event;
        while( ActionMgr.pollEvent( event ) )
        {
            if( event.type == EVENT_QUIT )
            {
                mGameRunning = false;

                // Hide the window to give the impression of a quick exit
                Device.showWindow( false );
            }
            // Events after a quit could start work during the shutdown
            else if( mGameRunning )
            {
                mGameState.handleEvent( event );
            }
        }
    }

    //
    //  DESC: Run one frame
    //  RET: bool - false when the game is done
    //
    bool gameLoop()
    {
        // A state change ends the frame so the next one starts the new state
        if( doStateChange() )
            return mGameRunning;

        handleEvents();

        // Get our elapsed time (after a load, one frame's worth)
        if( mRestartTimer )
        {
            HighResTimer.restart();
            mRestartTimer = false;
        }

        HighResTimer.calcElapsedTime();

        if( mGameRunning )
        {
            mGameState.update();
            mGameState.transform();

            Device.beginFrame();
            mGameState.render();
            Device.endFrame();

            StatCounter.incCycle();
        }

        return mGameRunning;
    }
};
