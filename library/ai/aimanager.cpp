//
//  FILE:  aimanager.cpp
//  DESC:  AI behavior-tree manager: script registration, XML tree loading,
//         AI clock, group objects, instances, and debug tracing
//

// Physical component dependency
#include <ai/aimanager.h>

// Game lib dependencies
#include <ai/ainode.h>
#include <ai/ainodedata.h>
#include <ai/ainodedatalist.h>
#include <ai/aitree.h>
#include <script/scriptmanager.h>
#include <script/scriptparam.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/highresolutiontimer.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// AngelScript lib dependencies
#include <angelscript.h>

// Standard lib dependencies
#include <algorithm>
#include <cstring>
#include <limits>
#include <memory>

namespace
{
    [[noreturn]] void ThrowScriptError( const std::string & msg )
    {
        throw NExcept::CCriticalException( "AI Script Error!", msg );
    }
}

//
//  DESC: Release a registered script's references
//
SAIScript::~SAIScript()
{
    if( pType != nullptr )
        pType->Release();

    if( pFactory != nullptr )
        pFactory->Release();

    if( pEvaluate != nullptr )
        pEvaluate->Release();
    if( pCheck != nullptr )
        pCheck->Release();
    if( pInit != nullptr )
        pInit->Release();
    if( pReset != nullptr )
        pReset->Release();
    if( pAbort != nullptr )
        pAbort->Release();
    if( pRespawn != nullptr )
        pRespawn->Release();
    if( pUpdate != nullptr )
        pUpdate->Release();
    if( pClear != nullptr )
        pClear->Release();
}

//
//  DESC: Tree data constructor and destructor
//
CAITreeData::CAITreeData( CAINodeDataList && rData ) :
    data(std::move(rData)),
    groupScript(data.getGroupScript()),
    groupFrame(std::numeric_limits<uint64_t>::max())
{
}

CAITreeData::~CAITreeData()
{
    if( pGroup != nullptr )
    {
        pGroup->Release();
        pGroup = nullptr;
    }
}

//
//  DESC: Constructor / destructor
//
CAIMgr::CAIMgr() :
    m_mainThreadId(std::this_thread::get_id())
{
}

CAIMgr::~CAIMgr()
{
    // CScriptMgr::cleanup() calls cleanup() before the engine shuts down;
    // this is only a safety net for maps already emptied.
}

//
//  DESC: Throw unless called on the main thread
//
void CAIMgr::checkMainThread( const char * pCall )
{
    if( std::this_thread::get_id() != m_mainThreadId )
    {
        throw NExcept::CCriticalException( "AI Manager Error!",
            NGenFunc::FormatString( "Only the main thread can call AI %s().\n\n%s\nLine: %d",
                pCall, __FUNCTION__, __LINE__ ) );
    }
}

//
//  DESC: Register a script class under a behavior name
//
void CAIMgr::registerHead( const std::string & name, const std::string & className )
{
    registerScript( EAIScriptKind::HEAD, name, className );
}

void CAIMgr::registerLeaf( const std::string & name, const std::string & className )
{
    registerScript( EAIScriptKind::LEAF, name, className );
}

void CAIMgr::registerCondition( const std::string & name, const std::string & className )
{
    registerScript( EAIScriptKind::CONDITION, name, className );
}

void CAIMgr::registerGroup( const std::string & name, const std::string & className )
{
    registerScript( EAIScriptKind::GROUP, name, className );
}

