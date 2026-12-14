
//
//  FILE:  font.cpp
//  DESC:  Bitmap font loaded from a BMFont XML (.fnt) file and its texture
//

// Physical component dependency
#include <2d/font.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <managers/texturemanager.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstdio>
#include <cstdlib>

//
//  DESC: Load the .fnt and .png files
//  PARAM: const std::string & group - texture group
//         const std::string & filePath - path without the extension
//
void CFont::load( const std::string & group, const std::string & filePath )
{
    m_filePath = filePath;

    const XMLNode mainNode = NParseHelper::openFile( (filePath + ".fnt").c_str(), "font" );

    // Padding is up,right,down,left
    const XMLNode infoNode = mainNode.getChildNode( "info" );
    if( infoNode.isAttributeSet( "padding" ) )
    {
        int up(0), right(0), down(0), left(0);
        if( std::sscanf( infoNode.getAttribute( "padding" ), "%d,%d,%d,%d", &up, &right, &down, &left ) != 4 )
        {
            throw NExcept::CCriticalException("Font Error!",
                NGenFunc::FormatString("Font padding is not up,right,down,left (%s).\n\n%s\nLine: %d", filePath.c_str(), __FUNCTION__, __LINE__));
        }

        m_horzPadding = left;
        m_vertPadding = up;
    }

    const XMLNode commonNode = mainNode.getChildNode( "common" );
    m_lineHeight = std::atof( commonNode.getAttribute( "lineHeight" ) );
    m_baselineOffset = std::atof( commonNode.getAttribute( "base" ) );

    const XMLNode charLstNode = mainNode.getChildNode( "chars" );
    const int charCount = charLstNode.nChildNode( "char" );

    for( int i = 0; i < charCount; ++i )
    {
        const XMLNode charNode = charLstNode.getChildNode( "char", i );

        // The ID is the character's ASCII value
        const int id = std::atoi( charNode.getAttribute( "id" ) );
        if( (id < 0) || (id >= (int)m_charDataAry.size()) )
        {
            throw NExcept::CCriticalException("Font Error!",
                NGenFunc::FormatString("Font character ID out of range (%d - %s).\n\n%s\nLine: %d", id, filePath.c_str(), __FUNCTION__, __LINE__));
        }

        CCharData & charData = m_charDataAry[id];
        charData.offset.w = std::atof( charNode.getAttribute( "xoffset" ) );
        charData.offset.h = std::atof( charNode.getAttribute( "yoffset" ) );
        charData.xAdvance = std::atof( charNode.getAttribute( "xadvance" ) );
        charData.rect.x1 = std::atof( charNode.getAttribute( "x" ) );
        charData.rect.y1 = std::atof( charNode.getAttribute( "y" ) );
        charData.rect.x2 = std::atof( charNode.getAttribute( "width" ) );
        charData.rect.y2 = std::atof( charNode.getAttribute( "height" ) );
        charData.loaded = true;
    }

    m_pTexture = &CTextureMgr::Instance().load( group, filePath + ".png" );
}


//
//  DESC: Get the data for this character. Throws if the font doesn't have it.
//
const CCharData & CFont::getCharData( char id ) const
{
    const CCharData & charData = m_charDataAry[(unsigned char)id];

    if( !charData.loaded )
    {
        throw NExcept::CCriticalException("Font Error!",
            NGenFunc::FormatString("Font character can't be found (%d - %s).\n\n%s\nLine: %d", (int)(unsigned char)id, m_filePath.c_str(), __FUNCTION__, __LINE__));
    }

    return charData;
}


//
//  DESC: Get the line height
//
float CFont::getLineHeight() const
{
    return m_lineHeight;
}


//
//  DESC: Get the baseline offset
//
float CFont::getBaselineOffset() const
{
    return m_baselineOffset;
}


//
//  DESC: Get the horizontal and vertical padding
//
float CFont::getHorzPadding() const
{
    return m_horzPadding;
}

float CFont::getVertPadding() const
{
    return m_vertPadding;
}


//
//  DESC: Get the texture
//
const CTexture * CFont::getTexture() const
{
    return m_pTexture;
}
