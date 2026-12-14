
//
//  FILE:  scriptphysics.h
//  DESC:  Physics AngelScript registration
//

#ifndef __script_physics_h__
#define __script_physics_h__

namespace NScriptPhysics
{
    // Register the physics calls on CSprite, CPhysicsWorld2D, the
    // PhysicsWorldManager2D global, and the ContactListener funcdef.
    // Register CSprite and CPoint first, and this before loading a world
    // with contact listeners.
    void Register();
}

#endif