void CAIMgr::registerScript( EAIScriptKind kind, const std::string & name, const std::string & className )
{
    if( m_scriptMap.find( name ) != m_scriptMap.end() )
        ThrowScriptError( "AI script name has already been added (" + name + ")." );

    asIScriptContext * pContext = asGetActiveContext();
    if( pContext == nullptr )
    {
        ThrowScriptError( "AI scripts can only be registered from a script context (" + name + ")." );
    }

    const std::string groupName = pContext->GetFunction()->GetModuleName();
    asIScriptEngine * pEngine = pContext->GetEngine();
    asIScriptModule * pModule = pEngine->GetModule( groupName.c_str(), asGM_ONLY_IF_EXISTS );
    if( pModule == nullptr )
    {
        ThrowScriptError( NGenFunc::FormatString( "AI script module does not exist (%s, %s).",
            groupName, name ) );
    }

    const std::string actualClass = className.empty() ? name : className;

    asITypeInfo * pType = pModule->GetTypeInfoByName( actualClass.c_str() );
    if( pType == nullptr )
        pType = pModule->GetTypeInfoByDecl( actualClass.c_str() );

    if( pType == nullptr )
    {
        ThrowScriptError( NGenFunc::FormatString( "AI script class \"%s\" wasn't found in script group %s.",
            actualClass, groupName ) );
    }

    if( (pType->GetFlags() & asOBJ_SCRIPT_OBJECT) == 0 )
    {
        ThrowScriptError( NGenFunc::FormatString( "AI script \"%s\" (%s) isn't a script class.",
            name, actualClass ) );
    }

    std::unique_ptr<SAIScript> upScript = validateScript( kind, name, actualClass, pType, pEngine );
    if( upScript == nullptr )
        return;

    m_scriptMap.emplace( name, std::move(upScript) );
}

//
//  DESC: Find a factory by its expected parameter declarations
//
asIScriptFunction * CAIMgr::findFactory(
    asIScriptEngine * pEngine, asITypeInfo * pType, const std::vector<const char *> & paramDecls ) const
{
    const asUINT expectedCount = static_cast<asUINT>(paramDecls.size());

    for( asUINT f = 0; f < pType->GetFactoryCount(); ++f )
    {
        asIScriptFunction * pFactory = pType->GetFactoryByIndex( f );
        if( (pFactory == nullptr) || (pFactory->GetParamCount() != expectedCount) )
            continue;

        bool matches = true;
        for( asUINT i = 0; i < expectedCount; ++i )
        {
            asDWORD flags = 0;
            int typeId = 0;
            pFactory->GetParam( i, &typeId, &flags );

            const bool expectedHandle = (std::strchr( paramDecls[i], '@' ) != nullptr);
            if( expectedHandle )
            {
                const int expectedId = pEngine->GetTypeIdByDecl( paramDecls[i] );
                if( ((typeId & ~asTYPEID_HANDLETOCONST) != (expectedId & ~asTYPEID_HANDLETOCONST)) ||
                    ((flags & (asTM_INREF | asTM_OUTREF | asTM_INOUTREF)) != 0) )
                {
                    matches = false;
                    break;
                }
            }
            else
            {
                const int expectedId = pEngine->GetTypeIdByDecl( paramDecls[i] );
                if( (typeId & ~asTYPEID_HANDLETOCONST) != (expectedId & ~asTYPEID_HANDLETOCONST) )
                {
                    matches = false;
                    break;
                }
            }
        }

        if( matches )
            return pFactory;
    }

    return nullptr;
}

//
//  DESC: Find and validate a method
//
asIScriptFunction * CAIMgr::findMethod(
    const std::string & className, asITypeInfo * pType, const char * pMethodName,
    int returnTypeId, bool required ) const
{
    asIScriptFunction * pMethod = pType->GetMethodByName( pMethodName, true );
    if( pMethod == nullptr )
    {
        if( required )
        {
            ThrowScriptError( NGenFunc::FormatString( "AI script class \"%s\" needs a %s() method.",
                className, pMethodName ) );
        }

        return nullptr;
    }

    if( (pMethod->GetParamCount() != 0) || (pMethod->GetReturnTypeId() != returnTypeId) )
    {
        ThrowScriptError( NGenFunc::FormatString( "AI script class \"%s\" has a %s() method with the wrong signature.",
            className, pMethodName ) );
    }

    pMethod->AddRef();
    return pMethod;
}

