//
//  FILE:  highresolutiontimer.cpp
//  DESC:  high resolution timer class
//

// Physical component dependency
#include <utilities/highresolutiontimer.h>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#else
    #include <time.h>
#endif

// Standard lib dependencies
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
    // Known hardware refresh rates and their frame times (ms)
    constexpr std::array<double, 9> KNOWN_FRAME_TIMES = {
        1000.0 / 360.0, 1000.0 / 240.0, 1000.0 / 165.0, 1000.0 / 144.0, 1000.0 / 120.0,
        1000.0 / 100.0, 1000.0 / 90.0,  1000.0 / 75.0,  1000.0 / 60.0 };
}

//
//  DESC: Get the current high-resolution time in nanoseconds
//
static uint64_t GetPerformanceCounter()
{
    #ifdef _WIN32
        LARGE_INTEGER counter;
        QueryPerformanceCounter( &counter );
        return static_cast<uint64_t>( counter.QuadPart );
    #else
        struct timespec ts;
        clock_gettime( CLOCK_MONOTONIC, &ts );
        return static_cast<uint64_t>( ts.tv_sec ) * 1000000000ULL + static_cast<uint64_t>( ts.tv_nsec );
    #endif
}


//
//  DESC: Get the performance counter frequency (ticks per second)
//
static uint64_t GetPerformanceFrequency()
{
    #ifdef _WIN32
        LARGE_INTEGER freq;
        QueryPerformanceFrequency( &freq );
        return static_cast<uint64_t>( freq.QuadPart );
    #else
        // clock_gettime with CLOCK_MONOTONIC uses nanoseconds
        return 1000000000ULL;
    #endif
}


//
//  DESC: Constructer
//
CHighResTimer::CHighResTimer()
    : m_inverseTimerFrequency(0.0),
      m_lastTime(0),
      m_elapsedTime(0.0),
      m_fps(0.0f),
      m_timeScale(1.0),
      m_targetFrameTime(1000.0 / 60.0),
      m_inverseTargetFrameTime(1.0 / (1000.0 / 60.0)),
      m_calibAry{},
      m_calibSamples(0),
      m_frameCount(0)
{
    // inverse it so that we can do a simple multiplication instead of division
    m_inverseTimerFrequency = 1000.0 / (double)GetPerformanceFrequency();

    // Init the lastTime variable for the first runthrough
    m_lastTime = GetPerformanceCounter();

}


//
//  DESC: Destructer
//
CHighResTimer::~CHighResTimer()
{
}


//
//  DESC: Calc the elapsed time
//
void CHighResTimer::CalcElapsedTime()
{
    // Get the current performance time
    uint64_t time = GetPerformanceCounter();

    // Set the elapsed time
    m_elapsedTime = (time - m_lastTime) * m_inverseTimerFrequency;

    // Catch any hickups - cap to about 10 fps
    if( m_elapsedTime > 100.0 )
        m_elapsedTime = 100.0;

    // Prevent division by zero
    else if( m_elapsedTime < 0.0001 )
        m_elapsedTime = 0.0001;

    // Set the fps (after clamping)
    m_fps = (float)(1000.0 / m_elapsedTime);

    // Time scale factor for frame-rate-independent movement
    m_timeScale = m_elapsedTime * m_inverseTargetFrameTime;

    // Reset the last time
    m_lastTime = time;

    // Count this frame
    ++m_frameCount;

    // Calibrate the target frame time from the median of the first frames
    if( m_calibSamples < CALIB_COUNT )
    {
        m_calibAry[m_calibSamples++] = static_cast<float>(m_elapsedTime);

        if( m_calibSamples == CALIB_COUNT )
        {
            std::sort( m_calibAry.begin(), m_calibAry.end() );

            const double calibMedian =
                (m_calibAry[CALIB_COUNT / 2 - 1] + m_calibAry[CALIB_COUNT / 2]) * 0.5;

            m_targetFrameTime = calibMedian;

            for( const double frameTime : KNOWN_FRAME_TIMES )
            {
                if( std::fabs( calibMedian - frameTime ) < std::fabs( calibMedian - m_targetFrameTime ) )
                    m_targetFrameTime = frameTime;
            }

            // With VSync off the frame rate can be far above the display's,
            // and calibrating to it would run the game faster than the
            // 60 fps it's designed at. Never assume a refresh above 60 Hz.
            m_targetFrameTime = std::max( m_targetFrameTime, 1000.0 / 60.0 );

            m_inverseTargetFrameTime = 1.0 / m_targetFrameTime;
        }
    }
}


//
//  DESC: Restart frame timing after a pause in the frames, so the next frame
//        measures one target frame instead of the whole pause
//
void CHighResTimer::Restart()
{
    const uint64_t frameTicks = static_cast<uint64_t>( m_targetFrameTime / m_inverseTimerFrequency );
    const uint64_t time = GetPerformanceCounter();

    m_lastTime = (time > frameTicks) ? (time - frameTicks) : 0;
}


//
//  DESC: Get the elapsed time
//
double CHighResTimer::GetElapsedTime()
{
    return m_elapsedTime;
}


//
//  DESC: Get the time scale factor for frame-rate-independent movement
//
double CHighResTimer::GetTimeScale()
{
    return m_timeScale;
}


//
//  DESC: get the elapsed time
//
float CHighResTimer::GetFPS()
{
    return m_fps;
}


//
//  DESC: get the raw time
//
double CHighResTimer::GetTime()
{
    // Get the current performance time
    uint64_t time = GetPerformanceCounter();

    return (double)(time * m_inverseTimerFrequency);

}


//
//  DESC: Get the frame count
//
uint64_t CHighResTimer::GetFrameCount() const
{
    return m_frameCount;
}
