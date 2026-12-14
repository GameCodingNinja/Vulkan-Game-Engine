
//
//  FILE:  spritesheet.h
//  DESC:  Class for holding sprite sheet data
//

#ifndef __sprite_sheet_h__
#define __sprite_sheet_h__

// Game lib dependencies
#include <sprite/spritesheetglyph.h>

// Standard lib dependencies
#include <string>
#include <map>

class CSpriteSheet
{
public:

    // Load the glyph data from an XML file
    void load( const std::string & filePath );

    // Find a glyph by name
    const CSpriteSheetGlyph & findGlyph( const std::string & glyphId ) const;

private:

    // File the glyphs were loaded from
    std::string m_filePath;

    // Size of the sprite sheet
    CSize<int> m_size;

    // A map of all the glyphs
    std::map< const std::string, CSpriteSheetGlyph > m_glyphMap;
};

#endif