//
//  DESC: Validate a registered script class and resolve its factory and methods
//
std::unique_ptr<SAIScript> CAIMgr::validateScript(
    EAIScriptKind kind, const std::string & name, const std::string & className,
    asITypeInfo * pType, asIScriptEngine * pEngine )
{
    auto upScript = std::make_unique<SAIScript>();
    upScript->kind = kind;
    upScript->name = name;
    upScript->className = className;
    upScript->pType = pType;
    pType->AddRef();

    asIScriptFunction * pFactory = nullptr;

    if( (kind == EAIScriptKind::HEAD) || (kind == EAIScriptKind::LEAF) || (kind == EAIScriptKind::CONDITION) )
    {
        if( kind == EAIScriptKind::HEAD )
        {
            pFactory = findFactory( pEngine, pType, { "AINodeData@" } );
            if( pFactory == nullptr )
                pFactory = findFactory( pEngine, pType, {} );
        }
        else
        {
            pFactory = findFactory( pEngine, pType, { "AINodeData@", "AIHead@", "CSprite@" } );
            if( pFactory == nullptr )
                pFactory = findFactory( pEngine, pType, { "AINodeData@", "AIHead@" } );
            if( pFactory == nullptr )
                pFactory = findFactory( pEngine, pType, { "AINodeData@" } );
        }

        if( pFactory == nullptr )
        {
            const char * pExpected = (kind == EAIScriptKind::HEAD) ?
                "AINodeData@" : "AINodeData@, AIHead@, CSprite@";
            ThrowScriptError( NGenFunc::FormatString( "AI script class \"%s\" needs a constructor taking (%s).",
                className, pExpected ) );
        }

        upScript->factoryParamCount = static_cast<int>(pFactory->GetParamCount());
        pFactory->AddRef();
        upScript->pFactory = pFactory;

        upScript->pInit = findMethod( className, pType, "init", asTYPEID_VOID, false );
        upScript->pReset = findMethod( className, pType, "reset", asTYPEID_VOID, false );
        upScript->pAbort = findMethod( className, pType, "abort", asTYPEID_VOID, false );
        upScript->pRespawn = findMethod( className, pType, "respawn", asTYPEID_VOID, false );

        if( kind == EAIScriptKind::LEAF )
        {
            upScript->pEvaluate = findMethod( className, pType, "evaluate", asTYPEID_INT32, true );
        }
        else if( kind == EAIScriptKind::CONDITION )
        {
            upScript->pCheck = findMethod( className, pType, "check", asTYPEID_BOOL, true );
        }
    }
    else
    {
        pFactory = findFactory( pEngine, pType, {} );
        if( pFactory == nullptr )
        {
            ThrowScriptError( NGenFunc::FormatString( "AI group script class \"%s\" needs a constructor taking ().",
                className ) );
        }

        upScript->factoryParamCount = 0;
        pFactory->AddRef();
        upScript->pFactory = pFactory;

        asITypeInfo * pGroupInterface = pEngine->GetTypeInfoByName( "IAIGroup" );
        if( (pGroupInterface != nullptr) && !pType->Implements( pGroupInterface ) )
        {
            ThrowScriptError( NGenFunc::FormatString( "AI group script class \"%s\" must implement IAIGroup.",
                className ) );
        }

        if( pGroupInterface != nullptr )
        {
            upScript->pUpdate = pGroupInterface->GetMethodByDecl( "void update()" );
            upScript->pClear = pGroupInterface->GetMethodByDecl( "void clear()" );

            if( upScript->pUpdate != nullptr )
                upScript->pUpdate->AddRef();

            if( upScript->pClear != nullptr )
                upScript->pClear->AddRef();
        }

        if( (upScript->pUpdate == nullptr) || (upScript->pClear == nullptr) )
        {
            ThrowScriptError( NGenFunc::FormatString( "AI group script class \"%s\" needs update() and clear() methods.",
                className ) );
        }
    }

    return upScript;
}

//
//  DESC: Is a script registered for this kind and name?
//
bool CAIMgr::hasScript( EAIScriptKind kind, const std::string & name ) const
{
    auto iter = m_scriptMap.find( name );
    return (iter != m_scriptMap.end()) && (iter->second->kind == kind);
}

