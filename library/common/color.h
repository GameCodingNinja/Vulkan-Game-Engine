//
//  FILE:  color.h
//  DESC:  Color class
//

#pragma once

// Game lib dependencies
#include <common/defs.h>

// Standard lib dependencies
#include <string>
#include <cmath>

#if defined(_WINDOWS)
#pragma warning(disable : 4244)
#endif

//
//  CLASS: CColor
//  DESC:  Class for holding color values
//
template <typename type>
class CColor
{
public:

    type r, g, b, a;

    //
    //  DESC: Constructor
    //
    CColor():r(1),g(1),b(1),a(1){};
    CColor(type _r, type _g, type _b, type _a) : r(_r), g(_g), b(_b), a(_a)
    {}

    // Needs to be done like this to avoid recursion
    template <typename U>
    CColor( const CColor<U> & color ) : r(color.r), g(color.g), b(color.b), a(color.a)
    {}

    
    //
    //  DESC: Get functions
    //
    type getR() const
    { return r; }

    type getG() const
    { return g; }

    type getB() const
    { return b; }

    type getA() const
    { return a; }

    //
    //  DESC: Convert from integer to decimal
    //
    void convert()
	{
        // 0.00390625f = 1 / 256;
        if (r > 1.5f)
            r *= defs_RGB_TO_DEC;

        if (g > 1.5f)
            g *= defs_RGB_TO_DEC;

        if (b > 1.5f)
            b *= defs_RGB_TO_DEC;

        if (a > 1.5f)
            a *= defs_RGB_TO_DEC;
    }

    //
    //  DESC: Clear the values
    //
    void clear()
    {
        r = 0;
        g = 0;
        b = 0;
        a = 0;
    }

    //
    //  DESC: Reset the values back to 1
    //
    void reset()
    {
        r = 1;
        g = 1;
        b = 1;
        a = 1;
    }

    //
    //  DESC: The equality operator
    //
    bool operator == ( const CColor & color ) const
    {
        if( (color.r == r) && (color.g == g) && (color.b == b) && (color.a == a) )
        {
            return true;
        }
        return false;
    }

    //
    //  DESC: The inequality operator
    //
    bool operator != ( const CColor & color ) const
    {
        if( ( color.r != r ) || ( color.g != g ) || ( color.b != b ) || ( color.a != a ) )
        {
            return true;
        }
        return false;
    }

    //
    //  SUBTRACTION
    //

    //
    //  DESC: The subtraction operator
    //
    CColor operator - ( const CColor & color ) const
    {
        CColor tmp;
        tmp.r = r - color.r;
        tmp.g = g - color.g;
        tmp.b = b - color.b;
        tmp.a = a - color.a;

        return tmp;
    }

    //
    //  DESC: The subtraction operator
    //
    CColor operator - ( type value ) const
    {
        CColor tmp;
        tmp.r = r - value;
        tmp.g = g - value;
        tmp.b = b - value;
        tmp.a = a - value;

        return tmp;
    }

    //
    //  DESC: The addition operator
    //
    CColor operator -= ( const CColor & color )
    {
        r -= color.r;
        g -= color.g;
        b -= color.b;
        a -= color.a;

        return *this;
    }

    //
    //  DESC: The addition operator
    //
    CColor operator -= ( type value )
    {
        r -= value;
        g -= value;
        b -= value;
        a -= value;

        return *this;
    }

    //
    //  ADDITION
    //

    //
    //  DESC: The addition operator
    //
    CColor operator + ( const CColor & color ) const
    {
        CColor tmp;
        tmp.r = r + color.r;
        tmp.g = g + color.g;
        tmp.b = b + color.b;
        tmp.a = a + color.a;

        return tmp;
    }

    //
    //  DESC: The addition operator
    //
    CColor operator + ( type value ) const
    {
        CColor tmp;
        tmp.r = r + value;
        tmp.g = g + value;
        tmp.b = b + value;
        tmp.a = a + value;

        return tmp;
    }

    //
    //  DESC: The addition operator
    //
    CColor operator += ( const CColor & color )
    {
        r += color.r;
        g += color.g;
        b += color.b;
        a += color.a;

        return *this;
    }

    //
    //  DESC: The addition operator
    //
    CColor operator += ( type value )
    {
        r += value;
        g += value;
        b += value;
        a += value;

        return *this;
    }

    //
    //  DIVISION
    //

