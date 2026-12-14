
//
//  FILE:  fontproperties.cpp
//  DESC:  How a font string is laid out: font, alignment, and spacing
//

// Physical component dependency
#include <common/fontproperties.h>

// Game lib dependencies
#include <managers/fontmanager.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>

// Standard lib dependencies
#include <cstdlib>

//
//  DESC: Constructor
//
CFontProperties::CFontProperties(
    const std::string & fontName,
    NDefs::EHorzAlignment hAlign,
    NDefs::EVertAlignment vAlign,
    float kerning ) :
    m_fontName( fontName ),
    m_hAlign( hAlign ),
    m_vAlign( vAlign ),
    m_kerning( kerning )
{
}


//
//  DESC: Load from a <font fontName> node with optional <attributes>
//        and <alignment> children. Throws if the font isn't loaded.
//
void CFontProperties::loadFromXML( const XMLNode & xmlNode )
{
    if( xmlNode.isAttributeSet( "fontName" ) )
        m_fontName = xmlNode.getAttribute( "fontName" );

    CFontMgr::Instance().getFont( m_fontName );

    const XMLNode attrNode = xmlNode.getChildNode( "attributes" );
    if( !attrNode.isEmpty() )
    {
        if( attrNode.isAttributeSet( "kerning" ) )
            m_kerning = std::atof( attrNode.getAttribute( "kerning" ) );

        if( attrNode.isAttributeSet( "spaceCharKerning" ) )
            m_spaceCharKerning = std::atof( attrNode.getAttribute( "spaceCharKerning" ) );

        if( attrNode.isAttributeSet( "lineWrapWidth" ) )
            m_lineWrapWidth = std::atof( attrNode.getAttribute( "lineWrapWidth" ) );

        if( attrNode.isAttributeSet( "lineWrapHeight" ) )
            m_lineWrapHeight = std::atof( attrNode.getAttribute( "lineWrapHeight" ) );
    }

    const XMLNode alignmentNode = xmlNode.getChildNode( "alignment" );
    if( !alignmentNode.isEmpty() )
    {
        m_hAlign = NParseHelper::loadHorzAlignment( alignmentNode, NDefs::EHA_HORZ_CENTER );
        m_vAlign = NParseHelper::loadVertAlignment( alignmentNode, NDefs::EVA_VERT_CENTER );
    }
}
