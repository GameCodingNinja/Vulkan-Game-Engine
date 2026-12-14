
//
//  FILE:  spritesheet.cpp
//  DESC:  Class for holding sprite sheet data
//

// Physical component dependency
#include <sprite/spritesheet.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstdlib>

//
//  DESC: Load the glyph data from an XML file. Each rect has x1, y1 for
//        the top left and x2, y2 for the size, in pixels.
//  PARAM: const std::string & filePath - sprite sheet XML file
//
void CSpriteSheet::load( const std::string & filePath )
{
    m_filePath = filePath;

    const XMLNode xmlNode = NParseHelper::openFile( filePath.c_str(), "spriteSheet" );

    m_size.w = std::atoi( xmlNode.getAttribute( "width" ) );
    m_size.h = std::atoi( xmlNode.getAttribute( "height" ) );

    if( (m_size.w <= 0) || (m_size.h <= 0) )
    {
        throw NExcept::CCriticalException("Sprite Sheet Error!",
            NGenFunc::FormatString("Sprite sheet size is missing (%s).\n\n%s\nLine: %d", filePath.c_str(), __FUNCTION__, __LINE__));
    }

    for( int i = 0; i < xmlNode.nChildNode("rect"); ++i )
    {
        const XMLNode rectNode = xmlNode.getChildNode( "rect", i );

        const CSize<int> glyphSize( std::atoi( rectNode.getAttribute( "x2" ) ), std::atoi( rectNode.getAttribute( "y2" ) ) );

        const CRect<float> uv(
            (float)std::atoi( rectNode.getAttribute( "x1" ) ) / (float)m_size.w,
            (float)std::atoi( rectNode.getAttribute( "y1" ) ) / (float)m_size.h,
            (float)glyphSize.w / (float)m_size.w,
            (float)glyphSize.h / (float)m_size.h );

        const CSize<int> cropOffset(
            std::atoi( rectNode.getAttribute( "cx" ) ),
            std::atoi( rectNode.getAttribute( "cy" ) ) );

        const std::string name = rectNode.getAttribute( "name" );

        if( !m_glyphMap.emplace( name, CSpriteSheetGlyph( glyphSize, uv, cropOffset ) ).second )
        {
            throw NExcept::CCriticalException("Sprite Sheet Error!",
                NGenFunc::FormatString("Duplicate glyph name (%s - %s).\n\n%s\nLine: %d", name.c_str(), filePath.c_str(), __FUNCTION__, __LINE__));
        }
    }
}


//
//  DESC: Find a glyph by name
//  PARAM: const std::string & glyphId - glyph name
//  RET: const CSpriteSheetGlyph & - the glyph
//
const CSpriteSheetGlyph & CSpriteSheet::findGlyph( const std::string & glyphId ) const
{
    auto mapIter = m_glyphMap.find( glyphId );
    if( mapIter == m_glyphMap.end() )
    {
        throw NExcept::CCriticalException("Sprite Sheet Error!",
            NGenFunc::FormatString("Glyph name is missing (%s - %s).\n\n%s\nLine: %d", glyphId.c_str(), m_filePath.c_str(), __FUNCTION__, __LINE__));
    }

    return mapIter->second;
}
