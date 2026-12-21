
//
//  FILE:  collisioncomponent2d.h
//  DESC:  A sprite's 2D collision shapes and checks, ported from the
//         JavaScript engine's collisioncomponent.js. Works in squared
//         space. The shape tests come from
//         http://jeffreythompson.org/collision-detection/
//  NOTE:  Rects are axis aligned and don't work rotated; use a polygon
//         for a sprite that rotates.
//

#ifndef __collision_component_2d_h__
#define __collision_component_2d_h__

// Game lib dependencies
#include <common/defs.h>
#include <common/point.h>
#include <common/rect.h>

// Standard lib dependencies
#include <vector>
#include <span>
#include <functional>
#include <memory>

// Forward declaration(s)
class CObjectCollisionData2D;
class CSprite;
class CStrategy;
class CMatrix;
class CNode;

class CCollisionComponent2D
{
public:

    // The collision signal: the sprite that checked, then the sprite it hit
    typedef std::function<void( CSprite & checker, CSprite & hit )> CollisionSignal;

    // The most steps one sweep may take
    static constexpr int MAX_SWEEP_STEPS = 256;

    // Set the one collision signal slot, replacing what was set. A hit by a
    // component whose data sets collisionSignal calls it before the check
    // returns. A state that sets it clears it before it's freed.
    static void setSignal( CollisionSignal signal );
    static void clearSignal();

    // Constructor. The data and the sprite outlive the component.
    CCollisionComponent2D( const CObjectCollisionData2D & data, CSprite & sprite );

    CCollisionComponent2D(const CCollisionComponent2D&) = delete;
    CCollisionComponent2D& operator=(const CCollisionComponent2D&) = delete;

    // Transform the shapes and scale the radius with the sprite's matrix,
    // when the matrix changed or the shapes are out of date, while enabled
    void transform( const CMatrix & matrix, bool matrixChanged );

    // Check the sprites of a strategy's active head nodes, and with
    // checkChildren their child nodes' sprites too. Returns the first
    // sprite hit, or null. Uses the last transform's positions.
    CSprite * checkForCollision( CStrategy & strategy, bool checkChildren = false );

    // Check along a move in steps of at most maxStep, stopping at the first
    // hit, for a fast object that would jump past thin targets. Starts at
    // the transformed position. Point and circle only; others throw, as
    // does a move needing more than MAX_SWEEP_STEPS steps or not finite.
    CSprite * sweepForCollision( CStrategy & strategy, float moveX, float moveY, float maxStep, bool checkChildren = false );

    // Shift the transformed shape until the next transform, such as to
    // check a copy across a wrap point. Point and circle only; others throw.
    void offsetTransform( float x, float y = 0 );

    // Set/Get the enable. A disabled component checks nothing and can't be hit.
    void setEnable( bool enable );
    bool isEnabled() const;

    // Set/Get the collision filter mask bits (the loaded data's by default)
    void setFilterMaskBits( uint32_t bits );
    uint32_t getFilterMaskBits() const;

    // Polygon shapes in model space, before the sprite's transform
    size_t getPolygonCount() const;
    size_t getPolygonPointCount( size_t polygon ) const;
    CPoint<float> getPolygonPoint( size_t polygon, size_t point ) const;

    // Get the shape type
    NDefs::ECollisionType getType() const;

private:

    // Check a node's sprite, then with checkChildren its children's
    CSprite * checkNode( CNode & node, bool checkChildren );

    // Check one sprite
    bool checkSprite( CSprite & sprite );

    // Shift the transformed shape. Point and circle only.
    void shift( float x, float y );

    // Throw unless the shape is a point list or circle
    void throwUnlessPointOrCircle( const char * pCall ) const;

    // Get a polygon's transformed points
    std::span<const CPoint<float>> getPolygon( size_t index ) const;

    // Broad phase: never misses a hit, not exact
    bool broadPhase( const CCollisionComponent2D & other ) const;

    // The shape pair tests. The first component has the first shape type.
    static bool pointToCircle( const CCollisionComponent2D & point, const CCollisionComponent2D & circle );
    static bool pointToRect( const CCollisionComponent2D & point, const CCollisionComponent2D & rect );
    static bool pointToPolygon( const CCollisionComponent2D & point, const CCollisionComponent2D & polygon );
    static bool circleToCircle( const CCollisionComponent2D & circle1, const CCollisionComponent2D & circle2 );
    static bool circleToRect( const CCollisionComponent2D & circle, const CCollisionComponent2D & rect );
    static bool circleToPolygon( const CCollisionComponent2D & circle, const CCollisionComponent2D & polygon );
    static bool circleToLine( const CCollisionComponent2D & circle, const CCollisionComponent2D & line );
    static bool lineToLine( const CCollisionComponent2D & line1, const CCollisionComponent2D & line2 );
    static bool lineToRect( const CCollisionComponent2D & line, const CCollisionComponent2D & rect );
    static bool lineToPolygon( const CCollisionComponent2D & line, const CCollisionComponent2D & polygon );
    static bool rectToRect( const CCollisionComponent2D & rect1, const CCollisionComponent2D & rect2 );
    static bool rectToPolygon( const CCollisionComponent2D & rect, const CCollisionComponent2D & polygon );
    static bool polygonToPolygon( const CCollisionComponent2D & polygon1, const CCollisionComponent2D & polygon2 );

private:

    // The collision signal slot, null when there's no signal. Shared so a
    // check copies the pointer, not the function, before calling it.
    static std::shared_ptr<const CollisionSignal> m_signal;

    // The collision data, with the shapes in model space
    const CObjectCollisionData2D & m_data;

    // The sprite this component belongs to
    CSprite & m_sprite;

    // The shape type
    const NDefs::ECollisionType m_type;

    // Enable flag
    bool m_enable;

    // Collision filter mask bits, changed at runtime by the player shield
    uint32_t m_filterMaskBits;

    // The transformed shapes are out of date: enabled or offset since the
    // last transform
    bool m_stale;

    // The transformed center and broad phase radius (squared)
    CPoint<float> m_center;
    float m_radiusSquared;

    // The transformed points (point list, line ends, polygon points) and rects
    std::vector<CPoint<float>> m_pointVec;
    std::vector<CRect<float>> m_rectVec;
};

#endif
