
//
//  FILE:  visualcomponentfont.cpp
//  DESC:  Visual component that draws a font string as one glyph-quad mesh
//

// Physical component dependency
#include <2d/visualcomponentfont.h>

// Game lib dependencies
#include <managers/fontmanager.h>
#include <managers/vertexbuffermanager.h>
#include <common/texture.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cmath>

//
//  DESC: Constructor
//
CVisualComponentFont::CVisualComponentFont( const CObjectData2D & objectData )
    : CVisualComponent2d( objectData ),
      m_rebuild( true )
{
}


//
//  DESC: do the render
//
void CVisualComponentFont::render( const CMatrix & modelMatrix, const CCamera & camera )
{
    // A longer string can grow the shared font IBO and move it, so get it now
    if( m_pVBO != nullptr )
    {
        m_pIBO = CVertBufMgr::Instance().CreateDynamicFontIBO( m_IndexCount );
        CVisualComponent2d::render( modelMatrix, camera );
    }
}


//
//  DESC: Load the font properties and optional fontString from a node's <font> child
//
void CVisualComponentFont::loadFontPropFromXML( const XMLNode & xmlNode )
{
    const XMLNode fontNode = xmlNode.getChildNode( "font" );
    if( !fontNode.isEmpty() )
    {
        m_fontProp.loadFromXML( fontNode );
        m_rebuild = true;

        if( fontNode.isAttributeSet( "fontString" ) )
            createFontString( fontNode.getAttribute( "fontString" ) );
    }
}


//
//  DESC: Set/Get the font properties. The next createFontString() rebuilds.
//
void CVisualComponentFont::setFontProperties( const CFontProperties & fontProp )
{
    m_fontProp = fontProp;
    m_rebuild = true;
}

const CFontProperties & CVisualComponentFont::getFontProperties() const
{
    return m_fontProp;
}


//
//  DESC: Build the mesh for the string. Does nothing when the string and
//        properties haven't changed. A '\n' starts a new line.
//        +Y is up: lines go down from the first one.
//
void CVisualComponentFont::createFontString( const std::string & fontString )
{
    if( fontString.empty() )
    {
        // Nothing to draw
        m_fontString.clear();
        m_fontStrSize = CSize<float>();
        m_pVBO = nullptr;
        m_vertexCount = 0;
        m_IndexCount = 0;
    }
    else if( m_rebuild || (fontString != m_fontString) )
    {
        const CFont & font = CFontMgr::Instance().getFont( m_fontProp.m_fontName );
        const CSize<float> textureSize( font.getTexture()->m_size );

        m_pTexture = font.getTexture();
        m_fontString = fontString;
        m_rebuild = false;
        m_fontStrSize = CSize<float>();

        // Spaces and line breaks don't get a quad
        uint charCount = 0;
        for( const char id : fontString )
            if( (id != ' ') && (id != '\n') )
                ++charCount;

        m_vertVec.resize( charCount * 4 );

        const float lineHeightWrap = font.getLineHeight() + font.getVertPadding() + m_fontProp.m_lineWrapHeight;
        const float initialHeightOffset = font.getBaselineOffset() + font.getVertPadding();
        const float lineSpace = font.getLineHeight() - font.getBaselineOffset();

        // Find the x offset of each line from the horizontal alignment
        calcLineWidthOffset( font, fontString );
        const size_t lineTotal = m_lineWidthOffsetVec.size();

        size_t lineCount = 0;
        float xOffset = m_lineWidthOffsetVec[lineCount++];
        float width = 0.f;
        float lastCharDif = 0.f;
        float lineHeightOffset = 0.f;

        // Handle the vertical alignment
        if( m_fontProp.m_vAlign == NDefs::EVA_VERT_TOP )
        {
            lineHeightOffset = -initialHeightOffset;
        }
        else if( m_fontProp.m_vAlign == NDefs::EVA_VERT_CENTER )
        {
            lineHeightOffset = -(initialHeightOffset - ((font.getBaselineOffset() - lineSpace) / 2.f) - font.getVertPadding());

            if( lineTotal > 1 )
                lineHeightOffset = ((lineHeightWrap * lineTotal) / 2.f) - font.getBaselineOffset();
        }
        else if( m_fontProp.m_vAlign == NDefs::EVA_VERT_BOTTOM )
        {
            lineHeightOffset = -(initialHeightOffset - font.getBaselineOffset() - font.getVertPadding());

            if( lineTotal > 1 )
                lineHeightOffset += lineHeightWrap * (lineTotal - 1);
        }

        // Remove any fractional component of the line height offset
        lineHeightOffset = std::trunc( lineHeightOffset );

        CVertex * pVert = m_vertVec.data();

        for( size_t i = 0; i < fontString.size(); ++i )
        {
            const char id = fontString[i];

            if( id == '\n' )
            {
                // Start a new line
                xOffset = m_lineWidthOffsetVec[lineCount++];
                width = 0.f;
                lineHeightOffset -= lineHeightWrap;
            }
            else
            {
                const CCharData & charData = font.getCharData( id );

                if( id != ' ' )
                {
                    const CRect<float> & rect = charData.rect;
                    const float yOffset = (font.getLineHeight() - rect.y2 - charData.offset.h) + lineHeightOffset;

                    // Offset odd sizes by 0.5 for proper orthographic rendering
                    const float additionalOffsetX = (((int)rect.x2 & 1) != 0) ? 0.5f : 0.f;
                    const float additionalOffsetY = (((int)rect.y2 & 1) != 0) ? 0.5f : 0.f;

                    // Bottom left
                    pVert[0].vert.x = xOffset + charData.offset.w + additionalOffsetX;
                    pVert[0].vert.y = yOffset + additionalOffsetY;
                    pVert[0].uv.u = rect.x1 / textureSize.w;
                    pVert[0].uv.v = (rect.y1 + rect.y2) / textureSize.h;

                    // Top right
                    pVert[1].vert.x = pVert[0].vert.x + rect.x2;
                    pVert[1].vert.y = pVert[0].vert.y + rect.y2;
                    pVert[1].uv.u = (rect.x1 + rect.x2) / textureSize.w;
                    pVert[1].uv.v = rect.y1 / textureSize.h;

                    // Top left
                    pVert[2].vert.x = pVert[0].vert.x;
                    pVert[2].vert.y = pVert[1].vert.y;
                    pVert[2].uv.u = pVert[0].uv.u;
                    pVert[2].uv.v = pVert[1].uv.v;

                    // Bottom right
                    pVert[3].vert.x = pVert[1].vert.x;
                    pVert[3].vert.y = pVert[0].vert.y;
                    pVert[3].uv.u = pVert[1].uv.u;
                    pVert[3].uv.v = pVert[0].uv.v;

                    pVert += 4;
                }

                // Advance to the next character
                float inc = charData.xAdvance + m_fontProp.m_kerning + font.getHorzPadding();

                if( id == ' ' )
                    inc += m_fontProp.m_spaceCharKerning;

                width += inc;
                xOffset += inc;

                // Keep the longest line's width, and the space after its last
                // character so it can be subtracted at the end
                if( m_fontStrSize.w < width )
                {
                    m_fontStrSize.w = width;
                    lastCharDif = inc - charData.rect.x2;
                }

                // Wrap to another line if the next word doesn't fit
                if( (id == ' ') && (m_fontProp.m_lineWrapWidth > 0.f) &&
                    ((width + getNextWordWidth( font, fontString, i + 1 )) >= m_fontProp.m_lineWrapWidth) )
                {
                    xOffset = m_lineWidthOffsetVec[lineCount++];
                    width = 0.f;
                    lineHeightOffset -= lineHeightWrap;
                }
            }
        }

        m_fontStrSize.w -= lastCharDif;
        m_fontStrSize.h = font.getLineHeight() + ((lineTotal - 1) * lineHeightWrap);

        m_pVBO = (charCount > 0) ? (float *)m_vertVec.data() : nullptr;
        m_vertexCount = charCount * 4;
        m_IndexCount = charCount * 6;

        // Grow the shared font IBO now if this string is the longest yet
        m_pIBO = CVertBufMgr::Instance().CreateDynamicFontIBO( m_IndexCount );
    }
}


