
//
//  FILE:  health_character.as
//  DESC:  The health character: its animation, hit, spawn, and the
//         per-character state the JavaScript game keeps on the sprite
//

//
//  DESC: Per-health-character state (the JavaScript game keeps these as
//        fields on the health sprite)
//
class CHealthCharacterData
{
    CNode @targetBuilding;  // The building it stands on
    uint helpUniqueId = 0;  // Its "help" marker node's unique id
}

array<CHealthCharacterData @> gHealthCharacterData;
array<uint> gHealthCharacterIds;

//
//  DESC: A health character's shared state, made on first use
//
CHealthCharacterData @HealthCharacterData( CSprite @sprite, bool create = false )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gHealthCharacterIds.length(); ++i )
        if( gHealthCharacterIds[i] == id )
            return gHealthCharacterData[i];

    if( !create )
        return null;

    CHealthCharacterData @data = CHealthCharacterData();
    gHealthCharacterIds.insertLast( id );
    gHealthCharacterData.insertLast( data );

    return data;
}

CHealthCharacterData @HealthCharacterDataById( uint id )
{
    for( uint i = 0; i < gHealthCharacterIds.length(); ++i )
        if( gHealthCharacterIds[i] == id )
            return gHealthCharacterData[i];

    return null;
}

void RemoveHealthCharacterDataById( uint id )
{
    for( uint i = 0; i < gHealthCharacterIds.length(); ++i )
    {
        if( gHealthCharacterIds[i] == id )
        {
            gHealthCharacterData.removeAt( i );
            gHealthCharacterIds.removeAt( i );
            break;
        }
    }
}

void ClearHealthCharacterData()
{
    gHealthCharacterData.resize( 0 );
    gHealthCharacterIds.resize( 0 );
}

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
//  DESC: The health character was shot: its explosion and hidden shot were
//        prepared by the collision callback, as the JavaScript constructor
//        does; its execute recycles only this character and its help marker
//  PARAM: CSprite &sprite - the health character
//         CSprite &projectileSprite - the player shot (unused; the prepare
//         call supplies both arguments like the JS constructor)
//  NOTE: The JS constructor/recycle runs at prepareScript time; because AS
//        prepare queues this coroutine, collisionCallBack() performs that
//        prepare-time part (explosion, hidden shot, target release).
//
void HealthCharacter_Hit( CSprite &sprite, CSprite &projectileSprite )
{
    DestroyHealthCharacterPair( sprite );
}

//
//  DESC: Take this health character and its own help marker off the run,
//        and release its building lock (the JavaScript recycle of the
//        specific hit node and its 'help')
//  PARAM: CSprite @healthSprite - the health character
//
void DestroyHealthCharacterPair( CSprite @healthSprite )
{
    if( healthSprite is null )
        return;

    const uint id = healthSprite.getNode().getUniqueId();
    CStrategy @enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );

    CHealthCharacterData @data = HealthCharacterDataById( id );
    uint helpId = 0;

    if( data !is null )
    {
        @data.targetBuilding = null;
        helpId = data.helpUniqueId;
    }

    // Find this character's own help marker before deleting either node
    CNode @helpNode = null;
    if( (enemyStrategy !is null) && (helpId != 0) )
    {
        for( uint i = 0; i < enemyStrategy.getActiveCount(); ++i )
        {
            CNode @node = enemyStrategy.getActiveNode( i );
            if( (node !is null) && (node.getUniqueId() == helpId) )
            {
                @helpNode = node;
                break;
            }
        }
    }

    RemoveHealthCharacterDataById( id );

    if( enemyStrategy !is null )
    {
        enemyStrategy.destroy( healthSprite.getNode() );

        if( helpNode !is null )
            enemyStrategy.destroy( helpNode );
    }
}

//
//  DESC: Release the health character's building lock (called synchronously
//        by the run state when a player shot hits it, before the queued hit
//        script runs)
//  PARAM: int nodeId - the health character node's unique id
//  RET: bool - true when the health character had state
//
bool HealthCharacter_ClearTarget( int nodeId )
{
    CHealthCharacterData @data = HealthCharacterDataById( uint( nodeId ) );
    if( data is null )
        return false;

    @data.targetBuilding = null;
    return true;
}

//
//  DESC: The player picked up this health character: take this character
//        and its own help marker off the run and release its building lock
//  PARAM: int nodeId - the health character node's unique id
//  RET: bool - true when the character was found
//
bool HealthCharacter_Pickup( int nodeId )
{
    CSprite @healthSprite = FindActiveSpriteByUniqueId(
        StrategyMgr.getStrategy( "_enemy_" ), uint( nodeId ) );

    if( healthSprite is null )
        return false;

    DestroyHealthCharacterPair( healthSprite );
    return true;
}

//
//  DESC: Is a building free for the health character? Not destroyed and
//        not targeted by an enemy
//  PARAM: CNode @building - the building node
//
bool IsBuildingFree( CNode @building )
{
    if( IsBuildingDestroyed( building ) )
        return false;

    return !IsBuildingTargeted( building );
}

//
//  DESC: Spawn the health character on a random free building, if there
//        is one. Called synchronously from the run state's spawn timer.
//  RET: bool - true when the health character and its help marker spawned
//  NOTE: PORT: JS RunState.handleEnemySpawn() creates and positions these;
//        this lives in (run) because the enemy strategy and health data do.
//
bool Run_TrySpawnHealthCharacter()
{
    if( gAIData.buildingsStrategy is null )
        initAIData();

    // Count the free buildings
    int freeCount = 0;
    for( uint i = 0; i < gAIData.buildings.length(); ++i )
        if( IsBuildingFree( gAIData.buildings[i] ) )
            freeCount++;

    if( freeCount > 0 )
    {
        // Pick one of them
        int index = randomInt( 0, freeCount - 1 );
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

        CNode @helpNode = gAIData.enemyStrategy.create( "help" );
        CNode @healthNode = gAIData.enemyStrategy.create( "health_character" );

        if( (helpNode !is null) && (healthNode !is null) )
        {
            // Stand on the building
            const CPoint buildingPos = gAIData.buildings[targetIndex].getObject().getPos();
            const float y = buildingPos.y + gBuildingYOffset[targetIndex];

            healthNode.getSprite().setPos( buildingPos.x, y );
            helpNode.getSprite().setPos( buildingPos.x, y + 90 );

            // Lock this building like the JavaScript sprite's targetBuilding
            CHealthCharacterData @data = HealthCharacterData( healthNode.getSprite(), true );
            @data.targetBuilding = gAIData.buildings[targetIndex];
            data.helpUniqueId = helpNode.getUniqueId();

            return true;
        }
    }

    return false;
}
