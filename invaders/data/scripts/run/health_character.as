//
//  FILE:  health_character.as
//  DESC:  The health character's scripts: animation and being hit. Ported
//         from the JavaScript game's runscripts.js.
//

//
//  DESC: The health character's idle animation, looping at 1.5 fps
//  PARAM: CSprite &sprite - the health character sprite
//
void HealthCharacter_Animation( CSprite &sprite )
{
    PlayAnim anim;
    anim.init( 1.5, true, sprite );

    while( true )
    {
        anim.execute();
        Suspend();
    }
}

//
//  DESC: The health character was shot: an explosion, hide the player shot,
//        and take the health character and its help marker off the run
//  PARAM: CSprite &sprite - the health character
//         CSprite &projectileSprite - the player shot
//
void HealthCharacter_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    CNode @explodeNode = enemyStrategy.create( "explode" );
    if( explodeNode !is null )
        explodeNode.getSprite().prepare( "explode", projectileSprite, sprite );

    // Hide the player shot; its script frees it when it leaves the view
    if( projectileSprite.getNode().getId() == PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );

    // The health character is gone, so release its building
    HealthCharacter_ClearTarget();

    // Take it and its help marker off the run
    for( uint i = 0; i < enemyStrategy.getActiveCount(); ++i )
    {
        CNode @node = enemyStrategy.getActiveNode( i );
        if( node is null )
            continue;

        const int id = node.getId();
        if( (id == HEALTH_CHARACTER) || (id == HEALTH_HELP) )
            enemyStrategy.destroy( node );
    }
}
