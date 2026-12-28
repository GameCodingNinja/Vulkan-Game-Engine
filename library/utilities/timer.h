//
//  FILE:  timer.h
//  DESC:  Timer Class, matching the JavaScript engine's Timer
//

#ifndef __timer_h__
#define __timer_h__

class CTimer
{
public:

    CTimer(const CTimer&) = delete;
    CTimer& operator=(const CTimer&) = delete;

    enum
    { START_EXPIRED = 1,
      RESTART_ON_EXPIRE = 1, };

    // Constructor
    CTimer();
    CTimer( double interval, bool startExpired = false );

    // Destructor
    ~CTimer();

    // Set the time to have expired
    void SetExpired();

    // Has the timer expired? resetOnExpire resets it; disableOnExpire
    // disables it when it expires.
    bool Expired( bool resetOnExpire = false, bool disableOnExpire = false );

    // Reset the timer to start over, optionally setting a new interval.
    // A negative interval keeps the current interval.
    void Reset( double interval = -1 );

    // Set the timer interval and restart the timer
    void Set( double interval );

    // Disable or enable this timer
    void Disable( bool value = true );

    // Pause or resume the timer
    void Pause();
    void Resume();

    // Get the elapsed time, capped at the interval
    double GetElapsedTime();

    // Value returned by Expired() while disabled
    void SetDisableValue( bool value );

    // Get/set the interval
    double GetInterval() const;
    void SetInterval( double interval );

    // State accessors
    bool IsDisabled() const;
    bool IsPaused() const;

private:

    // Time counted toward the interval (ms)
    double expiredTime;

    // Time interval (ms)
    double timeInterval;

    // Last time the timer accumulated elapsed time (ms)
    double lastTime;

    // Disabled flag
    bool disabled;

    // Disabled return value
    bool disableValue;

    // Paused flag
    bool isPaused;

};

#endif
