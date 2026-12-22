//
//  FILE:  highresolutiontimer.h
//  DESC:  high resolution timer class
//

#ifndef __highresolutiontimer_h__
#define __highresolutiontimer_h__

// Standard lib dependencies
#include <array>
#include <cstddef>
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

    // Restart frame timing after a pause in the frames, so the next frame
    // measures one target frame instead of the whole pause
    void Restart();

    // Get the elapsed time
    double GetElapsedTime();

    // Get the time scale factor for frame-rate-independent movement
    double GetTimeScale();

    // Get the FPS
    float GetFPS();

    // Get the time
    double GetTime();

    // Get the frame count: incremented once each CalcElapsedTime()
    uint64_t GetFrameCount() const;

private:

    // Constructor
    CHighResTimer();

    // Destructor
    ~CHighResTimer();

    // Number of frames measured to calibrate the display's frame time
    static constexpr std::size_t CALIB_COUNT = 60;

    // the inverse of the timer frequency - multiplying is faster
    double m_inverseTimerFrequency;

    // Last recorded time
    uint64_t m_lastTime;

    // The amount of time that has elapsed between frames
    double m_elapsedTime;

    // The frames per second
    float m_fps;

    // Time scale factor for frame-rate-independent movement
    double m_timeScale;

    // Calibrated target frame time (ms), defaulting to 60fps
    double m_targetFrameTime;
    double m_inverseTargetFrameTime;

    // The first frames' elapsed times, for calibration
    std::array<float, CALIB_COUNT> m_calibAry;
    std::size_t m_calibSamples;

    // Incremented once per CalcElapsedTime()
    uint64_t m_frameCount;

};

#endif
