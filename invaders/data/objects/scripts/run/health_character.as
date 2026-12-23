
//
//  FILE:  health_character.as
//  DESC:  The health character: its animation, hit, and spawn
//

//
//  DESC: The health character's idle animation, looping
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
//  DESC: The health character was shot: an explosion, then it and its
//        "help" marker go
//  PARAM: CSprite &sprite - the health character
//         CSprite &projectileSprite - the player shot
//
void HealthCharacter_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    CNode @explodeNode = enemyStrategy.create( "explode" );
    if( explodeNode !is null )
    {
        // The health character is freed below, so the explosion must not
        // follow it after this frame
        explodeNode.getSprite().prepare( "explode", projectileSprite, sprite, enemyStrategy, false );
    }

    // Hide the player shot; its script frees it when it leaves the view
    if( projectileSprite.getNode().getId() == NGameDefs::PLAYER_SHOT_ID )
        projectileSprite.setVisible( false );

    // It and its help marker go (getNode() throws for one that isn't there)
    for( uint i = 0; i < enemyStrategy.getActiveCount(); ++i )
    {
        CNode @node = enemyStrategy.getActiveNode( i );
        const int id = node.getId();

        if( (id == NGameDefs::HEALTH_CHARACTER) || (id == NGameDefs::HEALTH_HELP) )
            enemyStrategy.destroy( node );
    }
}

//
//  DESC: Is a building free for the health character? Not destroyed and
//        not targeted by an enemy
//  PARAM: CNode @building - the building node
//
bool IsBuildingFree( CNode @building )
{
    if( gAIData.enemyStrategy is null )
        return true;

    for( uint i = 0; i < gAIData.enemyStrategy.getActiveCount(); ++i )
    {
        CSprite @other = gAIData.enemyStrategy.getActiveNode( i ).getSprite();
        CWreck00Data @otherData = (other !is null) ? WreckData( other ) : null;

        if( (otherData !is null) && (otherData.building is building) )
            return false;
    }

    return true;
}

//
//  DESC: Spawn the health character on a random free building, if there
//        is one. Runs in the (run) group from the run state's spawn timer,
//        which it tells when one spawned.
//
void Run_TrySpawnHealthCharacter()
{
    if( gAIData.buildingsStrategy is null )
        InitAIData();

    // Count the free buildings
    int freeCount = 0;
    for( uint i = 0; i < gAIData.buildings.length(); ++i )
        if( IsBuildingFree( gAIData.buildings[i] ) )
            freeCount++;

    if( freeCount > 0 )
    {
        // Pick one of them
        int index = RandomInt( 0, freeCount - 1 );
        uint targetIndex = 0;

        for( uint i = 0; i < gAIData.buildings.length(); ++i )
        {
            if( IsBuildingFree( gAIData.buildings[i] ) && ((index--) == 0) )
            {
                targetIndex = i;
                break;
            }
        }

        SoundMgr.play( "(run)", "health_char_spawn" );

        CNode @helpNode = gAIData.enemyStrategy.create( "help", "help" );
        CNode @healthNode = gAIData.enemyStrategy.create( "health_character", "health_character" );

        if( (helpNode !is null) && (healthNode !is null) )
        {
            // Stand on the building
            const CPoint buildingPos = gAIData.buildings[targetIndex].getObject().getPos();
            const float y = buildingPos.y + gBuildingYOffset[targetIndex];

            healthNode.getSprite().setPos( buildingPos.x, y );
            helpNode.getSprite().setPos( buildingPos.x, y + 90 );

            DispatchEvent( NGameDefs::EGE_HEALTH_SPAWNED );
        }
    }
}
