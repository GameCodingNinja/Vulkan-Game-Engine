
//
//  FILE:  uimeter.h
//  DESC:  A meter that shows a whole number in its last font sprite and
//         counts ("bangs") up or down to a target over time. It takes its
//         camera as a parameter, so it also works outside a menu.
//

#ifndef __ui_meter_h__
#define __ui_meter_h__

// Physical component dependency
#include <gui/uicontrol.h>

// Game lib dependencies
#include <common/size.h>
#include <common/point.h>
#include <utilities/timer.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <cstdint>

class CUIMeter : public CUIControl
{
public:

    // Constructor
    CUIMeter( const std::string & group );

    // Destructor
    virtual ~CUIMeter();

    // Load the control. Throws on bad bang range or size data.
    void loadFromXML( const XMLNode & xmlNode ) override;

    // Init the control and display the current value
    void init() override;

    // Count toward the target by the frame time
    void update() override;

    // Set the value without banging up. Stops a bang in progress.
    void setMeterValue( double amount );

    // Bang up or down to an amount. Throws without a <bangRange>.
    void startBangUp( double amount );

    // Add to the target and bang to it. Throws without a <bangRange>.
    void incBangUp( double amount );

    // Speed up the bang so it ends within the fast bang time
    void fastBang();

    // Is the meter banging
    bool isBanging() const;

    // Set the meter to 0, run its clear script, and stop a bang in progress
    void clearMeter();

protected:

    // Load the .ctrl file's sprites. Throws without a font sprite.
    void loadControlFromXML( const XMLNode & xmlNode ) override;

private:

    enum class EBangType
    {
        RAMP_UP,
        LINEAR,
        HYBRID
    };

    enum class EScaleType
    {
        AXIS,
        ACCURATE
    };

    struct SBangRange
    {
        // The largest distance to the target this range is used for
        double target = 0;
        EBangType bangType = EBangType::RAMP_UP;

        // The start velocity, per second
        double velocity = 0;

        // The estimated time of the bang and the slow start time, in milliseconds
        double estimatedTime = 1;
        double slowStartTime = 0;
    };

    // Pick the bang range for the distance to the target, and init it
    void setBangRange();

    // Init the bang range
    void initBangRange( const SBangRange & bangRange );

    // Show the current value if the shown whole number changed
    void displayValue();

    // Set the font sprite back to the scale it loaded with
    void resetFitScale();

private:

    // Current and target values
    double m_currentValue;
    double m_targetValue;

    // Speed, terminal speed, acceleration, and impulse, per millisecond.
    // These are magnitudes; m_direction gives the sign.
    double m_velocity;
    double m_terminalVelocity;
    double m_acceleration;
    double m_impulse;

    // 1 counting up, -1 counting down
    double m_direction;

    // The time a fast bang takes, in milliseconds
    double m_fastBangTime;

    // Bang up flag
    bool m_bangUp;

    // The whole number shown, and whether the next display must rebuild the string
    int64_t m_displayedValue;
    bool m_displayDirty;

    // Slow start timer
    CTimer m_startUpTimer;

    // Current bang range
    SBangRange m_bangRange;

    // The font sprite that shows the value: the last font sprite
    // We DO NOT own this pointer. Don't free it!
    CSprite * m_pFontSprite;

    // The font sprite's loaded scale
    CPoint<float> m_fontScale;

    // Bang ranges, picked by the distance to the target
    std::vector<SBangRange> m_bangRangeVec;

    // Max font string size for this meter. Empty means the string isn't fitted.
    CSize<float> m_maxFontStrSize;

    // The amount the font is scaled by to fit within the meter
    CSize<float> m_bangScaleAdjustment;

    // Scale on axis or accurate
    EScaleType m_scaleType;
};

#endif
