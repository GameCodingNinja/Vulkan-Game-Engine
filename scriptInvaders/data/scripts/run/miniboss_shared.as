
//
//  FILE:  miniboss_shared.as
//  DESC:  State and helpers shared by the mini-boss AI and ship scripts
//

//
//  DESC: Per-mini-boss state shared by its AI leaves and ship scripts (the
//        JavaScript game keeps these as fields on the sprite)
//
class CMiniBossData
{
    float moveX = 0;    // Flight speed, px a frame at 60 fps
    int hitCount = 0;   // Player shots that hit it
    bool alive = true;  // The mini-boss 01 die script clears it
}

array<CMiniBossData @> gMiniBossData;
array<uint> gMiniBossIds;

// The hits each mini-boss type takes (which grows per kill). The JavaScript
// game keeps these on the run state; they live here with the hit count so
// the collision helpers can compare the hit count and update the next one.
int gMiniBoss00ShipHitCount = NGameDefs::MINI_BOSS_00_INITIAL_SHIP_HIT_COUNT;
int gMiniBoss01ShipHitCount = NGameDefs::MINI_BOSS_01_INITIAL_SHIP_HIT_COUNT;

//
//  DESC: A mini-boss's shared state, made on first use
//
CMiniBossData @MiniBossData( CSprite @sprite, bool create = false )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gMiniBossIds.length(); ++i )
        if( gMiniBossIds[i] == id )
            return gMiniBossData[i];

    if( !create )
        return null;

    CMiniBossData @data = CMiniBossData();
    gMiniBossIds.insertLast( id );
    gMiniBossData.insertLast( data );

    return data;
}

CMiniBossData @MiniBossDataById( uint id )
{
    for( uint i = 0; i < gMiniBossIds.length(); ++i )
        if( gMiniBossIds[i] == id )
            return gMiniBossData[i];

    return null;
}

void RemoveMiniBossData( CSprite @sprite )
{
    const uint id = sprite.getNode().getUniqueId();

    for( uint i = 0; i < gMiniBossIds.length(); ++i )
    {
        if( gMiniBossIds[i] == id )
        {
            gMiniBossData.removeAt( i );
            gMiniBossIds.removeAt( i );
            break;
        }
    }
}

void ClearMiniBossData()
{
    gMiniBossData.resize( 0 );
    gMiniBossIds.resize( 0 );
    gMiniBoss00ShipHitCount = NGameDefs::MINI_BOSS_00_INITIAL_SHIP_HIT_COUNT;
    gMiniBoss01ShipHitCount = NGameDefs::MINI_BOSS_01_INITIAL_SHIP_HIT_COUNT;
}

//
//  DESC: What every mini-boss AI leaf needs: the node data, the head, the
//        sprite, and the mini-boss's shared state
//
class CMiniBossNode
{
    AINodeData @nodeData;
    AIHead @head;
    CSprite @sprite;
    CMiniBossData @data;

    void setup( AINodeData @inNodeData, AIHead @inHead, CSprite @inSprite )
    {
        @nodeData = inNodeData;
        @head = inHead;
        @sprite = inSprite;
        @data = MiniBossData( sprite, true );
    }
}
