
//
//  FILE:  easing.cpp
//  DESC:  Easing functions and the class that runs one over time
//

// Physical component dependency
#include <utilities/easing.h>

// Game lib dependencies
#include <utilities/highresolutiontimer.h>

// Standard lib dependencies
#include <cmath>
#include <numbers>

namespace NEasing
{
    namespace
    {
        constexpr float PI = std::numbers::pi_v<float>;
        constexpr float PI2 = PI * 2.f;

        //
        //  DESC: Standard bounce out curve
        //
        float bounce( float t )
        {
            float result;

            if( t < 1.f / 2.75f )
            {
                result = 7.5625f * t * t;
            }
            else if( t < 2.f / 2.75f )
            {
                t -= 1.5f / 2.75f;
                result = 7.5625f * t * t + 0.75f;
            }
            else if( t < 2.5f / 2.75f )
            {
                t -= 2.25f / 2.75f;
                result = 7.5625f * t * t + 0.9375f;
            }
            else
            {
                t -= 2.625f / 2.75f;
                result = 7.5625f * t * t + 0.984375f;
            }

            return result;
        }

        //
        //  DESC: Elastic phase shift for an amplitude (taken as 1 below 1) and period
        //
        float elasticShift( float amp, float period )
        {
            return period / PI2 * std::asin( 1.f / amp );
        }
    }

    //
    //  DESC: Linear
    //
    float linear( float t, float, float )
    {
        return t;
    }

    //
    //  DESC: Quad functions
    //
    float inQuad( float t, float, float )
    {
        return t * t;
    }

    float outQuad( float t, float, float )
    {
        return t * (2.f - t);
    }

    float inOutQuad( float t, float, float )
    {
        return (t < 0.5f) ? 2.f * t * t : -1.f + (4.f - 2.f * t) * t;
    }

    //
    //  DESC: Cubic functions
    //
    float inCubic( float t, float, float )
    {
        return t * t * t;
    }

    float outCubic( float t, float, float )
    {
        const float u = t - 1.f;
        return u * u * u + 1.f;
    }

    float inOutCubic( float t, float, float )
    {
        const float u = 2.f * t - 2.f;
        return (t < 0.5f) ? 4.f * t * t * t : (t - 1.f) * u * u + 1.f;
    }

    //
    //  DESC: Quart functions
    //
    float inQuart( float t, float, float )
    {
        return t * t * t * t;
    }

    float outQuart( float t, float, float )
    {
        const float u = t - 1.f;
        return 1.f - u * u * u * u;
    }

    float inOutQuart( float t, float, float )
    {
        const float u = t - 1.f;
        return (t < 0.5f) ? 8.f * t * t * t * t : 1.f - 8.f * u * u * u * u;
    }

    //
    //  DESC: Sine functions
    //
    float inSine( float t, float, float )
    {
        return 1.f - std::cos( t * (PI / 2.f) );
    }

    float outSine( float t, float, float )
    {
        return std::sin( t * (PI / 2.f) );
    }

    float inOutSine( float t, float, float )
    {
        return -0.5f * (std::cos( PI * t ) - 1.f);
    }

    //
    //  DESC: Circle functions
    //
    float inCirc( float t, float, float )
    {
        return 1.f - std::sqrt( 1.f - t * t );
    }

    float outCirc( float t, float, float )
    {
        const float u = t - 1.f;
        return std::sqrt( 1.f - u * u );
    }

    float inOutCirc( float t, float, float )
    {
        float result;
        t *= 2.f;

        if( t < 1.f )
        {
            result = -0.5f * (std::sqrt( 1.f - t * t ) - 1.f);
        }
        else
        {
            t -= 2.f;
            result = 0.5f * (std::sqrt( 1.f - t * t ) + 1.f);
        }

        return result;
    }

    //
    //  DESC: Back functions
    //  PARAM: float a - amount of overshoot
    //
    float inBack( float t, float a, float )
    {
        return t * t * ((a + 1.f) * t - a);
    }

    float outBack( float t, float a, float )
    {
        const float u = t - 1.f;
        return u * u * ((a + 1.f) * u + a) + 1.f;
    }

    float inOutBack( float t, float a, float )
    {
        float result;
        a *= 1.525f;
        t *= 2.f;

        if( t < 1.f )
        {
            result = 0.5f * (t * t * ((a + 1.f) * t - a));
        }
        else
        {
            t -= 2.f;
            result = 0.5f * (t * t * ((a + 1.f) * t + a) + 2.f);
        }

        return result;
    }

    //
    //  DESC: Bounce functions
    //
    float inBounce( float t, float, float )
    {
        return 1.f - bounce( 1.f - t );
    }

