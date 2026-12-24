
//
//  FILE:  nodedata.cpp
//  DESC:  Node Data Class
//

// Physical component dependency
#include <node/nodedata.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>

//
//  DESC: Constructor — full XML parse. The payload element (<object>,
//        <sprite>, <uiMeter>, or <uiProgressBar>) may come before or
//        after the child <node>s; a node must have exactly one.
//
CNodeData::CNodeData(
    const XMLNode & xmlNode,
    const std::string & nodeName,
    int nodeId,
    int parentNodeId,
    const std::string & defGroup,
    const std::string & defObjName,
    int userId ) :
        m_group(defGroup),
        m_objectName(defObjName),
        m_nodeName(nodeName),
        m_nodeId(nodeId),
        m_parentNodeId(parentNodeId),
        m_userId(userId),
        m_nodeType(ENodeType::_NULL_),
        m_controlType(ENodeControlType::_NULL_),
        m_hasChildrenNodes(false),
        m_useSizeForRadius(true)
{
    // Does this node have children nodes?
    if( xmlNode.nChildNode("node") > 0 )
        m_hasChildrenNodes = true;

    // Find the payload element and the node type
    for( int i = 0; i < xmlNode.nChildNode(); ++i )
    {
        const XMLNode childXMLNode = xmlNode.getChildNode( i );
        const char * pName = childXMLNode.getName();
        ENodeType type = ENodeType::_NULL_;
        ENodeControlType controlType = ENodeControlType::_NULL_;

        if( std::strcmp( pName, "object" ) == 0 )
        {
            type = ENodeType::OBJECT;
        }
        else if( std::strcmp( pName, "sprite" ) == 0 )
        {
            type = ENodeType::SPRITE;
        }
        else if( std::strcmp( pName, "uiMeter" ) == 0 )
        {
            type = ENodeType::UI_CONTROL;
            controlType = ENodeControlType::METER;
        }
        else if( std::strcmp( pName, "uiProgressBar" ) == 0 )
        {
            type = ENodeType::UI_CONTROL;
            controlType = ENodeControlType::PROGRESS_BAR;
        }

        if( type != ENodeType::_NULL_ )
        {
            if( m_nodeType != ENodeType::_NULL_ )
                throw NExcept::CCriticalException("Node Load Error!",
                    NGenFunc::FormatString(
                        "Node has two payload elements, <%s> and <%s> (%s).\n\n%s\nLine: %d",
                        m_xmlNode.getName(), pName, nodeName, __FUNCTION__, __LINE__ ));

            m_nodeType = type;
            m_controlType = controlType;
            m_xmlNode = childXMLNode;
        }
    }

    if( m_nodeType == ENodeType::_NULL_ )
        throw NExcept::CCriticalException("Node Load Error!",
            NGenFunc::FormatString(
                "Node has no <object>, <sprite>, <uiMeter>, or <uiProgressBar> element (%s).\n\n%s\nLine: %d",
                nodeName, __FUNCTION__, __LINE__ ));

    // Does this node's size count toward its head node's radius?
    m_useSizeForRadius = NParseHelper::loadBool( m_xmlNode, "useSizeForRadiusCalc", true, nodeName );

    // Get the group this sprite/object belongs to
    if( m_xmlNode.isAttributeSet( "group" ) )
        m_group = m_xmlNode.getAttribute( "group" );

    // Get the object data name. Init with the node name if no object name
    // was specified and no default was provided.
    if( m_objectName.empty() )
        m_objectName = nodeName;

    if( m_xmlNode.isAttributeSet( "objectName" ) )
        m_objectName = m_xmlNode.getAttribute( "objectName" );

    /*else if( defObjName.empty() && (m_nodeType == ENodeType::SPRITE) )
        NGenFunc::PostDebugMsg(
            NGenFunc::FormatString(
                "Node name used for object data look-up (%s, %s)!",
                m_group, m_objectName ) );*/
}

//
//  DESC: Constructor — dynamic node data generation for sprite creation
//
CNodeData::CNodeData(
    const std::string & group,
    const std::string & objName ) :
        m_group(group),
        m_objectName(objName),
        m_nodeName(objName),
        m_nodeId(defs_DEFAULT_NODE_ID),
        m_parentNodeId(defs_DEFAULT_NODE_ID),
        m_userId(defs_DEFAULT_ID),
        m_nodeType(ENodeType::SPRITE),
        m_controlType(ENodeControlType::_NULL_),
        m_hasChildrenNodes(false),
        m_useSizeForRadius(true)
{
}

//
//  DESC: Destructor
//
CNodeData::~CNodeData()
{}

//
//  DESC: Get the node name
//
const std::string & CNodeData::getNodeName() const
{
    return m_nodeName;
}

//
//  DESC: Get the node id
//
uint8_t CNodeData::getNodeId() const
{
    return m_nodeId;
}

//
//  DESC: Get the parent node id
//
uint8_t CNodeData::getParentNodeId() const
{
    return m_parentNodeId;
}

//
//  DESC: Get the user id
//
int CNodeData::getUserId() const
{
    return m_userId;
}

//
//  DESC: Get the node type
//
ENodeType CNodeData::getNodeType() const
{
    return m_nodeType;
}

//
//  DESC: Get the control type
//
ENodeControlType CNodeData::getControlType() const
{
    return m_controlType;
}

//
//  DESC: Does this node have children?
//
bool CNodeData::hasChildrenNodes() const
{
    return m_hasChildrenNodes;
}

//
//  DESC: Does this node's size count toward its head node's radius?
//
bool CNodeData::useSizeForRadius() const
{
    return m_useSizeForRadius;
}

//
//  DESC: Get the group
//
const std::string & CNodeData::getGroup() const
{
    return m_group;
}

//
//  DESC: Get the object name
//
const std::string & CNodeData::getObjectName() const
{
    return m_objectName;
}

//
//  DESC: Get the XML Node
//
const XMLNode & CNodeData::getXMLNode() const
{
    return m_xmlNode;
}
