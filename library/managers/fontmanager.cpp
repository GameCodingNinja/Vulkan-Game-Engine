
//
//  FILE:  fontmanager.cpp
//  DESC:  Loads the fonts in a font list and holds them by name
//

// Physical component dependency
#include <managers/fontmanager.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <utilities/jsonparsehelper.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Load the fonts in an XML font list file
//  PARAM: const std::string & filePath - font list (font.lst)
//
void CFontMgr::loadFromXML( const std::string & filePath )
{
    const XMLNode mainNode = NParseHelper::openFile( filePath.c_str(), "fontList" );

    m_group = mainNode.getChildNode( "listGroup" ).getAttribute( "name" );

    const XMLNode fontLstNode = mainNode.getChildNode( "fonts" );
    const int fontCount = fontLstNode.nChildNode( "font" );

    for( int i = 0; i < fontCount; ++i )
    {
        const XMLNode fontNode = fontLstNode.getChildNode( "font", i );
        addFont( fontNode.getAttribute( "name" ), fontNode.getAttribute( "file" ) );
    }
}


//
//  DESC: Load the fonts in a JSON font list file, as the JavaScript
//        engine's array of { "name", "file", "filter"? } objects
//  PARAM: const std::string & filePath - font list (font.lst)
//
void CFontMgr::loadFromJSON( const std::string & filePath )
{
    const NJsonParseHelper::Json json = NJsonParseHelper::openFile( filePath );

    if( !json.is_array() )
    {
        throw NExcept::CCriticalException("Font Manager Error!",
            NGenFunc::FormatString("JSON font list is not an array (%s).\n\n%s\nLine: %d", filePath.c_str(), __FUNCTION__, __LINE__));
    }

    // The JavaScript engine's font list has no group name; its fonts load
    // into the (font) group.
    m_group = "(font)";

    for( const auto & font : json )
    {
        const std::string name = NJsonParseHelper::loadString( font, "name", filePath );
        const std::string file = NJsonParseHelper::loadString( font, "file", filePath );

        // This engine picks the texture filter per draw, so the filter is
        // checked and ignored.
        if( font.contains( "filter" ) )
        {
            const std::string filter = NJsonParseHelper::loadString( font, "filter", filePath );
            if( (filter != "LINEAR") && (filter != "NEAREST") )
            {
                throw NExcept::CCriticalException("Font Manager Error!",
                    NGenFunc::FormatString("Font filter must be LINEAR or NEAREST (%s, %s).\n\n%s\nLine: %d", name.c_str(), filter.c_str(), __FUNCTION__, __LINE__));
            }
        }

        addFont( name, file );
    }
}


//
//  DESC: Add a font to the map. Throws if the name is already loaded.
//  PARAM: const std::string & name - font name
//         const std::string & filePath - path without the extension
//
void CFontMgr::addFont( const std::string & name, const std::string & filePath )
{
    auto iter = m_fontMap.emplace( name, CFont() );
    if( !iter.second )
    {
        throw NExcept::CCriticalException("Font Manager Error!",
            NGenFunc::FormatString("Font name has already been loaded (%s).\n\n%s\nLine: %d", name.c_str(), __FUNCTION__, __LINE__));
    }

    // The .fnt and .png files share this path
    iter.first->second.load( m_group, filePath );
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
