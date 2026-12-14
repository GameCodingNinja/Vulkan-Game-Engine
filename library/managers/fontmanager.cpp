
//
//  FILE:  fontmanager.cpp
//  DESC:  Loads the fonts in a font list and holds them by name
//

// Physical component dependency
#include <managers/fontmanager.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Load the fonts in a font list file
//  PARAM: const std::string & filePath - font list (font.lst)
//
void CFontMgr::load( const std::string & filePath )
{
    const XMLNode mainNode = NParseHelper::openFile( filePath.c_str(), "fontList" );

    m_group = mainNode.getChildNode( "listGroup" ).getAttribute( "name" );

    const XMLNode fontLstNode = mainNode.getChildNode( "fonts" );
    const int fontCount = fontLstNode.nChildNode( "font" );

    for( int i = 0; i < fontCount; ++i )
    {
        const XMLNode fontNode = fontLstNode.getChildNode( "font", i );
        const std::string name = fontNode.getAttribute( "name" );

        auto iter = m_fontMap.emplace( name, CFont() );
        if( !iter.second )
        {
            throw NExcept::CCriticalException("Font Manager Error!",
                NGenFunc::FormatString("Font name has already been loaded (%s).\n\n%s\nLine: %d", name.c_str(), __FUNCTION__, __LINE__));
        }

        // The .fnt and .png files share this path
        iter.first->second.load( m_group, fontNode.getAttribute( "file" ) );
    }
}


//
//  DESC: Get the font. Throws if it isn't loaded.
//
const CFont & CFontMgr::getFont( const std::string & name ) const
{
    auto iter = m_fontMap.find( name );
    if( iter == m_fontMap.end() )
    {
        throw NExcept::CCriticalException("Font Manager Error!",
            NGenFunc::FormatString("Font name can't be found (%s).\n\n%s\nLine: %d", name.c_str(), __FUNCTION__, __LINE__));
    }

    return iter->second;
}


//
//  DESC: Get the texture group the fonts load into
//
const std::string & CFontMgr::getGroup() const
{
    return m_group;
}
