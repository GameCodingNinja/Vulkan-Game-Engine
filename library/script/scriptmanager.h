
//
//  FILE:  scriptmanager.h
//  DESC:  Class to manage AngelScripts. Every call runs on
//         the main thread, except the function a
//         spawnByThread() thread runs. Script engine
//         access is serialized with main thread updates.
//

#ifndef __script_manager_h__
#define __script_manager_h__

// Physical component dependency
#include <managers/managerbase.h>

// Game lib dependencies
#include <script/scriptparam.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <map>
#include <span>
#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>

// Forward declaration(s)
class asIScriptEngine;
class asIScriptContext;
class asIScriptModule;
class asIScriptFunction;
class asIScriptObject;
class asITypeInfo;
struct asSMessageInfo;

class CScriptMgr : public CManagerBase
{
public:

    // Get the instance of the singleton class
    static CScriptMgr & Instance()
    {
        static CScriptMgr scriptManager;
        return scriptManager;
    }

    // Create the script engine
    void init();

    // Release all contexts and shut down the script engine
    void cleanup();

    // Get the pointer to the script engine
    asIScriptEngine * getEnginePtr();

    // Load all of the scripts of a specific group
    void loadGroup( const std::string & group );

    // Load all of the scripts of each group in the list
    void loadGroupLst( const std::vector<std::string> & groupVec );

    // Free all of the scripts of a specific data group
    void freeGroup( const std::string & group );

    // Delete all the contexts
    void clear();

    // Get the script engine contex from a managed pool
    // NOTE: The receiver of this pointer is the owner if it's still
    //       holding on to it when the game terminates
    asIScriptContext * getContext();

    // Update the active scripts
    bool update();
    void update( std::vector<asIScriptContext *> & pContextVec, const bool forcedUpdate = false );

    // Add the script context back to the managed pool
    void recycleContext( asIScriptContext * pContext );

    // Get pointer to function
    asIScriptFunction * getPtrToFunc( const std::string & group, const std::string & name );

    // Get pointer to type declaration
    asITypeInfo * getPtrToTypeInfo( const std::string & typeDecl );

    // Prepare the script function to run
    void prepare(
        const std::string & group,
        const std::string & funcName,
        const std::vector<CScriptParam> & paramVec = std::vector<CScriptParam>() );

    void prepare(
        const std::string & group,
        const std::string & funcName,
        std::vector<asIScriptContext *> & pContextVec,
        const std::vector<CScriptParam> & paramVec = std::vector<CScriptParam>() );

    void prepare(
        const std::string & group,
        const std::string & funcName,
        asIScriptContext * pContext,
        const std::vector<CScriptParam> & paramVec = std::vector<CScriptParam>() );

    // Prepare a function resolved at load, without a name lookup
    void prepare(
        asIScriptFunction * pScriptFunc,
        std::vector<asIScriptContext *> & pContextVec,
        std::span<const CScriptParam> params = {} );

    void prepare(
        asIScriptFunction * pScriptFunc,
        asIScriptContext * pContext,
        std::span<const CScriptParam> params = {} );

    // Run a function to its end now on a pooled context, such as a callback
    // from C++ while another script may be running. Throws if the script
    // fails or suspends.
    void call( asIScriptFunction * pScriptFunc, std::span<const CScriptParam> params = {} );

    // Run a function from another script group to its end on a pooled
    // context. Throws if the group or function is missing, or if the
    // function fails or suspends.
    void call( const std::string & group, const std::string & funcName );
    bool callBool( const std::string & group, const std::string & funcName, int arg = 0 );

    // Call a method on a script class object to its end on a pooled context.
    // Throws if the script fails or suspends.
    void callMethod( asIScriptObject * pObject, asIScriptFunction * pMethod, std::span<const CScriptParam> params = {} );
    int callIntMethod( asIScriptObject * pObject, asIScriptFunction * pMethod, std::span<const CScriptParam> params = {} );
    bool callBoolMethod( asIScriptObject * pObject, asIScriptFunction * pMethod, std::span<const CScriptParam> params = {} );

    // Create a script class instance with a factory. The returned object has
    // one reference the caller owns. Throws if the script fails or suspends.
    asIScriptObject * createScriptObject( asIScriptFunction * pFactory, std::span<const CScriptParam> params = {} );

    // Prepare the spawn script function to run
    void prepareSpawn( const std::string & funcName, const std::string & group = "" );

    // Run a script function to its end on a new thread, on its own context.
    // Without a group, it uses the module of the script that calls it.
    // update() rethrows its error, or a Suspend(), on the main thread.
    void spawnByThread( const std::string & funcName, const std::string & group = "" );

    // Wait for the spawnByThread() threads to finish. A game calls this
    // first when it shuts down, before freeing what the threads load into.
    void waitForThreads();

    // Set the max pool percentage
    void setMaxPoolPercentage( float poolPercentage );

private:

    // Constructor
    CScriptMgr();

    // Destructor
    virtual ~CScriptMgr();

    // Add the script to the module
    void addScript( asIScriptModule * pScriptModule, const std::string & filePath );

    // Build all the scripts added to the module
    void buildScript( asIScriptModule * pScriptModule, const std::string & group );

    // Call back to display AngelScript messages
    void messageCallback( const asSMessageInfo & msg );