//
//  DESC: Get a registered script, throwing when missing or wrong kind
//
const SAIScript & CAIMgr::getScriptOrThrow( EAIScriptKind kind, const std::string & name ) const
{
    auto iter = m_scriptMap.find( name );
    if( (iter == m_scriptMap.end()) || (iter->second->kind != kind) )
    {
        ThrowScriptError( "AI script \"" + name + "\" is not registered." );
    }

    return *iter->second;
}

//
//  DESC: Load AI trees from an <ai> XML file
//
void CAIMgr::loadFromXML( const std::string & filePath )
{
    const XMLNode mainNode = NParseHelper::openFile( filePath.c_str(), "ai" );

    if( std::strcmp( mainNode.getName(), "ai" ) != 0 )
    {
        throw NExcept::CCriticalException( "AI Load Error!",
            NGenFunc::FormatString( "File root is <%s>, expected <ai> (%s).",
                mainNode.getName(), filePath ) );
    }

    for( int i = 0; i < mainNode.nChildNode(); ++i )
    {
        const XMLNode child = mainNode.getChildNode( i );
        if( std::strcmp( child.getName(), "node" ) != 0 )
        {
            throw NExcept::CCriticalException( "AI Load Error!",
                NGenFunc::FormatString( "AI: unknown element <%s> in <ai> (expected node)! (%s)",
                    child.getName(), filePath ) );
        }

        const char * pName = child.isAttributeSet( "name" ) ? child.getAttribute( "name" ) : nullptr;
        if( (pName == nullptr) || (*pName == '\0') )
        {
            throw NExcept::CCriticalException( "AI Load Error!",
                NGenFunc::FormatString( "AI: a top <node> in <ai> is missing its name! (%s)", filePath ) );
        }

        loadTree( child, filePath );
    }
}

//
//  DESC: Load one tree from its top <node> element
//
void CAIMgr::loadTree( const XMLNode & xmlNode, const std::string & filePath )
{
    (void)filePath;

    const std::string name = xmlNode.getAttribute( "name" );

    if( m_treeMap.find( name ) != m_treeMap.end() )
    {
        throw NExcept::CCriticalException( "AI Load Error!",
            "AI: Duplicate AI name (" + name + ")!" );
    }

    CAINodeDataList data( xmlNode, name );
    auto pTreeData = std::make_shared<CAITreeData>( std::move(data) );
    m_treeMap.emplace( name, std::move(pTreeData) );
}

//
//  DESC: Is the named tree loaded?
//
bool CAIMgr::hasAI( const std::string & name ) const
{
    return m_treeMap.find( name ) != m_treeMap.end();
}

//
//  DESC: Delete a loaded AI tree by name
//
void CAIMgr::deleteAI( const std::string & name )
{
    checkMainThread( "deleteAI" );

    auto iter = m_treeMap.find( name );
    if( iter != m_treeMap.end() )
        m_treeMap.erase( iter );
    else
        NGenFunc::PostDebugMsg( "AI can't be found to delete (" + name + ")!" );
}

//
//  DESC: Create the group script object for a tree on the main thread
//
void CAIMgr::ensureGroup( CAITreeData & treeData )
{
    if( treeData.groupScript.empty() || (treeData.pGroup != nullptr) )
        return;

    const SAIScript & script = getScriptOrThrow( EAIScriptKind::GROUP, treeData.groupScript );
    asIScriptObject * pGroup = CScriptMgr::Instance().createScriptObject( script.pFactory, {} );
    if( pGroup == nullptr )
    {
        ThrowScriptError( "AI group script \"" + treeData.groupScript + "\" returned null." );
    }

    treeData.pGroup = pGroup;
    treeData.groupFrame = std::numeric_limits<uint64_t>::max();
}

