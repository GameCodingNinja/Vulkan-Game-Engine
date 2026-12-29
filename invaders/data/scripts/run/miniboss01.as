//
//  FILE:  miniboss01.as
//  DESC:  mini_boss_01's ship scripts (hit, die). Ported from the
//         JavaScript game's miniboss01scripts.js.
//

//
//  DESC: Run the mini_boss_01 AI tree
//  PARAM: CSprite &sprite - the mini_boss_01 ship
//
void AI_MiniBoss01( CSprite &sprite )
{
    RunAIScript( sprite, "AI_MiniBoss01" );
}

//
//  DESC: Hit: show the explosion and hide the player shot
//  PARAM: CSprite &sprite - the mini-boss
//         CSprite &projectileSprite - what hit it
//
void MiniBoss01Ship_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    if( projectileSprite.getNode().getId() != PLAYER_SHIP_ID )
    {
        CNode @explodeNode = enemyStrategy.create( "explode" );
        if( explodeNode !is null )
            explodeNode.getSprite().prepare( "explode", projectileSprite, sprite );
    }

    // Hide the player shot; its script frees it when it leaves the view
    if( projectileSprite.getNode().getId() == PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );
}

//
//  DESC: Falls off the bottom of the screen spinning
//  PARAM: CSprite &sprite - the mini-boss
//
void MiniBoss01Ship_Die( CSprite &sprite )
{
    // The AI stays while it falls, so the seek keeps moving it in X as the
    // JavaScript game's leaf does; it is removed at the end
    CMiniBossData @data = MiniBossData( sprite, true );
    if( data !is null )
        data.alive = false;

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
