
//
//  FILE:  visualcomponentfont.h
//  DESC:  Visual component that draws a font string as one glyph-quad mesh
//

#ifndef __visual_component_font_h__
#define __visual_component_font_h__

// Physical component dependency
#include <2d/visualcomponent2d.h>

// Game lib dependencies
#include <common/fontproperties.h>
#include <common/vertex.h>
#include <common/size.h>

// Standard lib dependencies
#include <string>
#include <vector>

// Forward declaration(s)
class CFont;
struct XMLNode;

class CVisualComponentFont : public CVisualComponent2d
{
public:

    // Constructor
    CVisualComponentFont( const CObjectData2D & objectData );

    // do the render
    void render( const CMatrix & modelMatrix, const CCamera & camera ) override;

    // Load the font properties and optional fontString from a node's <font> child
    void loadFontPropFromXML( const XMLNode & xmlNode );

    // Set/Get the font properties. The next createFontString() rebuilds.
    void setFontProperties( const CFontProperties & fontProp );
    const CFontProperties & getFontProperties() const;

    // Build the mesh for the string. Does nothing when the string and
    // properties haven't changed. A '\n' starts a new line.
    void createFontString( const std::string & fontString );

    // Get the displayed string
    const std::string & getFontString() const;

    // Get the size of the displayed string
    const CSize<float> & getFontSize() const;

private:

    // Get the width of the word starting at the index, up to the next space or line break
    float getNextWordWidth( const CFont & font, const std::string & str, size_t startIndex ) const;

    // Find the x offset of each line from the horizontal alignment
    void calcLineWidthOffset( const CFont & font, const std::string & str );

    // Add a line's x offset from the horizontal alignment
    void addLineWidthOffset( const CFont & font, float width, float firstCharOffset, float lastCharOffset );

private:

    // Font properties
    CFontProperties m_fontProp;

    // Displayed string
    std::string m_fontString;

    // Rebuild even if the string is the same, after the properties change
    bool m_rebuild;

    // Size of the displayed string
    CSize<float> m_fontStrSize;

    // Glyph quads, reused between builds. The indexes are the shared font IBO.
    std::vector<CVertex> m_vertVec;

    // X offset of each line, reused between builds
    std::vector<float> m_lineWidthOffsetVec;
};

#endif
