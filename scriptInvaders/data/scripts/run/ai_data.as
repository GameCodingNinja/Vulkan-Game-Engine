
//
//  FILE:  ai_data.as
//  DESC:  Data shared by the enemy AI scripts, and the bookkeeping of
//         each enemy's AI head
//

//
//  DESC: The game objects the AI scripts use, filled the first time an AI
//        head runs. Only references go here: state that changes lives in
//        CWreck00Data (per enemy) or in the group (per enemy type).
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

bool gAIHeadFilled = false;

// The health character's Y offset on each building type (building01 to
// building08), from the JavaScript game's level state
array<float> gBuildingTypeYOffset = { 80, 102, 45, 86, 110, 68, 66, 98 };

// The building type of each head in run.loader, in order (the block of 14
// repeats twice)
array<int> gBuildingTypeOrder = { 1, 4, 7, 2, 3, 8, 1, 5, 3, 2, 7, 4, 6, 5 };

// The Y offset of each living building, parallel to gAIData.buildings
array<float> gBuildingYOffset;

// Buildings that have started falling (removed from gAIData.buildings at once)
int gBuildingsFallingCount = 0;

// The building list is filled on its first use: by the AI, or by a building
// being destroyed (so the count is right before any enemy existed)
bool gBuildingListFilled = false;

//
//  DESC: Fill the living building list from the buildings strategy, once
//
void InitBuildingList()
{
    if( gBuildingListFilled )
        return;

    CStrategy @buildingsStrategy = StrategyMgr.getStrategy( "_buildings_" );

    gAIData.buildings.resize( 0 );
    gBuildingYOffset.resize( 0 );

    for( uint i = 0; i < buildingsStrategy.getActiveCount(); ++i )
    {
        gAIData.buildings.insertLast( buildingsStrategy.getActiveNode( i ) );
        gBuildingYOffset.insertLast( gBuildingTypeYOffset[gBuildingTypeOrder[i % 14] - 1] );
    }

    gBuildingListFilled = true;
}

//
//  DESC: Fill the AI data if it hasn't been yet
//
void InitAIData()
{
    if( gAIData.playerShipStrategy !is null )
        return;

    @gAIData.playerShipStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    @gAIData.playerShipSprite = gAIData.playerShipStrategy.getNode( "player_ship" ).getSprite();
    @gAIData.camera = gAIData.playerShipStrategy.getCamera();
    @gAIData.enemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
    @gAIData.enemyShotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
    @gAIData.buildingsStrategy = StrategyMgr.getStrategy( "_buildings_" );

    InitBuildingList();

    if( gAIData.buildings.length() > 0 )
    {
        gAIData.minX = gAIData.buildings[0].getObject().getPos().x;
        gAIData.maxX = gAIData.buildings[gAIData.buildings.length() - 1].getObject().getPos().x;
    }

    gAIHeadFilled = true;
}

//
//  DESC: Clear the AI data so the next level load fills it again
//
void ClearAIData()
{
    @gAIData.playerShipStrategy = null;
    @gAIData.playerShipSprite = null;
    @gAIData.camera = null;
    gAIData.buildings.resize( 0 );
    gBuildingYOffset.resize( 0 );
    gBuildingsFallingCount = 0;
    gBuildingListFilled = false;
    gAIData.minX = 0;
    gAIData.maxX = 0;
    @gAIData.enemyStrategy = null;
    @gAIData.enemyShotStrategy = null;
    @gAIData.buildingsStrategy = null;

    gAIHeadFilled = false;
}

//
//  DESC: Take a building out of the AI's list, before its node is freed
//  PARAM: CNode @node - the building node
//
void RemoveBuildingData( CNode @node )
{
    if( node is null )
        return;

    InitBuildingList();

    const uint id = node.getUniqueId();

    for( uint i = 0; i < gAIData.buildings.length(); ++i )
    {
        if( gAIData.buildings[i].getUniqueId() == id )
        {
            gAIData.buildings.removeAt( i );
            gBuildingYOffset.removeAt( i );
            break;
        }
    }
}

//
//  DESC: Random int in [minValue, maxValue]
//
int RandomInt( int minValue, int maxValue )
{
    if( maxValue <= minValue )
        return minValue;

    return minValue + int( RandomArbitrary( 0, float( maxValue - minValue + 1 ) ) );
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
//  DESC: Register every enemy AI's scripts and load its trees. Runs in the
//        (run) script group on the main thread at level start; each enemy's
//        own file registers its own.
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
//        restart). Spawned in the (run) group, since its state lives here.
//
void Run_ClearRunAI()
{
    ClearAIHeads();
    ClearWreckData();
    ClearMiniBossData();
    ClearPest00Data();
    ClearPest01Data();
    ClearBossData();
    AIMgr.clearGroups();
    ClearAIData();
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
//
class AI_Enemy_Head
{
    AI_Enemy_Head( AINodeData @nodeData ) {}

    void init()
    {
        InitAIData();
    }
}
