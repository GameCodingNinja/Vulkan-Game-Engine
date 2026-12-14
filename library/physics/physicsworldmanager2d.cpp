
//
//  FILE:  physicsworldmanager2d.cpp
//  DESC:  Physics world manager class singleton
//

// Physical component dependency
#include <physics/physicsworldmanager2d.h>

// Game lib dependencies
#include <physics/physicsworld2d.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Constructor
//
CPhysicsWorldMgr2D::CPhysicsWorldMgr2D()
{
}


//
//  DESC: Destructor
//
CPhysicsWorldMgr2D::~CPhysicsWorldMgr2D()
{
}


//
//  DESC: Create a group's world from the one file the list table gives it
//  PARAM: const std::string & group - the world's group, such as "(game)"
//
void CPhysicsWorldMgr2D::LoadGroup( const std::string & group )
{
    auto listIter = m_listTableMap.find( group );
    if( listIter == m_listTableMap.end() )
    {
        throw NExcept::CCriticalException( "Physics World Load Error!",
            NGenFunc::FormatString( "Physics world list group name can't be found (%s).\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );
    }

    if( listIter->second.size() != 1 )
    {
        throw NExcept::CCriticalException( "Physics World Load Error!",
            NGenFunc::FormatString( "Physics world group (%s) needs one file in the list table, not %d.\n\n%s\nLine: %d",
                group, static_cast<int>(listIter->second.size()), __FUNCTION__, __LINE__ ) );
    }

    if( m_worldMap.contains( group ) )
    {
        throw NExcept::CCriticalException( "Physics World Load Error!",
            NGenFunc::FormatString( "Physics world group has already been loaded (%s).\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );
    }

    const std::string & filePath = listIter->second.front();
    const XMLNode xmlNode = NParseHelper::openFile( filePath.c_str(), "physics2d" );

    // Add the world only once it has loaded, so a load error leaves no world behind
    auto pWorld = std::make_unique<CPhysicsWorld2D>();
    pWorld->loadFromXML( xmlNode, NGenFunc::FormatString( "Physics world (%s, %s)", group, filePath ) );
    m_worldMap.emplace( group, std::move( pWorld ) );
}


//
//  DESC: Free a group's world
//
void CPhysicsWorldMgr2D::FreeGroup( const std::string & group )
{
    auto iter = m_worldMap.find( group );
    if( iter != m_worldMap.end() )
    {
        throwIfSendingEvents( *iter->second, group );
        m_worldMap.erase( iter );
    }
}


//
//  DESC: Get a group's world
//
CPhysicsWorld2D & CPhysicsWorldMgr2D::getWorld( const std::string & group )
{
    auto iter = m_worldMap.find( group );
    if( iter == m_worldMap.end() )
    {
        throw NExcept::CCriticalException( "Physics World Error!",
            NGenFunc::FormatString( "Physics world doesn't exist (%s).\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );
    }

    return *iter->second;
}


//
//  DESC: Free all worlds
//
void CPhysicsWorldMgr2D::clear()
{
    for( auto & [group, upWorld] : m_worldMap )
        throwIfSendingEvents( *upWorld, group );

    m_worldMap.clear();
}


//
//  DESC: Throw if the world is sending contact events: a contact listener
//        can't free the world that called it
//
void CPhysicsWorldMgr2D::throwIfSendingEvents( const CPhysicsWorld2D & world, const std::string & group )
{
    if( world.isSendingEvents() )
    {
        throw NExcept::CCriticalException( "Physics World Error!",
            NGenFunc::FormatString( "Physics world (%s) can't be freed from its own contact listener.\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );
    }
}
