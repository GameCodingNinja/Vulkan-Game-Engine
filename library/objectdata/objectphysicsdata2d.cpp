
//
//  FILE:  objectphysicsdata2d.cpp
//  DESC:  Class containing the 2D object's physics data
//

// Physical component dependency
#include <objectdata/objectphysicsdata2d.h>

// Game lib dependencies
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Box2D lib dependencies
#include <box2d/collision.h>

// Standard lib dependencies
#include <cstring>
#include <cfloat>
#include <climits>
#include <array>

namespace
{
    // Body type and fixture shape names. Index 0 of the shapes is NONE.
    constexpr std::array<std::pair<const char *, b2BodyType>, 3> BODY_TYPES =
        {{ {"static", b2_staticBody}, {"kinematic", b2_kinematicBody}, {"dynamic", b2_dynamicBody} }};

    constexpr std::array<const char *, 5> SHAPE_NAMES =
        { "", "circle", "polygon", "edge", "chain" };

    //
    //  DESC: Throw a physics load error
    //
    [[noreturn]] void ThrowLoadError( const std::string & msg )
    {
        throw NExcept::CCriticalException( "Physics Load Error!", msg );
    }
}


//
//  DESC: Load the object's <physics>. The body attributes override the
//        default's and the fixtures update the default's in order.
//  PARAM: const XMLNode & objectXMLNode - the object's node
//         const std::string & context - names the object in the load errors
//
void CObjectPhysicsData2D::loadFromXML( const XMLNode & objectXMLNode, const std::string & context )
{
    const XMLNode physicsXMLNode = objectXMLNode.getChildNode( "physics" );

    if( !physicsXMLNode.isEmpty() )
    {
        NParseHelper::checkAttributes( physicsXMLNode, {"world"}, context );
        NParseHelper::checkChildren( physicsXMLNode, {"body", "fixtureList"}, context );

        if( physicsXMLNode.isAttributeSet( "world" ) )
            m_world = physicsXMLNode.getAttribute( "world" );

        const XMLNode bodyXMLNode = physicsXMLNode.getChildNode( "body" );
        if( !bodyXMLNode.isEmpty() )
        {
            NParseHelper::checkAttributes( bodyXMLNode, {"type", "linearDamping", "angularDamping", "fixedRotation"}, context );

            // The body type makes the object a physics object
            if( bodyXMLNode.isAttributeSet( "type" ) )
            {
                const char * pType = bodyXMLNode.getAttribute( "type" );
                bool found = false;

                for( auto & [pName, type] : BODY_TYPES )
                {
                    if( std::strcmp( pType, pName ) == 0 )
                    {
                        m_bodyType = type;
                        found = true;
                    }
                }

                if( !found )
                {
                    ThrowLoadError( NGenFunc::FormatString( "Unknown <body type=\"%s\">, expected static, kinematic or dynamic (%s).\n\n%s\nLine: %d",
                        pType, context, __FUNCTION__, __LINE__ ) );
                }

                m_active = true;
            }

            m_linearDamping = NParseHelper::loadFloat( bodyXMLNode, "linearDamping", m_linearDamping, 0, FLT_MAX, context );
            m_angularDamping = NParseHelper::loadFloat( bodyXMLNode, "angularDamping", m_angularDamping, 0, FLT_MAX, context );
            m_fixedRotation = NParseHelper::loadBool( bodyXMLNode, "fixedRotation", m_fixedRotation, context );
        }

        const XMLNode fixtureListXMLNode = physicsXMLNode.getChildNode( "fixtureList" );
        if( !fixtureListXMLNode.isEmpty() )
        {
            NParseHelper::checkAttributes( fixtureListXMLNode, {}, context );
            NParseHelper::checkChildren( fixtureListXMLNode, {"fixture"}, context );

            // A fixture past the default's adds one
            if( static_cast<int>(m_fixtureVec.size()) < fixtureListXMLNode.nChildNode() )
                m_fixtureVec.resize( fixtureListXMLNode.nChildNode() );

            for( int i = 0; i < fixtureListXMLNode.nChildNode(); ++i )
            {
                const XMLNode fixtureXMLNode = fixtureListXMLNode.getChildNode( i );
                CFixture & fixture = m_fixtureVec[i];

                NParseHelper::checkAttributes( fixtureXMLNode,
                    {"shape", "radius", "chainLoop", "friction", "density", "restitution", "sensor"}, context );

                if( fixtureXMLNode.isAttributeSet( "shape" ) )
                {
                    const char * pShape = fixtureXMLNode.getAttribute( "shape" );
                    fixture.m_shape = EShape::NONE;

                    for( size_t s = 1; s < SHAPE_NAMES.size(); ++s )
                    {
                        if( std::strcmp( pShape, SHAPE_NAMES[s] ) == 0 )
                            fixture.m_shape = static_cast<EShape>(s);
                    }

                    if( fixture.m_shape == EShape::NONE )
                    {
                        ThrowLoadError( NGenFunc::FormatString( "Unknown <fixture shape=\"%s\">, expected circle, polygon, edge or chain (%s).\n\n%s\nLine: %d",
                            pShape, context, __FUNCTION__, __LINE__ ) );
                    }
                }

                fixture.m_radius = NParseHelper::loadFloat( fixtureXMLNode, "radius", fixture.m_radius, 0, FLT_MAX, context );
                fixture.m_chainLoop = NParseHelper::loadBool( fixtureXMLNode, "chainLoop", fixture.m_chainLoop, context );
                fixture.m_friction = NParseHelper::loadFloat( fixtureXMLNode, "friction", fixture.m_friction, 0, FLT_MAX, context );
                fixture.m_density = NParseHelper::loadFloat( fixtureXMLNode, "density", fixture.m_density, 0, FLT_MAX, context );
                fixture.m_restitution = NParseHelper::loadFloat( fixtureXMLNode, "restitution", fixture.m_restitution, 0, FLT_MAX, context );
                fixture.m_sensor = NParseHelper::loadBool( fixtureXMLNode, "sensor", fixture.m_sensor, context );

                loadFixtureChildrenFromXML( fixtureXMLNode, fixture, context );
            }
        }
    }
}


