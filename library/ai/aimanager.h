//
//  FILE:  aimanager.h
//  DESC:  AI behavior-tree manager: script registration, XML tree loading,
//         AI clock, group objects, instances, and debug tracing
//

#ifndef __ai_manager_h__
#define __ai_manager_h__

// Game lib dependencies
#include <ai/ainodef.h>

// Standard lib dependencies
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

// Forward declaration(s)
class CAIHead;
class CAINode;
class CAINodeData;
struct CAITreeData;
class asIScriptEngine;
class asIScriptFunction;
class asIScriptObject;
class asITypeInfo;
struct XMLNode;

class CAIMgr
{
public:

    // Get the instance of the singleton class
    static CAIMgr & Instance()
    {
        static CAIMgr aiManager;
        return aiManager;
    }

    // Register a script class under a behavior name. The class is looked up
    // in the script module of the caller. An empty className uses name.
    void registerHead( const std::string & name, const std::string & className = "" );
    void registerLeaf( const std::string & name, const std::string & className = "" );
    void registerCondition( const std::string & name, const std::string & className = "" );
    void registerGroup( const std::string & name, const std::string & className = "" );

    // Is a script registered for this kind and name?
    bool hasScript( EAIScriptKind kind, const std::string & name ) const;

    // Load AI trees from an <ai> XML file. Validation uses the registered
    // scripts; no script object is created here, so this can run on the load
    // thread.
    void loadFromXML( const std::string & filePath );

    // Is the named tree loaded?
    bool hasAI( const std::string & name ) const;

    // Delete a loaded AI tree by name
    void deleteAI( const std::string & name );

    // Create an AI tree instance. Main thread only. The returned pointer is
    // owned by the manager until destroy() or clear().
    CAIHead * create( const std::string & name, void * pObjectArg = nullptr );

    // Destroy an AI tree instance
    void destroy( CAIHead * pHead );

    // Get a tree's shared group script object (null when none). Creates the
    // group on the main thread on first use.
    asIScriptObject * getGroup( const std::string & name );

    // Call clear() on every created group and reset their update frame
    void clearGroups();

    // Delete all loaded trees and AI instances
    void clear();

    // Delete all trees, groups, instances, and release registered script
    // references. Called before the script engine shuts down.
    void cleanup();

    // Advance the AI clock once per frame and update a tree's group once per
    // frame, called by CAIHead::execute() before evaluating the tree
    void tick( CAIHead * pHead );

    // Get the AI clock (ms), advanced once per frame by the first head
    double getTime() const { return m_time; }

    // Get the current frame number
    uint64_t getFrameNumber() const;

    // Debug trace controls and queries
    void setDebugOff();
    void setDebugTree( const std::string & treeName );
    void setDebugObject( void * pObjectArg );
    bool isTracing( const CAIHead * pHead ) const;
    void trace( CAIHead * pHead );
    void traceAbort( CAIHead * pHead, CAINode * pNode, const char * pReason );
    std::string getActivePath( void * pObjectArg ) const;

    // Internal helpers used by the node and node-data classes (public only so
    // they can be called without exposing private types)
    asIScriptObject * createBehaviorObject( const SAIScript & script, const CAINodeData & nodeData,
                                            CAIHead * pHead, void * pObjectArg );

private:

    // Constructor / destructor
    CAIMgr();
    virtual ~CAIMgr();

    CAIMgr( const CAIMgr & ) = delete;
    CAIMgr & operator=( const CAIMgr & ) = delete;

    // Throw unless called on the main thread
    void checkMainThread( const char * pCall );

    // Register a behavior script class
    void registerScript( EAIScriptKind kind, const std::string & name, const std::string & className );

    // Validate a script class and resolve its factory and methods
    std::unique_ptr<SAIScript> validateScript( EAIScriptKind kind, const std::string & name,
                                               const std::string & className, asITypeInfo * pType,
                                               asIScriptEngine * pEngine );

    // Get a registered script, throwing when it is missing or the wrong kind
    const SAIScript & getScriptOrThrow( EAIScriptKind kind, const std::string & name ) const;

    // Find a factory by its expected parameter types
    asIScriptFunction * findFactory( asIScriptEngine * pEngine, asITypeInfo * pType,
                                     const std::vector<const char *> & paramDecls ) const;

    // Find and validate a method
    asIScriptFunction * findMethod( const std::string & className, asITypeInfo * pType,
                                    const char * pMethodName, int returnTypeId, bool required ) const;

    // Load one tree from its top <node> element
    void loadTree( const XMLNode & xmlNode, const std::string & filePath );

    // Create the group script object for a tree on the main thread
    void ensureGroup( CAITreeData & treeData );

    // Create a node from its data
    std::unique_ptr<CAINode> createNode( const CAINodeData & data, CAIHead * pHead, void * pObjectArg );

    // Build the node tree below an already created head
    void buildChildren( CAIHead & head, CAITreeData & treeData, void * pObjectArg );

private:

    // The main thread that may create and run AI instances
    std::thread::id m_mainThreadId;

    // The AI clock (ms) and its last advanced frame
    double m_time = 0.0;
    uint64_t m_frame = ~uint64_t(0);

    // Registered script classes by behavior name
    std::map<std::string, std::unique_ptr<SAIScript>> m_scriptMap;

    // Loaded trees by name
    std::map<std::string, std::shared_ptr<CAITreeData>> m_treeMap;

    // Created AI head instances owned by the manager
    std::vector<std::unique_ptr<CAIHead>> m_headVec;

    // Debug target: a tree name or one object handle (null for off)
    std::string m_debugTree;
    void * m_pDebugObject = nullptr;
};

#endif
