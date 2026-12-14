
//
//  FILE:  font.h
//  DESC:  Bitmap font loaded from a BMFont XML (.fnt) file and its texture
//

#ifndef __font_h__
#define __font_h__

// Game lib dependencies
#include <common/size.h>
#include <common/rect.h>

// Standard lib dependencies
#include <string>
#include <array>

// Forward declaration(s)
class CTexture;

class CCharData
{
public:

    // Character offsets
    CSize<float> offset;

    // Character rect: x1, y1 is the top left and x2, y2 the size, in texture pixels
    CRect<float> rect;

    // Amount to advance
    float xAdvance = 0.f;

    // Is this character in the font
    bool loaded = false;
};

class CFont
{
public:

    // Load the .fnt and .png files. The file path has no extension.
    void load( const std::string & group, const std::string & filePath );

    // Get the data for this character. Throws if the font doesn't have it.
    const CCharData & getCharData( char id ) const;

    // Get the line height
    float getLineHeight() const;

    // Get the baseline offset
    float getBaselineOffset() const;

    // Get the horizontal and vertical padding
    float getHorzPadding() const;
    float getVertPadding() const;

    // Get the texture
    const CTexture * getTexture() const;

private:

    // File path without the extension
    std::string m_filePath;

    // Character data indexed by the character
    std::array<CCharData, 256> m_charDataAry;

    // Line height
    float m_lineHeight = 0.f;

    // Base line offset
    float m_baselineOffset = 0.f;

    // Padding
    float m_horzPadding = 0.f;
    float m_vertPadding = 0.f;

    // The texture
    const CTexture * m_pTexture = nullptr;
};

#endif