    // Call back to turn a C++ exception thrown inside a script into a script exception
    void translateException( asIScriptContext * pContext );

    // Execute the script
    void executeScript( asIScriptContext * pContext );

    // Prepare a script class method call on a context
    void prepareMethod( asIScriptObject * pObject, asIScriptFunction * pMethod, asIScriptContext * pContext, std::span<const CScriptParam> params );

    // Get a failed context's error with its call stack
    std::string getErrorStr( asIScriptContext * pContext ) const;

    // Join the spawnByThread() threads that are done, or all of them
    void joinThreads( bool all );

private:

    // AngelScript script engine. Owned between init() and cleanup().
    asIScriptEngine * m_pEngine = nullptr;

    // Function pointers by group and name
    std::map< const std::string, std::map< const std::string, asIScriptFunction * > > m_scriptFunctMapMap;

    // Holds the pointer to type declaration
    std::map<const std::string, asITypeInfo *> m_pTypeDeclMap;

    // Holds the pool of script contexts
    std::vector<asIScriptContext *> m_pContextPoolVec;

    // Holds active contexts that are executing scripts
    std::vector<asIScriptContext *> m_pActiveContextVec;

    // Compiler messages for the error of the build in progress
    std::string m_buildMsgStr;

    // Active context counter
    int m_activeContextCounter = 0;

    // Maximum pool percentage
    float m_maxPoolPercentage = 0.25f;

    // A spawnByThread() thread and whether its function finished
    struct SSpawnThread
    {
        std::jthread thread;
        std::atomic<bool> done = false;
    };
    std::vector<std::unique_ptr<SSpawnThread>> m_spawnThreadVec;

    // Shared script execution slices may run at the same time (multiple
    // contexts), while an engine build or module change is exclusive.
    // Readers are recursive per thread, so a script that re-enters the
    // manager while a build waits cannot deadlock. A waiting build stops
    // new readers, so it cannot be starved by the main thread's frames.
    class CScriptEngineMutex
    {
    public:
        void lockShared()
        {
            const std::thread::id id = std::this_thread::get_id();
            std::unique_lock<std::mutex> lock( m_mutex );

            auto iter = m_sharedCounts.find( id );
            if( (iter != m_sharedCounts.end()) && (iter->second > 0) )
            {
                ++iter->second;
                ++m_sharedCount;
                return;
            }

            m_cond.wait( lock, [this]()
            {
                return !m_exclusive && (m_exclusiveWaiting == 0);
            } );

            m_sharedCounts.emplace( id, 1 );
            ++m_sharedCount;
        }

        void unlockShared()
        {
            std::lock_guard<std::mutex> lock( m_mutex );

            const std::thread::id id = std::this_thread::get_id();
            auto iter = m_sharedCounts.find( id );
            if( (iter != m_sharedCounts.end()) && (--iter->second == 0) )
                m_sharedCounts.erase( iter );

            if( --m_sharedCount == 0 )
                m_cond.notify_all();
        }

        void lockExclusive()
        {
            const std::thread::id id = std::this_thread::get_id();
            std::unique_lock<std::mutex> lock( m_mutex );

            if( m_exclusive && (m_exclusiveOwner == id) )
            {
                ++m_exclusiveDepth;
                return;
            }

            ++m_exclusiveWaiting;
            m_cond.wait( lock, [this]()
            {
                return !m_exclusive && (m_sharedCount == 0);
            } );
            --m_exclusiveWaiting;

            m_exclusive = true;
            m_exclusiveOwner = id;
            m_exclusiveDepth = 1;
        }

        void unlockExclusive()
        {
            std::lock_guard<std::mutex> lock( m_mutex );
            if( --m_exclusiveDepth == 0 )
            {
                m_exclusive = false;
                m_exclusiveOwner = std::thread::id();
                m_cond.notify_all();
            }
        }

    private:
        std::mutex m_mutex;
        std::condition_variable m_cond;
        bool m_exclusive = false;
        std::thread::id m_exclusiveOwner;
        int m_exclusiveDepth = 0;
        int m_exclusiveWaiting = 0;
        int m_sharedCount = 0;
        std::map<std::thread::id, int> m_sharedCounts;
    };

    struct CSharedLock
    {
        explicit CSharedLock( CScriptEngineMutex & rMutex ) : m_rMutex(rMutex) { m_rMutex.lockShared(); }
        ~CSharedLock() { m_rMutex.unlockShared(); }
        CScriptEngineMutex & m_rMutex;
    };

    struct CExclusiveLock
    {
        explicit CExclusiveLock( CScriptEngineMutex & rMutex ) : m_rMutex(rMutex) { m_rMutex.lockExclusive(); }
        ~CExclusiveLock() { m_rMutex.unlockExclusive(); }
        CScriptEngineMutex & m_rMutex;
    };

    // Guards AngelScript execution against module builds and module changes.
    mutable CScriptEngineMutex m_scriptMutex;

    // Guards the function/type maps and the context pool used by both the
    // main thread and the load thread.
    mutable std::mutex m_dataMutex;

    // The first spawnByThread() error, for update() to rethrow
    std::mutex m_threadErrorMutex;
    std::string m_threadErrorStr;
};

#endif
