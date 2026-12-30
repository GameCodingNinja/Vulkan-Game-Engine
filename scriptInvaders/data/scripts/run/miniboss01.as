
//
//  FILE:  miniboss01.as
//  DESC:  mini_boss_01's ship scripts (hit, die)
//

//
//  DESC: Run the mini_boss_01 AI tree
//
void AI_MiniBoss01( CSprite &sprite )
{
    RunAIScript( sprite, "AI_MiniBoss01" );
}

//
//  DESC: Count a player shot on mini_boss_01 in its data (like the
//        JavaScript sprite's hitCount), returning true when it reaches the
//        current kill count and advancing that count for the next one.
//  PARAM: int nodeId - the mini-boss node's unique id
//
bool MiniBoss01_ApplyShotHit( int nodeId )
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

    if( data.hitCount == gMiniBoss01ShipHitCount )
    {
        // Each kill makes the next mini_boss_01 take more hits
        if( gMiniBoss01ShipHitCount < NGameDefs::MINI_BOSS_01_MAX_SHIP_HIT_COUNT )
            gMiniBoss01ShipHitCount += NGameDefs::MINI_BOSS_01_SHIP_HIT_INC;

        return true;
    }

    return false;
}

//
//  DESC: The die script was prepared on mini_boss_01: let its AI know it
//        is dying now, as the JavaScript MiniBoss01Ship_Die recycle does
//
bool MiniBoss01_PrepareDie( int nodeId )
{
    const uint id = uint( nodeId );
    CSprite @sprite = FindActiveSpriteByUniqueId(
        StrategyMgr.getStrategy( "_enemy_" ), id );
    CMiniBossData @data = MiniBossDataById( id );

    if( (data is null) && (sprite !is null) )
        @data = MiniBossData( sprite, true );

    if( data is null )
        return false;

    // Let this sprite die (its seek AI stops setting its Y when false)
    data.alive = false;
    return true;
}

//
//  DESC: Hit: show the explosion, hide the player shot
//  PARAM: CSprite &sprite - the mini-boss
//         CSprite &projectileSprite - what hit it
//
void MiniBoss01Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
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
//  DESC: Falls off the bottom of the screen spinning. Its alive flag is
//        cleared in MiniBoss01_PrepareDie() when the die script is prepared.
//  PARAM: CSprite &sprite - the mini-boss
//
void MiniBoss01Ship_Die( CSprite &sprite )
{
    // The AI stays while it falls, so the seek keeps moving it in X as the
    // JavaScript game's leaf does; it is removed at the end
    const float dest = -(Settings.getDeviceSizeHalf().h + sprite.getNode().getRadius());
    const float offsetY = abs( sprite.getPos().y - dest );

    CEasing easingY;
    easingY.init( sprite.getPos().y, dest, offsetY / 250, NEasing::inSine, 0, 0, true );

    float rotate = 0.04;
    float rotateVelocity = 0.00004;
    if( sprite.getRot().y > 1 )
    {
        rotate = -0.04;
        rotateVelocity = -0.00004;
    }

    while( true )
    {
        easingY.execute();
        sprite.setPos( sprite.getPos().x, easingY.getValue() );
        sprite.incRot( 0, 0, rotate * HighResTimer.getElapsedTime() );
        rotate += rotateVelocity * HighResTimer.getElapsedTime();

        if( easingY.isFinished() )
            break;

        Suspend();
    }

    SoundMgr.play( "(run)", "mini_boss_01_crash" );

    RemoveAIHead( sprite );
    RemoveMiniBossData( sprite );
    StrategyMgr.getStrategy( "_enemy_" ).destroy( sprite.getNode() );
}
