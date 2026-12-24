
//
//  FILE:  objectcollisiondata2d.cpp
//  DESC:  Class containing the 2D object's collision data
//

// Physical component dependency
#include <objectdata/objectcollisiondata2d.h>

// Game lib dependencies
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>
#include <cmath>
#include <cfloat>
#include <algorithm>

//
//  DESC: Constructor
//
CObjectCollisionData2D::CObjectCollisionData2D()
{
    reset();
}


//
//  DESC: Back to no collision
//
void CObjectCollisionData2D::reset()
{
    m_type = NDefs::ECT_NULL;
    m_filterCategoryBits = 0x00000001;
    m_filterMaskBits = 0xFFFFFFFF;
    m_collisionSignal = false;
    m_radiusSquared = -1;
    m_radiusFromVisual = false;
    m_radiusModifier = 0;
    m_pointsToModelView = false;
    m_optionalPointCheck = false;
    m_rectFromVisual = false;
    m_rectAsSizeModifier = false;
    m_rectToModelView = false;
    m_pointVec.clear();
    m_polygonEndVec.clear();
    m_rectVec.clear();
}


//
//  DESC: Load the object's <collision>, which replaces the default's
//  PARAM: const XMLNode & objectXMLNode - the object's node
//         const std::string & context - names the object in the load errors
//
void CObjectCollisionData2D::loadFromXML( const XMLNode & objectXMLNode, const std::string & context )
{
    const XMLNode collisionXMLNode = objectXMLNode.getChildNode( "collision" );

    if( !collisionXMLNode.isEmpty() )
    {
        reset();

        NParseHelper::checkAttributes( collisionXMLNode, {"filterCategoryBits", "filterMaskBits", "collisionSignal"}, context );
        m_filterCategoryBits = NParseHelper::loadBits( collisionXMLNode, "filterCategoryBits", m_filterCategoryBits, context );
        m_filterMaskBits = NParseHelper::loadBits( collisionXMLNode, "filterMaskBits", m_filterMaskBits, context );
        m_collisionSignal = NParseHelper::loadBool( collisionXMLNode, "collisionSignal", m_collisionSignal, context );

        // The shape is the one element
        if( collisionXMLNode.nChildNode() != 1 )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "<collision> takes one lineList, rectList, circle, pointList or polygonList, not %d elements (%s).\n\n%s\nLine: %d",
                    collisionXMLNode.nChildNode(), context, __FUNCTION__, __LINE__ ) );
        }

        const XMLNode shapeXMLNode = collisionXMLNode.getChildNode( 0 );
        const char * pShapeName = shapeXMLNode.getName();

        if( std::strcmp( pShapeName, "pointList" ) == 0 )
        {
            NParseHelper::checkAttributes( shapeXMLNode, {"radius", "radiusFromVisual", "radiusModifier", "pointsToModelView"}, context );
            m_type = NDefs::ECT_POINT;
            loadPointsFromXML( shapeXMLNode, context );
        }
        else if( std::strcmp( pShapeName, "circle" ) == 0 )
        {
            NParseHelper::checkAttributes( shapeXMLNode, {"radius", "radiusFromVisual", "radiusModifier"}, context );
            m_type = NDefs::ECT_CIRCLE;

            if( shapeXMLNode.nChildNode() != 0 )
            {
                throw NExcept::CCriticalException( "Collision Load Error!",
                    NGenFunc::FormatString( "<circle> takes no elements (%s).\n\n%s\nLine: %d",
                        context, __FUNCTION__, __LINE__ ) );
            }
        }
        else if( std::strcmp( pShapeName, "lineList" ) == 0 )
        {
            NParseHelper::checkAttributes( shapeXMLNode, {"radius", "radiusFromVisual", "radiusModifier", "pointsToModelView"}, context );
            m_type = NDefs::ECT_LINE;
            loadLinesFromXML( shapeXMLNode, context );
        }
        else if( std::strcmp( pShapeName, "rectList" ) == 0 )
        {
            NParseHelper::checkAttributes( shapeXMLNode,
                {"radius", "radiusFromVisual", "radiusModifier", "rectFromVisual", "rectAsSizeModifier", "rectToModelView"}, context );
            m_type = NDefs::ECT_RECT;
            loadRectsFromXML( shapeXMLNode, context );
        }
        else if( std::strcmp( pShapeName, "polygonList" ) == 0 )
        {
            NParseHelper::checkAttributes( shapeXMLNode,
                {"radius", "radiusFromVisual", "radiusModifier", "pointsToModelView", "optionalPointCheck"}, context );
            m_type = NDefs::ECT_POLYGON;
            loadPolygonsFromXML( shapeXMLNode, context );
        }
        else
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "Unknown <collision> element <%s>, expected lineList, rectList, circle, pointList or polygonList (%s).\n\n%s\nLine: %d",
                    pShapeName, context, __FUNCTION__, __LINE__ ) );
        }

        loadRadiusFromXML( shapeXMLNode, context );
    }
}


