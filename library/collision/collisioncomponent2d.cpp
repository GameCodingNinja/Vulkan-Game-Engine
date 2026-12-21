
//
//  FILE:  collisioncomponent2d.cpp
//  DESC:  A sprite's 2D collision shapes and checks
//

// Physical component dependency
#include <collision/collisioncomponent2d.h>

// Game lib dependencies
#include <objectdata/objectcollisiondata2d.h>
#include <objectdata/iobjectdata.h>
#include <sprite/sprite.h>
#include <strategy/strategy.h>
#include <node/compositenode.h>
#include <common/matrix.h>
#include <utilities/statcounter.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cmath>
#include <algorithm>

namespace
{
    //
    //  DESC: Squared 2D distance between two points
    //
    float lengthSquared2D( const CPoint<float> & p1, const CPoint<float> & p2 )
    {
        const float x = p1.x - p2.x;
        const float y = p1.y - p2.y;

        return (x * x) + (y * y);
    }

    //
    //  DESC: Is the point in the circle. The radius is squared.
    //
    bool pointToCircleCheck( const CPoint<float> & point, const CPoint<float> & center, float radiusSquared )
    {
        return (lengthSquared2D( point, center ) <= radiusSquared);
    }

    //
    //  DESC: Is the point in the rect (x1, y1 the top left, Y up)
    //
    bool pointToRectCheck( const CPoint<float> & point, const CRect<float> & rect )
    {
        return !((point.x < rect.x1) || (point.x > rect.x2) || (point.y > rect.y1) || (point.y < rect.y2));
    }

    //
    //  DESC: Does the circle touch the line segment. Measures to the closest
    //        point on the segment, clamped to its ends, not the endless line.
    //
    bool lineToCircleCheck( const CPoint<float> & p1, const CPoint<float> & p2, const CPoint<float> & center, float radiusSquared )
    {
        const float lengthSq = lengthSquared2D( p1, p2 );

        // Where the closest point is, as a fraction of the line (0 = p1, 1 = p2)
        float dot = 0;
        if( lengthSq > 0 )
            dot = (((center.x - p1.x) * (p2.x - p1.x)) + ((center.y - p1.y) * (p2.y - p1.y))) / lengthSq;

        if( dot < 0 )
            dot = 0;
        else if( dot > 1 )
            dot = 1;

        const CPoint<float> closest( p1.x + (dot * (p2.x - p1.x)), p1.y + (dot * (p2.y - p1.y)) );

        return pointToCircleCheck( closest, center, radiusSquared );
    }

    //
    //  DESC: Do the two line segments cross. Parallel lines never do.
    //
    bool lineToLineCheck( const CPoint<float> & head1, const CPoint<float> & tail1, const CPoint<float> & head2, const CPoint<float> & tail2 )
    {
        const float denom = ((tail2.y - head2.y) * (tail1.x - head1.x)) - ((tail2.x - head2.x) * (tail1.y - head1.y));

        // The distances to the crossing point along each line
        const float uA = (((tail2.x - head2.x) * (head1.y - head2.y)) - ((tail2.y - head2.y) * (head1.x - head2.x))) / denom;
        const float uB = (((tail1.x - head1.x) * (head1.y - head2.y)) - ((tail1.y - head1.y) * (head1.x - head2.x))) / denom;

        return ((uA >= 0) && (uA <= 1) && (uB >= 0) && (uB <= 1));
    }

    //
    //  DESC: Does the line segment cross a side of the rect
    //
    bool lineToRectCheck( const CPoint<float> & head, const CPoint<float> & tail, const CRect<float> & rect )
    {
        const CPoint<float> topLeft( rect.x1, rect.y1 );
        const CPoint<float> topRight( rect.x2, rect.y1 );
        const CPoint<float> bottomRight( rect.x2, rect.y2 );
        const CPoint<float> bottomLeft( rect.x1, rect.y2 );

        return lineToLineCheck( head, tail, topLeft, topRight ) ||
               lineToLineCheck( head, tail, topRight, bottomRight ) ||
               lineToLineCheck( head, tail, bottomRight, bottomLeft ) ||
               lineToLineCheck( head, tail, bottomLeft, topLeft );
    }

