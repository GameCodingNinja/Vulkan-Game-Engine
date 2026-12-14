
//
//  FILE:  spritesheetglyph.h
//  DESC:  Class to hold sprite sheet glyph data
//

#ifndef __sprite_sheet_glyph_h__
#define __sprite_sheet_glyph_h__

// Game lib dependencies
#include <common/size.h>
#include <common/rect.h>

class CSpriteSheetGlyph
{
public:

    CSpriteSheetGlyph( const CSize<int> & size, const CRect<float> & uv, const CSize<int> & cropOffset ) :
        m_size( size ),
        m_uv( uv ),
        m_cropOffset( cropOffset )
    {}

    // Get the size in pixels
    const CSize<int> & getSize() const
    { return m_size; }

    // Get the UV: x1, y1 is the top left and x2, y2 the size, as fractions of the texture
    const CRect<float> & getUV() const
    { return m_uv; }

    // Get the crop offset
    const CSize<int> & getCropOffset() const
    { return m_cropOffset; }

private:

    // Size of the glyph
    CSize<int> m_size;

    // UV coordinates
    CRect<float> m_uv;

    // Crop Offset
    CSize<int> m_cropOffset;
};

#endif
