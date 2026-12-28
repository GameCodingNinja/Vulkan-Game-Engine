
//
//  FILE:  runstate.cpp
//  DESC:  CRunState Class State. Runs the game for the
//         rest of the session.
//

// Physical component dependency
#include "runstate.h"

// Game lib dependencies
#include <objectdata/objectdatamanager.h>
#include <managers/lightmanager.h>
#include <strategy/strategymanager.h>
#include <strategy/strategyloader.h>
#include <gui/menumanager.h>
#include <script/scriptparam.h>

// Game dependencies
#include "statedefs.h"

// Standard lib dependencies
#include <vector>

//
//  DESC: Load the run state assets. Called from the startup state's
//        load thread after the list tables and the scripts are loaded.
//  NOTE: The strategies load here but only the main thread activates them.
//
void CRunState::Load()
{
    // Load all of the meshes and materials in these groups
    CObjectDataMgr::Instance().LoadGroupLst( {"(run)", "(menu)"} );

    CLightMgr::Instance().LoadGroup( "(default)" );

    // Create the _run_ strategies and their nodes
    CStrategyLoader::Instance().loadGroup( "-run-" );

}   // Load


//
//  DESC: Constructer
//
CRunState::CRunState()
{
}	// Constructer


//
//  DESC: Activate the strategies and open the pause menu
//
void CRunState::Init()
{
    // The 2D strategy draws first, then the 3D one
    CStrategyMgr::Instance().activateStrategyLst( {"_run_"} );

    // One update moves the new nodes into the active lists, so they show
    // behind the pause menu while the strategy updates are paused
    CStrategyMgr::Instance().update();

    // Start paused behind the pause menu. The gameplay starts when it closes.
    CMenuMgr::Instance().activateTree( "pause_tree" );
    CMenuMgr::Instance().transitionMenu( "pause_tree" );
    CMenuMgr::Instance().allow();

    // Fade in from the startup screen's black
    const std::vector<CScriptParam> fadeParams = {
        CScriptParam( 0.0f ),
        CScriptParam( 1.0f ),
        CScriptParam( 500.0f ),
        CScriptParam( NStateDefs::ESE_FADE_GAME_STATE_CHANGE ) };
    m_scriptComponent.prepare( "(state)", "ScreenFade", fadeParams );

}	// Init


//
//  DESC: Handle events
//
void CRunState::HandleEvent( const CEvent & rEvent )
{
    CMenuMgr::Instance().handleEvent( rEvent );

    // The window lost the focus: pause the game behind the pause menu
    if( (rEvent.type == EVENT_WINDOW_FOCUS_LOST) && !CMenuMgr::Instance().isActive() )
        CMenuMgr::Instance().transitionMenu( "pause_tree" );

}	// HandleEvent


//
//  DESC: Update objects that require them
//
void CRunState::Update()
{
    // Run the fade script
    m_scriptComponent.update();

    CMenuMgr::Instance().update();

    // The gameplay stops while a menu is up
    if( !CMenuMgr::Instance().isActive() )
        CStrategyMgr::Instance().update();

}	// Update


//
//  DESC: Transform the game objects
//
void CRunState::Transform()
{
    CStrategyMgr::Instance().transform();
    CMenuMgr::Instance().transform();

}	// Transform


//
//  DESC: 2D/3D Render of game content
//
void CRunState::render()
{
    CStrategyMgr::Instance().render();

    // The menus draw on top
    CMenuMgr::Instance().render();
}	// Render
