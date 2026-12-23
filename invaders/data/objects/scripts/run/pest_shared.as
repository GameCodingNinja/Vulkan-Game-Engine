
//
//  FILE:  pest_shared.as
//  DESC:  Helpers shared by the pest AI scripts
//

const float PEST_PI = 3.14159265;
const float PEST_TWO_PI = 6.28318531;
const float PEST_DEG_TO_RAD = 0.01745329251;

float PestMin( float a, float b ) { return (a < b) ? a : b; }
float PestMax( float a, float b ) { return (a > b) ? a : b; }

//
//  DESC: Keep an angle in the -PI..PI range
//
float PestNormalizeAngle( float angle )
{
    if( angle > PEST_PI )
        return angle - PEST_TWO_PI;
    else if( angle < -PEST_PI )
        return angle + PEST_TWO_PI;

    return angle;
}

//
//  DESC: The turn rate in radians/ms from degrees/sec
//
float PestTurnRate( float degPerSec )
{
    return degPerSec * PEST_DEG_TO_RAD / 1000;
}
