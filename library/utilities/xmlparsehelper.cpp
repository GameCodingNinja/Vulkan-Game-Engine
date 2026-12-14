//
//  FILE:  xmlparsehelper.cpp
//  DESC:  General xml parse helper functions
//

// Physical component dependency
#include <utilities/xmlparsehelper.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>
#include <cstdlib>
#include <cctype>

namespace NParseHelper
{
    //
    //  DESC: Open an XML file with XMLNode::openFileHelper() and count the load
    //
    XMLNode openFile( const char * filePath, const char * tag )
    {
        const XMLNode xmlNode = XMLNode::openFileHelper( filePath, tag );
        NGenFunc::IncLoadCount();
        return xmlNode;
    }

    //
    //  DESC: Load the 2d vertex
    //  PARAM: node - passed in node
    //
    /*CVertex LoadVertex2d( const XMLNode & xmlNode )
    {
        CVertex vert2D;

        if( !xmlNode.isEmpty() )
        {
            if( xmlNode.isAttributeSet( "x" ) )
                vert2D.vert.x = std::atof( xmlNode.getAttribute( "x" ) );

            if( xmlNode.isAttributeSet( "y" ) )
                vert2D.vert.y = std::atof( xmlNode.getAttribute( "y" ) );

            if( xmlNode.isAttributeSet( "z" ) )
                vert2D.vert.z = std::atof( xmlNode.getAttribute( "z" ) );

            if( xmlNode.isAttributeSet( "u" ) )
                vert2D.uv.u = std::atof( xmlNode.getAttribute( "u" ) );

            if( xmlNode.isAttributeSet( "v" ) )
                vert2D.uv.v = std::atof( xmlNode.getAttribute( "v" ) );
        }

        return vert2D;

    }*/


    //
    //  DESC: Load the position
    //  PARAM: node - passed in node
    //
    CPoint<float> loadPosition( const XMLNode & xmlNode, bool & loaded )
    {
        CPoint<float> point;

        loaded = false;

        XMLNode positionNode = xmlNode.getChildNode( "position" );

        if( !positionNode.isEmpty() )
        {
            loaded = true;

            if( positionNode.isAttributeSet( "x" ) )
                point.x = std::atof( positionNode.getAttribute( "x" ) );

            if( positionNode.isAttributeSet( "y" ) )
                point.y = std::atof( positionNode.getAttribute( "y" ) );

            if( positionNode.isAttributeSet( "z" ) )
                point.z = std::atof( positionNode.getAttribute( "z" ) );
        }

        return point;

    }

    CPoint<float> loadPosition( const XMLNode & xmlNode )
    {
        bool dummy;
        return loadPosition( xmlNode, dummy );
    }


    //
    //  DESC: Load the direction
    //  PARAM: node - passed in node
    //
    CPoint<float> loadDirection( const XMLNode & xmlNode, bool & loaded )
    {
        CPoint<float> point;

        loaded = false;

        XMLNode directionNode = xmlNode.getChildNode( "direction" );

        if( !directionNode.isEmpty() )
        {
            loaded = true;

            if( directionNode.isAttributeSet( "x" ) )
                point.x = std::atof( directionNode.getAttribute( "x" ) );

            if( directionNode.isAttributeSet( "y" ) )
                point.y = std::atof( directionNode.getAttribute( "y" ) );

            if( directionNode.isAttributeSet( "z" ) )
                point.z = std::atof( directionNode.getAttribute( "z" ) );

            point.normalize();
        }

        return point;

    }

    CPoint<float> loadDirection( const XMLNode & xmlNode )
    {
        bool dummy;
        return loadDirection( xmlNode, dummy );
    }


    //
    //  DESC: Load the rotation
    //  PARAM: node - passed in node
    //
    CPoint<float> loadRotation( const XMLNode & xmlNode, bool & loaded )
    {
        CPoint<float> point;

        loaded = false;

        XMLNode rotationNode = xmlNode.getChildNode( "rotation" );

        if( !rotationNode.isEmpty() )
        {
            loaded = true;

            if( rotationNode.isAttributeSet( "x" ) )
                point.x = std::atof( rotationNode.getAttribute( "x" ) );

            if( rotationNode.isAttributeSet( "y" ) )
                point.y = std::atof( rotationNode.getAttribute( "y" ) );

            if( rotationNode.isAttributeSet( "z" ) )
                point.z = std::atof( rotationNode.getAttribute( "z" ) );
        }

        return point;

    }

    CPoint<float> loadRotation( const XMLNode & xmlNode )
    {
        bool dummy;
        return loadRotation( xmlNode, dummy );
    }


