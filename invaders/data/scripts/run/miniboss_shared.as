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
    bool alive = true;  // MiniBoss01Ship_Die clears it
}

array<CMiniBossData @> gMiniBossData;
array<uint> gMiniBossIds;

//
//  DESC: A mini-boss's shared state, made on first use
//  PARAM: CSprite @sprite - the mini-boss ship
//         bool create - make the state when it doesn't exist yet
//
CMiniBossData @MiniBossData( CSprite @sprite, bool create = false )
{
    if( sprite is null )
        return null;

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

//
//  DESC: Drop a dead mini-boss's state
//  PARAM: CSprite @sprite - the mini-boss ship
//
void RemoveMiniBossData( CSprite @sprite )
{
    if( sprite is null )
        return;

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

//
//  DESC: Clear every mini-boss's state (restart)
//
void ClearMiniBossData()
{
    gMiniBossData.resize( 0 );
    gMiniBossIds.resize( 0 );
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
