
//
//  FILE:  runstate.as
//  DESC:  CRunState class. Runs the game for the rest of the session.
//

//  NOTE: A black screen until the run state is ported.
final class CRunState : iGameState
{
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
