
//
//  FILE:  enemy_shared.as
//  DESC:  Scripts every enemy type uses
//

// Angles and small math helpers, shared by all the enemy scripts
const float MATH_PI = 3.14159265;
const float MATH_TWO_PI = 6.28318531;
const float MATH_DEG_TO_RAD = 0.01745329251;

float MinF( float a, float b ) { return (a < b) ? a : b; }
float MaxF( float a, float b ) { return (a > b) ? a : b; }

//
//  DESC: Keep an angle in the -PI..PI range
//
float normalizeAngle( float angle )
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

//
//  DESC: Is a building already targeted by an enemy (a wreck locked onto it,
//        the boss attacking it, or a health character standing on it)? The
//        JavaScript game checks every enemy's targetBuilding.
//  PARAM: CNode @building - the building node
//
bool IsBuildingTargeted( CNode @building )
{
    CStrategy @enemy = gAIData.enemyStrategy;

    if( enemy !is null )
    {
        for( uint i = 0; i < enemy.getActiveCount(); ++i )
        {
            CSprite @sprite = enemy.getActiveNode( i ).getSprite();
            if( sprite is null )
                continue;

            CWreck00Data @wreckData = WreckData( sprite );
            if( (wreckData !is null) && (wreckData.targetBuilding is building) )
                return true;

            CHealthCharacterData @healthData = HealthCharacterData( sprite );
            if( (healthData !is null) && (healthData.targetBuilding is building) )
                return true;
        }
    }

    for( uint i = 0; i < gBossData.length(); ++i )
        if( gBossData[i].targetBuilding is building )
            return true;

    return false;
}

//
//  DESC: Check the enemy against the player ship. Its collision data has
//        collisionSignal set, so the hit calls the game's collision signal.
//
void EnemyShip_CheckForCollideWithPlayer( CSprite &sprite )
{
    // PORT: JS's constructor/recycle caches these on the script object; this
    // coroutine resolves them at its start. The player strategy can be read
    // before the AI data has been filled (the health character).
    CStrategy @playerShipStrategy = gAIData.playerShipStrategy;
    if( playerShipStrategy is null )
        @playerShipStrategy = StrategyMgr.getStrategy( "_player_ship_" );

    CCamera @camera = playerShipStrategy.getCamera();
    CNode @shieldNode = playerShipStrategy.getNode( "player_ship" ).findChild( "player_shield" );
    CSprite @shieldSprite = (shieldNode !is null) ? shieldNode.getSprite() : null;

    while( true )
    {
        // JS checks the camera first and calls checkForCollision every frame;
        // the engine returns null when the checker is disabled, like JS. The
        // shield child visibility is the AS equivalent of playerShipSprite.shieldOn.
        if( camera.inView( sprite.getTransPos(), sprite.getNode().getRadius() ) )
        {
            const bool checkChildren = (shieldSprite !is null) && shieldSprite.isVisible();
            CSprite @hitSprite = sprite.checkForCollision( playerShipStrategy, checkChildren );

            // If the collision handler disabled this sprite, JS's execute
            // returns true to stop the script; end this coroutine instead
            if( (hitSprite !is null) && !sprite.isCollisionEnabled() )
                break;
        }

        Suspend();
    }
}