    //
    //  DESC: Load the scale
    //  PARAM: node - passed in node
    //
    CPoint<float> loadScale( const XMLNode & xmlNode, bool & loaded )
    {
        CPoint<float> point(1,1,1);

        loaded = false;

        XMLNode scaleNode = xmlNode.getChildNode( "scale" );
        if( !scaleNode.isEmpty() )
        {
            loaded = true;

            if( scaleNode.isAttributeSet( "uniform" ) )
                    point.set( std::atof( scaleNode.getAttribute( "uniform" ) ) );

            else
            {
                if( scaleNode.isAttributeSet( "x" ) )
                    point.x = std::atof( scaleNode.getAttribute( "x" ) );

                if( scaleNode.isAttributeSet( "y" ) )
                    point.y = std::atof( scaleNode.getAttribute( "y" ) );

                if( scaleNode.isAttributeSet( "z" ) )
                    point.z = std::atof( scaleNode.getAttribute( "z" ) );
            }
        }

        return point;

    }

    CPoint<float> loadScale( const XMLNode & xmlNode )
    {
        bool dummy;
        return loadScale( xmlNode, dummy );

    }


    //
    //  DESC: Load the color
    //  PARAM: node - passed in node
    //
    CColor<float> loadColor( const XMLNode & xmlNode, const CColor<float> & currentColor )
    {
        CColor<float> color( currentColor );

        XMLNode colorNode = xmlNode.getChildNode( "color" );
        if( !colorNode.isEmpty() )
        {
            if( colorNode.isAttributeSet( "r" ) )
                color.r = std::atof(colorNode.getAttribute( "r" ));

            if( colorNode.isAttributeSet( "g" ) )
                color.g = std::atof(colorNode.getAttribute( "g" ));

            if( colorNode.isAttributeSet( "b" ) )
                color.b = std::atof(colorNode.getAttribute( "b" ));

            if( colorNode.isAttributeSet( "a" ) )
                color.a = std::atof(colorNode.getAttribute( "a" ));

            // Convert if in RGBA format
            color.convert();
        }

        return color;

    }


    //
    //  DESC: Load the size
    //  PARAM: node - passed in node
    //
    CSize<int> loadSize( const XMLNode & xmlNode )
    {
        CSize<int> size;

        XMLNode sizeNode = xmlNode.getChildNode( "size" );
        if( sizeNode.isAttributeSet("width") )
            size.w = std::atoi(sizeNode.getAttribute( "width" ));

        if( sizeNode.isAttributeSet("height") )
            size.h = std::atoi(sizeNode.getAttribute( "height" ));

        return size;

    }


    //
    //  DESC: Load the rect
    //  PARAM: node - passed in node
    //
    CRect<int> loadRect( const XMLNode & xmlNode )
    {
        CRect<int> rect;

        XMLNode sizeNode = xmlNode.getChildNode( "rect" );
        if( sizeNode.isAttributeSet("x1") )
            rect.x1 = std::atoi(sizeNode.getAttribute( "x1" ));

        if( sizeNode.isAttributeSet("y1") )
            rect.y1 = std::atoi(sizeNode.getAttribute( "y1" ));

        if( sizeNode.isAttributeSet("x2") )
            rect.x2 = std::atoi(sizeNode.getAttribute( "x2" ));

        if( sizeNode.isAttributeSet("y2") )
            rect.y2 = std::atoi(sizeNode.getAttribute( "y2" ));

        return rect;

    }


    //
    //  DESC: Load the rotation
    //  PARAM: node - passed in node
    //
    /*pair<int,int> LoadDivisions( const XMLNode & xmlNode )
    {
        pair<int,int> divisions;

        if( xmlNode.isAttributeSet("rows") )
            divisions.first = std::atof(xmlNode.getAttribute( "rows" ));

        if( xmlNode.isAttributeSet("columns") )
            divisions.second = std::atof(xmlNode.getAttribute( "columns" ));

        return divisions;

    }*/


    //
    //  DESC: Load the horizontal alignment
    //  PARAM: node - passed in node
    //         horzAlignment - passed in default alignment
    //
    NDefs::EHorzAlignment loadHorzAlignment( const XMLNode & xmlNode, NDefs::EHorzAlignment horzAlignment )
    {
        NDefs::EHorzAlignment horzAlign = horzAlignment;

        if( xmlNode.isAttributeSet( "horzAlign" ) )
        {
            std::string horzAlignStr = xmlNode.getAttribute( "horzAlign" );
            if( horzAlignStr == "left" )
                horzAlign = NDefs::EHA_HORZ_LEFT;

            else if( horzAlignStr == "center" )
                horzAlign = NDefs::EHA_HORZ_CENTER;

            else if( horzAlignStr == "right" )
                horzAlign = NDefs::EHA_HORZ_RIGHT;
        }

        return horzAlign;

    }


