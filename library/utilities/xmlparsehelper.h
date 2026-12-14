//
//  FILE:  xmlparsehelper.h
//  DESC:  General xml parse helper functions
//

#ifndef __xml_parse_helper_h__
#define __xml_parse_helper_h__

// Standard lib dependencies
#include <assert.h>
#include <cstdint>
#include <utility>
#include <string>
#include <initializer_list>

// Game lib dependencies
#include <common/point.h>
//#include <common/transformdata.h>
#include <common/color.h>
#include <common/size.h>
#include <common/rect.h>
#include <common/defs.h>
//#include <common/vertex.h>
#include <common/dynamicoffset.h>
#include <utilities/xmlParser.h>

namespace NParseHelper
{
    // Open an XML file with XMLNode::openFileHelper() and count the load
    XMLNode openFile( const char * filePath, const char * tag = nullptr );

    // Load the 2d vertex
    //CVertex LoadVertex2d( const XMLNode & node );

    // load position data
    CPoint<float> loadPosition( const XMLNode & xmlNode );
    CPoint<float> loadPosition( const XMLNode & xmlNode, bool & loaded );

    // Load the direction
    CPoint<float> loadDirection( const XMLNode & xmlNode );
    CPoint<float> loadDirection( const XMLNode & xmlNode, bool & loaded );

    // Load the rotation
    CPoint<float> loadRotation( const XMLNode & xmlNode );
    CPoint<float> loadRotation( const XMLNode & xmlNode, bool & loaded );

    // Load the scale
    CPoint<float> loadScale( const XMLNode & xmlNode );
    CPoint<float> loadScale( const XMLNode & xmlNode, bool & loaded );

    // Load the color
    CColor<float> loadColor(const  XMLNode & xmlNode, const CColor<float> & currentColor );

    // Load the size
    CSize<int> loadSize( const XMLNode & xmlNode );

    // Load the rect
    CRect<int> loadRect( const XMLNode & xmlNode );

    // Load the divisions of a mesh
    //std::pair<int,int> LoadDivisions( const XMLNode & node );

    // Load the horizontal alignment
    NDefs::EHorzAlignment loadHorzAlignment( const XMLNode & xmlNode, NDefs::EHorzAlignment horzAlignment );

    // Load the vertical alignment
    NDefs::EVertAlignment loadVertAlignment( const XMLNode & xmlNode, NDefs::EVertAlignment vertAlignment );

    // Load the dynamic offset
    CDynamicOffset loadDynamicOffset( const XMLNode & xmlNode );

    // Strict attribute helpers. Each throws a CCriticalException naming the
    // attribute and the context (such as file and id) when the data is bad.

    // Throw if the node has an attribute that is not in the allowed list
    void checkAttributes( const XMLNode & xmlNode, std::initializer_list<const char *> allowed, const std::string & context );

    // Throw if the node has a child element that is not in the allowed list
    void checkChildren( const XMLNode & xmlNode, std::initializer_list<const char *> allowed, const std::string & context );

    // Load a "true"/"false" attribute, or the default when it is not set
    bool loadBool( const XMLNode & xmlNode, const char * name, bool defaultValue, const std::string & context );

    // Load a number within [minValue, maxValue], or the default when it is not set
    float loadFloat( const XMLNode & xmlNode, const char * name, float defaultValue, float minValue, float maxValue, const std::string & context );

    // Load a whole number within [minValue, maxValue], or the default when it is not set
    int loadInt( const XMLNode & xmlNode, const char * name, int defaultValue, int minValue, int maxValue, const std::string & context );

    // Load 32 bits written in decimal or 0x hex, or the default when it is not set
    uint32_t loadBits( const XMLNode & xmlNode, const char * name, uint32_t defaultValue, const std::string & context );
}

#endif
