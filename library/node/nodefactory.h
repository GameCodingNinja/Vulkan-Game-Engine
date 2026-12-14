
//
//  FILE:  nodefactory.h
//  DESC:  Class factory for node creation.
//         Creates CCompositeNodes from CNodeData and
//         assembles full node trees from CNodeDataList.
//

#pragma once

// Standard lib dependencies
#include <memory>

// Forward declaration(s)
class CCompositeNode;
class CNodeData;
class CNodeDataList;

namespace NNodeFactory
{
    // Create a single node from node data
    std::unique_ptr<CCompositeNode> Create( const CNodeData & rNodeData );

    // Create a full node tree from a node data list. Call init() on the head
    // once any overrides are applied.
    std::unique_ptr<CCompositeNode> Create( const CNodeDataList & rNodeDataList );
};