    //
    //  DESC: Load the vertical alignment
    //  PARAM: node - passed in node
    //         horzAlignment - passed in default alignment
    //
    NDefs::EVertAlignment loadVertAlignment( const XMLNode & xmlNode, NDefs::EVertAlignment vertAlignment )
    {
        NDefs::EVertAlignment vertAlign = vertAlignment;

        if( xmlNode.isAttributeSet( "vertAlign" ) )
        {
            std::string vertAlignStr = xmlNode.getAttribute( "vertAlign" );
            if( vertAlignStr == "top" )
                vertAlign = NDefs::EVA_VERT_TOP;

            else if( vertAlignStr == "center" )
                vertAlign = NDefs::EVA_VERT_CENTER;

            else if( vertAlignStr == "bottom" )
                vertAlign = NDefs::EVA_VERT_BOTTOM;
        }

        return vertAlign;

    }


    //
    //  DESC: Load the dynamic offset
    //  PARAM: node - passed in node
    //         dynamicOffset - bitmask to set
    //         dynamicOffsetPt - point to set
    //
    CDynamicOffset loadDynamicOffset( const XMLNode & xmlNode )
    {
        CDynamicOffset dynamicOffset;

        XMLNode dynamicOffsetNode = xmlNode.getChildNode( "dynamicOffset" );

        if( !dynamicOffsetNode.isEmpty() )
        {
            if( dynamicOffsetNode.isAttributeSet( "left" ) )
            {
                dynamicOffset.AndBitMask( CDynamicOffset::EDO_LEFT );
                dynamicOffset.SetX( std::atof( dynamicOffsetNode.getAttribute( "left" ) ) );
            }
            else if( dynamicOffsetNode.isAttributeSet( "right" ) )
            {
                dynamicOffset.AndBitMask( CDynamicOffset::EDO_RIGHT );
                dynamicOffset.SetX( std::atof( dynamicOffsetNode.getAttribute( "right" ) ) );
            }
            else if( dynamicOffsetNode.isAttributeSet( "horzCenter" ) )
            {
                dynamicOffset.AndBitMask( CDynamicOffset::EDO_HORZ_CENTER );
                dynamicOffset.SetX( std::atof( dynamicOffsetNode.getAttribute( "horzCenter" ) ) );
            }

            if( dynamicOffsetNode.isAttributeSet( "top" ) )
            {
                dynamicOffset.AndBitMask( CDynamicOffset::EDO_TOP );
                dynamicOffset.SetY( std::atof( dynamicOffsetNode.getAttribute( "top" ) ) );
            }

            else if( dynamicOffsetNode.isAttributeSet( "bottom" ) )
            {
                dynamicOffset.AndBitMask( CDynamicOffset::EDO_BOTTOM );
                dynamicOffset.SetY( std::atof( dynamicOffsetNode.getAttribute( "bottom" ) ) );
            }
            else if( dynamicOffsetNode.isAttributeSet( "vertCenter" ) )
            {
                dynamicOffset.AndBitMask( CDynamicOffset::EDO_VERT_CENTER );
                dynamicOffset.SetX( std::atof( dynamicOffsetNode.getAttribute( "vertCenter" ) ) );
            }
        }

        return dynamicOffset;

    }


    //
    //  DESC: Throw if the node has an attribute that is not in the
    //        allowed list
    //
    void checkAttributes( const XMLNode & xmlNode, std::initializer_list<const char *> allowed, const std::string & context )
    {
        for( int i = 0; i < xmlNode.nAttribute(); ++i )
        {
            const char * name = xmlNode.getAttributeName( i );
            bool found = false;

            for( const char * allowedName : allowed )
            {
                if( std::strcmp( name, allowedName ) == 0 )
                    found = true;
            }

            if( !found )
            {
                throw NExcept::CCriticalException( "XML Parse Error!",
                    NGenFunc::FormatString( "Unknown attribute \"%s\" on <%s> (%s).\n\n%s\nLine: %d",
                        name, xmlNode.getName(), context, __FUNCTION__, __LINE__ ) );
            }
        }
    }


    //
    //  DESC: Throw if the node has a child element that is not in the
    //        allowed list
    //
    void checkChildren( const XMLNode & xmlNode, std::initializer_list<const char *> allowed, const std::string & context )
    {
        for( int i = 0; i < xmlNode.nChildNode(); ++i )
        {
            const char * name = xmlNode.getChildNode( i ).getName();
            bool found = false;

            for( const char * allowedName : allowed )
            {
                if( std::strcmp( name, allowedName ) == 0 )
                    found = true;
            }

            if( !found )
            {
                throw NExcept::CCriticalException( "XML Parse Error!",
                    NGenFunc::FormatString( "Unknown element <%s> in <%s> (%s).\n\n%s\nLine: %d",
                        name, xmlNode.getName(), context, __FUNCTION__, __LINE__ ) );
            }
        }
    }


