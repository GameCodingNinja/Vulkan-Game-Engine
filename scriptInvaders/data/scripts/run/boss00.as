
//
//  FILE:  boss00.as
//  DESC:  boss00's sprite scripts: the AI entry, the hit, the die with
//         death bursts, and its missiles
//

//
//  DESC: Run the boss00 AI tree
//
void AI_Boss00( CSprite &sprite )
{
    RunAIScript( sprite, "AI_Boss00" );
}

//
//  DESC: Is the boss vulnerable (attacking a building, hit bar active)?
//  PARAM: int nodeId - the boss node's unique id
//
bool Boss00_IsVulnerable( int nodeId )
{
    CBossData @data = BossDataById( uint( nodeId ) );

    return (data !is null) && data.vulnerable;
}

//
//  DESC: Apply a player shot to the boss while vulnerable (called
//        synchronously by the run state's collision callback): drain the
//        hit bar; when it's empty the attack is interrupted and the boss
//        loses a health point.
//  PARAM: int nodeId - the boss node's unique id
//  RET: bool - true when the boss's health is depleted
//
bool Boss00_ApplyShotHit( int nodeId )
{
    CBossData @data = BossDataById( uint( nodeId ) );

    if( (data is null) || !data.vulnerable )
        return false;

    // Drain the hit bar
    data.bossHitBar -= 1;
    if( data.hitBarCtrl !is null )
        data.hitBarCtrl.setProgressBarValue( float(data.bossHitBar) );

    // Depleted: interrupt the attack and cost the boss a health point
    if( data.bossHitBar <= 0 )
    {
        SetBossVulnerable( data, false );
        data.interrupted = true;

        // It fires missiles faster each time its hit bar is depleted
        data.fireInterval -= NGameDefs::BOSS00_FIRE_INTERVAL_STEP;

        data.bossHealth -= 1;
        if( data.healthBarCtrl !is null )
            data.healthBarCtrl.setProgressBarValue( float(data.bossHealth) );

        // Health depleted: the boss dies
        if( data.bossHealth <= 0 )
            return true;
    }

    return false;
}

//
//  DESC: The die script was prepared on the boss: remove its AI, dispatch
//        the defeated event, hide the beam and bars, and restore a building
//        caught mid-attack now, as the JavaScript Boss00Ship_Die
//        constructor/recycle does.
//
bool Boss00_PrepareDie( int nodeId )
{
    const uint id = uint( nodeId );
    CSprite @sprite = FindActiveSpriteByUniqueId(
        StrategyMgr.getStrategy( "_enemy_" ), id );

    if( sprite !is null )
        RemoveAIHead( sprite );

    // The level switches back to the game music
    DispatchEvent( NGameDefs::EGE_BOSS_DEFEATED );

    CBossData @data = BossDataById( id );
    CSprite @beamSprite = (data !is null) ? data.beamSprite : null;

    // JS looks the beam child up at die time, so do the same when the boss
    // node is available
    if( sprite !is null )
    {
        CNode @beamNode = sprite.getNode().findChild( "boss00_beam" );
        if( beamNode !is null )
            @beamSprite = beamNode.getSprite();
    }

    // Hide the beam and the progress bars
    if( beamSprite !is null )
        beamSprite.setVisible( false );

    if( data !is null )
    {
        if( data.healthBarCtrl !is null )
            data.healthBarCtrl.setVisible( false );

        if( data.hitBarCtrl !is null )
            data.hitBarCtrl.setVisible( false );

        // Restore a building caught mid-attack
        if( data.targetBuilding !is null )
        {
            data.targetBuilding.getObject().setPos( data.buildingBaseX, data.buildingBaseY );
            @data.targetBuilding = null;
        }
    }

    return true;
}

