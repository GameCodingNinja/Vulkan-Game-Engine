
//
//  FILE:  igamestate.as
//  DESC:  Game state interface class
//

class iGameState
{
    // Flag to indicate the state is done
    protected bool mChangeState = false;

    //
    //  DESC: Load and set up the state
    //
    void init()
    {
    }

    //
    //  DESC: Free what the state loaded
    //
    void destroy()
    {
    }

    //
    //  DESC: Handle an event
    //
    void handleEvent( const CEvent &in event )
    {
    }

    //
    //  DESC: Update the state's objects
    //
    void update()
    {
    }

    //
    //  DESC: Transform the state's objects
    //
    void transform()
    {
    }

    //
    //  DESC: Draw the frame's strategies, then its menus
    //
    void render()
    {
        StrategyMgr.render();
        MenuMgr.render();
    }

    //
    //  DESC: Is the state done
    //
    bool doStateChange()
    {
        return mChangeState;
    }

    //
    //  DESC: Make the state that follows this one
    //
    iGameState @ getNextState()
    {
        return null;
    }
};
