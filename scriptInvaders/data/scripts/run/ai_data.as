
//
//  FILE:  ai_data.as
//  DESC:  Data shared by the enemy AI scripts, and the bookkeeping of
//         each enemy's AI head
//

//
//  DESC: The game objects the AI scripts use, filled the first time an AI
//        head runs. Only references go here: state that changes lives in
//        per-enemy data (the JavaScript game puts it on the sprite) or in
//        the group (per enemy type).
//  NOTE: PORT: JS gAIData also has `enemy` (the strategy's active node list)
//        and `groupPlayer` (the run sound group). The engine exposes active
//        nodes through enemyStrategy and plays sounds through SoundMgr, so
//        those references aren't stored. buildingsStrategy is the
//        `_buildings_` reference (gAIData.buildings holds its nodes); the
//        parallel arrays below track the engine-side state JS keeps on each
//        building sprite.
//
class CAIData
{
    CStrategy @playerShipStrategy;
    CSprite @playerShipSprite;
    CCamera @camera;
    array<CNode @> buildings;
    float minX = 0;
    float maxX = 0;
    CStrategy @enemyStrategy;
    CStrategy @enemyShotStrategy;
    CStrategy @buildingsStrategy;
}

CAIData gAIData;

// The health character's Y offset on each building type (building01 to
// building08), from the JavaScript game's level state
array<float> gBuildingTypeYOffset = { 80, 102, 45, 86, 110, 68, 66, 98 };

// The building type of each head in buildings.loader, in order (the block of
// 14 repeats across the loader). JS derives this per building from its node
// name suffix; this table is fixed to the loader order (OQ7: buildings are
// never reordered).
array<int> gBuildingTypeOrder = { 1, 4, 7, 2, 3, 8, 1, 5, 3, 2, 7, 4, 6, 5 };

// The Y offset of each building still in gAIData.buildings, parallel to it.
// Depends on the fixed buildings.loader order above (OQ7).
array<float> gBuildingYOffset;

// Per-building state, parallel to gAIData.buildings (the JavaScript game
// keeps these as fields on the building sprite). A destroyed building stays
// in the list while it falls, like JS's strategy node array, until its node
// is freed at the bottom of the screen.
array<bool> gBuildingDestroyed;
array<float> gBuildingRotDir;

// The unique ids of buildings whose fall finished (JS building.toBeDeleted);
// they stay here after the node leaves the strategy so the game-over scan of
// the remaining buildings can test them
array<uint> gBuildingToBeDeletedIds;

// The building list is filled on its first use: by the AI, or by a building
// being destroyed (so the count is right before any enemy existed)
bool gBuildingListFilled = false;

//
//  DESC: Fill the building list from the buildings strategy, once
//
void initBuildingList()
{
    if( gBuildingListFilled )
        return;

    CStrategy @buildingsStrategy = StrategyMgr.getStrategy( "_buildings_" );

    gAIData.buildings.resize( 0 );
    gBuildingYOffset.resize( 0 );
    gBuildingDestroyed.resize( 0 );
    gBuildingRotDir.resize( 0 );
    gBuildingToBeDeletedIds.resize( 0 );

    for( uint i = 0; i < buildingsStrategy.getActiveCount(); ++i )
    {
        gAIData.buildings.insertLast( buildingsStrategy.getActiveNode( i ) );
        gBuildingYOffset.insertLast( gBuildingTypeYOffset[gBuildingTypeOrder[i % 14] - 1] );
        gBuildingDestroyed.insertLast( false );
        gBuildingRotDir.insertLast( 0.005 );
    }

    gBuildingListFilled = true;
}