    //
    //  DESC: The division operator
    //
    CColor operator / ( const CColor & color ) const
    {
        CColor tmp;
        tmp.r = r / color.r;
        tmp.g = g / color.g;
        tmp.b = b / color.b;
        tmp.a = a / color.a;

        return tmp;
    }

    //
    //  DESC: The addition operator
    //
    CColor operator / ( type value ) const
    {
        CColor tmp;
        tmp.r = r / value;
        tmp.g = g / value;
        tmp.b = b / value;
        tmp.a = a / value;

        return tmp;
    }

    //
    //  DESC: The division operator
    //
    CColor operator /= ( const CColor & color )
    {
        r /= color.r;
        g /= color.g;
        b /= color.b;
        a /= color.a;

        return *this;
    }

    //
    //  DESC: The division operator
    //
    CColor operator /= ( type value )
    {
        r /= value;
        g /= value;
        b /= value;
        a /= value;

        return *this;
    }

    //
    //  MULTIPLICATION
    //

    //
    //  DESC: The multiplication operator
    //
    CColor operator * ( const CColor & color ) const
    {
        CColor tmp;
        tmp.r = r * color.r;
        tmp.g = g * color.g;
        tmp.b = b * color.b;
        tmp.a = a * color.a;

        return tmp;
    }

    //
    //  DESC: The multiplication operator
    //
    CColor operator * ( type value ) const
    {
        CColor tmp;
        tmp.r = r * value;
        tmp.g = g * value;
        tmp.b = b * value;
        tmp.a = a * value;

        return tmp;
    }

    //
    //  DESC: The multiplication operator
    //
    CColor operator *= ( const CColor & color )
    {
        r *= color.r;
        g *= color.g;
        b *= color.b;
        a *= color.a;

        return *this;
    }

    //
    //  DESC: The multiplication operator
    //
    CColor operator *= ( type value )
    {
        r *= value;
        g *= value;
        b *= value;
        a *= value;

        return *this;
    }

    //
    //  DESC: Set the point data
    //
    void set( type _r, type _g, type _b, type _a )
    {
        r = _r;
        g = _g;
        b = _b;
        a = _a;
    }

    //
    //  DESC: HSV transformation
    //
    /*CColor TransformHSV( float hue, float sat, float val )
    {
        float VSU = val * sat * cos(hue * defs_DEG_TO_RAD);
        float VSW = val * sat * sin(hue * defs_DEG_TO_RAD);

        CColor ret(r,g,b,a);

        ret.r = (.299 * val + .701 * VSU + .168 * VSW) * r
                  + (.587 * val - .587 * VSU + .330 * VSW) * g
                  + (.114 * val - .114 * VSU - .497 * VSW) * b;
        ret.g = (.299 * val - .299 * VSU - .328 * VSW) * r
                  + (.587 * val + .413 * VSU + .035 * VSW) * g
                  + (.114 * val - .114 * VSU + .292 * VSW) * b;
        ret.b = (.299 * val - .3 * VSU + 1.25 * VSW) * r
                  + (.587 * val - .588 * VSU - 1.05 * VSW) * g
                  + (.114 * val + .886 * VSU -.203 * VSW) * b;

        return ret;
    }*/

    void transformHSV( float hue, float sat, float val )
    {
        float VSU = val * sat * cos(hue * defs_DEG_TO_RAD);
        float VSW = val * sat * sin(hue * defs_DEG_TO_RAD);

        float _r(r), _g(g), _b(b);

        r = (.299 * val + .701 * VSU + .168 * VSW) * _r
          + (.587 * val - .587 * VSU + .330 * VSW) * _g
          + (.114 * val - .114 * VSU - .497 * VSW) * _b;
        g = (.299 * val - .299 * VSU - .328 * VSW) * _r
          + (.587 * val + .413 * VSU + .035 * VSW) * _g
          + (.114 * val - .114 * VSU + .292 * VSW) * _b;
        b = (.299 * val - .3 * VSU + 1.25 * VSW) * _r
          + (.587 * val - .588 * VSU - 1.05 * VSW) * _g
          + (.114 * val + .886 * VSU -.203 * VSW) * _b;
    }

    //
    //  DESC: Get a string of the color's data
    //
    std::string dump() const
    {
        std::string printout = "Color( " +
            std::to_string(r) + "r, " +
            std::to_string(g) + "g, " +
            std::to_string(b) + "b, " +
            std::to_string(a) + "a )";
        return printout;
    }

};