//
//  DESC: Get the width of the word starting at the index, up to the next space or line break
//
float CVisualComponentFont::getNextWordWidth( const CFont & font, const std::string & str, size_t startIndex ) const
{
    float width = 0.f;

    for( size_t i = startIndex; (i < str.size()) && (str[i] != ' ') && (str[i] != '\n'); ++i )
        width += font.getCharData( str[i] ).xAdvance + m_fontProp.m_kerning + font.getHorzPadding();

    return width;
}


//
//  DESC: Find the x offset of each line from the horizontal alignment
//
void CVisualComponentFont::calcLineWidthOffset( const CFont & font, const std::string & str )
{
    float firstCharOffset = 0.f;
    float lastCharOffset = 0.f;
    float spaceWidth = 0.f;
    float width = 0.f;
    int counter = 0;

    m_lineWidthOffsetVec.clear();

    for( size_t i = 0; i < str.size(); ++i )
    {
        const char id = str[i];

        if( id == '\n' )
        {
            addLineWidthOffset( font, width, firstCharOffset, lastCharOffset );

            counter = 0;
            width = 0.f;
        }
        else
        {
            const CCharData & charData = font.getCharData( id );

            if( counter == 0 )
                firstCharOffset = charData.offset.w;

            spaceWidth = charData.xAdvance + m_fontProp.m_kerning + font.getHorzPadding();

            if( id == ' ' )
                spaceWidth += m_fontProp.m_spaceCharKerning;
            else
                lastCharOffset = charData.offset.w;

            width += spaceWidth;
            ++counter;

            // Wrap to another line if the next word doesn't fit
            if( (id == ' ') && (m_fontProp.m_lineWrapWidth > 0.f) &&
                ((width + getNextWordWidth( font, str, i + 1 )) >= m_fontProp.m_lineWrapWidth) )
            {
                addLineWidthOffset( font, width - spaceWidth, firstCharOffset, lastCharOffset );

                counter = 0;
                width = 0.f;
            }
        }
    }

    addLineWidthOffset( font, width, firstCharOffset, lastCharOffset );
}


//
//  DESC: Add a line's x offset from the horizontal alignment
//
void CVisualComponentFont::addLineWidthOffset( const CFont & font, float width, float firstCharOffset, float lastCharOffset )
{
    float offset = 0.f;

    if( m_fontProp.m_hAlign == NDefs::EHA_HORZ_LEFT )
        offset = -(firstCharOffset + font.getHorzPadding());

    else if( m_fontProp.m_hAlign == NDefs::EHA_HORZ_CENTER )
        offset = -((width - font.getHorzPadding()) / 2.f);

    else if( m_fontProp.m_hAlign == NDefs::EHA_HORZ_RIGHT )
        offset = -(width - lastCharOffset - font.getHorzPadding());

    // Remove any fractional component
    m_lineWidthOffsetVec.push_back( std::trunc( offset ) );
}


//
//  DESC: Get the displayed string
//
const std::string & CVisualComponentFont::getFontString() const
{
    return m_fontString;
}


//
//  DESC: Get the size of the displayed string
//
const CSize<float> & CVisualComponentFont::getFontSize() const
{
    return m_fontStrSize;
}
