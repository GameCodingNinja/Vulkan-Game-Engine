//
//  FILE:  aitree.h
//  DESC:  Loaded AI tree data and its shared runtime group object
//

#ifndef __ai_tree_h__
#define __ai_tree_h__

// Game lib dependencies
#include <ai/ainodedatalist.h>

// Standard lib dependencies
#include <cstdint>
#include <string>

// Forward declaration(s)
class asIScriptObject;

struct CAITreeData
{
    ~CAITreeData();

    CAINodeDataList data;

    // Shared group script object (created on the main thread on first use)
    std::string groupScript;
    asIScriptObject * pGroup = nullptr;

    // Last frame the group was updated, and the number of instances made
    uint64_t groupFrame = 0;
    uint32_t instanceCount = 0;

    explicit CAITreeData( CAINodeDataList && rData );
};

#endif
