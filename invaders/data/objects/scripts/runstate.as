
//
//  FILE:  runstate.as
//  DESC:  CRunState class. Runs the level's world shell: the background,
//         clouds, buildings, and foreground, with the radar strip. The
//         gameplay scripts come in later phases.
//

const float RUN_SCROLL_SPEED = 0.5;        // World pixels per millisecond
const float RUN_WRAP_DIST = 1280;          // The backgrounds wrap at this distance
const float RUN_RADAR_SCALE = 0.1;         // The radar shows the world at this scale
const float RUN_RADAR_HEIGHT = 66;         // The radar strip's height, in design pixels
const float RUN_RADAR_SPAN = 1120;         // The radar cameras' offset from each other
const int RUN_MAX_CLOUDS = 8;
const float RUN_CLOUD_MIN_Y = -150;
const float RUN_CLOUD_MAX_Y = 300;

final class CRunState : iGameState
{
    // Clouds, their speeds, and the scroll of the backgrounds
    array<CSprite @> mClouds;
    array<float> mCloudSpeed;
    float mScroll = 0;

    // The world scrolls while a move key is held: -1 left, 1 right, 0 still
    int mMoveDir = 0;
    uint mLeftId = 0;
    uint mRightId = 0;

    //
    //  DESC: Activate the strategies and open the pause menu
    //
    void init() override
    {
        // The cameras go back to their XML positions for a fresh start
        CameraMgr.reset();
        CameraMgr.clearTransList();
        CameraMgr.addToTransList( "buildingsbackCamera" );
        CameraMgr.addToTransList( "buildingsfrontCamera" );
        CameraMgr.addToTransList( "forgroundCamera" );
        CameraMgr.addToTransList( "radarCamera1" );
        CameraMgr.addToTransList( "radarCamera2" );

        StrategyMgr.activateStrategyLst( {"_background_", "_buildingsback_", "_buildingsfront_", "_forground_"} );

        // One update moves the new nodes into the active lists, so they show
        // behind the pause menu while the strategy updates are paused
        StrategyMgr.update();

        InitClouds();

        mLeftId = ActionMgr.getActionId( "left" );
        mRightId = ActionMgr.getActionId( "right" );

        // Start paused behind the pause menu. The gameplay starts when it closes.
        MenuMgr.activateTree( "pause_tree" );
        MenuMgr.transitionMenu( "pause_tree" );
        MenuMgr.allow();

        // Fade in from the startup screen's black
        Spawn( "State_FadeIn" );
    }

    //
    //  DESC: Place the clouds at random, as the JavaScript level does
    //
    void InitClouds()
    {
        CStrategy @background = StrategyMgr.getStrategy( "_background_" );

        for( int i = 0; i < RUN_MAX_CLOUDS; ++i )
        {
            CSprite @sprite = background.getNode( "cloud_" + i ).getSprite();

            sprite.setPos( RandomArbitrary( -640, 640 ), RandomArbitrary( RUN_CLOUD_MIN_Y, RUN_CLOUD_MAX_Y ) );
            sprite.setScale( RandomArbitrary( 2, 4 ), RandomArbitrary( 2, 4 ) );
            if( RandomArbitrary( 0, 2 ) >= 1 )
                sprite.setRot( 0, 180 );

            mClouds.insertLast( sprite );
            mCloudSpeed.insertLast( RandomArbitrary( 0.001, 0.02 ) );
        }
    }

    //
    //  DESC: Free the state's sprite handles before the strategies go
    //
    void destroy() override
    {
        mClouds.resize( 0 );
        mCloudSpeed.resize( 0 );
    }

    //
    //  DESC: The window lost the focus: pause the game behind the pause
    //        menu. The C++ host already passed the event to the menus.
    //        The move keys set the scroll direction.
    //
    void handleEvent( const CEvent &in event ) override
    {
        if( (event.type == EVENT_WINDOW_FOCUS_LOST) && !MenuMgr.isActive() )
            MenuMgr.transitionMenu( "pause_tree" );

        if( ActionMgr.wasAction( event, mLeftId ) )
            mMoveDir = -1;
        else if( ActionMgr.wasAction( event, mLeftId, EAP_UP ) && (mMoveDir == -1) )
            mMoveDir = 0;

        if( ActionMgr.wasAction( event, mRightId ) )
            mMoveDir = 1;
        else if( ActionMgr.wasAction( event, mRightId, EAP_UP ) && (mMoveDir == 1) )
            mMoveDir = 0;
    }

