
//
//  FILE:  physicscomponent2d.cpp
//  DESC:  Class for handling the physics part of the sprite. Box2D works
//         in meters; this class takes pixels and radians.
//

// Physical component dependency
#include <physics/physicscomponent2d.h>

// Game lib dependencies
#include <physics/physicsworld2d.h>
#include <objectdata/objectphysicsdata2d.h>
#include <sprite/sprite.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/statcounter.h>

// Box2D lib dependencies
#include <box2d/box2d.h>

// Standard lib dependencies
#include <array>
#include <vector>
#include <cmath>

namespace
{
    //
    //  DESC: Throw a physics error naming the sprite's object
    //
    [[noreturn]] void ThrowBodyError( const CSprite & sprite, int fixture, const char * pProblem )
    {
        throw NExcept::CCriticalException( "Physics Body Error!",
            NGenFunc::FormatString( "Physics fixture %d %s (object %s, %s).\n\n%s\nLine: %d",
                fixture, pProblem, sprite.GetObjectData().GetGroup(), sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Constructor
//
CPhysicsComponent2D::CPhysicsComponent2D( const CObjectPhysicsData2D & physicsData, CPhysicsWorld2D & world ) :
    m_physicsData( physicsData ),
    m_world( world ),
    m_worldId( world.getWorldId() ),
    m_bodyId( b2_nullBodyId ),
    m_prevTransform( b2Transform_identity ),
    m_currTransform( b2Transform_identity ),
    m_stepCount( 0 ),
    m_settled( true ),
    m_pixelsPerMeter( world.getPixelsPerMeter() ),
    m_metersPerPixel( 1.f / world.getPixelsPerMeter() )
{
}


//
//  DESC: Destructor. Destroys the body, unless its world is already gone.
//
CPhysicsComponent2D::~CPhysicsComponent2D()
{
    if( isValid() )
        b2DestroyBody( m_bodyId );
}


//
//  DESC: Create the body, disabled, at the sprite's pose under the parent frame
//  PARAM: CSprite & sprite - the sprite the body moves
//         const SFrame & parent - the parent node's frame in the strategy's space
//
void CPhysicsComponent2D::createBody( CSprite & sprite, const SFrame & parent )
{
    const CPoint<float> & pos = sprite.getPos();
    const CPoint<float> & scale = sprite.getScale();

    // The sprite's pose in the strategy's space, in meters
    const b2Vec2 local = { pos.x, pos.y };
    const b2Vec2 position = b2MulSV( m_metersPerPixel, b2Add( parent.pos, b2MulSV( parent.scale, b2RotateVector( parent.rot, local ) ) ) );
    const b2Rot rotation = b2MulRot( parent.rot, makeRot( sprite.getRot().z ) );

    b2BodyDef bodyDef = b2DefaultBodyDef();
    bodyDef.type = m_physicsData.getBodyType();
    bodyDef.position = position;
    bodyDef.rotation = rotation;
    bodyDef.linearDamping = m_physicsData.getLinearDamping();
    bodyDef.angularDamping = m_physicsData.getAngularDamping();
    bodyDef.motionLocks.angularZ = m_physicsData.isRotationFixed();
    bodyDef.userData = this;
    bodyDef.isEnabled = false;

    m_bodyId = b2CreateBody( m_world.getWorldId(), &bodyDef );
    m_prevTransform = m_currTransform = { position, rotation };

    // Not moved in the last step, and a head's sprite already shows the pose
    m_stepCount = m_world.getStepCount() - 1;
    m_settled = true;

    createShapes( sprite, scale.x * parent.scale, scale.y * parent.scale );
}


//
//  DESC: Create the fixtures' shapes, scaled by sx, sy
//
void CPhysicsComponent2D::createShapes( CSprite & sprite, float sx, float sy )
{
    using EShape = CObjectPhysicsData2D::EShape;

    const auto & fixtureVec = m_physicsData.getFixtureVec();

    for( size_t i = 0; i < fixtureVec.size(); ++i )
    {
        const CObjectPhysicsData2D::CFixture & fixture = fixtureVec[i];
        const int index = static_cast<int>(i);

        b2ShapeDef shapeDef = b2DefaultShapeDef();
        shapeDef.userData = &sprite;
        shapeDef.material.friction = fixture.m_friction;
        shapeDef.material.restitution = fixture.m_restitution;
        shapeDef.density = fixture.m_density;
        shapeDef.filter.categoryBits = fixture.m_filterCategoryBits;
        shapeDef.filter.maskBits = fixture.m_filterMaskBits;
        shapeDef.filter.groupIndex = fixture.m_filterGroupIndex;
        shapeDef.isSensor = fixture.m_sensor;

        // Report contacts, and be seen by sensors, for the world's contact events
        shapeDef.enableContactEvents = true;
        shapeDef.enableSensorEvents = true;

        // The verts in meters, scaled
        const size_t vertCount = fixture.m_modelVertVec.size();
        auto vert = [&]( size_t v ) -> b2Vec2
        {
            return { fixture.m_modelVertVec[v].x * sx * m_metersPerPixel, fixture.m_modelVertVec[v].y * sy * m_metersPerPixel };
        };

        if( fixture.m_shape == EShape::CIRCLE )
        {
            const b2Circle circle = { { 0, 0 }, fixture.m_radius * std::fabs( sx ) * m_metersPerPixel };
            if( !(circle.radius > 0) )
                ThrowBodyError( sprite, index, "is a circle with no size at this scale" );

            b2CreateCircleShape( m_bodyId, &shapeDef, &circle );
        }
        else if( fixture.m_shape == EShape::POLYGON )
        {
            std::array<b2Vec2, B2_MAX_POLYGON_VERTICES> points;
            for( size_t v = 0; v < vertCount; ++v )
                points[v] = vert( v );

            // The hull winds the points counter clockwise, even when a negative scale mirrors them
            const b2Hull hull = b2ComputeHull( points.data(), static_cast<int>(vertCount) );
            if( hull.count == 0 )
                ThrowBodyError( sprite, index, "is a polygon whose verts make no polygon at this scale" );

            const b2Polygon polygon = b2MakePolygon( &hull, 0 );
            b2CreatePolygonShape( m_bodyId, &shapeDef, &polygon );
        }
        else if( fixture.m_shape == EShape::EDGE )
        {
            const b2Segment segment = { vert( 0 ), vert( 1 ) };
            if( b2DistanceSquared( segment.point1, segment.point2 ) <= B2_LINEAR_SLOP * B2_LINEAR_SLOP )
                ThrowBodyError( sprite, index, "is an edge too short at this scale" );

            b2CreateSegmentShape( m_bodyId, &shapeDef, &segment );
        }
        else
        {
            std::vector<b2Vec2> points( vertCount );
            for( size_t v = 0; v < vertCount; ++v )
                points[v] = vert( v );

            b2ChainDef chainDef = b2DefaultChainDef();
            chainDef.userData = &sprite;
            chainDef.points = points.data();
            chainDef.pointCount = static_cast<int>(vertCount);
            chainDef.materials = &shapeDef.material;
            chainDef.materialCount = 1;
            chainDef.filter = shapeDef.filter;
            chainDef.isLoop = fixture.m_chainLoop;
            chainDef.enableSensorEvents = true;

            b2CreateChain( m_bodyId, &chainDef );
        }
    }
}


//
//  DESC: Set the sprite to the body's pose, blended between the last two
//        steps by the world's time ratio, relative to the parent frame
//  PARAM: CSprite & sprite - the sprite the body moves
//         const SFrame & parent - the parent node's frame in the strategy's space
//         bool isHead - a head's settled body leaves its sprite alone
//
void CPhysicsComponent2D::applyToSprite( CSprite & sprite, const SFrame & parent, bool isHead )
{
    if( isValid() && !(isHead && m_settled) )
    {
        CStatCounter::Instance().IncPhysicsCounter();

        // A body that didn't move in the last step shows where it stopped
        const bool moved = (m_stepCount == m_world.getStepCount());
        const float t = moved ? m_world.getTimeRatio() : 1.f;

        const b2Vec2 position = b2MulSV( m_pixelsPerMeter, b2Lerp( m_prevTransform.p, m_currTransform.p, t ) );
        const b2Rot rotation = b2NLerp( m_prevTransform.q, m_currTransform.q, t );

        // Back to the parent's space
        const b2Vec2 local = b2MulSV( 1.f / parent.scale, b2InvRotateVector( parent.rot, b2Sub( position, parent.pos ) ) );
        const float angle = b2Rot_GetAngle( b2InvMulRot( parent.rot, rotation ) );

        sprite.setPos( local.x, local.y, sprite.getPos().z );
        sprite.setRot( sprite.getRot().x, sprite.getRot().y, angle, false );

        m_settled = !moved;
    }
}


//
//  DESC: Record the body's pose after a world step. The pose before the step
//        is the last one recorded: a body that didn't move kept it.
//
void CPhysicsComponent2D::onStep( const b2Transform & transform, uint32_t stepCount )
{
    m_prevTransform = m_currTransform;
    m_currTransform = transform;
    m_stepCount = stepCount;
    m_settled = false;
}


//
//  DESC: Enable or disable the body
//
void CPhysicsComponent2D::setEnabled( bool enable )
{
    if( isValid() )
    {
        if( enable )
            b2Body_Enable( m_bodyId );
        else
            b2Body_Disable( m_bodyId );
    }
}

bool CPhysicsComponent2D::isEnabled() const
{
    return isValid() && b2Body_IsEnabled( m_bodyId );
}


//
//  DESC: Is this body static, kinematic, or dynamic
//
b2BodyType CPhysicsComponent2D::getBodyType() const
{
    return m_physicsData.getBodyType();
}


//
//  DESC: Set the position in pixels in the strategy's space, and the angle in
//        radians. The sprite jumps there without blending.
//
void CPhysicsComponent2D::setTransform( float x, float y, float angle, bool resetVelocity )
{
    if( isValid() )
    {
        const b2Transform transform = { { x * m_metersPerPixel, y * m_metersPerPixel }, makeRot( angle ) };
        b2Body_SetTransform( m_bodyId, transform.p, transform.q );

        // Box2D leaves a sleeping body asleep where it's put
        if( m_physicsData.getBodyType() != b2_staticBody )
            b2Body_SetAwake( m_bodyId, true );

        if( resetVelocity )
        {
            b2Body_SetLinearVelocity( m_bodyId, b2Vec2_zero );
            b2Body_SetAngularVelocity( m_bodyId, 0 );
        }

        m_prevTransform = m_currTransform = transform;
        m_stepCount = m_world.getStepCount();
        m_settled = false;
    }
}


//
//  DESC: Set-Get the velocity in pixels per second, and radians per second
//
void CPhysicsComponent2D::setLinearVelocity( float x, float y )
{
    if( isValid() )
        b2Body_SetLinearVelocity( m_bodyId, { x * m_metersPerPixel, y * m_metersPerPixel } );
}

b2Vec2 CPhysicsComponent2D::getLinearVelocity() const
{
    b2Vec2 velocity = b2Vec2_zero;

    if( isValid() )
        velocity = b2MulSV( m_pixelsPerMeter, b2Body_GetLinearVelocity( m_bodyId ) );

    return velocity;
}

void CPhysicsComponent2D::setAngularVelocity( float value )
{
    if( isValid() )
        b2Body_SetAngularVelocity( m_bodyId, value );
}

float CPhysicsComponent2D::getAngularVelocity() const
{
    float value = 0;

    if( isValid() )
        value = b2Body_GetAngularVelocity( m_bodyId );

    return value;
}


//
//  DESC: Apply an impulse or a force to the center of mass
//
void CPhysicsComponent2D::applyLinearImpulse( float x, float y, bool wake )
{
    if( isValid() )
        b2Body_ApplyLinearImpulseToCenter( m_bodyId, { x * m_metersPerPixel, y * m_metersPerPixel }, wake );
}

void CPhysicsComponent2D::applyForce( float x, float y, bool wake )
{
    if( isValid() )
        b2Body_ApplyForceToCenter( m_bodyId, { x * m_metersPerPixel, y * m_metersPerPixel }, wake );
}


//
//  DESC: Apply an angular impulse or a torque
//
void CPhysicsComponent2D::applyAngularImpulse( float value, bool wake )
{
    if( isValid() )
        b2Body_ApplyAngularImpulse( m_bodyId, value, wake );
}

void CPhysicsComponent2D::applyTorque( float value, bool wake )
{
    if( isValid() )
        b2Body_ApplyTorque( m_bodyId, value, wake );
}


//
//  DESC: Set-Get the awake state
//
void CPhysicsComponent2D::setAwake( bool awake )
{
    if( isValid() )
        b2Body_SetAwake( m_bodyId, awake );
}

bool CPhysicsComponent2D::isAwake() const
{
    return isValid() && b2Body_IsAwake( m_bodyId );
}


//
//  DESC: Get the Box2D body
//
b2BodyId CPhysicsComponent2D::getBodyId() const
{
    return m_bodyId;
}


//
//  DESC: Make a rotation with exact cos and sin
//
b2Rot CPhysicsComponent2D::makeRot( float radians )
{
    return { std::cos( radians ), std::sin( radians ) };
}


//
//  DESC: Do the world and the body still exist. Box2D's b2Body_IsValid()
//        doesn't check the world's generation, so after a world is freed and
//        another takes its slot, it can pass for that world's body.
//
bool CPhysicsComponent2D::isValid() const
{
    return b2World_IsValid( m_worldId ) && b2Body_IsValid( m_bodyId );
}
