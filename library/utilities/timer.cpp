
//
//  FILE:  timer.cpp
//  DESC:  Timer Class
//

// Physical component dependency
#include <utilities/timer.h>

// Game lib dependencies
#include <utilities/highresolutiontimer.h>


//
//  DESC: Constructer
//
CTimer::CTimer(double interval, bool startExpired)
    : timeInterval(interval),
      disabled(false)
{
    if( startExpired )
        SetExpired();
    else
        Reset();

}

CTimer::CTimer()
    : expiredTime(CHighResTimer::Instance().GetTime()),
      disabled(false)
{
}


//
//  DESC: destructer
//
CTimer::~CTimer()
{
}


//
//  DESC: Reset the timer to start over
//
void CTimer::Reset()
{
    expiredTime = timeInterval + CHighResTimer::Instance().GetTime();
    disabled = false;

}


//
//  DESC: Set the time to have expired
//
void CTimer::SetExpired()
{
    expiredTime = CHighResTimer::Instance().GetTime();

}


//
//  DESC: Set the timer interval
//
void CTimer::Set( double interval )
{
    timeInterval = interval;
    Reset();

}


//
//  DESC: Has the timer expired
//  PARAM: resetOnExpire - Reset the timer if it has expired
//
bool CTimer::Expired( bool resetOnExpire )
{
    // Has the timer been disabled
    if( disabled )
        return false;

    bool result(false);

    if( CHighResTimer::Instance().GetTime() > expiredTime )
    {
        result = true;

        if( resetOnExpire )
            Reset();
    }

    return result;

}


//
//  DESC: Disable this timer
//
void CTimer::Disable(bool value)
{
    disabled = value;

}

