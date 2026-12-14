
//
//  FILE:  fontproperties.h
//  DESC:  How a font string is laid out: font, alignment, and spacing
//

#ifndef __font_properties_h__
#define __font_properties_h__

// Game lib dependencies
#include <common/defs.h>

// Standard lib dependencies
#include <string>

// Forward declaration(s)
struct XMLNode;

class CFontProperties
{
public:

    CFontProperties() = default;

    // The font is checked when a string is built with it
    CFontProperties(
        const std::string & fontName,
        NDefs::EHorzAlignment hAlign = NDefs::EHA_HORZ_CENTER,
        NDefs::EVertAlignment vAlign = NDefs::EVA_VERT_CENTER,
        float kerning = 0.f );

    // Load from a <font fontName> node with optional <attributes> and <alignment> children
    void loadFromXML( const XMLNode & xmlNode );

    // Font to use
    std::string m_fontName;

    // Alignment of the string around the sprite's position
    NDefs::EHorzAlignment m_hAlign = NDefs::EHA_HORZ_CENTER;
    NDefs::EVertAlignment m_vAlign = NDefs::EVA_VERT_CENTER;

    // Distance added between each character
    float m_kerning = 0.f;

    // Distance added after each space character
    float m_spaceCharKerning = 0.f;

    // Width at which lines wrap at a space. Not used when 0 or less.
    float m_lineWrapWidth = -1.f;

    // Distance added between lines
    float m_lineWrapHeight = 0.f;
};

#endif