//
//  DESC: Create a behavior script instance
//
asIScriptObject * CAIMgr::createBehaviorObject(
    const SAIScript & script, const CAINodeData & nodeData, CAIHead * pHead, void * pObjectArg )
{
    auto & rMgr = CScriptMgr::Instance();
    asIScriptObject * pObject = nullptr;

    if( script.kind == EAIScriptKind::HEAD )
    {
        if( script.factoryParamCount == 0 )
        {
            pObject = rMgr.createScriptObject( script.pFactory, {} );
        }
        else
        {
            const CScriptParam params[] = {
                CScriptParam( const_cast<CAINodeData *>(&nodeData) ) };
            pObject = rMgr.createScriptObject( script.pFactory, params );
        }
    }
    else if( (script.kind == EAIScriptKind::LEAF) || (script.kind == EAIScriptKind::CONDITION) )
    {
        if( script.factoryParamCount == 1 )
        {
            const CScriptParam params[] = {
                CScriptParam( const_cast<CAINodeData *>(&nodeData) ) };
            pObject = rMgr.createScriptObject( script.pFactory, params );
        }
        else if( script.factoryParamCount == 2 )
        {
            const CScriptParam params[] = {
                CScriptParam( const_cast<CAINodeData *>(&nodeData) ),
                CScriptParam( static_cast<void *>(pHead) ) };
            pObject = rMgr.createScriptObject( script.pFactory, params );
        }
        else
        {
            const CScriptParam params[] = {
                CScriptParam( const_cast<CAINodeData *>(&nodeData) ),
                CScriptParam( static_cast<void *>(pHead) ),
                CScriptParam( pObjectArg ) };
            pObject = rMgr.createScriptObject( script.pFactory, params );
        }
    }

    if( pObject == nullptr )
    {
        ThrowScriptError( "AI script \"" + script.name + "\" factory returned null." );
    }

    return pObject;
}

//
//  DESC: Create a node from its data
//
std::unique_ptr<CAINode> CAIMgr::createNode( const CAINodeData & data, CAIHead * pHead, void * pObjectArg )
{
    switch( data.getBehavior() )
    {
    case NAI::EAIB_COMPOSITE:
        return std::make_unique<CAIComposite>( data, pHead );

    case NAI::EAIB_DECORATOR:
    {
        std::unique_ptr<CAIScriptCondition> upCheck;
        if( data.getType() == NAI::EAIT_GUARD )
        {
            const SAIScript & checkScript = getScriptOrThrow( EAIScriptKind::CONDITION, data.getCheckScript() );
            asIScriptObject * pObj = createBehaviorObject( checkScript, data, pHead, pObjectArg );
            upCheck = std::make_unique<CAIScriptCondition>( data, pHead, checkScript, pObj );
        }

        return std::make_unique<CAIDecorator>( data, pHead, std::move(upCheck) );
    }

    case NAI::EAIB_WAIT:
        return std::make_unique<CAIWait>( data, pHead );

    case NAI::EAIB_LEAF_TASK:
    {
        const SAIScript & script = getScriptOrThrow( EAIScriptKind::LEAF, data.getScriptName() );
        asIScriptObject * pObj = createBehaviorObject( script, data, pHead, pObjectArg );
        return std::make_unique<CAIScriptLeaf>( data, pHead, script, pObj );
    }

    case NAI::EAIB_CONDITION:
    {
        const SAIScript & script = getScriptOrThrow( EAIScriptKind::CONDITION, data.getScriptName() );
        asIScriptObject * pObj = createBehaviorObject( script, data, pHead, pObjectArg );
        return std::make_unique<CAIScriptCondition>( data, pHead, script, pObj );
    }

    default:
        break;
    }

    throw NExcept::CCriticalException( "AI Tree Error!",
        NGenFunc::FormatString( "Invalid node behavior (%d).\n\n%s\nLine: %d",
            data.getBehavior(), __FUNCTION__, __LINE__ ) );
}