//
//  DESC: Load a fixture's verts, collision filter, and size mods
//
void CObjectPhysicsData2D::loadFixtureChildrenFromXML( const XMLNode & fixtureXMLNode, CFixture & fixture, const std::string & context )
{
    NParseHelper::checkChildren( fixtureXMLNode, {"vertList", "collisionFilter", "sizeMod"}, context );

    // A vert list replaces the default's
    const XMLNode vertListXMLNode = fixtureXMLNode.getChildNode( "vertList" );
    if( !vertListXMLNode.isEmpty() )
    {
        NParseHelper::checkAttributes( vertListXMLNode, {}, context );
        NParseHelper::checkChildren( vertListXMLNode, {"vert"}, context );

        fixture.m_vertVec.clear();
        fixture.m_vertVec.reserve( vertListXMLNode.nChildNode() );

        for( int i = 0; i < vertListXMLNode.nChildNode(); ++i )
        {
            const XMLNode vertXMLNode = vertListXMLNode.getChildNode( i );
            NParseHelper::checkAttributes( vertXMLNode, {"x", "y"}, context );

            if( !vertXMLNode.isAttributeSet( "x" ) || !vertXMLNode.isAttributeSet( "y" ) )
            {
                ThrowLoadError( NGenFunc::FormatString( "<vert> needs x and y (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
            }

            fixture.m_vertVec.emplace_back(
                NParseHelper::loadFloat( vertXMLNode, "x", 0, -FLT_MAX, FLT_MAX, context ),
                NParseHelper::loadFloat( vertXMLNode, "y", 0, -FLT_MAX, FLT_MAX, context ) );
        }
    }

    const XMLNode filterXMLNode = fixtureXMLNode.getChildNode( "collisionFilter" );
    if( !filterXMLNode.isEmpty() )
    {
        NParseHelper::checkAttributes( filterXMLNode, {"categoryBits", "maskBits", "groupIndex"}, context );
        fixture.m_filterCategoryBits = NParseHelper::loadBits( filterXMLNode, "categoryBits", fixture.m_filterCategoryBits, context );
        fixture.m_filterMaskBits = NParseHelper::loadBits( filterXMLNode, "maskBits", fixture.m_filterMaskBits, context );
        fixture.m_filterGroupIndex = NParseHelper::loadInt( filterXMLNode, "groupIndex", fixture.m_filterGroupIndex, INT_MIN, INT_MAX, context );
    }

    const XMLNode sizeModXMLNode = fixtureXMLNode.getChildNode( "sizeMod" );
    if( !sizeModXMLNode.isEmpty() )
    {
        NParseHelper::checkAttributes( sizeModXMLNode, {"top", "bottom", "left", "right"}, context );
        fixture.m_topMod = NParseHelper::loadFloat( sizeModXMLNode, "top", fixture.m_topMod, -FLT_MAX, FLT_MAX, context );
        fixture.m_bottomMod = NParseHelper::loadFloat( sizeModXMLNode, "bottom", fixture.m_bottomMod, -FLT_MAX, FLT_MAX, context );
        fixture.m_leftMod = NParseHelper::loadFloat( sizeModXMLNode, "left", fixture.m_leftMod, -FLT_MAX, FLT_MAX, context );
        fixture.m_rightMod = NParseHelper::loadFloat( sizeModXMLNode, "right", fixture.m_rightMod, -FLT_MAX, FLT_MAX, context );
    }
}


//
//  DESC: Check the fixtures of a body and convert their verts to model space
//  PARAM: const CSize<int> & size - the object's size in pixels
//         const std::string & context - names the object in the load errors
//
void CObjectPhysicsData2D::createFromData( const CSize<int> & size, const std::string & context )
{
    if( m_active )
    {
        if( m_world.empty() )
        {
            ThrowLoadError( NGenFunc::FormatString( "A physics body needs <physics world> (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
        }

        if( m_fixtureVec.empty() )
        {
            ThrowLoadError( NGenFunc::FormatString( "A physics body needs at least one <fixture> (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
        }

        for( size_t i = 0; i < m_fixtureVec.size(); ++i )
            createFixtureFromData( m_fixtureVec[i], static_cast<int>(i), size, context );
    }
}


//
//  DESC: Check a fixture and set its model space verts
//
void CObjectPhysicsData2D::createFixtureFromData( CFixture & fixture, int index, const CSize<int> & size, const std::string & context )
{
    const int vertCount = static_cast<int>(fixture.m_vertVec.size());
    const char * pShapeName = SHAPE_NAMES[static_cast<size_t>(fixture.m_shape)];
    int minVerts = 0;
    int maxVerts = INT_MAX;

    if( fixture.m_shape == EShape::NONE )
    {
        ThrowLoadError( NGenFunc::FormatString( "Physics fixture %d needs a shape (%s).\n\n%s\nLine: %d",
            index, context, __FUNCTION__, __LINE__ ) );
    }
    else if( fixture.m_shape == EShape::CIRCLE )
    {
        if( !(fixture.m_radius > 0) )
        {
            ThrowLoadError( NGenFunc::FormatString( "Physics circle fixture %d needs a radius above 0 (%s).\n\n%s\nLine: %d",
                index, context, __FUNCTION__, __LINE__ ) );
        }

        maxVerts = 0;
    }
    else if( fixture.m_shape == EShape::POLYGON )
    {
        // No verts means the object's rect adjusted by the size mods
        minVerts = (vertCount == 0) ? 0 : 3;
        maxVerts = B2_MAX_POLYGON_VERTICES;
    }
    else if( fixture.m_shape == EShape::EDGE )
    {
        minVerts = 2;
        maxVerts = 2;
    }
    else
    {
        minVerts = fixture.m_chainLoop ? 3 : 2;

        if( fixture.m_sensor )
        {
            ThrowLoadError( NGenFunc::FormatString( "Physics chain fixture %d can't be a sensor; Box2D chains don't sense (%s).\n\n%s\nLine: %d",
                index, context, __FUNCTION__, __LINE__ ) );
        }
    }

    if( (vertCount < minVerts) || (vertCount > maxVerts) )
    {
        const std::string takes = (maxVerts == INT_MAX) ?
            NGenFunc::FormatString( "at least %d", minVerts ) :
            NGenFunc::FormatString( "%d to %d", minVerts, maxVerts );

        ThrowLoadError( NGenFunc::FormatString( "Physics %s fixture %d has %d verts; it takes %s (%s).\n\n%s\nLine: %d",
            pShapeName, index, vertCount, takes, context, __FUNCTION__, __LINE__ ) );
    }

    const bool sizeModSet = (fixture.m_topMod != 0) || (fixture.m_bottomMod != 0) || (fixture.m_leftMod != 0) || (fixture.m_rightMod != 0);
    if( sizeModSet && ((fixture.m_shape != EShape::POLYGON) || (vertCount > 0)) )
    {
        ThrowLoadError( NGenFunc::FormatString( "Physics %s fixture %d has a <sizeMod>, which only a polygon without verts uses (%s).\n\n%s\nLine: %d",
            pShapeName, index, context, __FUNCTION__, __LINE__ ) );
    }

    // Model space: centered on the object, Y up
    const float halfW = size.w * 0.5f;
    const float halfH = size.h * 0.5f;
    fixture.m_modelVertVec.clear();

    if( (fixture.m_shape == EShape::POLYGON) && (vertCount == 0) )
    {
        const float left = -halfW - fixture.m_leftMod;
        const float right = halfW + fixture.m_rightMod;
        const float top = halfH + fixture.m_topMod;
        const float bottom = -halfH - fixture.m_bottomMod;

        if( !(left < right) || !(bottom < top) )
        {
            ThrowLoadError( NGenFunc::FormatString( "Physics polygon fixture %d has no verts and its sized rect is empty or inside out (size %d x %d) (%s).\n\n%s\nLine: %d",
                index, size.w, size.h, context, __FUNCTION__, __LINE__ ) );
        }

        // Counter clockwise, as Box2D winds polygons
        fixture.m_modelVertVec = { {left, top}, {left, bottom}, {right, bottom}, {right, top} };
    }
    else
    {
        fixture.m_modelVertVec.reserve( vertCount );
        for( const auto & vert : fixture.m_vertVec )
            fixture.m_modelVertVec.emplace_back( vert.x - halfW, halfH - vert.y );
    }

    // A polygon's points must make a hull: not all on a line, and not all one point
    if( (fixture.m_shape == EShape::POLYGON) && (vertCount > 0) )
    {
        std::array<b2Vec2, B2_MAX_POLYGON_VERTICES> points;
        for( int i = 0; i < vertCount; ++i )
            points[i] = { fixture.m_modelVertVec[i].x, fixture.m_modelVertVec[i].y };

        if( b2ComputeHull( points.data(), vertCount ).count == 0 )
        {
            ThrowLoadError( NGenFunc::FormatString( "Physics polygon fixture %d's verts don't make a polygon: they're on one line or too close together (%s).\n\n%s\nLine: %d",
                index, context, __FUNCTION__, __LINE__ ) );
        }
    }
}


//
//  DESC: Does the object have a body
//
bool CObjectPhysicsData2D::isActive() const
{
    return m_active;
}


//
//  DESC: Get the physics world name
//
const std::string & CObjectPhysicsData2D::getWorld() const
{
    return m_world;
}


//
//  DESC: Get the body type
//
b2BodyType CObjectPhysicsData2D::getBodyType() const
{
    return m_bodyType;
}


//
//  DESC: Get the damping
//
float CObjectPhysicsData2D::getLinearDamping() const
{
    return m_linearDamping;
}

float CObjectPhysicsData2D::getAngularDamping() const
{
    return m_angularDamping;
}


//
//  DESC: Is the rotation fixed
//
bool CObjectPhysicsData2D::isRotationFixed() const
{
    return m_fixedRotation;
}


//
//  DESC: Get the fixtures
//
const std::vector<CObjectPhysicsData2D::CFixture> & CObjectPhysicsData2D::getFixtureVec() const
{
    return m_fixtureVec;
}
