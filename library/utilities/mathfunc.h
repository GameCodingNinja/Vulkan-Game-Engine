//
//  FILE:  mathfunc.h
//  DESC:  Math utility functions
//

#ifndef __math_func_2d_h__
#define __math_func_2d_h__

// Game lib dependencies
#include <common/point.h>

namespace NMathFunc
{
    // 2D dot product
    float DotProduct2D( const CPoint<float> & p1, const CPoint<float> & p2 );

    // 2D cross products
    float CrossProduct2D( const CPoint<float> & p1, const CPoint<float> & p2 );
    CPoint<float> CrossProduct2D( const CPoint<float> & p, float s );
    CPoint<float> CrossProduct2D( float s, const CPoint<float> & p );

    // Perform a modulus operation on the passed in floats
    float Modulus( float v1, float v2 );
}

#endif

