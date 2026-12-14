//
//  FILE:  quad2d.h
//  NOTE: This class assumes 4 verts per quad using vert sharing.
//  DESC:  quad 2d class
//

#ifndef __quad_2d_h__
#define __quad_2d_h__

#include <common/vertex.h>

class CQuad2D
{
public:

    CQuad2D(){};
    CQuad2D( const CQuad2D &obj )
    {
        *this = obj;
    }

    // Verts
    CVertex vert[4];

};

#endif

