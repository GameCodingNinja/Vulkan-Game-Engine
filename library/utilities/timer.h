
//
//  FILE:  timer.h
//  DESC:  Timer Class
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

    // Has the timer expired
    bool Expired( bool resetOnExpire = false );

    // Reset the timer to start over
    void Reset();

    // Set the timer interval
    void Set(double interval);

    // Set the timer interval
    void Disable(bool value = true);

private:

    // Expired time
    double expiredTime;

    // time interval
    double timeInterval;

    // Disabled flag
    bool disabled;

};

#endif
