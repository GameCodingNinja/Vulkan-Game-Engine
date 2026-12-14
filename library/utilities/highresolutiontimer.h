//
//  FILE:  highresolutiontimer.h
//  DESC:  high resolution timer class
//

#ifndef __highresolutiontimer_h__
#define __highresolutiontimer_h__

// Standard lib dependencies
#include <cstdint>

class CHighResTimer
{
public:

    // Get the instance of the singleton class
    static CHighResTimer & Instance()
    {
        static CHighResTimer highResTimer;
        return highResTimer;
    }

    // Calc the elapsed time
    void CalcElapsedTime();

    // Get the elapsed time
    double GetElapsedTime();

    // Get the FPS
    float GetFPS();

    // Get the time
    double GetTime();

private:

    // Constructor
    CHighResTimer();

    // Destructor
    ~CHighResTimer();

    // the inverse of the timer frequency - multiplying is faster
    double m_inverseTimerFrequency;

    // Last recorded time
    uint64_t m_lastTime;

    // The amount of time that has elapsed between frames
    double m_elapsedTime;

    // The frames per second
    float m_fps;

};

#endif
