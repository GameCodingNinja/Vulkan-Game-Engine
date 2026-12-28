//
//  FILE:  timer.cpp
//  DESC:  Timer Class, matching the JavaScript engine's Timer
//

// Physical component dependency
#include <utilities/timer.h>

// Game lib dependencies
#include <utilities/highresolutiontimer.h>


//
//  DESC: Constructer
//
CTimer::CTimer() : CTimer( 0.0, false )
{
}

CTimer::CTimer( double interval, bool startExpired )
    : expiredTime(0),
      timeInterval(interval),
      lastTime(CHighResTimer::Instance().GetTime()),
      disabled(false),
      disableValue(false),
      isPaused(false)
{
    if( startExpired )
        SetExpired();
    else
        Reset();
}


//
//  DESC: Destructor
//
CTimer::~CTimer()
{
}


//
//  DESC: Set the time to have expired
//
void CTimer::SetExpired()
{
    expiredTime = timeInterval;
}


//
//  DESC: Has the timer expired
//  PARAM: resetOnExpire - reset the timer if it has expired
//         disableOnExpire - disable the timer if it has expired
//
bool CTimer::Expired( bool resetOnExpire, bool disableOnExpire )
{
    // Has the timer been disabled
    if( disabled )
        return disableValue;

    bool result = false;

    if( !isPaused )
    {
        const double currentTime = CHighResTimer::Instance().GetTime();
        expiredTime += currentTime - lastTime;
        lastTime = currentTime;

        if( expiredTime > timeInterval )
        {
            result = true;

            if( resetOnExpire )
                Reset();

            if( disableOnExpire )
                disabled = disableOnExpire;
        }
    }

    return result;
}


//
//  DESC: Reset the timer to start over
//  PARAM: double interval - new interval, or a negative value to keep the
//         current interval
//
void CTimer::Reset( double interval )
{
    if( interval >= 0 )
        timeInterval = interval;

    expiredTime = 0;
    disabled = false;
    lastTime = CHighResTimer::Instance().GetTime();
}


//
//  DESC: Set the timer interval and restart the timer
//
void CTimer::Set( double interval )
{
    timeInterval = interval;
    Reset();
}


//
//  DESC: Disable or enable this timer
//
void CTimer::Disable( bool value )
{
    disabled = value;
}


//
//  DESC: Pause the timer (it stops counting until Resume())
//
void CTimer::Pause()
{
    if( !isPaused && !disabled )
    {
        isPaused = true;
        expiredTime += CHighResTimer::Instance().GetTime() - lastTime;
    }
}


//
//  DESC: Resume a paused timer
//
void CTimer::Resume()
{
    if( isPaused && !disabled )
    {
        isPaused = false;
        lastTime = CHighResTimer::Instance().GetTime();
    }
}


//
//  DESC: Get the elapsed time, capped at the interval
//
double CTimer::GetElapsedTime()
{
    const double currentTime = CHighResTimer::Instance().GetTime();
    expiredTime += currentTime - lastTime;
    lastTime = currentTime;

    if( expiredTime > timeInterval )
        return timeInterval;

    return expiredTime;
}


//
//  DESC: Value returned by Expired() while disabled
//
void CTimer::SetDisableValue( bool value )
{
    disableValue = value;
}


//
//  DESC: Get/set the interval
//
double CTimer::GetInterval() const
{
    return timeInterval;
}

void CTimer::SetInterval( double interval )
{
    timeInterval = interval;
}


//
//  DESC: State accessors
//
bool CTimer::IsDisabled() const
{
    return disabled;
}

bool CTimer::IsPaused() const
{
    return isPaused;
}