//
//  DESC: Fill the AI data if it hasn't been yet
//
void initAIData()
{
    if( gAIData.playerShipStrategy !is null )
        return;

    @gAIData.playerShipStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    @gAIData.playerShipSprite = gAIData.playerShipStrategy.getNode( "player_ship" ).getSprite();
    @gAIData.camera = gAIData.playerShipStrategy.getCamera();
    @gAIData.enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
    @gAIData.enemyShotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
    @gAIData.buildingsStrategy = StrategyMgr.getStrategy( "_buildings_" );

    initBuildingList();

    if( gAIData.buildings.length() > 0 )
    {
        gAIData.minX = gAIData.buildings[0].getObject().getPos().x;
        gAIData.maxX = gAIData.buildings[gAIData.buildings.length() - 1].getObject().getPos().x;
    }
}

//
//  DESC: Clear the AI data so the next level load fills it again
//
void clearAIData()
{
    @gAIData.playerShipStrategy = null;
    @gAIData.playerShipSprite = null;
    @gAIData.camera = null;
    gAIData.buildings.resize( 0 );
    gBuildingYOffset.resize( 0 );
    gBuildingDestroyed.resize( 0 );
    gBuildingRotDir.resize( 0 );
    gBuildingToBeDeletedIds.resize( 0 );
    gBuildingListFilled = false;
    gAIData.minX = 0;
    gAIData.maxX = 0;
    @gAIData.enemyStrategy = null;
    @gAIData.enemyShotStrategy = null;
    @gAIData.buildingsStrategy = null;
}

//
//  DESC: The index of a building in gAIData.buildings, or -1
//
int findBuildingIndex( CNode @node )
{
    if( node is null )
        return -1;

    if( !gBuildingListFilled )
        initBuildingList();

    const uint id = node.getUniqueId();

    for( uint i = 0; i < gAIData.buildings.length(); ++i )
        if( gAIData.buildings[i].getUniqueId() == id )
            return int(i);

    return -1;
}

//
//  DESC: Has this building been destroyed (its die script prepared)?
//
bool IsBuildingDestroyed( CNode @node )
{
    const int index = findBuildingIndex( node );
    return (index >= 0) && gBuildingDestroyed[index];
}

//
//  DESC: Has this building finished falling and been queued for deletion?
//
bool IsBuildingToBeDeleted( CNode @node )
{
    if( node is null )
        return false;

    const uint id = node.getUniqueId();

    for( uint i = 0; i < gBuildingToBeDeletedIds.length(); ++i )
        if( gBuildingToBeDeletedIds[i] == id )
            return true;

    return false;
}

//
//  DESC: Every building has finished falling: JS scans the buildings
//        strategy's nodes and requires each to have toBeDeleted
//
bool Run_AllBuildingsToBeDeleted()
{
    CStrategy @buildingsStrategy = StrategyMgr.getStrategy( "_buildings_" );
    if( buildingsStrategy is null )
        return true;

    for( uint i = 0; i < buildingsStrategy.getActiveCount(); ++i )
    {
        CNode @node = buildingsStrategy.getActiveNode( i );
        if( (node !is null) && !IsBuildingToBeDeleted( node ) )
            return false;
    }

    return true;
}

//
//  DESC: The die script was prepared on a building: set its destroyed flag
//        and pick its fall spin now, as the JavaScript Building_Die
//        constructor/recycle does. The building stays in the list while it
//        falls.
//  PARAM: CNode @node - the building node
//
void Building_PrepareDie( CNode @node )
{
    const int index = findBuildingIndex( node );
    if( index < 0 )
        return;

    gBuildingDestroyed[index] = true;
    gBuildingRotDir[index] = (randomInt( 0, 1 ) == 0) ? -0.005 : 0.005;
}

//
//  DESC: The fall spin picked when the die script was prepared
//
float Building_GetRotDir( CNode @node )
{
    const int index = findBuildingIndex( node );
    return (index >= 0) ? gBuildingRotDir[index] : 0.005;
}

//
//  DESC: The building reached the bottom of the screen and its node is
//        queued to be deleted
//
void Building_MarkToBeDeleted( CNode @node )
{
    if( node is null )
        return;

    const uint id = node.getUniqueId();
    for( uint i = 0; i < gBuildingToBeDeletedIds.length(); ++i )
        if( gBuildingToBeDeletedIds[i] == id )
            return;

    gBuildingToBeDeletedIds.insertLast( id );
}

