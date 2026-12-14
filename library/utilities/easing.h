
//
//  FILE:  easing.h
//  DESC:  Easing functions and the class that runs one over time
//

#ifndef __easing_h__
#define __easing_h__

// Every curve takes the time (0 to 1) and two parameters. Plain curves ignore them;
// back takes the amount in a, elastic the amplitude in a and period in b, pow the power in a
typedef float (*EasingFunc)( float t, float a, float b );

namespace NEasing
{
    // Linear
    float linear( float t, float a = 0, float b = 0 );

    // Quad functions
    float inQuad( float t, float a = 0, float b = 0 );
    float outQuad( float t, float a = 0, float b = 0 );
    float inOutQuad( float t, float a = 0, float b = 0 );

    // Cubic functions
    float inCubic( float t, float a = 0, float b = 0 );
    float outCubic( float t, float a = 0, float b = 0 );
    float inOutCubic( float t, float a = 0, float b = 0 );

    // Quart functions
    float inQuart( float t, float a = 0, float b = 0 );
    float outQuart( float t, float a = 0, float b = 0 );
    float inOutQuart( float t, float a = 0, float b = 0 );

    // Sine functions
    float inSine( float t, float a = 0, float b = 0 );
    float outSine( float t, float a = 0, float b = 0 );
    float inOutSine( float t, float a = 0, float b = 0 );

    // Circle functions
    float inCirc( float t, float a = 0, float b = 0 );
    float outCirc( float t, float a = 0, float b = 0 );
    float inOutCirc( float t, float a = 0, float b = 0 );

    // Back functions - a = amount (1.7 is the usual value)
    float inBack( float t, float a = 1.7f, float b = 0 );
    float outBack( float t, float a = 1.7f, float b = 0 );
    float inOutBack( float t, float a = 1.7f, float b = 0 );

    // Bounce functions
    float inBounce( float t, float a = 0, float b = 0 );
    float outBounce( float t, float a = 0, float b = 0 );
    float inOutBounce( float t, float a = 0, float b = 0 );

    // Elastic functions - a = amplitude (below 1 is taken as 1), b = period
    float inElastic( float t, float a = 1, float b = 0.3f );
    float outElastic( float t, float a = 1, float b = 0.3f );
    float inOutElastic( float t, float a = 1, float b = 0.3f );

    // Pow functions - a = power
    float inPow( float t, float a = 2, float b = 0 );
    float outPow( float t, float a = 2, float b = 0 );
    float inOutPow( float t, float a = 2, float b = 0 );
}

class CEasing
{
public:

    // Constructor
    CEasing();

    // Init for use. Time is in seconds
    void init( float start, float end, float seconds, EasingFunc func, float a = 0, float b = 0, bool resetCurrent = false );

    // Advance by the frame time
    void execute();

    // Set back to a pre-init state
    void clear( bool clearFunc = false );

    // Get the current value
    float getValue() const;

    // Force the easing to finish
    void finish();

    // Is the easing finished
    bool isFinished() const;

    // Is a function set
    bool isInitialized() const;

private:

    float m_start;
    float m_end;
    float m_current;
    float m_time;
    float m_totalTime;
    float m_dif;
    float m_a;
    float m_b;
    bool m_finished;
    EasingFunc m_func;
};

#endif
