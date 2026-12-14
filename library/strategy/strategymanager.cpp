
//
//  FILE:  strategymanager.cpp
//  DESC:  Owns the strategies and runs the active ones
//

// Physical component dependency
#include <strategy/strategymanager.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <algorithm>
#include <thread>

//
//  DESC: Constructor
//  NOTE: The game first uses the manager on the main thread, so that's the
//        thread recorded here.
//
CStrategyMgr::CStrategyMgr() :
    m_mainThreadId(std::this_thread::get_id()),
    m_inPass(false),
    m_sortPending(false)
{
}

//
//  DESC: Destructor
//
CStrategyMgr::~CStrategyMgr()
{
}

//
//  DESC: Add a strategy and load the files the list table gives its name
//
CStrategy & CStrategyMgr::addStrategy( const std::string & name )
{
    if( m_strategyMap.contains( name ) )
        throw NExcept::CCriticalException( "Strategy Manager Add Error!",
            NGenFunc::FormatString( "Duplicate strategy name (%s).\n\n%s\nLine: %d", name, __FUNCTION__, __LINE__ ) );

    // Load before adding, so a throw leaves nothing behind
    auto upStrategy = std::make_unique<CStrategy>( name );

    auto listTableIter = m_listTableMap.find( name );
    if( listTableIter != m_listTableMap.end() )
    {
        for( const auto & file : listTableIter->second )
            upStrategy->loadFromFile( file );
    }

    CStrategy & rStrategy = *upStrategy;
    m_strategyMap.emplace( name, std::move(upStrategy) );

    return rStrategy;
}

//
//  DESC: Get a strategy. Throws on an unknown name.
//
CStrategy & CStrategyMgr::getStrategy( const std::string & name )
{
    auto iter = m_strategyMap.find( name );
    if( iter == m_strategyMap.end() )
        throw NExcept::CCriticalException( "Strategy Manager Get Error!",
            NGenFunc::FormatString( "Strategy can't be found (%s).\n\n%s\nLine: %d", name, __FUNCTION__, __LINE__ ) );

    return *iter->second;
}

//
//  DESC: Activate a strategy. Throws on an unknown name.
//
CStrategy & CStrategyMgr::activateStrategy( const std::string & name )
{
    CStrategy & rStrategy = getStrategy( name );
    change( EChange::ACTIVATE, name );

    return rStrategy;
}

//
//  DESC: Deactivate a strategy
//
void CStrategyMgr::deactivateStrategy( const std::string & name )
{
    if( m_strategyMap.contains( name ) )
        change( EChange::DEACTIVATE, name );
    else
        NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Strategy can't be found to deactivate (%s)!", name ) );
}

//
//  DESC: Delete a strategy
//
void CStrategyMgr::deleteStrategy( const std::string & name )
{
    if( m_strategyMap.contains( name ) )
        change( EChange::REMOVE, name );
    else
        NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Strategy can't be found to delete (%s)!", name ) );
}

//
//  DESC: The list forms
//
void CStrategyMgr::activateStrategyLst( const std::vector<std::string> & nameVec )
{
    for( const auto & name : nameVec )
        activateStrategy( name );
}

void CStrategyMgr::deactivateStrategyLst( const std::vector<std::string> & nameVec )
{
    for( const auto & name : nameVec )
        deactivateStrategy( name );
}

void CStrategyMgr::deleteStrategyLst( const std::vector<std::string> & nameVec )
{
    for( const auto & name : nameVec )
        deleteStrategy( name );
}

//
//  DESC: Delete every strategy now. Not for use during a pass (scripts
//        can't call it). It also resets the pass state, which an exception
//        thrown during a pass leaves set, so the game's shutdown frees the
//        strategies and their scripts.
//
void CStrategyMgr::clear()
{
    m_activeVec.clear();
    m_changeVec.clear();
    m_strategyMap.clear();
    m_inPass = false;
    m_sortPending = false;
}

//
//  DESC: Sort the active strategies by z, highest first, so the lowest z
//        draws last, on top. Strategies with equal z may change order.
//        During a pass the sort waits until the pass ends.
//
void CStrategyMgr::sort()
{
    if( std::this_thread::get_id() != m_mainThreadId )
        throw NExcept::CCriticalException( "Strategy Manager Error!",
            NGenFunc::FormatString( "Only the main thread can sort the strategies.\n\n%s\nLine: %d", __FUNCTION__, __LINE__ ) );

    else if( m_inPass )
        m_sortPending = true;

    else
        std::sort( m_activeVec.begin(), m_activeVec.end(),
            []( const CStrategy * pA, const CStrategy * pB ) { return pA->getPos().z > pB->getPos().z; } );
}

//
//  DESC: Apply a change now, or queue it during a pass. Only the main thread
//        changes the active strategies, because it walks them every frame.
//
void CStrategyMgr::change( EChange change, const std::string & name )
{
    if( std::this_thread::get_id() != m_mainThreadId )
        throw NExcept::CCriticalException( "Strategy Manager Error!",
            NGenFunc::FormatString( "Only the main thread can activate, deactivate, or delete a strategy (%s).\n\n%s\nLine: %d",
                name, __FUNCTION__, __LINE__ ) );

    else if( m_inPass )
        m_changeVec.push_back( {change, name} );

    else
        apply( change, name );
}

//
//  DESC: Apply a change. A queued change whose strategy was deleted
//        earlier in the queue does nothing.
//
void CStrategyMgr::apply( EChange change, const std::string & name )
{
    auto mapIter = m_strategyMap.find( name );
    if( mapIter != m_strategyMap.end() )
    {
        CStrategy * pStrategy = mapIter->second.get();
        auto activeIter = std::find( m_activeVec.begin(), m_activeVec.end(), pStrategy );

        if( change == EChange::ACTIVATE )
        {
            if( activeIter == m_activeVec.end() )
                m_activeVec.push_back( pStrategy );
            else
                NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Strategy is already active (%s)!", name ) );
        }
        else
        {
            if( activeIter != m_activeVec.end() )
                m_activeVec.erase( activeIter );
            else if( change == EChange::DEACTIVATE )
                NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Strategy is not active (%s)!", name ) );

            if( change == EChange::REMOVE )
                m_strategyMap.erase( mapIter );
        }
    }
}

//
//  DESC: Apply the changes queued during a pass, then a sort asked for
//        during it, so strategies activated in the pass are sorted too
//
void CStrategyMgr::applyQueued()
{
    for( const auto & rChange : m_changeVec )
        apply( rChange.change, rChange.name );

    m_changeVec.clear();

    if( m_sortPending )
    {
        m_sortPending = false;
        sort();
    }
}

//
//  DESC: Update the active strategies
//
void CStrategyMgr::update()
{
    m_inPass = true;

    for( auto pStrategy : m_activeVec )
        pStrategy->update();

    m_inPass = false;
    applyQueued();
}

//
//  DESC: Transform the active strategies
//
void CStrategyMgr::transform()
{
    m_inPass = true;

    for( auto pStrategy : m_activeVec )
        pStrategy->transform();

    m_inPass = false;
    applyQueued();
}

//
//  DESC: Render the active strategies with their cameras
//
void CStrategyMgr::render()
{
    m_inPass = true;

    for( auto pStrategy : m_activeVec )
        pStrategy->render();

    m_inPass = false;
    applyQueued();
}
