
//
//  FILE:  physicsworldmanager2d.h
//  DESC:  Physics world manager class singleton
//

#ifndef __physics_world_manager_2d_h__
#define __physics_world_manager_2d_h__

// Physical component dependency
#include <managers/managerbase.h>

// Standard lib dependencies
#include <string>
#include <map>
#include <memory>

// Forward declaration(s)
class CPhysicsWorld2D;

class CPhysicsWorldMgr2D : public CManagerBase
{
public:

    // Get the instance of the singleton class
    static CPhysicsWorldMgr2D & Instance()
    {
        static CPhysicsWorldMgr2D physicsWorldMgr;
        return physicsWorldMgr;
    }

    // Create a group's world from the one file the list table gives it
    void LoadGroup( const std::string & group );

    // Free a group's world. Throws from the world's own contact listener.
    void FreeGroup( const std::string & group );

    // Get a group's world
    CPhysicsWorld2D & getWorld( const std::string & group );

    // Free all worlds. Throws from a world's contact listener.
    void clear();

private:

    // Constructor
    CPhysicsWorldMgr2D();

    // Destructor
    ~CPhysicsWorldMgr2D();

    // Throw if the world is sending contact events
    void throwIfSendingEvents( const CPhysicsWorld2D & world, const std::string & group );

private:

    // Map of worlds by group
    std::map<const std::string, std::unique_ptr<CPhysicsWorld2D>> m_worldMap;
};

#endif