//
//  DESC: Build the node tree below a head
//
void CAIMgr::buildChildren( CAIHead & head, CAITreeData & treeData, void * pObjectArg )
{
    std::map<int, CAINode *> nodeMap;
    nodeMap.emplace( treeData.data.getRoot().getId(), &head );

    for( size_t i = 1; i < treeData.data.size(); ++i )
    {
        const CAINodeData & data = treeData.data.getData( i );

        auto iter = nodeMap.find( data.getParentId() );
        if( iter == nodeMap.end() )
        {
            throw NExcept::CCriticalException( "AI Tree Error!",
                NGenFunc::FormatString( "Parent node id %d wasn't found for node %d (tree \"%s\").\n\n%s\nLine: %d",
                    data.getParentId(), data.getId(), treeData.data.getName(), __FUNCTION__, __LINE__ ) );
        }

        std::unique_ptr<CAINode> upNode = createNode( data, &head, pObjectArg );
        CAINode * pNode = iter->second->addChild( std::move(upNode) );
        nodeMap.emplace( data.getId(), pNode );
    }
}

//
//  DESC: Create an AI tree instance
//
CAIHead * CAIMgr::create( const std::string & name, void * pObjectArg )
{
    checkMainThread( "create" );

    auto iter = m_treeMap.find( name );
    if( iter == m_treeMap.end() )
    {
        throw NExcept::CCriticalException( "AI Error!",
            "Error finding ai node data (" + name + ")!" );
    }

    const std::shared_ptr<CAITreeData> pTreeData = iter->second;
    ensureGroup( *pTreeData );

    const SAIScript & headScript = getScriptOrThrow( EAIScriptKind::HEAD, pTreeData->data.getRoot().getScriptName() );
    asIScriptObject * pHeadObj = createBehaviorObject( headScript, pTreeData->data.getRoot(), nullptr, pObjectArg );

    auto pHead = std::make_unique<CAIHead>( pTreeData, name, headScript, pHeadObj, pObjectArg );
    pHead->setInstanceId( ++pTreeData->instanceCount );

    buildChildren( *pHead, *pTreeData, pObjectArg );
    pHead->resetTree();

    CAIHead * pRaw = pHead.get();
    m_headVec.push_back( std::move(pHead) );
    return pRaw;
}

//
//  DESC: Destroy an AI tree instance
//
void CAIMgr::destroy( CAIHead * pHead )
{
    checkMainThread( "destroy" );

    if( pHead == nullptr )
        return;

    auto iter = std::find_if( m_headVec.begin(), m_headVec.end(),
        [pHead]( const std::unique_ptr<CAIHead> & upHead ) { return upHead.get() == pHead; } );

    if( iter != m_headVec.end() )
        m_headVec.erase( iter );
}

//
//  DESC: Get a tree's shared group script object
//
asIScriptObject * CAIMgr::getGroup( const std::string & name )
{
    checkMainThread( "getGroup" );

    auto iter = m_treeMap.find( name );
    if( iter == m_treeMap.end() )
    {
        throw NExcept::CCriticalException( "AI Error!",
            "Error finding ai node data (" + name + ")!" );
    }

    if( iter->second->groupScript.empty() )
        return nullptr;

    ensureGroup( *iter->second );
    return iter->second->pGroup;
}

//
//  DESC: Clear every tree's group
//
void CAIMgr::clearGroups()
{
    checkMainThread( "clearGroups" );

    for( auto & [name, pTreeData] : m_treeMap )
    {
        if( !pTreeData->groupScript.empty() )
        {
            if( pTreeData->pGroup != nullptr )
            {
                const SAIScript & script = getScriptOrThrow( EAIScriptKind::GROUP, pTreeData->groupScript );
                CScriptMgr::Instance().callMethod( pTreeData->pGroup, script.pClear );
            }

            pTreeData->groupFrame = std::numeric_limits<uint64_t>::max();
        }
    }
}

//
//  DESC: Delete all loaded trees and AI instances
//
void CAIMgr::clear()
{
    checkMainThread( "clear" );

    m_headVec.clear();
    m_treeMap.clear();
}

