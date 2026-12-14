//
//  FILE:  collisionfunc2d.cpp
//  DESC:  2D collision functions
//

// Physical component dependency
#include <utilities/mathfunc.h>

namespace NMathFunc
{
    //
    //  DESC: Calculate the dot product of the passed in values
    //  PARAM: const CPoint/CWorldPoint & p1 - point to compare
    //         const CPoint/CWorldPoint & p2 - point to compare
    //  RET: float - result of dot product
    //
    float DotProduct2D( const CPoint<float> & p1, const CPoint<float> & p2 )
    {
        return p1.x * p2.x + p1.y * p2.y;

    }


    //
    //  DESC: Calculate the cross product of the passed in values
    //  PARAM: CPoint/float - value to compare
    //         CPoint/float - value to compare
    //  RET: float/CPoint - result of cross product
    //
    float CrossProduct2D( const CPoint<float> & p1, const CPoint<float> & p2 )
    {
        return p1.x * p2.y - p1.y * p2.x;

    }

    CPoint<float> CrossProduct2D( const CPoint<float> & p, float s )
    {
        return CPoint<float>( s * p.y, -s * p.x );

    }
 
    CPoint<float> CrossProduct2D( float s, const CPoint<float> & p )
    {
        return CPoint<float>( -s * p.y, s * p.x );

    }


    //
    //  DESC: Perform a modulus operation on the passed in floats
    //  PARAM: float v1, v2 - values to mod
    //  RET: float - result
    //
    float Modulus( float v1, float v2 )
    {
        return v1 - v2 * floor(v1 / v2);

    }
}