    //
    //  DESC: Update the menus, and the world while no menu is up
    //
    void update() override
    {
        MenuMgr.update();

        if( !MenuMgr.isActive() )
        {
            StrategyMgr.update();

            ScrollWorld( mMoveDir * RUN_SCROLL_SPEED * HighResTimer.getElapsedTime() );
            MoveClouds();
        }
    }

    //
    //  DESC: Scroll the backgrounds (the far ones move slower) and wrap them
    //  PARAM: float dx - the scroll in design pixels
    //
    void ScrollWorld( float dx )
    {
        mScroll += dx;

        CCamera @back = CameraMgr.get( "buildingsbackCamera" );
        CCamera @front = CameraMgr.get( "buildingsfrontCamera" );
        CCamera @forground = CameraMgr.get( "forgroundCamera" );

        back.incPos( dx * 0.25 );
        front.incPos( dx * 0.5 );
        forground.incPos( dx );

        WrapCamera( back );
        WrapCamera( front );
        WrapCamera( forground );

        // The radar shows the world at RUN_RADAR_SCALE, from the forground's scroll
        CCamera @radar1 = CameraMgr.get( "radarCamera1" );
        CCamera @radar2 = CameraMgr.get( "radarCamera2" );

        const float radarX = 68 - (mScroll * RUN_RADAR_SCALE);
        radar1.setPos( radarX, 0, 0 );
        radar2.setPos( (radarX > -68) ? (radarX - RUN_RADAR_SPAN) : (radarX + RUN_RADAR_SPAN), 0, 0 );
    }

    //
    //  DESC: Loop a background camera by one wrap distance when it's past the edge
    //
    void WrapCamera( CCamera @camera )
    {
        const float x = camera.getPos().x;

        if( x < -RUN_WRAP_DIST )
            camera.incPos( RUN_WRAP_DIST * 2 );
        else if( x > RUN_WRAP_DIST )
            camera.incPos( -RUN_WRAP_DIST * 2 );
    }

    //
    //  DESC: Move the clouds across the screen and respawn them at the left
    //
    void MoveClouds()
    {
        const float elapsed = HighResTimer.getElapsedTime();

        for( uint i = 0; i < mClouds.length(); ++i )
        {
            CSprite @cloud = mClouds[i];
            cloud.incPos( elapsed * mCloudSpeed[i], 0 );

            const float halfW = cloud.getSize().w / 2;
            if( cloud.getPos().x - halfW > 640 )
            {
                cloud.setScale( RandomArbitrary( 2, 4 ), RandomArbitrary( 2, 4 ) );
                mCloudSpeed[i] = RandomArbitrary( 0.001, 0.02 );
                cloud.setPos( -(halfW + 640), RandomArbitrary( RUN_CLOUD_MIN_Y, RUN_CLOUD_MAX_Y ) );

                cloud.setRot( 0, 0 );
                if( RandomArbitrary( 0, 2 ) >= 1 )
                    cloud.setRot( 0, 180 );
            }
        }
    }

    //
    //  DESC: Transform the strategies, then the menus
    //
    void transform() override
    {
        CameraMgr.transform();
        StrategyMgr.transform();
        MenuMgr.transform();
    }

    //
    //  DESC: Draw the world, then the radar strip (design-space top of the
    //        screen), then the menus
    //
    void render() override
    {
        StrategyMgr.render();

        Device.setViewport( 0, 0, 1280, RUN_RADAR_HEIGHT );
        const array<string> radarStrategies = {"_buildingsback_", "_buildingsfront_", "_forground_"};
        for( uint i = 0; i < radarStrategies.length(); ++i )
        {
            CStrategy @strategy = StrategyMgr.getStrategy( radarStrategies[i] );
            strategy.render( CameraMgr.get( "radarCamera1" ) );
            strategy.render( CameraMgr.get( "radarCamera2" ) );
        }
        Device.clearViewport();

        MenuMgr.render();
    }
};

//
//  DESC: Load the run state assets. Called from the startup state's
//        load thread after the list tables and the scripts are loaded.
//  NOTE: The strategies load here but only the main thread activates them.
//
void LoadRunAssets()
{
    // Load all of the textures and meshes in these groups
    ObjectDataMgr.loadGroupLst( {"(level_1)", "(menu)"} );
    LightMgr.loadGroup( "(default)" );

    // Create the level's strategies and their nodes
    StrategyLoader.loadGroup( "-run-" );
}
