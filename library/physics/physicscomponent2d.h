
//
//  FILE:  physicscomponent2d.h
//  DESC:  Class for handling the physics part of the sprite. Box2D works
//         in meters; this class takes pixels and radians.
//

#ifndef __physics_component_2d_h__
#define __physics_component_2d_h__

// Box2D lib dependencies
#include <box2d/id.h>
#include <box2d/math_functions.h>
#include <box2d/types.h>

// Standard lib dependencies
#include <cstdint>
#include <string>

// Forward declaration(s)
class CObjectPhysicsData2D;
class CPhysicsWorld2D;
class CSprite;

class CPhysicsComponent2D
{
public:

    // A frame in the strategy's space, in pixels: the pose of a body's parent
    // node, or the identity for a head node. Its scale is uniform.
    struct SFrame
    {
        b2Vec2 pos = { 0, 0 };
        b2Rot rot = b2Rot_identity;
        float scale = 1;
    };

    // Constructor
    CPhysicsComponent2D( const CObjectPhysicsData2D & physicsData, CPhysicsWorld2D & world );

    // Destructor. Destroys the body.
    ~CPhysicsComponent2D();

    CPhysicsComponent2D( const CPhysicsComponent2D & ) = delete;
    CPhysicsComponent2D & operator=( const CPhysicsComponent2D & ) = delete;

    // Create the body, disabled, at the sprite's pose under the parent frame,
    // with its shapes sized by the sprite's scale times the frame's scale
    void createBody( CSprite & sprite, const SFrame & parent );

    // Set the sprite to the body's pose, blended between the last two steps by
    // the world's time ratio, relative to the parent frame. A head whose body
    // is settled is left alone.
    void applyToSprite( CSprite & sprite, const SFrame & parent, bool isHead );

    // Record the body's pose after a world step. Called by the world.
    void onStep( const b2Transform & transform, uint32_t stepCount );

    // Enable or disable the body. The strategy enables it while its head is active.
    void setEnabled( bool enable );
    bool isEnabled() const;

    // Is this body static, kinematic, or dynamic
    b2BodyType getBodyType() const;

    // Set the position, in pixels in the strategy's space, and the angle in
    // radians. The sprite jumps there without blending, and a sleeping body wakes.
    void setTransform( float x, float y, float angle = 0, bool resetVelocity = true );

    // Set-Get the velocity in pixels per second, and radians per second
    void setLinearVelocity( float x, float y );
    b2Vec2 getLinearVelocity() const;
    void setAngularVelocity( float value );
    float getAngularVelocity() const;

    // Apply an impulse (pixels per second times mass) or a force (pixels per
    // second squared times mass) to the center of mass. As in Vulkan, they
    // don't wake a sleeping body unless wake is set.
    void applyLinearImpulse( float x, float y, bool wake = false );
    void applyForce( float x, float y, bool wake = false );

    // Apply an angular impulse or a torque
    void applyAngularImpulse( float value, bool wake = false );
    void applyTorque( float value, bool wake = false );

    // Set-Get the awake state
    void setAwake( bool awake );
    bool isAwake() const;

    // Get the Box2D body
    b2BodyId getBodyId() const;

    // Make a rotation with exact cos and sin. Box2D's b2MakeRot() approximates
    // them, which would move a sprite's angle by up to 0.04 degrees.
    static b2Rot makeRot( float radians );

private:

    // Create the fixtures' shapes, scaled by sx, sy
    void createShapes( CSprite & sprite, float sx, float sy );

    // Do the world and the body still exist. Box2D's b2Body_IsValid() alone
    // can pass for a body of a new world that reused a freed world's slot.
    bool isValid() const;

private:

    // The physics data
    const CObjectPhysicsData2D & m_physicsData;

    // The world the body is in. Read only while isValid().
    CPhysicsWorld2D & m_world;

    // The Box2D world's id, which tells when the world is freed
    b2WorldId m_worldId;

    // The body
    b2BodyId m_bodyId;

    // The body's pose before and after the last step it moved in, in meters
    b2Transform m_prevTransform;
    b2Transform m_currTransform;

    // The world step count when the body last moved
    uint32_t m_stepCount;

    // A head's sprite already shows the body's pose and the body hasn't moved
    bool m_settled;

    // Pixels per meter, and its inverse
    float m_pixelsPerMeter;
    float m_metersPerPixel;
};

#endif
