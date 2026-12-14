
//
//  FILE:  nodedatalist.cpp
//  DESC:  Based on how the XML is written, creates a node
//         list for easy Parent/child node creation
//

// Physical component dependency
#include <node/nodedatalist.h>

// Game lib dependencies
#include <node/nodedata.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/genfunc.h>

//
//  DESC: Constructor — full XML parse
//
CNodeDataList::CNodeDataList(
    const XMLNode & xmlNode,
    const std::string & _defGroup,
    const std::string & _defObjName,
    int userId ) :
        m_idCounter(defs_DEFAULT_NODE_ID)
{
    std::string defGroup(_defGroup), defObjName(_defObjName), nodeName;

    // Check for any defaults
    if( xmlNode.isAttributeSet( "defaultGroup" ) )
        defGroup = xmlNode.getAttribute( "defaultGroup" );

    if( xmlNode.isAttributeSet( "defaultObjectName" ) )
        defObjName = xmlNode.getAttribute( "defaultObjectName" );

    if( xmlNode.isAttributeSet( "name" ) )
        nodeName = xmlNode.getAttribute( "name" );

    // Get the user id number. It must fit in 16 bits.
    userId = NParseHelper::loadInt( xmlNode, "defaultId", userId, INT16_MIN, INT16_MAX, nodeName );
    userId = NParseHelper::loadInt( xmlNode, "id", userId, INT16_MIN, INT16_MAX, nodeName );

    // Load the node data into the vector
    m_dataVec.emplace_back( xmlNode, nodeName, m_idCounter++, defs_DEFAULT_NODE_ID, defGroup, defObjName, userId );

    // Call the recursive function to load the children
    loadNode( xmlNode, m_dataVec.back().getNodeId(), defGroup, defObjName, userId );

    // findChild() finds a node by its name CRC, so no two named nodes may share one
    std::vector<uint16_t> crcVec;
    std::vector<const std::string *> nameVec;
    for( const auto & rData : m_dataVec )
    {
        if( !rData.getNodeName().empty() )
        {
            const uint16_t crc = NGenFunc::CalcCRC16( rData.getNodeName() );
            for( size_t i = 0; i < crcVec.size(); ++i )
            {
                if( crcVec[i] == crc )
                    throw NExcept::CCriticalException("Node Data List Error!",
                        NGenFunc::FormatString(
                            "Two nodes in one tree share a name CRC (%s, %s).\n\n%s\nLine: %d",
                            *nameVec[i], rData.getNodeName(), __FUNCTION__, __LINE__ ));
            }

            crcVec.push_back( crc );
            nameVec.push_back( &rData.getNodeName() );
        }
    }
}

//
//  DESC: Constructor — dynamic node data generation for sprite creation
//
CNodeDataList::CNodeDataList(
    const std::string & group,
    const std::string & objName ) :
        m_idCounter(defs_DEFAULT_NODE_ID)
{
    m_dataVec.emplace_back( group, objName );
}

//
//  DESC: Destructor
//
CNodeDataList::~CNodeDataList()
{}

//
//  DESC: Load the node data recursively
//
void CNodeDataList::loadNode(
    const XMLNode & xmlNode,
    uint8_t parentNodeId,
    const std::string & defGroup,
    const std::string & defObjName,
    int userId )
{
    for( int i = 0; i < xmlNode.nChildNode("node"); ++i )
    {
        const XMLNode & childXMLNode = xmlNode.getChildNode("node", i);

        std::string nodeName;
        if( childXMLNode.isAttributeSet( "name" ) )
            nodeName = childXMLNode.getAttribute( "name" );

        // Node ids are 8 bits, so a tree holds at most 256 nodes
        if( m_idCounter > UINT8_MAX )
            throw NExcept::CCriticalException("Node Data List Error!",
                NGenFunc::FormatString(
                    "A node tree holds at most %d nodes (%s).\n\n%s\nLine: %d",
                    UINT8_MAX + 1, nodeName, __FUNCTION__, __LINE__ ));

        m_dataVec.emplace_back( childXMLNode, nodeName, m_idCounter++, parentNodeId, defGroup, defObjName, userId );

        // Try to recursively load more children. The id goes by value: loading
        // them grows the vector, which moves its elements.
        loadNode( childXMLNode, m_dataVec.back().getNodeId(), defGroup, defObjName, userId );
    }
}

//
//  DESC: Get the node data
//
const std::vector<CNodeData> & CNodeDataList::getData() const
{
    return m_dataVec;
}
