//
//  FILE:  ainodedata.h
//  DESC:  One AI behavior-tree node's data, loaded and validated from XML
//

#ifndef __ai_node_data_h__
#define __ai_node_data_h__

// Standard lib dependencies
#include <string>

// Forward declaration(s)
struct XMLNode;

class CAINodeData
{
public:

    // Load and validate one XML node. Throws on bad data, naming the tree.
    CAINodeData( const XMLNode & xmlNode, const std::string & aiName, int nodeId, int parentId );

    // Accessors
    int getId() const { return m_nodeId; }
    int getParentId() const { return m_parentId; }
    int getBehavior() const { return m_behavior; }
    int getType() const { return m_type; }
    int getRepeatCount() const { return m_repeatCount; }
    int getAccessOrder() const { return m_accessOrder; }
    int getCondition() const { return m_condition; }
    bool isReactive() const { return m_reactive; }
    int getTime() const { return m_time; }
    int getTimeMax() const { return m_timeMax; }
    int getResult() const { return m_result; }
    const std::string & getScriptName() const { return m_scriptName; }
    const std::string & getCheckScript() const { return m_checkScript; }
    const std::string & getGroupScript() const { return m_groupScript; }

private:

    // Original data
    int m_nodeId;
    int m_parentId;
    int m_behavior = 0;
    int m_type = 0;
    int m_repeatCount = 0;
    int m_accessOrder = 0;
    int m_condition = 0;
    bool m_reactive = false;
    int m_time = 0;
    int m_timeMax = 0;
    int m_result = 0;
    std::string m_scriptName;
    std::string m_checkScript;
    std::string m_groupScript;
};

#endif