//
//  DESC: Release all script data before the script engine shuts down
//
void CAIMgr::cleanup()
{
    clear();

    m_scriptMap.clear();

    m_debugTree.clear();
    m_pDebugObject = nullptr;
    m_time = 0.0;
    m_frame = std::numeric_limits<uint64_t>::max();
}

//
//  DESC: Get the current frame number
//
uint64_t CAIMgr::getFrameNumber() const
{
    return CHighResTimer::Instance().GetFrameCount();
}

//
//  DESC: Advance the AI clock and update a tree's group once per frame
//
void CAIMgr::tick( CAIHead * pHead )
{
    checkMainThread( "tick" );

    const uint64_t frame = CHighResTimer::Instance().GetFrameCount();
    if( m_frame != frame )
    {
        m_frame = frame;
        m_time += CHighResTimer::Instance().GetElapsedTime();
    }

    const std::shared_ptr<CAITreeData> & pTreeData = pHead->getTreeData();
    if( (pTreeData != nullptr) && !pTreeData->groupScript.empty() && (pTreeData->groupFrame != frame) )
    {
        if( pTreeData->pGroup == nullptr )
            ensureGroup( *pTreeData );

        pTreeData->groupFrame = frame;

        if( pTreeData->pGroup != nullptr )
        {
            const SAIScript & script = getScriptOrThrow( EAIScriptKind::GROUP, pTreeData->groupScript );
            CScriptMgr::Instance().callMethod( pTreeData->pGroup, script.pUpdate );
        }
    }
}

//
//  DESC: Set the debug trace off
//
void CAIMgr::setDebugOff()
{
    m_debugTree.clear();
    m_pDebugObject = nullptr;
    NGenFunc::PostDebugMsg( "AI debug: off" );
}

//
//  DESC: Trace one tree by name
//
void CAIMgr::setDebugTree( const std::string & treeName )
{
    if( treeName.empty() )
    {
        setDebugOff();
        return;
    }

    m_debugTree = treeName;
    m_pDebugObject = nullptr;
    NGenFunc::PostDebugMsg( "AI debug: tracing " + treeName );
}

//
//  DESC: Trace one object's tree
//
void CAIMgr::setDebugObject( void * pObjectArg )
{
    if( pObjectArg == nullptr )
    {
        setDebugOff();
        return;
    }

    m_debugTree.clear();
    m_pDebugObject = pObjectArg;
    NGenFunc::PostDebugMsg( "AI debug: tracing one sprite" );
}

//
//  DESC: Is this head traced?
//
bool CAIMgr::isTracing( const CAIHead * pHead ) const
{
    if( pHead == nullptr )
        return false;

    if( !m_debugTree.empty() )
        return m_debugTree == pHead->getName();

    return (m_pDebugObject != nullptr) && (m_pDebugObject == pHead->getObjectArg());
}

//
//  DESC: Log a head's running path when it changed
//
void CAIMgr::trace( CAIHead * pHead )
{
    if( isTracing( pHead ) )
    {
        const std::string path = pHead->debugPath();
        if( path != pHead->getDebugPathStr() )
        {
            pHead->setDebugPathStr( path );
            NGenFunc::PostDebugMsg( NGenFunc::FormatString( "%s #%u: %s",
                pHead->getName(), pHead->getInstanceId(), path ) );
        }
    }
}

//
//  DESC: Log an abort
//
void CAIMgr::traceAbort( CAIHead * pHead, CAINode * pNode, const char * pReason )
{
    if( isTracing( pHead ) && (pNode != nullptr) )
    {
        NGenFunc::PostDebugMsg( NGenFunc::FormatString( "%s #%u: abort %s (%s)",
            pHead->getName(), pHead->getInstanceId(), pNode->debugPath(), pReason ) );
    }
}

//
//  DESC: A tree's running path for a bound object, empty if none
//
std::string CAIMgr::getActivePath( void * pObjectArg ) const
{
    if( pObjectArg == nullptr )
        return "";

    for( const auto & upHead : m_headVec )
    {
        if( upHead->getObjectArg() == pObjectArg )
            return upHead->debugPath();
    }

    return "";
}