//
//  DESC: A player shot hit the boss: show the explosion and hide the shot.
//        The hit bar, health and death are handled by the run state's
//        collision callback, as in the JavaScript game.
//  PARAM: CSprite &sprite - the boss
//         CSprite &projectileSprite - the player shot
//
void Boss00Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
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
//  DESC: The boss died: falls off the screen spinning, with staggered bursts
//        of explosions on the way. Its AI removal, defeated event, beam/bar
//        hiding, and building restore run in Boss00_PrepareDie() when the
//        die script is prepared.
//  PARAM: CSprite &sprite - the boss
//
void Boss00Ship_Die( CSprite &sprite )
{
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    const float dest = -(Settings.getDeviceSizeHalf().h + sprite.getNode().getRadius());
    const float offsetY = abs( sprite.getPos().y - dest );

    CEasing easingY;
    easingY.init( sprite.getPos().y, dest, offsetY / 450, NEasing::inSine, 0, 0, true );

    float rotate = -0.003;
    float rotateVelocity = -0.00001;

    // First burst right away
    int burstCount = NGameDefs::BOSS00_DEATH_BURSTS;
    float burstTime = 0;

    while( true )
    {
        const float elapsed = HighResTimer.getElapsedTime();

        easingY.execute();
        sprite.setPos( sprite.getPos().x, easingY.getValue() );
        sprite.incRot( 0, 0, rotate * elapsed );
        rotate += rotateVelocity * elapsed;

        // Staggered bursts of random size scattered over the body
        if( burstCount > 0 )
        {
            burstTime -= elapsed;
            if( burstTime <= 0 )
            {
                burstTime = NGameDefs::BOSS00_DEATH_BURST_INTERVAL;
                --burstCount;

                CNode @explodeNode = enemyStrategy.create( "explode" );
                if( explodeNode !is null )
                {
                    explodeNode.getSprite().prepare( "explode", sprite, sprite,
                        RandomArbitrary( -NGameDefs::BOSS00_DEATH_BURST_SPREAD_X, NGameDefs::BOSS00_DEATH_BURST_SPREAD_X ),
                        RandomArbitrary( -NGameDefs::BOSS00_DEATH_BURST_SPREAD_Y, NGameDefs::BOSS00_DEATH_BURST_SPREAD_Y ) );

                    const float scale = RandomArbitrary( NGameDefs::BOSS00_DEATH_BURST_SCALE_MIN, NGameDefs::BOSS00_DEATH_BURST_SCALE_MAX );
                    explodeNode.getSprite().setScale( scale, scale );
                }

                SoundMgr.play( "(run)", "enemy_explosion" );
            }
        }

        if( easingY.isFinished() )
            break;

        Suspend();
    }

    SoundMgr.play( "(run)", "boss_crash" );

    RemoveBossData( sprite );
    enemyStrategy.destroy( sprite.getNode() );
}

