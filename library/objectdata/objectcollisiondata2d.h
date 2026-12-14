
//
//  FILE:  objectcollisiondata2d.h
//  DESC:  Class containing the 2D object's collision data
//

#ifndef __object_collision_data_2d_h__
#define __object_collision_data_2d_h__

// Game lib dependencies
#include <common/defs.h>
#include <common/point.h>
#include <common/rect.h>
#include <common/size.h>

// Standard lib dependencies
#include <cstdint>
#include <string>
#include <vector>
#include <span>

// Forward Declarations
struct XMLNode;

class CObjectCollisionData2D
{
public:

    // Constructor
    CObjectCollisionData2D();

    // Load the object's <collision>, which replaces the default's. Context
    // names the object in the load errors.
    void loadFromXML( const XMLNode & objectXMLNode, const std::string & context );

    // Convert the shapes to model space (centered, Y up) and set the broad
    // phase radius, once the object's size is known
    void createFromData( const CSize<int> & size, const std::string & context );

    // Is there collision data
    bool isActive() const;

    // Get the shape type
    NDefs::ECollisionType getType() const;

    // Get the collision filter
    uint32_t getFilterCategoryBits() const;
    uint32_t getFilterMaskBits() const;

    // Does a hit send the collision signal
    bool isCollisionSignal() const;

    // Get the broad phase radius, squared, in the object's own units
    float getRadiusSquared() const;

    // Does a polygon also test for a shape inside it
    bool isOptionalPointCheck() const;

    // Get the points in model space: a point list's points, a line list's
    // head and tail pairs, or every polygon's points one after another
    std::span<const CPoint<float>> getPoints() const;

    // Get where each polygon's points end in getPoints()
    std::span<const uint16_t> getPolygonEnds() const;

    // Get the rects in model space (x1, y1 the top left, Y up)
    std::span<const CRect<float>> getRects() const;

private:

    // Back to no collision
    void reset();

    // Load the radius attributes of the shape node
    void loadRadiusFromXML( const XMLNode & shapeXMLNode, const std::string & context );

    // Load the shapes
    void loadPointsFromXML( const XMLNode & shapeXMLNode, const std::string & context );
    void loadLinesFromXML( const XMLNode & shapeXMLNode, const std::string & context );
    void loadRectsFromXML( const XMLNode & shapeXMLNode, const std::string & context );
    void loadPolygonsFromXML( const XMLNode & shapeXMLNode, const std::string & context );

    // Load the x, y, z of a <point>
    CPoint<float> loadPointFromXML( const XMLNode & pointXMLNode, const std::string & context );

private:

    // Shape type
    NDefs::ECollisionType m_type;

    // Collision filter
    uint32_t m_filterCategoryBits;
    uint32_t m_filterMaskBits;

    // Send the collision signal on a hit
    bool m_collisionSignal;

    // The radius from the radius attribute (squared, -1 when not set), from
    // the visual size, and the modifier added to the unsquared radius
    float m_radiusSquared;
    bool m_radiusFromVisual;
    float m_radiusModifier;

    // Shape options
    bool m_pointsToModelView;
    bool m_optionalPointCheck;
    bool m_rectFromVisual;
    bool m_rectAsSizeModifier;
    bool m_rectToModelView;

    // The shapes. One shape type uses the points, so lines and polygons share them.
    std::vector<CPoint<float>> m_pointVec;
    std::vector<uint16_t> m_polygonEndVec;
    std::vector<CRect<float>> m_rectVec;
};

#endif