    //
    //  DESC: Load a "true"/"false" attribute, or the default when it
    //        is not set
    //
    bool loadBool( const XMLNode & xmlNode, const char * name, bool defaultValue, const std::string & context )
    {
        bool value = defaultValue;

        if( xmlNode.isAttributeSet( name ) )
        {
            const char * str = xmlNode.getAttribute( name );

            if( std::strcmp( str, "true" ) == 0 )
            {
                value = true;
            }
            else if( std::strcmp( str, "false" ) == 0 )
            {
                value = false;
            }
            else
            {
                throw NExcept::CCriticalException( "XML Parse Error!",
                    NGenFunc::FormatString( "Attribute \"%s\" must be true or false, not \"%s\" (%s).\n\n%s\nLine: %d",
                        name, str, context, __FUNCTION__, __LINE__ ) );
            }
        }

        return value;
    }


    //
    //  DESC: Load a number within [minValue, maxValue], or the default
    //        when it is not set
    //
    float loadFloat( const XMLNode & xmlNode, const char * name, float defaultValue, float minValue, float maxValue, const std::string & context )
    {
        float value = defaultValue;

        if( xmlNode.isAttributeSet( name ) )
        {
            const char * str = xmlNode.getAttribute( name );
            char * pEnd = nullptr;
            value = std::strtof( str, &pEnd );

            if( (pEnd == str) || (*pEnd != '\0') )
            {
                throw NExcept::CCriticalException( "XML Parse Error!",
                    NGenFunc::FormatString( "Attribute \"%s\" must be a number, not \"%s\" (%s).\n\n%s\nLine: %d",
                        name, str, context, __FUNCTION__, __LINE__ ) );
            }

            // Written so NaN fails too
            if( !((value >= minValue) && (value <= maxValue)) )
            {
                throw NExcept::CCriticalException( "XML Parse Error!",
                    NGenFunc::FormatString( "Attribute \"%s\" must be between %g and %g, not %s (%s).\n\n%s\nLine: %d",
                        name, minValue, maxValue, str, context, __FUNCTION__, __LINE__ ) );
            }
        }

        return value;
    }

    //
    //  DESC: Load a whole number within [minValue, maxValue], or the default when it is not set
    //
    int loadInt( const XMLNode & xmlNode, const char * name, int defaultValue, int minValue, int maxValue, const std::string & context )
    {
        int value = defaultValue;

        if( xmlNode.isAttributeSet( name ) )
        {
            const char * str = xmlNode.getAttribute( name );
            char * pEnd = nullptr;
            const long number = std::strtol( str, &pEnd, 10 );

            if( (pEnd == str) || (*pEnd != '\0') )
            {
                throw NExcept::CCriticalException( "XML Parse Error!",
                    NGenFunc::FormatString( "Attribute \"%s\" must be a whole number, not \"%s\" (%s).\n\n%s\nLine: %d",
                        name, str, context, __FUNCTION__, __LINE__ ) );
            }

            if( (number < minValue) || (number > maxValue) )
            {
                throw NExcept::CCriticalException( "XML Parse Error!",
                    NGenFunc::FormatString( "Attribute \"%s\" must be between %d and %d, not %s (%s).\n\n%s\nLine: %d",
                        name, minValue, maxValue, str, context, __FUNCTION__, __LINE__ ) );
            }

            value = (int)number;
        }

        return value;
    }


    //
    //  DESC: Load 32 bits written in decimal or 0x hex, or the default when
    //        it is not set
    //
    uint32_t loadBits( const XMLNode & xmlNode, const char * name, uint32_t defaultValue, const std::string & context )
    {
        uint32_t value = defaultValue;

        if( xmlNode.isAttributeSet( name ) )
        {
            const char * str = xmlNode.getAttribute( name );
            const bool hex = (str[0] == '0') && ((str[1] == 'x') || (str[1] == 'X'));
            const char * pDigits = hex ? (str + 2) : str;
            char * pEnd = nullptr;
            const unsigned long long number = std::strtoull( pDigits, &pEnd, hex ? 16 : 10 );

            // strtoull takes a sign and spaces, so require a digit first
            const bool isDigit = hex ? (std::isxdigit( (unsigned char)pDigits[0] ) != 0) : (std::isdigit( (unsigned char)pDigits[0] ) != 0);

            if( !isDigit || (*pEnd != '\0') || (number > 0xFFFFFFFFull) )
            {
                throw NExcept::CCriticalException( "XML Parse Error!",
                    NGenFunc::FormatString( "Attribute \"%s\" must be a 32 bit number in decimal or 0x hex, not \"%s\" (%s).\n\n%s\nLine: %d",
                        name, str, context, __FUNCTION__, __LINE__ ) );
            }

            value = (uint32_t)number;
        }

        return value;
    }

}