//
//  DESC: A boss00 missile: launched from the boss, curves around to home in
//        on the player, and commits to a straight final run when close.
//  PARAM: CSprite &sprite - the missile
//         CSprite &bossSprite - the boss that fired it
//
void Boss00Shot_Fire( CSprite &sprite, CSprite &bossSprite )
{
    CStrategy @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    CStrategy @shotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
    CSprite @playerShipSprite = playerStrategy.getNode( "player_ship" ).getSprite();
    CCamera @camera = playerStrategy.getCamera();

    // Launch from the center area of the boss, randomly from either side
    const int sideSign = (randomInt( 0, 1 ) == 0) ? -1 : 1;
    sprite.setPos( bossSprite.getPos() );
    sprite.incPos( sideSign * NGameDefs::BOSS00_MISSILE_SPAWN_OFFSET_X );

    // Shoot straight up or down at random, then curve to the player
    const bool up = (randomInt( 0, 1 ) == 0);
    float heading = up ? (MATH_PI / 2) : -(MATH_PI / 2);

    // Launched from the side away from the player: force the turn outward so
    // it shoots out and loops back around
    int loopTurnSign = 0;
    const float bossToPlayerX = WrapDelta( playerShipSprite.getPos().x - bossSprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
    if( ((bossToPlayerX < 0) ? -1 : 1) != sideSign )
        loopTurnSign = up ? -sideSign : sideSign;

    sprite.setRot( 0, 0, heading, false );

    sprite.setFrame( 0 );
    float animTime = NGameDefs::BOSS00_MISSILE_ANIM_MS;
    float age = 0;
    bool locked = true;

    sprite.transform();

    while( true )
    {
        if( camera.inViewY( sprite.getTransPos(), sprite.getNode().getRadius() ) )
        {
            // Fly straight out of the launch first, then start curving toward the player
            if( locked && (age >= NGameDefs::BOSS00_MISSILE_LAUNCH_TIME) )
            {
                const float deltaX = WrapDelta( playerShipSprite.getPos().x - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
                const float deltaY = playerShipSprite.getPos().y - sprite.getPos().y;
                const float distSq = (deltaX * deltaX) + (deltaY * deltaY);

                // Shortest angular difference from the heading to the player
                float turn = atan2( deltaY, deltaX ) - heading;
                if( turn > MATH_PI )
                    turn -= MATH_TWO_PI;
                else if( turn < -MATH_PI )
                    turn += MATH_TWO_PI;

                // Outward loop is done once the natural turn is in the same direction
                if( (loopTurnSign != 0) && (((turn < 0) ? -1 : 1) == loopTurnSign) )
                    loopTurnSign = 0;

                // Still looping out
                if( loopTurnSign != 0 )
                {
                    heading += loopTurnSign * DegPerSecToRadPerMs( NGameDefs::BOSS00_MISSILE_LOOP_TURN_RATE ) * HighResTimer.getElapsedTime();
                }
                // Close and lined up: commit to a straight final run
                else if( (distSq < (NGameDefs::BOSS00_MISSILE_LOCK_DIST * NGameDefs::BOSS00_MISSILE_LOCK_DIST)) &&
                         (abs( turn ) < (NGameDefs::BOSS00_MISSILE_LOCK_ALIGN * MATH_DEG_TO_RAD)) )
                {
                    locked = false;
                }
                else
                {
                    const float maxTurn = DegPerSecToRadPerMs( NGameDefs::BOSS00_MISSILE_TURN_RATE ) * HighResTimer.getElapsedTime();
                    if( turn > maxTurn )
                        turn = maxTurn;
                    else if( turn < -maxTurn )
                        turn = -maxTurn;

                    heading += turn;
                }

                heading = normalizeAngle( heading );
            }

            // Fly along the heading with the nose facing the flight direction
            const float moveInc = HighResTimer.getElapsedTime() * NGameDefs::BOSS00_MISSILE_SPEED;
            sprite.incPos( cos( heading ) * moveInc, sin( heading ) * moveInc );
            sprite.setRot( 0, 0, heading, false );

            // Cycle between the two animation frames
            animTime -= HighResTimer.getElapsedTime();
            if( animTime <= 0 )
            {
                animTime = NGameDefs::BOSS00_MISSILE_ANIM_MS;
                sprite.setFrame( uint(1 - int(sprite.getCurrentFrame())) );
            }

            // Wrap at the map boundary
            if( sprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            else if( sprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
                sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );

            CNode @shieldNode = playerStrategy.getNode( "player_ship" ).findChild( "player_shield" );
            const bool checkChildren = (shieldNode !is null) && shieldNode.getSprite().isVisible();

            sprite.checkForCollision( playerStrategy, checkChildren );

            age += HighResTimer.getElapsedTime();
            if( age < NGameDefs::BOSS00_MISSILE_LIFETIME )
            {
                Suspend();
                continue;
            }
        }

        // Done with the missile
        shotStrategy.destroy( sprite.getNode() );
        break;
    }
}

//
//  DESC: The boss missile hit the player: hide it, its flight script frees it
//  NOTE: PORT: JS's hit recycle removes the shot node at once; the engine has
//        no node pool, so it stays hidden until the flight script destroys it
//        at the end of its lifetime or view.
//
void Boss00Shot_Hit( CSprite &sprite )
{
    sprite.setVisible( false );
}
