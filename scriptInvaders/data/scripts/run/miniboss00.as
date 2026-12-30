
//
//  FILE:  miniboss00.as
//  DESC:  mini_boss_00's ship scripts (hit, die with death bursts) and its
//         mine
//

const float MINI_BOSS_DEG_TO_RAD = 0.01745329251;

//
//  DESC: Run the mini_boss_00 AI tree
//
void AI_MiniBoss00( CSprite &sprite )
{
    RunAIScript( sprite, "AI_MiniBoss00" );
}

//
//  DESC: Count a player shot on mini_boss_00 in its data (like the
//        JavaScript sprite's hitCount), returning true when it reaches the
//        current kill count and advancing that count for the next one.
//  PARAM: int nodeId - the mini-boss node's unique id
//
bool MiniBoss00_ApplyShotHit( int nodeId )
{
    const uint id = uint( nodeId );
    CSprite @sprite = FindActiveSpriteByUniqueId(
        StrategyMgr.getStrategy( "_enemy_" ), id );
    CMiniBossData @data = MiniBossDataById( id );

    if( (data is null) && (sprite !is null) )
        @data = MiniBossData( sprite, true );

    if( data is null )
        return false;

    data.hitCount++;

    if( data.hitCount == gMiniBoss00ShipHitCount )
    {
        // Each kill makes the next mini_boss_00 take more hits
        if( gMiniBoss00ShipHitCount < NGameDefs::MINI_BOSS_00_MAX_SHIP_HIT_COUNT )
            gMiniBoss00ShipHitCount += NGameDefs::MINI_BOSS_00_SHIP_HIT_INC;

        return true;
    }

    return false;
}

//
//  DESC: Hit: show the explosion, hide the player shot
//  PARAM: CSprite &sprite - the mini-boss
//         CSprite &projectileSprite - what hit it
//
void MiniBoss00Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    if( projectileSprite.getNode().getId() != NGameDefs::PLAYER_SHIP_ID )
    {
        CNode @explodeNode = enemyStrategy.create( "explode" );
        if( explodeNode !is null )
            explodeNode.getSprite().prepare( "explode", projectileSprite, sprite );
    }

    // Hide the player shot; its script frees it when it leaves the view
    if( projectileSprite.getNode().getId() == NGameDefs::PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );
}

//
//  DESC: Area of the fan triangle (p0, pj, pj+1) of one of a sprite's
//        collision polygons
//
float triangleArea( CSprite &sprite, uint polygon, uint j )
{
    const CPoint p0 = sprite.getCollisionPolygonPoint( polygon, 0 );
    const CPoint p1 = sprite.getCollisionPolygonPoint( polygon, j );
    const CPoint p2 = sprite.getCollisionPolygonPoint( polygon, j + 1 );

    return abs( ((p1.x - p0.x) * (p2.y - p0.y)) - ((p2.x - p0.x) * (p1.y - p0.y)) ) / 2;
}

//
//  DESC: A random point on the ship, inside its collision polygons (area
//        weighted over the polygons' fan triangles), in world space with
//        the ship's current transform
//
CPoint randomPointOnShip( CSprite &sprite )
{
    const uint polygonCount = sprite.getCollisionPolygonCount();

    // Total area of the fan triangles
    float totalArea = 0;
    for( uint i = 0; i < polygonCount; ++i )
    {
        const uint pointCount = sprite.getCollisionPolygonPointCount( i );
        for( uint j = 1; j + 1 < pointCount; ++j )
            totalArea += triangleArea( sprite, i, j );
    }

    // Pick a triangle by area
    float pick = RandomArbitrary( 0, totalArea );
    uint pickedPoly = 0;
    uint pickedJ = 1;
    bool found = false;

    for( uint i = 0; (i < polygonCount) && !found; ++i )
    {
        const uint pointCount = sprite.getCollisionPolygonPointCount( i );
        for( uint j = 1; j + 1 < pointCount; ++j )
        {
            pick -= triangleArea( sprite, i, j );
            if( pick <= 0 )
            {
                pickedPoly = i;
                pickedJ = j;
                found = true;
                break;
            }
        }
    }

    // Fall back to the last polygon like JS if rounding didn't pick one
    if( !found && (polygonCount > 0) )
    {
        pickedPoly = polygonCount - 1;
        pickedJ = sprite.getCollisionPolygonPointCount( pickedPoly ) - 2;
    }

    const CPoint p0 = sprite.getCollisionPolygonPoint( pickedPoly, 0 );
    const CPoint p1 = sprite.getCollisionPolygonPoint( pickedPoly, pickedJ );
    const CPoint p2 = sprite.getCollisionPolygonPoint( pickedPoly, pickedJ + 1 );

    // Uniform random point in the triangle (p0, p1, p2)
    const float r1 = sqrt( RandomArbitrary( 0, 1 ) );
    const float r2 = RandomArbitrary( 0, 1 );
    const float a = 1 - r1;
    const float b = r1 * (1 - r2);
    const float c = r1 * r2;

    const CPoint local( (a * p0.x) + (b * p1.x) + (c * p2.x),
                        (a * p0.y) + (b * p1.y) + (c * p2.y) );

    return sprite.transformPoint( local );
}