//
//  DESC: Take a building out of the AI's list, after its fall finished
//  PARAM: CNode @node - the building node
//
void removeBuildingData( CNode @node )
{
    const int index = findBuildingIndex( node );
    if( index < 0 )
        return;

    gAIData.buildings.removeAt( index );
    gBuildingYOffset.removeAt( index );
    gBuildingDestroyed.removeAt( index );
    gBuildingRotDir.removeAt( index );
}

//
//  DESC: The living AI heads, by their sprite's unique id
//
array<AIHead @> gAIHeads;
array<uint> gAIHeadIds;

void AddAIHead( CSprite @sprite, AIHead @head )
{
    gAIHeads.insertLast( head );
    gAIHeadIds.insertLast( sprite.getNode().getUniqueId() );
}

bool HasAIHead( CSprite @sprite )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gAIHeadIds.length(); ++i )
        if( gAIHeadIds[i] == id )
            return true;

    return false;
}

//
//  DESC: Free an enemy's AI head (its die script). The AI script's loop
//        sees it gone and returns.
//
void RemoveAIHead( CSprite @sprite )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gAIHeadIds.length(); ++i )
    {
        if( gAIHeadIds[i] == id )
        {
            AIMgr.destroy( gAIHeads[i] );
            gAIHeads.removeAt( i );
            gAIHeadIds.removeAt( i );
            break;
        }
    }
}

void ClearAIHeads()
{
    for( uint i = 0; i < gAIHeads.length(); ++i )
        AIMgr.destroy( gAIHeads[i] );

    gAIHeads.resize( 0 );
    gAIHeadIds.resize( 0 );
}

//
//  DESC: Register every enemy AI's scripts and load its trees. Called
//        synchronously from CRunState.init() on the main thread before the
//        strategies activate (JavaScript loads the AI XML before the strategy
//        loader); each enemy's file registers its own scripts.
//
void Run_RegisterAndLoadAI()
{
    AIMgr.registerHead( "AI_Enemy_Head" );

    Wreck00_RegisterAI();
    MiniBoss00_RegisterAI();
    MiniBoss01_RegisterAI();
    Pest00_RegisterAI();
    Pest01_RegisterAI();
    Boss00_RegisterAI();

    // The run state in (main) calls this at restart, before the strategies
    // reload: a separate script group can't call it directly
    scriptCleanupCallback.set( @Run_ClearRunAI );
}

//
//  DESC: Clear the run's AI state before its strategies reload (on
//        restart). Called through scriptCleanupCallback from
//        CRunState.restartGame(); the state lives in the (run) group.
//
void Run_ClearRunAI()
{
    ClearAIHeads();
    ClearWreckData();
    ClearMiniBossData();
    ClearPest00Data();
    ClearPest01Data();
    ClearBossData();
    ClearHealthCharacterData();
    AIMgr.clearGroups();
    clearAIData();
}

//
//  DESC: The sprite script that runs an enemy's AI tree
//  PARAM: const string &in treeName - the loaded AI tree
//
void RunAIScript( CSprite &sprite, const string &in treeName )
{
    AIHead @head = AIMgr.create( treeName, sprite );
    AddAIHead( sprite, head );

    while( HasAIHead( sprite ) )
    {
        if( head.execute() )
            break;

        Suspend();
    }

    RemoveAIHead( sprite );
}

//
//  DESC: The head (root) node of every enemy AI tree: fills the shared
//        AI data the first time it runs
//  NOTE: PORT: JS's AI_Enemy_Head extends AIHead and passes gAIData to it.
//        Script AI heads here share the gAIData global, so the class just
//        supplies the engine head init() callback.
//
class AI_Enemy_Head
{
    AI_Enemy_Head( AINodeData @nodeData ) {}

    void init()
    {
        initAIData();
    }
}
