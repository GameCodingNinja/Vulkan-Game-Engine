//
//  FILE:  enemy_shared.as
//  DESC:  Building target and health-character helpers shared by the
//         enemy scripts and the run state
//

// Angles and small math helpers, shared by the enemy scripts
const float MATH_PI = 3.14159265;
const float MATH_TWO_PI = 6.28318531;
const float MATH_DEG_TO_RAD = 0.01745329251;

float MinF( float a, float b )
{
    return (a < b) ? a : b;
}

float MaxF( float a, float b )
{
    return (a > b) ? a : b;
}

//
//  DESC: Keep an angle in the -PI..PI range
//
float NormalizeAngle( float angle )
{
    if( angle > MATH_PI )
        return angle - MATH_TWO_PI;
    else if( angle < -MATH_PI )
        return angle + MATH_TWO_PI;

    return angle;
}

//
//  DESC: A turn rate in radians/ms from degrees/sec
//
float DegPerSecToRadPerMs( float degPerSec )
{
    return degPerSec * MATH_DEG_TO_RAD / 1000;
}

// The building the health character is standing on (0 when there is none),
// kept here because the wreck00 AI checks every enemy's target building
uint gHealthTargetBuildingId = 0;

//
//  DESC: Set the health character's target building
//  PARAM: int nodeId - the building node's unique id
//
void HealthCharacter_SetTarget( int nodeId )
{
    gHealthTargetBuildingId = uint(nodeId);
}

//
//  DESC: Release the health character's target building
//
void HealthCharacter_ClearTarget()
{
    gHealthTargetBuildingId = 0;
}

//
//  DESC: Is a building targeted by an enemy? Checks the wreck00 AI's target,
//        the boss's target, and the health character, as the JavaScript game
//        checks every enemy node's targetBuilding.
//  PARAM: int nodeId - the building node's unique id
//  RET: bool - true when an enemy has it targeted
//
bool IsBuildingTargetedById( int nodeId )
{
    const uint id = uint(nodeId);

    for( uint i = 0; i < gWreckIds.length(); ++i )
    {
        if( (gWreckData[i].targetBuilding !is null) &&
            (gWreckData[i].targetBuilding.getUniqueId() == id) )
        {
            return true;
        }
    }

    for( uint i = 0; i < gBossData.length(); ++i )
    {
        if( (gBossData[i].targetBuilding !is null) &&
            (gBossData[i].targetBuilding.getUniqueId() == id) )
        {
            return true;
        }
    }

    if( (gHealthTargetBuildingId != 0) && (gHealthTargetBuildingId == id) )
        return true;

    return false;
}

//
//  DESC: Is a building targeted by an enemy?
//  PARAM: CNode @building - the building node
//  RET: bool - true when an enemy has it targeted
//
bool IsBuildingTargeted( CNode @building )
{
    if( building is null )
        return false;

    return IsBuildingTargetedById( int(building.getUniqueId()) );
}

//
//  DESC: Is a building free for the health character? Not destroyed and
//        not targeted by an enemy.
//  PARAM: int nodeId - the building node's unique id
//  RET: bool - true when the health character can stand on it
//
bool Run_IsBuildingFree( int nodeId )
{
    return !Building_IsDestroyedById( nodeId ) && !IsBuildingTargetedById( nodeId );
}