    float outBounce( float t, float, float )
    {
        return bounce( t );
    }

    float inOutBounce( float t, float, float )
    {
        return (t < 0.5f) ? (1.f - bounce( 1.f - t * 2.f )) * 0.5f : bounce( t * 2.f - 1.f ) * 0.5f + 0.5f;
    }

    //
    //  DESC: Elastic functions
    //  PARAM: float a - amplitude, taken as 1 below 1
    //         float b - period
    //
    float inElastic( float t, float a, float b )
    {
        float result = t;

        if( (t != 0.f) && (t != 1.f) )
        {
            const float amp = std::fmax( a, 1.f );
            const float s = elasticShift( amp, b );
            t -= 1.f;
            result = -(amp * std::pow( 2.f, 10.f * t ) * std::sin( (t - s) * PI2 / b ));
        }

        return result;
    }

    float outElastic( float t, float a, float b )
    {
        float result = t;

        if( (t != 0.f) && (t != 1.f) )
        {
            const float amp = std::fmax( a, 1.f );
            const float s = elasticShift( amp, b );
            result = amp * std::pow( 2.f, -10.f * t ) * std::sin( (t - s) * PI2 / b ) + 1.f;
        }

        return result;
    }

    float inOutElastic( float t, float a, float b )
    {
        float result = t;

        if( (t != 0.f) && (t != 1.f) )
        {
            const float amp = std::fmax( a, 1.f );
            const float s = elasticShift( amp, b );
            t = t * 2.f - 1.f;

            if( t < 0.f )
                result = -0.5f * (amp * std::pow( 2.f, 10.f * t ) * std::sin( (t - s) * PI2 / b ));
            else
                result = amp * std::pow( 2.f, -10.f * t ) * std::sin( (t - s) * PI2 / b ) * 0.5f + 1.f;
        }

        return result;
    }

    //
    //  DESC: Pow functions
    //  PARAM: float a - power
    //
    float inPow( float t, float a, float )
    {
        return std::pow( t, a );
    }

    float outPow( float t, float a, float )
    {
        return 1.f - std::pow( 1.f - t, a );
    }

    float inOutPow( float t, float a, float )
    {
        t *= 2.f;
        return (t < 1.f) ? 0.5f * std::pow( t, a ) : 1.f - 0.5f * std::fabs( std::pow( 2.f - t, a ) );
    }
}


//
//  DESC: Constructor
//
CEasing::CEasing() :
    m_start(0.f),
    m_end(0.f),
    m_current(0.f),
    m_time(0.f),
    m_totalTime(0.f),
    m_dif(0.f),
    m_a(0.f),
    m_b(0.f),
    m_finished(false),
    m_func(nullptr)
{
}


//
//  DESC: Init for use
//  PARAM: float start - start value
//         float end - end value
//         float seconds - time to go from start to end
//         EasingFunc func - easing curve
//         float a - first curve parameter
//         float b - second curve parameter
//         bool resetCurrent - start the current value at 0 instead of start
//
void CEasing::init( float start, float end, float seconds, EasingFunc func, float a, float b, bool resetCurrent )
{
    m_current = resetCurrent ? 0.f : start;
    m_start = start;
    m_end = end;
    m_time = 0.f;
    m_totalTime = seconds * 1000.f;
    m_dif = end - start;
    m_a = a;
    m_b = b;
    m_finished = false;
    m_func = func;
}


//
//  DESC: Advance by the frame time
//
void CEasing::execute()
{
    m_time += static_cast<float>(CHighResTimer::Instance().GetElapsedTime());

    if( m_time < m_totalTime )
        m_current = (m_dif * m_func( m_time / m_totalTime, m_a, m_b )) + m_start;
    else
        m_finished = true;
}


//
//  DESC: Set back to a pre-init state
//  PARAM: bool clearFunc - also clear the easing function
//
void CEasing::clear( bool clearFunc )
{
    m_start = 0.f;
    m_end = 0.f;
    m_current = 0.f;
    m_time = 0.f;
    m_totalTime = 0.f;
    m_dif = 0.f;
    m_finished = false;

    if( clearFunc )
        m_func = nullptr;
}


//
//  DESC: Get the current value
//
float CEasing::getValue() const
{
    return m_finished ? m_end : m_current;
}


//
//  DESC: Force the easing to finish
//
void CEasing::finish()
{
    m_time = m_totalTime;
    m_finished = true;
    m_current = m_end;
}


//
//  DESC: Is the easing finished
//
bool CEasing::isFinished() const
{
    return m_finished;
}


//
//  DESC: Is a function set
//
bool CEasing::isInitialized() const
{
    return (m_func != nullptr);
}
