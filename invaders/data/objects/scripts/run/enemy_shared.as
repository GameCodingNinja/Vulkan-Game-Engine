
//
//  FILE:  enemy_shared.as
//  DESC:  Scripts every enemy type uses
//

//
//  DESC: Check the enemy against the player ship. Its collision data has
//        collisionSignal set, so the hit calls the game's collision signal.
//
void EnemyShip_CheckForCollideWithPlayer( CSprite &sprite )
{
    while( true )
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

            // Shot down: the ship let go of the enemy
            if( !sprite.isCollisionEnabled() )
                break;
        }

        Suspend();
    }
}
