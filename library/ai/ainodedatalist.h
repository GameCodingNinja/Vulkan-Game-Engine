//
//  FILE:  ainodedatalist.h
//  DESC:  One AI behavior tree's validated node data list
//

#ifndef __ai_node_data_list_h__
#define __ai_node_data_list_h__

// Game lib dependencies
#include <ai/ainodedata.h>

// Standard lib dependencies
#include <string>
#include <vector>

// Forward declaration(s)
struct XMLNode;

class CAINodeDataList
{
public:

    // Load a tree from its top <node name="tree"> XML element
    CAINodeDataList( const XMLNode & xmlNode, const std::string & aiName );

    // Get the tree name
    const std::string & getName() const { return m_aiName; }

    // Get the group script name (empty when there is none)
    const std::string & getGroupScript() const { return m_groupScript; }

    // Get the node data
    const std::vector<CAINodeData> & getData() const { return m_dataVec; }

    // Get the node data at an index
    const CAINodeData & getData( size_t index ) const { return m_dataVec[index]; }

    // Get the root node data
    const CAINodeData & getRoot() const { return m_dataVec[0]; }

    // Get the number of node data entries
    size_t size() const { return m_dataVec.size(); }

private:

    // Load the child nodes recursively
    void loadChildren( const XMLNode & xmlNode, int parentId, const std::string & aiName );

    // The tree name
    std::string m_aiName;

    // The group script name
    std::string m_groupScript;

    // Node data in depth-first order; the root is at index 0
    std::vector<CAINodeData> m_dataVec;
};

#endif
