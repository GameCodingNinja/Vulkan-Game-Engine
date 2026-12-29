
//
//  FILE:  startupstate.as
//  DESC:  CStartUpState class. Shows the startup screen while the rest
//         of the assets load on a thread.
//

// The number of files LoadStartUpAssets() loads, which fill the loading
// bar, as the JavaScript engine's STARTUP_ASSET_COUNT does. The load logs
// the real count when it's done; update this when it changes.
const int LOAD_FILE_COUNT = 184;

// Minimum time the logo stays visible (ms), and the post-load progress hold
const int MIN_LOAD_TIME = 1500;
const int POST_LOAD_HOLD_TIME = 500;

final class CStartUpState : iGameState
{
    // The loading bar node's control in the _startup_ strategy
    uiControl @mLoadBar;

    // The library's file load count when the load started
    int mLoadCountStart = 0;

    // Is the load thread running?
    bool mLoading = false;

    // Load start time and fade-out timing (ms)
    double mLoadStartTime = 0;
    double mFadeOutReadyTime = 0;
    bool mFadeOutPending = false;
    bool mFadeOutStarted = false;

    //
    //  DESC: Load and show the startup screen, then fade it in
    //
    void init() override
    {
        // Load the startup screen assets
        ObjectDataMgr.loadListTableFromJSON( "data/objects/2d/objectDataList/dataListTable.json" );
        ObjectDataMgr.loadGroup( "(startup)" );

        // The strategy and loader list tables. The load thread only reads them.
        StrategyMgr.loadListTableFromJSON( "data/objects/strategy/strategyListTable.json" );
        StrategyLoader.loadListTableFromJSON( "data/objects/strategy/loaderListTable.json" );

        // The startup screen is the _startup_ strategy: the logo and the loading bar
        StrategyLoader.load( "data/objects/strategy/state/startup.loader" );

        @mLoadBar = StrategyMgr.getStrategy( "_startup_" ).getNode( "loading_bar" ).getControl();
        mLoadBar.setProgressBarMaxValue( LOAD_FILE_COUNT );
        mLoadBar.setProgressBarValue( 0 );

        // No actions until the load thread has the key and mouse bindings
        ActionMgr.enableAction( false );

        // The loading bar counts the files loaded from here on
        mLoadCountStart = GetLoadCount();

        // The startup screen starts faded to black, as the JavaScript
        // preload does before the first frame
        CVisual visual;
        visual.setAdditiveColor( CColor(0,0,0,1) );

        // The load thread starts when the fade in is done
        Spawn( "State_StartUpFadeIn" );
    }

    //
    //  DESC: Free the startup screen. Its sprites go before their data.
    //  NOTE: A quit during the load leaves them to the C++ host, which
    //        waits for the load thread before it frees the managers.
    //
    void destroy() override
    {
        if( !mLoading )
        {
            StrategyMgr.deleteStrategy( "_startup_" );
            ObjectDataMgr.freeGroup( "(startup)" );
        }
    }

    //
    //  DESC: Handle the fade and load events
    //
    void handleEvent( const CEvent &in event ) override
    {
        // Load the rest while the game loop draws the startup screen
        if( event.type == NStateDefs::ESE_FADE_IN_COMPLETE )
        {
            if( event.getCode() == NStateDefs::ESE_FADE_GAME_STATE_CHANGE )
            {
                mLoadStartTime = HighResTimer.getTime();
                mLoading = true;
                SpawnByThread( "LoadStartUpAssets" );
            }
        }
        // Sent from the load thread when its assets are ready. An error on
        // the thread is rethrown by the C++ host instead.
        else if( event.type == NStateDefs::ESE_ASSET_LOAD_COMPLETE )
        {
            mLoading = false;

            // The real file count, for LOAD_FILE_COUNT
            Print( "StartUp State load complete!: " + (GetLoadCount() - mLoadCountStart) + " files" );

            // PORT: Sounds load on the main thread after the load thread,
            // since the C++ host's sound update walks the sound groups every
            // frame. The music group starts the title music through
            // playOnLoad. The 500 ms hold and MIN_LOAD_TIME are measured
            // after these loads finish, as JavaScript's assetLoad() does.
            SoundMgr.loadListTableFromJSON( "data/sound/soundListTable.json" );
            SoundMgr.loadGroup( "(menu)" );
            SoundMgr.loadGroup( "(music)" );
            SoundMgr.loadGroup( "(run)" );

            // The bindings are loaded
            ActionMgr.enableAction( true );

            // Hold the finished loading bar for 500 ms and keep the logo up
            // for at least MIN_LOAD_TIME before fading out
            const double now = HighResTimer.getTime();
            const double holdTime = now + POST_LOAD_HOLD_TIME;
            const double minTime = mLoadStartTime + MIN_LOAD_TIME;
            mFadeOutReadyTime = (holdTime > minTime) ? holdTime : minTime;
            mFadeOutPending = true;
        }
        else if( event.type == NStateDefs::ESE_FADE_OUT_COMPLETE )
        {
            if( event.getCode() == NStateDefs::ESE_FADE_GAME_STATE_CHANGE )
                mChangeState = true;
        }
    }

    //
    //  DESC: Set the loading bar from the files loaded so far and
    //        update the strategies
    //
    void update() override
    {
        const int count = GetLoadCount() - mLoadCountStart;
        if( count != int(mLoadBar.getProgressBarValue()) )
            mLoadBar.setProgressBarValue( count );

        StrategyMgr.update();

        // Start the fade-out once the post-load hold and minimum logo time are done
        if( mFadeOutPending && !mFadeOutStarted && (HighResTimer.getTime() >= mFadeOutReadyTime) )
        {
            mFadeOutStarted = true;
            mFadeOutPending = false;
            Spawn( "State_FadeOut" );
        }
    }

    //
    //  DESC: Transform the strategies
    //
    void transform() override
    {
        StrategyMgr.transform();
    }

    //
    //  DESC: Draw the startup screen's strategies only, as the JavaScript
    //        startup state does
    //
    void render() override
    {
        StrategyMgr.render();
    }

    //
    //  DESC: The run state follows
    //
    iGameState @ getNextState() override
    {
        return CRunState();
    }
};

//
//  DESC: Load the assets. Runs on the load thread.
//  NOTE: Only load what the main thread doesn't touch while it runs.
//        Sounds load on the main thread when this is done.
//
void LoadStartUpAssets()
{
    // Load the fonts first; menus and text need them
    FontMgr.loadFromJSON( "data/textures/fonts/font.json" );

    // Load the key and mouse bindings
    ActionMgr.loadFromJSON( "data/settings/controllerMapping.json" );

    // Load the list tables
    MenuMgr.loadListTableFromJSON( "data/objects/2d/menu/menuListTable.json" );

    // Build the scripts before the objects whose script lists name them
    ScriptMgr.loadGroup( "(menu)" );
    ScriptMgr.loadGroup( "(run)" );

    // Load the run state assets
    loadRunAssets();

    // Load and init the menus. Init prepares the controls' scripts; none
    // run on the main thread until the load is done.
    MenuMgr.loadMenuActionFromJSON( "data/objects/2d/menu/menu_action.json" );
    MenuMgr.loadGroup( "(menu)" );

    // Let the main thread know the load is done
    DispatchEvent( NStateDefs::ESE_ASSET_LOAD_COMPLETE );
}
