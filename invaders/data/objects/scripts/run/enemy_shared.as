
//
//  FILE:  enemy_shared.as
//  DESC:  Scripts every enemy type uses
//

//
//  DESC: Is a building already targeted by an enemy (a wreck locked onto it,
//        or the boss attacking it)? The JavaScript game checks every enemy's
//        targetBuilding.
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
            if( (wreckData !is null) && (wreckData.building is building) )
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
    while( true )
    {
        // Collision can be off for a while without the enemy being done (a
        // boss descends with it off), so keep checking; a dying enemy just
        // finds nothing until its node is freed.
        if( sprite.isCollisionEnabled() )
        {
            // The camera comes from the AI data, or the player strategy before
            // the AI has filled it (the health character)
            CStrategy @playerStrategy = gAIData.playerShipStrategy;
            if( playerStrategy is null )
                @playerStrategy = StrategyMgr.getStrategy( "_player_ship_" );

            if( (playerStrategy !is null) &&
                playerStrategy.getCamera().inView( sprite.getTransPos(), sprite.getNode().getRadius() ) )
            {
                bool checkChildren = false;

                CNode @shieldNode = playerStrategy.getNode( "player_ship" ).findChild( "player_shield" );
                if( shieldNode !is null )
                    checkChildren = shieldNode.getSprite().isVisible();

                sprite.checkForCollision( playerStrategy, checkChildren );
            }
        }

        Suspend();
    }
}