//
//  DESC: Falls off the bottom of the screen spinning, with random explosions
//        on it the whole way down
//  PARAM: CSprite &sprite - the mini-boss
//
void MiniBoss00Ship_Die( CSprite &sprite )
{
    // The AI stays while it falls, so the flight keeps moving it in X as the
    // JavaScript game's leaves do; it is removed at the end
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    const float dest = -(Settings.getDeviceSizeHalf().h + sprite.getNode().getRadius());
    const float offsetY = abs( sprite.getPos().y - dest );

    CEasing easingY;
    easingY.init( sprite.getPos().y, dest, offsetY / 300, NEasing::inSine, 0, 0, true );

    float rotate = -0.005;
    float rotateVelocity = -0.00001;
    if( sprite.getRot().y > 1 )
    {
        rotate = 0.005;
        rotateVelocity = 0.00001;
    }

    // First explosion right away
    float burstTime = 0;

    while( true )
    {
        easingY.execute();
        sprite.setPos( sprite.getPos().x, easingY.getValue() );
        sprite.incRot( 0, 0, rotate * HighResTimer.getElapsedTime() );
        rotate += rotateVelocity * HighResTimer.getElapsedTime();

        // Random explosions of random size on the ship, inside its collision
        // area. Each follows it as it falls.
        burstTime -= HighResTimer.getElapsedTime();
        if( burstTime <= 0 )
        {
            burstTime = float( randomInt( int(NGameDefs::MINI_BOSS_00_DEATH_BURST_INTERVAL_MIN),
                int(NGameDefs::MINI_BOSS_00_DEATH_BURST_INTERVAL_MAX) ) );

            const CPoint worldPoint = randomPointOnShip( sprite );

            CNode @explodeNode = enemyStrategy.create( "explode" );
            if( explodeNode !is null )
            {
                explodeNode.getSprite().prepare( "explode", sprite, sprite,
                    worldPoint.x - sprite.getPos().x, worldPoint.y - sprite.getPos().y );

                const float scale = RandomArbitrary( NGameDefs::MINI_BOSS_00_DEATH_BURST_SCALE_MIN,
                    NGameDefs::MINI_BOSS_00_DEATH_BURST_SCALE_MAX );

                explodeNode.getSprite().setScale( scale, scale );
            }

            SoundMgr.play( "(run)", "enemy_explosion" );
        }

        if( easingY.isFinished() )
            break;

        Suspend();
    }

    SoundMgr.play( "(run)", "mini_boss_00_crash" );

    RemoveAIHead( sprite );
    RemoveMiniBossData( sprite );
    enemyStrategy.destroy( sprite.getNode() );
}

//
//  DESC: A mine dropped by mini_boss_00 in the path of a player chasing it.
//        It leaves with the ship's speed, thrown up or down to the height the
//        player ship is heading for; air drag slows it quickly and it sinks
//        slowly, tumbling end over end.
//  PARAM: CSprite &sprite - the mine
//         CSprite &bossSprite - the mini-boss that dropped it
//         float velocityX - the ship's speed when it dropped it (px/s)
//         float targetY - the height the player ship is heading for
//
void MiniBoss00Mine_Drop( CSprite &sprite, CSprite &bossSprite, float velocityX, float targetY )
{
    CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    CStrategy @shotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
    CSprite @playerShipSprite = playerStrategy.getNode( "player_ship" ).getSprite();
    CCamera @camera = playerStrategy.getCamera();

    // Dropped from behind the ship, thrown up or down so the drag stops it at
    // the target height: with drag k it travels v / k before it stops
    float velX = velocityX;
    float velY = NGameDefs::MINI_BOSS_00_MINE_DRAG * (targetY - bossSprite.getPos().y);

    const int dropSign = (velocityX < 0) ? -1 : ((velocityX > 0) ? 1 : 0);
    sprite.setPos( bossSprite.getPos().x - (dropSign * NGameDefs::MINI_BOSS_00_MINE_DROP_OFFSET),
        bossSprite.getPos().y );

    // Tumbles with its leading end tipping down, in radians/sec
    const int tumbleDir = (velocityX < 0) ? 1 : -1;
    float spinRate = tumbleDir * randomInt( int(NGameDefs::MINI_BOSS_00_MINE_SPIN_MIN), int(NGameDefs::MINI_BOSS_00_MINE_SPIN_MAX) ) * MINI_BOSS_DEG_TO_RAD;
    float angle = 0;

    sprite.setRot();
    sprite.transform();

    float age = 0;

    while( true )
    {
        // Gone when it sinks out of the bottom of the view or gets old
        if( camera.inViewY( sprite.getTransPos(), sprite.getNode().getRadius() ) &&
            (age < NGameDefs::MINI_BOSS_00_MINE_LIFETIME) )
        {
            const float dt = HighResTimer.getElapsedTime() / 1000;

            // PORT: JS uses Math.exp(-drag * dt); the math add-on has no
            // exp(), so compute e^x with pow
            const float drag = pow( 2.718281828, -NGameDefs::MINI_BOSS_00_MINE_DRAG * dt );

            // Air drag slows it, gravity pulls it down (with the drag it sinks slowly)
            velX *= drag;
            velY = (velY * drag) - (NGameDefs::MINI_BOSS_00_MINE_GRAVITY * dt);
            sprite.incPos( velX * dt, velY * dt );

            // The tumble slows down with the drag too, to a lazy tumble
            const float tumble = tumbleDir * NGameDefs::MINI_BOSS_00_MINE_TUMBLE * MINI_BOSS_DEG_TO_RAD;
            spinRate = tumble + ((spinRate - tumble) * drag);
            angle += spinRate * dt;
            sprite.setRot( 0, 0, angle, false );

            // Wrap the mine at the map boundary
            if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );

            CNode @shieldNode = playerStrategy.getNode( "player_ship" ).findChild( "player_shield" );
            const bool checkChildren = (shieldNode !is null) && shieldNode.getSprite().isVisible();

            sprite.checkForCollision( playerStrategy, checkChildren );

            age += HighResTimer.getElapsedTime();

            Suspend();
            continue;
        }

        // Done with the mine
        shotStrategy.destroy( sprite.getNode() );
        break;
    }
}