    //
    //  DESC: Is the point inside the polygon (even-odd crossing test)
    //
    bool pointToPolygonCheck( const CPoint<float> & point, std::span<const CPoint<float>> polygon )
    {
        bool inside = false;

        for( size_t i = 0; i < polygon.size(); ++i )
        {
            const CPoint<float> & vc = polygon[i];
            const CPoint<float> & vn = polygon[(i + 1 == polygon.size()) ? 0 : i + 1];

            if( (((vc.y >= point.y) && (vn.y < point.y)) || ((vc.y < point.y) && (vn.y >= point.y))) &&
                (point.x < ((vn.x - vc.x) * (point.y - vc.y) / (vn.y - vc.y)) + vc.x) )
            {
                inside = !inside;
            }
        }

        return inside;
    }
}


// The collision signal slot
std::shared_ptr<const CCollisionComponent2D::CollisionSignal> CCollisionComponent2D::m_signal;


//
//  DESC: Set the one collision signal slot, replacing what was set
//  PARAM: CollisionSignal signal - called with the checker, then the sprite it hit
//
void CCollisionComponent2D::setSignal( CollisionSignal signal )
{
    // An empty function clears the slot, so a set slot always holds one to call
    if( signal )
    {
        m_signal = std::make_shared<const CollisionSignal>( std::move( signal ) );
    }
    else
    {
        m_signal.reset();
    }
}


//
//  DESC: Clear the collision signal slot
//
void CCollisionComponent2D::clearSignal()
{
    m_signal.reset();
}


//
//  DESC: Constructor
//  PARAM: const CObjectCollisionData2D & data - the object's collision data
//         CSprite & sprite - the sprite this component belongs to
//
CCollisionComponent2D::CCollisionComponent2D( const CObjectCollisionData2D & data, CSprite & sprite )
    : m_data( data ),
      m_sprite( sprite ),
      m_type( data.getType() ),
      m_enable( true ),
      m_filterMaskBits( data.getFilterMaskBits() ),
      m_stale( true ),
      m_radiusSquared( 0 ),
      m_pointVec( data.getPoints().begin(), data.getPoints().end() ),
      m_rectVec( data.getRects().begin(), data.getRects().end() )
{
}


//
//  DESC: Transform the shapes and scale the radius with the sprite's matrix
//  PARAM: const CMatrix & matrix - the sprite's matrix, parents included
//         bool matrixChanged - the sprite was transformed this frame
//
void CCollisionComponent2D::transform( const CMatrix & matrix, bool matrixChanged )
{
    if( m_enable && (matrixChanged || m_stale) )
    {
        const std::span<const CPoint<float>> points = m_data.getPoints();
        for( size_t i = 0; i < points.size(); ++i )
            matrix.transform( m_pointVec[i], points[i] );

        const std::span<const CRect<float>> rects = m_data.getRects();
        for( size_t i = 0; i < rects.size(); ++i )
            matrix.transform( m_rectVec[i], rects[i] );

        matrix.transform( m_center, CPoint<float>() );

        // The matrix's X axis length is the scale, parents included. The
        // radius is squared, so times the squared scale.
        const float scaleSquared = (matrix[CMatrix::m00] * matrix[CMatrix::m00]) +
                                   (matrix[CMatrix::m01] * matrix[CMatrix::m01]) +
                                   (matrix[CMatrix::m02] * matrix[CMatrix::m02]);
        m_radiusSquared = m_data.getRadiusSquared() * scaleSquared;

        m_stale = false;
    }
}


//
//  DESC: Check the sprites of a strategy's active head nodes
//  PARAM: CStrategy & strategy - the strategy to check
//         bool checkChildren - also check the head nodes' children
//  RET: The first sprite hit, or null
//
CSprite * CCollisionComponent2D::checkForCollision( CStrategy & strategy, bool checkChildren )
{
    CSprite * pResult = nullptr;

    if( m_enable )
    {
        const auto heads = strategy.getActiveNodes();

        // Heads being deactivated or deleted this frame can't be hit
        for( size_t i = 0; (i < heads.size()) && (pResult == nullptr); ++i )
        {
            if( heads[i]->getHeadState() == CCompositeNode::EHeadState::ACTIVE )
                pResult = checkNode( *heads[i], checkChildren );
        }
    }

    return pResult;
}


