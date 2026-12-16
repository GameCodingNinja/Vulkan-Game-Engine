
//
//  FILE:  strategymanager.h
//  DESC:  Owns the strategies and updates, transforms, and renders the
//         active ones in activation order, or in z order after sort().
//         Activate, deactivate, delete, and sort called during a pass
//         are checked at once and applied after the pass. Only the main
//         thread activates or sorts strategies.
//

#pragma once

// Physical component dependency
#include <managers/managerbase.h>

// Game lib dependencies
#include <strategy/strategy.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <thread>

class CStrategyMgr : public CManagerBase
{
public:

    // Get the instance of the singleton class
    static CStrategyMgr & Instance()
    {
        static CStrategyMgr strategyMgr;
        return strategyMgr;
    }

    // Add a strategy and load the files the list table gives its name.
    // A name with no files makes an empty strategy. Throws on a duplicate.
    CStrategy & addStrategy( const std::string & name );

    // Get a strategy. Throws on an unknown name.
    CStrategy & getStrategy( const std::string & name );

    // Activate, deactivate, or delete strategies. Activate throws on an
    // unknown name. All three throw off the main thread.
    CStrategy & activateStrategy( const std::string & name );
    void deactivateStrategy( const std::string & name );
    void deleteStrategy( const std::string & name );
    void activateStrategyLst( const std::vector<std::string> & nameVec );
    void deactivateStrategyLst( const std::vector<std::string> & nameVec );
    void deleteStrategyLst( const std::vector<std::string> & nameVec );

    // Delete every strategy now. Not for use during a pass.
    void clear();

    // Sort the active strategies by z position, highest first, so the
    // lowest z draws on top. Equal z may change order. Called
    // during a pass, it sorts once after the pass. Throws off the main thread.
    void sort();

    // Update, transform, and render the active strategies
    void update();
    void transform();
    void render();

    // Is a pass walking the active strategies?
    bool isInPass() const { return m_inPass; }

private:

    // A strategy change requested during a pass
    enum class EChange : uint8_t
    {
        ACTIVATE,
        DEACTIVATE,
        REMOVE      // Not DELETE, which windows.h defines
    };

    struct SChange
    {
        EChange change;
        std::string name;
    };

    // Constructor
    CStrategyMgr();

    // Destructor
    virtual ~CStrategyMgr();

    // Apply a change now, or queue it during a pass
    void change( EChange change, const std::string & name );

    // Apply a change
    void apply( EChange change, const std::string & name );

    // Apply the changes queued during a pass
    void applyQueued();

private:

    // The strategies by name
    std::map<const std::string, std::unique_ptr<CStrategy>> m_strategyMap;

    // The active strategies in activation order
    std::vector<CStrategy *> m_activeVec;

    // Changes requested during a pass
    std::vector<SChange> m_changeVec;

    // The thread that may change the active strategies
    std::thread::id m_mainThreadId;

    // Is a pass walking the active strategies?
    bool m_inPass;

    // Was a sort asked for during a pass?
    bool m_sortPending;
};
