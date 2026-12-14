
//
//  FILE:  objectphysicsdata2d.h
//  DESC:  Class containing the 2D object's physics data
//

#ifndef __object_physics_data_2d_h__
#define __object_physics_data_2d_h__

// Game lib dependencies
#include <common/point.h>
#include <common/size.h>

// Box2D lib dependencies
#include <box2d/types.h>

// Standard lib dependencies
#include <cstdint>
#include <string>
#include <vector>

// Forward Declarations
struct XMLNode;

class CObjectPhysicsData2D
{
public:

    // Fixture shapes. A chain isn't a Box2D shape type, so these aren't b2ShapeType.
    enum class EShape
    {
        NONE,
        CIRCLE,
        POLYGON,
        EDGE,
        CHAIN
    };

    // One fixture of the body
    class CFixture
    {
    public:

        // Shape of the fixture
        EShape m_shape = EShape::NONE;

        // Radius of a circle, in pixels
        float m_radius = 0;

        // How much drag this fixture has on another
        float m_friction = 0.2f;

        // How much the fixture resists movement
        float m_density = 0.2f;

        // The fraction of velocity kept after a hit
        float m_restitution = 0.2f;

        // Amount to adjust the top, bottom, left, and right side of a polygon
        // built from the object's size. A positive mod grows that side.
        float m_topMod = 0;
        float m_bottomMod = 0;
        float m_leftMod = 0;
        float m_rightMod = 0;

        // Is a chain a loop
        bool m_chainLoop = false;

        // A sensor reports contacts but doesn't react to them
        bool m_sensor = false;

        // Collision filter
        uint32_t m_filterCategoryBits = 0x00000001;
        uint32_t m_filterMaskBits = 0xFFFFFFFF;
        int m_filterGroupIndex = 0;

        // The verts as loaded: art pixels from the top left, Y down
        std::vector<CPoint<float>> m_vertVec;

        // The verts in model space (pixels, centered, Y up), set by createFromData().
        // A polygon with no verts gets the corners of its sized rect.
        std::vector<CPoint<float>> m_modelVertVec;
    };

    // Load the object's <physics>. The body attributes override the default's
    // and the fixtures update the default's in order. Context names the object
    // in the load errors.
    void loadFromXML( const XMLNode & objectXMLNode, const std::string & context );

    // Check the fixtures of a body and convert their verts to model space,
    // once the object's size is known
    void createFromData( const CSize<int> & size, const std::string & context );

    // Does the object have a body
    bool isActive() const;

    // Get the physics world name
    const std::string & getWorld() const;

    // Get the body type
    b2BodyType getBodyType() const;

    // Get the damping
    float getLinearDamping() const;
    float getAngularDamping() const;

    // Is the rotation fixed
    bool isRotationFixed() const;

    // Get the fixtures
    const std::vector<CFixture> & getFixtureVec() const;

private:

    // Load a fixture's verts, collision filter, and size mods
    void loadFixtureChildrenFromXML( const XMLNode & fixtureXMLNode, CFixture & fixture, const std::string & context );

    // Check a fixture and set its model space verts
    void createFixtureFromData( CFixture & fixture, int index, const CSize<int> & size, const std::string & context );

private:

    // Physics world name
    std::string m_world;

    // Is there a body. Set by the body type attribute.
    bool m_active = false;

    // Body type
    b2BodyType m_bodyType = b2_staticBody;

    // The constant deceleration of movement and rotation
    float m_linearDamping = 0;
    float m_angularDamping = 0;

    // Prevent the physics from rotating the body
    bool m_fixedRotation = false;

    // The fixtures
    std::vector<CFixture> m_fixtureVec;
};

#endif
