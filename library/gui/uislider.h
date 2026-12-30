
//
//  FILE:  uislider.h
//  DESC:  A slider: its first sub control is the button that moves
//         along the track. A vertical slider's minimum is at the top.
//

#ifndef __ui_slider_h__
#define __ui_slider_h__

// Physical component dependency
#include <gui/uisubcontrol.h>

class CUISlider : public CUISubControl
{
public:

    // Constructor
    CUISlider( const std::string & group );

    // Load the control. Throws on a bad range, travel distance, or label format.
    void loadFromXML( const XMLNode & xmlNode ) override;

    // Init the control and its sub controls, then place the button
    void init() override;

    // Set the slider min and max values
    void setSliderMinValue( float value );
    void setSliderMaxValue( float value );

    // Get/Set the slider value
    void setSliderPosValue( float value = 0 );
    float getSliderPosValue() const;

    // Is the mouse holding the slider
    bool isSliderMouseDown() const;

    // Deactivate and reset the control, ending any drag
    void deactivateControl() override;
    void reset( bool complete = false ) override;

    // Handle the mouse move, dragging the button while the mouse holds it
    bool onMouseMove( const CEvent & rEvent ) override;

    // Move the slider by a distance along its track, in the control's units
    float incSliderMovePos( float value );

protected:

    // Load the .ctrl file. Throws without the button.
    void loadControlFromXML( const XMLNode & xmlNode ) override;

    // Handle the select action
    bool handleSelectAction( const CSelectMsgCracker & msgCracker ) override;

private:

    // Cap the value, place the button, and update the label
    void updateSlider();

    // Place the button for the value
    void setSliderPos();

    // Move the slider by a world distance, converted to the control's units
    void moveByWorldDist( const CPoint<float> & dist );

    // Handle action and scroll events
    void onLeftAction( const CEvent & rEvent ) override;
    void onRightAction( const CEvent & rEvent ) override;
    void onLeftScroll( const CEvent & rEvent ) override;
    void onRightScroll( const CEvent & rEvent ) override;

    // Step the slider and blink the button
    void handleSliderChange( float value, bool prepareOnSelect = false );

private:

    // Slider travel distance in the control's units
    float m_travelDistPixels;

    // Is the slider vertical
    bool m_vertical;

    // Min, max, current, and step values
    float m_minValue;
    float m_maxValue;
    float m_curValue;
    float m_incValue;

    // Show the value as an int (%d) instead of a float (%f)
    bool m_displayValueAsInt;

    // The value the label shows, so it's only formatted when that changes
    float m_shownValue;
    bool m_labelShown;

    // Default position of the slider button
    CPoint<float> m_defaultPos;

    // The current press type
    NDefs::EActionPress m_pressType;
};

#endif
