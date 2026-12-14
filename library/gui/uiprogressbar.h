
//
//  FILE:  uiprogressbar.h
//  DESC:  A bar that fills by scaling one of its sprites, or a stencil
//         mask sprite that the sprite is drawn through. It takes its
//         camera as a parameter, so it also works outside a menu.
//

#ifndef __ui_progress_bar_h__
#define __ui_progress_bar_h__

// Physical component dependency
#include <gui/uicontrol.h>

// Game lib dependencies
#include <common/defs.h>

class CUIProgressBar : public CUIControl
{
public:

    // Constructor
    CUIProgressBar( const std::string & group );

    // Destructor
    virtual ~CUIProgressBar();

    // Load the control. Throws on a bad range or sprite index.
    void loadFromXML( const XMLNode & xmlNode ) override;

    // Transform the control and its mask
    void transform() override;
    void transform( const CObject & object ) override;

    // Render the sprites, drawing the mask just before the sprite it masks
    void render( const CCamera & camera ) override;

    // Set/Get/Inc the current value. The setters redraw the bar.
    void setProgressBarValue( float value );
    float getProgressBarValue() const;
    void incProgressBarValue( float value );

    // Set/Get the min and max values
    void setProgressBarMinValue( float value );
    float getProgressBarMinValue() const;
    void setProgressBarMaxValue( float value );
    float getProgressBarMaxValue() const;

protected:

    // Load the .ctrl file's sprites and stencil mask
    void loadControlFromXML( const XMLNode & xmlNode ) override;

private:

    // Scale and place the fill sprite, or the mask, for the current value
    void setSizePos();

private:

    // The stencil mask sprite, if there is one
    std::unique_ptr<CSprite> m_upStencilMaskSprite;

    // Current, min, and max values
    float m_curValue;
    float m_minValue;
    float m_maxValue;

    // The index of the sprite the bar scales, or that the mask applies to
    int m_spriteApplyIndex;

    // The full size, position, and scale of the scaled sprite
    CSize<float> m_barSize;
    CPoint<float> m_barPos;
    CPoint<float> m_barScale;

    // Orientation and alignment
    bool m_vertical;
    NDefs::EHorzAlignment m_horzAlignment;
    NDefs::EVertAlignment m_vertAlignment;
};

#endif
