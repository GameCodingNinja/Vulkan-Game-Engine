
//
//  FILE:  runstate.as
//  DESC:  CRunState class. Runs the game for the rest of the session.
//

final class CRunState : iGameState
{
    //
    //  DESC: Activate the strategies and open the pause menu
    //
    void init() override
    {
        StrategyMgr.activateStrategyLst( {"_run_"} );

        // One update moves the new nodes into the active lists, so they show
        // behind the pause menu while the strategy updates are paused
        StrategyMgr.update();

        // Start paused behind the pause menu. The gameplay starts when it closes.
        MenuMgr.activateTree( "pause_tree" );
        MenuMgr.transitionMenu( "pause_tree" );
        MenuMgr.allow();

        // Fade in from the startup screen's black
        Spawn( "State_FadeIn" );
    }

    //
    //  DESC: The window lost the focus: pause the game behind the pause
    //        menu. The C++ host already passed the event to the menus.
    //
    void handleEvent( const CEvent &in event ) override
    {
        if( (event.type == EVENT_WINDOW_FOCUS_LOST) && !MenuMgr.isActive() )
            MenuMgr.transitionMenu( "pause_tree" );
    }

    //
    //  DESC: Update the menus, and the gameplay while no menu is up
    //
    void update() override
    {
        MenuMgr.update();

        if( !MenuMgr.isActive() )
            StrategyMgr.update();
    }

    //
    //  DESC: Transform the strategies, then the menus
    //
    void transform() override
    {
        StrategyMgr.transform();
        MenuMgr.transform();
    }
};

//
//  DESC: Load the run state assets. Called from the startup state's
//        load thread after the list tables and the scripts are loaded.
//  NOTE: The strategies load here but only the main thread activates them.
//
void LoadRunAssets()
{
    // Load all of the meshes and materials in these groups
    ObjectDataMgr.loadGroupLst( {"(run)", "(menu)"} );
    LightMgr.loadGroup( "(default)" );

    // Create the _run_ strategies and their nodes
    StrategyLoader.loadGroup( "-run-" );
}
