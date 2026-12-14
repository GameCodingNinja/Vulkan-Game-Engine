//
//  FILE:  statcounter.h
//  DESC:  3D stat counter class singleton
//

#ifndef __stat_counter_h__
#define __stat_counter_h__

// Standard lib dependencies
#include <string>
#include <atomic>

// Game lib dependencies
#include <utilities/timer.h>

// Forward declaration(s)
class IWindow;

class CStatCounter
{
public:

    // Get the instance of the singleton class
    static CStatCounter & Instance()
    {
        static CStatCounter statCounter;
        return statCounter;
    }

    // Have we run through one cycle.
    void IncCycle( IWindow * pWindow );

    // Inc the display counter
    void incDisplayCounter( size_t i = 1 );

    // Inc the collision counter
    void IncCollisionCounter( size_t i = 1 );

    // Inc the physics body counter
    void IncPhysicsCounter( size_t i = 1 );

    // Inc the script contex counter
    void IncScriptContexCounter();
    void IncActiveScriptContexCounter();

private:

    // Reset the counter
    void ResetCounters();

    // Get the stat string
    const std::string & GetStatString();

    CStatCounter();
    ~CStatCounter();

private:

    // Counter for static visual objects
    size_t m_vObjCounter;

    // Counter for collision objects
    size_t m_cObjCounter;

    // Counter for physics bodies
    size_t m_pObjCounter;

    // Elapsed time counter
    long double m_elapsedFPSCounter;

    // cycle counter. This counter is never reset
    size_t m_cycleCounter;

    // Angle Script contex counter. Atomic because the load thread creates
    // contexts while the main thread shows the stats.
    std::atomic<size_t> m_scriptContexCounter;
    size_t m_activeContexCounter;

    // Stat string
    std::string m_statStr;

    // Stats display timer
    CTimer m_statsDisplayTimer;

};

#endif