//
//  DESC: Check along a move in steps of at most maxStep
//  PARAM: CStrategy & strategy - the strategy to check
//         float moveX, moveY - the move
//         float maxStep - the longest step
//         bool checkChildren - also check the head nodes' children
//  RET: The first sprite hit, or null
//
CSprite * CCollisionComponent2D::sweepForCollision( CStrategy & strategy, float moveX, float moveY, float maxStep, bool checkChildren )
{
    throwUnlessPointOrCircle( "sweepForCollision" );

    if( !(maxStep > 0) )
    {
        throw NExcept::CCriticalException( "Collision Error!",
            NGenFunc::FormatString( "sweepForCollision needs a maxStep above 0, not %g (%s, %s).\n\n%s\nLine: %d",
                maxStep, m_sprite.GetObjectData().GetGroup(), m_sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
    }

    // Cap the steps so a tiny maxStep or a non-finite move can't overflow the count
    const float stepCount = std::ceil( std::sqrt( (moveX * moveX) + (moveY * moveY) ) / maxStep );

    if( !(stepCount <= MAX_SWEEP_STEPS) )
    {
        throw NExcept::CCriticalException( "Collision Error!",
            NGenFunc::FormatString( "sweepForCollision needs at most %d steps, not %g (move %g, %g, maxStep %g) (%s, %s).\n\n%s\nLine: %d",
                MAX_SWEEP_STEPS, stepCount, moveX, moveY, maxStep,
                m_sprite.GetObjectData().GetGroup(), m_sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
    }

    CSprite * pResult = nullptr;

    if( m_enable )
    {
        const int steps = std::max( 1, (int)stepCount );
        const float stepX = moveX / steps;
        const float stepY = moveY / steps;
        int shifts = 0;

        for( int i = 0; (i < steps) && (pResult == nullptr); ++i )
        {
            if( i > 0 )
            {
                shift( stepX, stepY );
                ++shifts;
            }

            pResult = checkForCollision( strategy, checkChildren );
        }

        // Back to where it started
        shift( -stepX * shifts, -stepY * shifts );
    }

    return pResult;
}


//
//  DESC: Shift the transformed shape until the next transform
//  PARAM: float x, y - the shift
//
void CCollisionComponent2D::offsetTransform( float x, float y )
{
    throwUnlessPointOrCircle( "offsetTransform" );

    shift( x, y );

    // The next transform puts it back, even if the sprite doesn't move
    m_stale = true;
}


//
//  DESC: Set the enable. Enabling brings the shapes up to date at the next
//        transform.
//
void CCollisionComponent2D::setEnable( bool enable )
{
    if( enable && !m_enable )
        m_stale = true;

    m_enable = enable;
}


//
//  DESC: Get the enable
//
bool CCollisionComponent2D::isEnabled() const
{
    return m_enable;
}


//
//  DESC: Set the collision filter mask bits
//
void CCollisionComponent2D::setFilterMaskBits( uint32_t bits )
{
    m_filterMaskBits = bits;
}


//
//  DESC: Get the collision filter mask bits
//
uint32_t CCollisionComponent2D::getFilterMaskBits() const
{
    return m_filterMaskBits;
}


//
//  DESC: Get the polygon shape count
//
size_t CCollisionComponent2D::getPolygonCount() const
{
    return m_data.getPolygonEnds().size();
}


//
//  DESC: Get a polygon's point count
//
size_t CCollisionComponent2D::getPolygonPointCount( size_t polygon ) const
{
    const std::span<const uint16_t> ends = m_data.getPolygonEnds();

    if( polygon >= ends.size() )
    {
        throw NExcept::CCriticalException( "Collision Error!",
            NGenFunc::FormatString( "Polygon %zu is out of range (%s, %s).\n\n%s\nLine: %d",
                polygon, m_sprite.GetObjectData().GetGroup(), m_sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
    }

    const size_t start = (polygon == 0) ? 0 : ends[polygon - 1];

    return ends[polygon] - start;
}


//
//  DESC: Get a polygon point in model space (centered, Y up, before transform)
//
CPoint<float> CCollisionComponent2D::getPolygonPoint( size_t polygon, size_t point ) const
{
    const std::span<const uint16_t> ends = m_data.getPolygonEnds();

    if( polygon >= ends.size() )
    {
        throw NExcept::CCriticalException( "Collision Error!",
            NGenFunc::FormatString( "Polygon %zu is out of range (%s, %s).\n\n%s\nLine: %d",
                polygon, m_sprite.GetObjectData().GetGroup(), m_sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
    }

    const size_t start = (polygon == 0) ? 0 : ends[polygon - 1];
    const size_t count = ends[polygon] - start;

    if( point >= count )
    {
        throw NExcept::CCriticalException( "Collision Error!",
            NGenFunc::FormatString( "Polygon %zu point %zu is out of range (%s, %s).\n\n%s\nLine: %d",
                polygon, point, m_sprite.GetObjectData().GetGroup(), m_sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
    }

    return m_data.getPoints()[start + point];
}


//
//  DESC: Get the shape type
//
NDefs::ECollisionType CCollisionComponent2D::getType() const
{
    return m_type;
}


//
//  DESC: Check a node's sprite, then with checkChildren its children's
//
CSprite * CCollisionComponent2D::checkNode( CNode & node, bool checkChildren )
{
    CSprite * pResult = nullptr;
    CSprite * pSprite = node.getSprite();

    if( (pSprite != nullptr) && checkSprite( *pSprite ) )
    {
        pResult = pSprite;
    }
    else if( checkChildren )
    {
        const auto children = node.getChildren();

        for( size_t i = 0; (i < children.size()) && (pResult == nullptr); ++i )
            pResult = checkNode( *children[i], true );
    }

    return pResult;
}


//
//  DESC: Check one sprite. A sprite can't hit itself.
//
bool CCollisionComponent2D::checkSprite( CSprite & sprite )
{
    bool result = false;
    const CCollisionComponent2D * pOther = sprite.getCollisionComponent();

    if( (pOther != nullptr) && (pOther != this) && pOther->m_enable &&
        ((m_data.getFilterCategoryBits() & pOther->m_filterMaskBits) != 0) )
    {
        const CCollisionComponent2D & other = *pOther;

        CStatCounter::Instance().IncCollisionCounter();

        switch( m_type )
        {
            case NDefs::ECT_POINT:
                switch( other.m_type )
                {
                    case NDefs::ECT_CIRCLE:  result = pointToCircle( *this, other );  break;
                    case NDefs::ECT_RECT:    result = pointToRect( *this, other );    break;
                    case NDefs::ECT_POLYGON: result = pointToPolygon( *this, other ); break;
                    default: break;
                }
                break;

            case NDefs::ECT_CIRCLE:
                switch( other.m_type )
                {
                    case NDefs::ECT_POINT:   result = pointToCircle( other, *this );   break;
                    case NDefs::ECT_CIRCLE:  result = circleToCircle( *this, other );  break;
                    case NDefs::ECT_RECT:    result = circleToRect( *this, other );    break;
                    case NDefs::ECT_POLYGON: result = circleToPolygon( *this, other ); break;
                    case NDefs::ECT_LINE:    result = circleToLine( *this, other );    break;
                    default: break;
                }
                break;

            case NDefs::ECT_LINE:
                switch( other.m_type )
                {
                    case NDefs::ECT_CIRCLE:  result = circleToLine( other, *this );  break;
                    case NDefs::ECT_LINE:    result = lineToLine( *this, other );    break;
                    case NDefs::ECT_RECT:    result = lineToRect( *this, other );    break;
                    case NDefs::ECT_POLYGON: result = lineToPolygon( *this, other ); break;
                    default: break;
                }
                break;

            case NDefs::ECT_RECT:
                switch( other.m_type )
                {
                    case NDefs::ECT_POINT:   result = pointToRect( other, *this );   break;
                    case NDefs::ECT_CIRCLE:  result = circleToRect( other, *this );  break;
                    case NDefs::ECT_RECT:    result = rectToRect( *this, other );    break;
                    case NDefs::ECT_LINE:    result = lineToRect( other, *this );    break;
                    case NDefs::ECT_POLYGON: result = rectToPolygon( *this, other ); break;
                    default: break;
                }
                break;

            case NDefs::ECT_POLYGON:
                switch( other.m_type )
                {
                    case NDefs::ECT_POINT:   result = pointToPolygon( other, *this );   break;
                    case NDefs::ECT_CIRCLE:  result = circleToPolygon( other, *this );  break;
                    case NDefs::ECT_RECT:    result = rectToPolygon( other, *this );    break;
                    case NDefs::ECT_LINE:    result = lineToPolygon( other, *this );    break;
                    case NDefs::ECT_POLYGON: result = polygonToPolygon( *this, other ); break;
                    default: break;
                }
                break;

            default:
                break;
        }

        // The checker is always the first parameter. The call holds its own
        // pointer to the slot's function, so the signal can set or clear the slot.
        if( result && m_data.isCollisionSignal() && (m_signal != nullptr) )
        {
            const std::shared_ptr<const CollisionSignal> pSignal = m_signal;
            (*pSignal)( m_sprite, sprite );
        }
    }

    return result;
}


//
//  DESC: Shift the transformed shape. Point and circle only.
//
void CCollisionComponent2D::shift( float x, float y )
{
    for( auto & point : m_pointVec )
    {
        point.x += x;
        point.y += y;
    }

    m_center.x += x;
    m_center.y += y;
}


//
//  DESC: Throw unless the shape is a point list or circle
//
void CCollisionComponent2D::throwUnlessPointOrCircle( const char * pCall ) const
{
    if( (m_type != NDefs::ECT_POINT) && (m_type != NDefs::ECT_CIRCLE) )
    {
        throw NExcept::CCriticalException( "Collision Error!",
            NGenFunc::FormatString( "%s only supports point and circle collision (%s, %s).\n\n%s\nLine: %d",
                pCall, m_sprite.GetObjectData().GetGroup(), m_sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Get a polygon's transformed points
//
std::span<const CPoint<float>> CCollisionComponent2D::getPolygon( size_t index ) const
{
    const std::span<const uint16_t> ends = m_data.getPolygonEnds();
    const size_t start = (index == 0) ? 0 : ends[index - 1];

    return std::span<const CPoint<float>>( m_pointVec.data() + start, ends[index] - start );
}


//
//  DESC: Broad phase. Touching is distance <= r1 + r2, and
//        (r1 + r2)² <= 2 × (r1² + r2²), so this never misses a hit and needs
//        no square root: exact for equal radii, looser the more they differ.
//
bool CCollisionComponent2D::broadPhase( const CCollisionComponent2D & other ) const
{
    return (lengthSquared2D( m_center, other.m_center ) <= (2 * (m_radiusSquared + other.m_radiusSquared)));
}


//
//  DESC: Point to circle. No broad phase: the circle test is as cheap.
//
bool CCollisionComponent2D::pointToCircle( const CCollisionComponent2D & point, const CCollisionComponent2D & circle )
{
    bool hit = false;

    for( size_t i = 0; (i < point.m_pointVec.size()) && !hit; ++i )
        hit = pointToCircleCheck( point.m_pointVec[i], circle.m_center, circle.m_radiusSquared );

    return hit;
}


//
//  DESC: Point to rect
//
bool CCollisionComponent2D::pointToRect( const CCollisionComponent2D & point, const CCollisionComponent2D & rect )
{
    bool hit = false;

    if( point.broadPhase( rect ) )
    {
        for( size_t i = 0; (i < point.m_pointVec.size()) && !hit; ++i )
            for( size_t j = 0; (j < rect.m_rectVec.size()) && !hit; ++j )
                hit = pointToRectCheck( point.m_pointVec[i], rect.m_rectVec[j] );
    }

    return hit;
}


//
//  DESC: Point to polygon
//
bool CCollisionComponent2D::pointToPolygon( const CCollisionComponent2D & point, const CCollisionComponent2D & polygon )
{
    bool hit = false;

    if( point.broadPhase( polygon ) )
    {
        const size_t polygonCount = polygon.m_data.getPolygonEnds().size();

        for( size_t i = 0; (i < point.m_pointVec.size()) && !hit; ++i )
            for( size_t j = 0; (j < polygonCount) && !hit; ++j )
                hit = pointToPolygonCheck( point.m_pointVec[i], polygon.getPolygon( j ) );
    }

    return hit;
}


//
//  DESC: Circle to circle, exact
//
bool CCollisionComponent2D::circleToCircle( const CCollisionComponent2D & circle1, const CCollisionComponent2D & circle2 )
{
    const float radiusSum = std::sqrt( circle1.m_radiusSquared ) + std::sqrt( circle2.m_radiusSquared );

    return (lengthSquared2D( circle1.m_center, circle2.m_center ) <= (radiusSum * radiusSum));
}


//
//  DESC: Circle to rect: the distance to the rect's closest edge point
//
bool CCollisionComponent2D::circleToRect( const CCollisionComponent2D & circle, const CCollisionComponent2D & rect )
{
    bool hit = false;

    if( circle.broadPhase( rect ) )
    {
        const CPoint<float> & center = circle.m_center;

        for( size_t i = 0; (i < rect.m_rectVec.size()) && !hit; ++i )
        {
            const CRect<float> & r = rect.m_rectVec[i];
            const CPoint<float> edge(
                (center.x < r.x1) ? r.x1 : ((center.x > r.x2) ? r.x2 : center.x),
                (center.y < r.y2) ? r.y2 : ((center.y > r.y1) ? r.y1 : center.y) );

            hit = pointToCircleCheck( edge, center, circle.m_radiusSquared );
        }
    }

    return hit;
}


//
//  DESC: Circle to polygon: the polygon's edges, and with the polygon's
//        optionalPointCheck the circle's center inside it
//
bool CCollisionComponent2D::circleToPolygon( const CCollisionComponent2D & circle, const CCollisionComponent2D & polygon )
{
    bool hit = false;

    if( circle.broadPhase( polygon ) )
    {
        const size_t polygonCount = polygon.m_data.getPolygonEnds().size();

        for( size_t i = 0; (i < polygonCount) && !hit; ++i )
        {
            const std::span<const CPoint<float>> points = polygon.getPolygon( i );

            for( size_t j = 0; (j < points.size()) && !hit; ++j )
                hit = lineToCircleCheck( points[j], points[(j + 1 == points.size()) ? 0 : j + 1], circle.m_center, circle.m_radiusSquared );

            if( !hit && polygon.m_data.isOptionalPointCheck() )
                hit = pointToPolygonCheck( circle.m_center, points );
        }
    }

    return hit;
}


//
//  DESC: Circle to line
//
bool CCollisionComponent2D::circleToLine( const CCollisionComponent2D & circle, const CCollisionComponent2D & line )
{
    bool hit = false;

    if( circle.broadPhase( line ) )
    {
        for( size_t i = 0; (i < line.m_pointVec.size()) && !hit; i += 2 )
            hit = lineToCircleCheck( line.m_pointVec[i], line.m_pointVec[i + 1], circle.m_center, circle.m_radiusSquared );
    }

    return hit;
}


//
//  DESC: Line to line
//
bool CCollisionComponent2D::lineToLine( const CCollisionComponent2D & line1, const CCollisionComponent2D & line2 )
{
    bool hit = false;

    if( line1.broadPhase( line2 ) )
    {
        for( size_t i = 0; (i < line2.m_pointVec.size()) && !hit; i += 2 )
            for( size_t j = 0; (j < line1.m_pointVec.size()) && !hit; j += 2 )
                hit = lineToLineCheck( line1.m_pointVec[j], line1.m_pointVec[j + 1], line2.m_pointVec[i], line2.m_pointVec[i + 1] );
    }

    return hit;
}


//
//  DESC: Line to rect
//
bool CCollisionComponent2D::lineToRect( const CCollisionComponent2D & line, const CCollisionComponent2D & rect )
{
    bool hit = false;

    if( line.broadPhase( rect ) )
    {
        for( size_t i = 0; (i < rect.m_rectVec.size()) && !hit; ++i )
            for( size_t j = 0; (j < line.m_pointVec.size()) && !hit; j += 2 )
                hit = lineToRectCheck( line.m_pointVec[j], line.m_pointVec[j + 1], rect.m_rectVec[i] );
    }

    return hit;
}


//
//  DESC: Line to polygon: the polygon's edges, and with the polygon's
//        optionalPointCheck the line's ends inside it
//
bool CCollisionComponent2D::lineToPolygon( const CCollisionComponent2D & line, const CCollisionComponent2D & polygon )
{
    bool hit = false;

    if( line.broadPhase( polygon ) )
    {
        const size_t polygonCount = polygon.m_data.getPolygonEnds().size();

        for( size_t l = 0; (l < line.m_pointVec.size()) && !hit; l += 2 )
        {
            const CPoint<float> & head = line.m_pointVec[l];
            const CPoint<float> & tail = line.m_pointVec[l + 1];

            for( size_t i = 0; (i < polygonCount) && !hit; ++i )
            {
                const std::span<const CPoint<float>> points = polygon.getPolygon( i );

                for( size_t j = 0; (j < points.size()) && !hit; ++j )
                    hit = lineToLineCheck( points[j], points[(j + 1 == points.size()) ? 0 : j + 1], head, tail );

                if( !hit && polygon.m_data.isOptionalPointCheck() )
                    hit = pointToPolygonCheck( head, points ) || pointToPolygonCheck( tail, points );
            }
        }
    }

    return hit;
}


//
//  DESC: Rect to rect, axis aligned
//
bool CCollisionComponent2D::rectToRect( const CCollisionComponent2D & rect1, const CCollisionComponent2D & rect2 )
{
    bool hit = false;

    if( rect1.broadPhase( rect2 ) )
    {
        for( size_t i = 0; (i < rect2.m_rectVec.size()) && !hit; ++i )
        {
            for( size_t j = 0; (j < rect1.m_rectVec.size()) && !hit; ++j )
            {
                const CRect<float> & a = rect1.m_rectVec[j];
                const CRect<float> & b = rect2.m_rectVec[i];

                hit = (a.x1 < b.x2) && (a.x2 > b.x1) && (a.y1 > b.y2) && (a.y2 < b.y1);
            }
        }
    }

    return hit;
}


//
//  DESC: Rect to polygon: the polygon's edges, and with the polygon's
//        optionalPointCheck the rect's corners inside it
//
bool CCollisionComponent2D::rectToPolygon( const CCollisionComponent2D & rect, const CCollisionComponent2D & polygon )
{
    bool hit = false;

    if( rect.broadPhase( polygon ) )
    {
        const size_t polygonCount = polygon.m_data.getPolygonEnds().size();

        for( size_t r = 0; (r < rect.m_rectVec.size()) && !hit; ++r )
        {
            const CRect<float> & rc = rect.m_rectVec[r];

            for( size_t i = 0; (i < polygonCount) && !hit; ++i )
            {
                const std::span<const CPoint<float>> points = polygon.getPolygon( i );

                for( size_t j = 0; (j < points.size()) && !hit; ++j )
                    hit = lineToRectCheck( points[j], points[(j + 1 == points.size()) ? 0 : j + 1], rc );

                if( !hit && polygon.m_data.isOptionalPointCheck() )
                {
                    hit = pointToPolygonCheck( CPoint<float>( rc.x1, rc.y1 ), points ) ||
                          pointToPolygonCheck( CPoint<float>( rc.x2, rc.y1 ), points ) ||
                          pointToPolygonCheck( CPoint<float>( rc.x2, rc.y2 ), points ) ||
                          pointToPolygonCheck( CPoint<float>( rc.x1, rc.y2 ), points );
                }
            }
        }
    }

    return hit;
}


//
//  DESC: Polygon to polygon: does an edge of one cross an edge of the
//        other. Then, with optionalPointCheck, is one inside the other: no
//        edges cross, so one vertex tells.
//
bool CCollisionComponent2D::polygonToPolygon( const CCollisionComponent2D & polygon1, const CCollisionComponent2D & polygon2 )
{
    bool hit = false;

    if( polygon1.broadPhase( polygon2 ) )
    {
        const size_t count1 = polygon1.m_data.getPolygonEnds().size();
        const size_t count2 = polygon2.m_data.getPolygonEnds().size();

        for( size_t p1 = 0; (p1 < count1) && !hit; ++p1 )
        {
            const std::span<const CPoint<float>> points1 = polygon1.getPolygon( p1 );

            for( size_t i = 0; (i < points1.size()) && !hit; ++i )
            {
                const CPoint<float> & head1 = points1[i];
                const CPoint<float> & tail1 = points1[(i + 1 == points1.size()) ? 0 : i + 1];

                for( size_t p2 = 0; (p2 < count2) && !hit; ++p2 )
                {
                    const std::span<const CPoint<float>> points2 = polygon2.getPolygon( p2 );

                    for( size_t j = 0; (j < points2.size()) && !hit; ++j )
                        hit = lineToLineCheck( head1, tail1, points2[j], points2[(j + 1 == points2.size()) ? 0 : j + 1] );
                }
            }
        }

        for( size_t p1 = 0; (p1 < count1) && !hit; ++p1 )
        {
            for( size_t p2 = 0; (p2 < count2) && !hit; ++p2 )
            {
                const std::span<const CPoint<float>> points1 = polygon1.getPolygon( p1 );
                const std::span<const CPoint<float>> points2 = polygon2.getPolygon( p2 );

                hit = (polygon1.m_data.isOptionalPointCheck() && pointToPolygonCheck( points2[0], points1 )) ||
                      (polygon2.m_data.isOptionalPointCheck() && pointToPolygonCheck( points1[0], points2 ));
            }
        }
    }

    return hit;
}