//
//  DESC: Load the radius attributes of the shape node
//
void CObjectCollisionData2D::loadRadiusFromXML( const XMLNode & shapeXMLNode, const std::string & context )
{
    m_radiusFromVisual = NParseHelper::loadBool( shapeXMLNode, "radiusFromVisual", false, context );
    m_radiusModifier = NParseHelper::loadFloat( shapeXMLNode, "radiusModifier", 0, -FLT_MAX, FLT_MAX, context );

    // Every shape needs the broad phase radius: one way to set it, not both
    if( static_cast<bool>(shapeXMLNode.isAttributeSet( "radius" )) == m_radiusFromVisual )
    {
        throw NExcept::CCriticalException( "Collision Load Error!",
            NGenFunc::FormatString( "<%s> needs radius or radiusFromVisual=\"true\", but not both (%s).\n\n%s\nLine: %d",
                shapeXMLNode.getName(), context, __FUNCTION__, __LINE__ ) );
    }

    // The radius is kept squared
    if( !m_radiusFromVisual )
    {
        const float radius = NParseHelper::loadFloat( shapeXMLNode, "radius", 0, 0, FLT_MAX, context );
        m_radiusSquared = radius * radius;
    }
}


//
//  DESC: Load the point list
//
void CObjectCollisionData2D::loadPointsFromXML( const XMLNode & shapeXMLNode, const std::string & context )
{
    m_pointsToModelView = NParseHelper::loadBool( shapeXMLNode, "pointsToModelView", false, context );

    for( int i = 0; i < shapeXMLNode.nChildNode(); ++i )
    {
        const XMLNode pointXMLNode = shapeXMLNode.getChildNode( i );

        if( std::strcmp( pointXMLNode.getName(), "point" ) != 0 )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "<pointList> takes <point> elements, not <%s> (%s).\n\n%s\nLine: %d",
                    pointXMLNode.getName(), context, __FUNCTION__, __LINE__ ) );
        }

        m_pointVec.push_back( loadPointFromXML( pointXMLNode, context ) );
    }

    if( m_pointVec.empty() )
    {
        throw NExcept::CCriticalException( "Collision Load Error!",
            NGenFunc::FormatString( "<pointList> needs at least one <point> (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Load the line list. Each line adds its head and tail point.
//
void CObjectCollisionData2D::loadLinesFromXML( const XMLNode & shapeXMLNode, const std::string & context )
{
    m_pointsToModelView = NParseHelper::loadBool( shapeXMLNode, "pointsToModelView", false, context );

    for( int i = 0; i < shapeXMLNode.nChildNode(); ++i )
    {
        const XMLNode lineXMLNode = shapeXMLNode.getChildNode( i );

        if( std::strcmp( lineXMLNode.getName(), "line" ) != 0 )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "<lineList> takes <line> elements, not <%s> (%s).\n\n%s\nLine: %d",
                    lineXMLNode.getName(), context, __FUNCTION__, __LINE__ ) );
        }

        NParseHelper::checkAttributes( lineXMLNode, {}, context );

        if( (lineXMLNode.nChildNode() != 2) || (lineXMLNode.nChildNode( "point" ) != 2) )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "A <line> takes two <point> elements, its head and tail (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }

        m_pointVec.push_back( loadPointFromXML( lineXMLNode.getChildNode( 0 ), context ) );
        m_pointVec.push_back( loadPointFromXML( lineXMLNode.getChildNode( 1 ), context ) );
    }

    if( m_pointVec.empty() )
    {
        throw NExcept::CCriticalException( "Collision Load Error!",
            NGenFunc::FormatString( "<lineList> needs at least one <line> (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Load the rect list
//
void CObjectCollisionData2D::loadRectsFromXML( const XMLNode & shapeXMLNode, const std::string & context )
{
    m_rectFromVisual = NParseHelper::loadBool( shapeXMLNode, "rectFromVisual", false, context );
    m_rectAsSizeModifier = NParseHelper::loadBool( shapeXMLNode, "rectAsSizeModifier", false, context );
    m_rectToModelView = NParseHelper::loadBool( shapeXMLNode, "rectToModelView", false, context );

    if( m_rectAsSizeModifier && !m_rectFromVisual )
    {
        throw NExcept::CCriticalException( "Collision Load Error!",
            NGenFunc::FormatString( "rectAsSizeModifier needs rectFromVisual=\"true\" (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    if( m_rectToModelView && m_rectFromVisual )
    {
        throw NExcept::CCriticalException( "Collision Load Error!",
            NGenFunc::FormatString( "rectToModelView and rectFromVisual can't both be set (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    for( int i = 0; i < shapeXMLNode.nChildNode(); ++i )
    {
        const XMLNode rectXMLNode = shapeXMLNode.getChildNode( i );

        if( std::strcmp( rectXMLNode.getName(), "rect" ) != 0 )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "<rectList> takes <rect> elements, not <%s> (%s).\n\n%s\nLine: %d",
                    rectXMLNode.getName(), context, __FUNCTION__, __LINE__ ) );
        }

        NParseHelper::checkAttributes( rectXMLNode, {"x1", "y1", "x2", "y2"}, context );

        m_rectVec.emplace_back(
            NParseHelper::loadFloat( rectXMLNode, "x1", 0, -FLT_MAX, FLT_MAX, context ),
            NParseHelper::loadFloat( rectXMLNode, "y1", 0, -FLT_MAX, FLT_MAX, context ),
            NParseHelper::loadFloat( rectXMLNode, "x2", 0, -FLT_MAX, FLT_MAX, context ),
            NParseHelper::loadFloat( rectXMLNode, "y2", 0, -FLT_MAX, FLT_MAX, context ) );
    }

    // A rect from the visual size takes no rects, unless they modify its size
    if( m_rectFromVisual && !m_rectAsSizeModifier )
    {
        if( !m_rectVec.empty() )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "<rectList rectFromVisual=\"true\"> takes no <rect> unless rectAsSizeModifier=\"true\" (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }
    }
    else if( m_rectVec.empty() )
    {
        throw NExcept::CCriticalException( "Collision Load Error!",
            NGenFunc::FormatString( "<rectList> needs at least one <rect> (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Load the polygon list. The polygons' points go one after another.
//
void CObjectCollisionData2D::loadPolygonsFromXML( const XMLNode & shapeXMLNode, const std::string & context )
{
    m_pointsToModelView = NParseHelper::loadBool( shapeXMLNode, "pointsToModelView", false, context );
    m_optionalPointCheck = NParseHelper::loadBool( shapeXMLNode, "optionalPointCheck", false, context );

    for( int i = 0; i < shapeXMLNode.nChildNode(); ++i )
    {
        const XMLNode polygonXMLNode = shapeXMLNode.getChildNode( i );

        if( std::strcmp( polygonXMLNode.getName(), "polygon" ) != 0 )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "<polygonList> takes <polygon> elements, not <%s> (%s).\n\n%s\nLine: %d",
                    polygonXMLNode.getName(), context, __FUNCTION__, __LINE__ ) );
        }

        NParseHelper::checkAttributes( polygonXMLNode, {}, context );

        if( (polygonXMLNode.nChildNode() < 3) || (polygonXMLNode.nChildNode( "point" ) != polygonXMLNode.nChildNode()) )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "A <polygon> takes three or more <point> elements and nothing else (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }

        for( int j = 0; j < polygonXMLNode.nChildNode(); ++j )
            m_pointVec.push_back( loadPointFromXML( polygonXMLNode.getChildNode( j ), context ) );

        if( m_pointVec.size() > UINT16_MAX )
        {
            throw NExcept::CCriticalException( "Collision Load Error!",
                NGenFunc::FormatString( "<polygonList> has more than %d points (%s).\n\n%s\nLine: %d",
                    UINT16_MAX, context, __FUNCTION__, __LINE__ ) );
        }

        m_polygonEndVec.push_back( (uint16_t)m_pointVec.size() );
    }

    if( m_polygonEndVec.empty() )
    {
        throw NExcept::CCriticalException( "Collision Load Error!",
            NGenFunc::FormatString( "<polygonList> needs at least one <polygon> (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Load the x, y, z of a <point>
//
CPoint<float> CObjectCollisionData2D::loadPointFromXML( const XMLNode & pointXMLNode, const std::string & context )
{
    NParseHelper::checkAttributes( pointXMLNode, {"x", "y", "z"}, context );

    return CPoint<float>(
        NParseHelper::loadFloat( pointXMLNode, "x", 0, -FLT_MAX, FLT_MAX, context ),
        NParseHelper::loadFloat( pointXMLNode, "y", 0, -FLT_MAX, FLT_MAX, context ),
        NParseHelper::loadFloat( pointXMLNode, "z", 0, -FLT_MAX, FLT_MAX, context ) );
}


//
//  DESC: Convert the shapes to model space (centered, Y up) and set the
//        broad phase radius, once the object's size is known
//  PARAM: const CSize<int> & size - the object's size
//         const std::string & context - names the object in the load errors
//
void CObjectCollisionData2D::createFromData( const CSize<int> & size, const std::string & context )
{
    if( isActive() )
    {
        const float halfW = (float)size.w / 2;
        const float halfH = (float)size.h / 2;

        // The circle around the art: half the diagonal, squared
        if( m_radiusFromVisual )
            m_radiusSquared = (halfW * halfW) + (halfH * halfH);

        // The modifier is added to the unsquared radius
        if( m_radiusModifier != 0 )
        {
            const float radius = std::max( std::sqrt( m_radiusSquared ) + m_radiusModifier, 0.f );
            m_radiusSquared = radius * radius;
        }

        // Points given in art pixels from the top left
        if( m_pointsToModelView )
        {
            for( auto & point : m_pointVec )
            {
                point.x = point.x - halfW;
                point.y = halfH - point.y;
            }
        }

        if( m_rectFromVisual )
        {
            if( m_rectAsSizeModifier )
            {
                // Each rect grows the visual rect by its values
                for( auto & rect : m_rectVec )
                    rect = CRect<float>( -(halfW + rect.x1), halfH + rect.y1, halfW + rect.x2, -(halfH + rect.y2) );
            }
            else
            {
                m_rectVec.emplace_back( -halfW, halfH, halfW, -halfH );
            }
        }
        else if( m_rectToModelView )
        {
            for( auto & rect : m_rectVec )
                rect = CRect<float>( rect.x1 - halfW, halfH - rect.y1, rect.x2 - halfW, halfH - rect.y2 );
        }

        // The rect tests need x1 left of x2 and y1 above y2
        for( const auto & rect : m_rectVec )
        {
            if( (rect.x1 > rect.x2) || (rect.y1 < rect.y2) )
            {
                throw NExcept::CCriticalException( "Collision Load Error!",
                    NGenFunc::FormatString( "A collision rect is inside out (x1 %g, y1 %g, x2 %g, y2 %g); x1 must be left of x2 and y1 above y2 (%s).\n\n%s\nLine: %d",
                        rect.x1, rect.y1, rect.x2, rect.y2, context, __FUNCTION__, __LINE__ ) );
            }
        }
    }
}


//
//  DESC: Is there collision data
//
bool CObjectCollisionData2D::isActive() const
{
    return (m_type != NDefs::ECT_NULL);
}


//
//  DESC: Get the shape type
//
NDefs::ECollisionType CObjectCollisionData2D::getType() const
{
    return m_type;
}


//
//  DESC: Get the collision filter
//
uint32_t CObjectCollisionData2D::getFilterCategoryBits() const
{
    return m_filterCategoryBits;
}

uint32_t CObjectCollisionData2D::getFilterMaskBits() const
{
    return m_filterMaskBits;
}


//
//  DESC: Does a hit send the collision signal
//
bool CObjectCollisionData2D::isCollisionSignal() const
{
    return m_collisionSignal;
}


//
//  DESC: Get the broad phase radius, squared, in the object's own units
//
float CObjectCollisionData2D::getRadiusSquared() const
{
    return m_radiusSquared;
}


//
//  DESC: Does a polygon also test for a shape inside it
//
bool CObjectCollisionData2D::isOptionalPointCheck() const
{
    return m_optionalPointCheck;
}


//
//  DESC: Get the points in model space
//
std::span<const CPoint<float>> CObjectCollisionData2D::getPoints() const
{
    return m_pointVec;
}


//
//  DESC: Get where each polygon's points end in getPoints()
//
std::span<const uint16_t> CObjectCollisionData2D::getPolygonEnds() const
{
    return m_polygonEndVec;
}


//
//  DESC: Get the rects in model space
//
std::span<const CRect<float>> CObjectCollisionData2D::getRects() const
{
    return m_rectVec;
}
