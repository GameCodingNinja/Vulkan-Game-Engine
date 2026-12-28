
//
//  FILE:  scriptmanager.cpp
//  DESC:  Class to manage AngelScripts. Every call runs on
//         the main thread.
//

// Physical component dependency
#include <script/scriptmanager.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/statcounter.h>
#include <collision/collisioncomponent2d.h>
#include <ai/aimanager.h>
#include <script/scriptcleanup.h>

// AngelScript lib dependencies
#include <angelscript.h>

// Standard lib dependencies
#include <exception>
#include <memory>

//
//  DESC: Constructor
//
CScriptMgr::CScriptMgr()
{
}


//
//  DESC: destructor
//
CScriptMgr::~CScriptMgr()
{
}


//
//  DESC: Create the script engine
//
void CScriptMgr::init()
{
    m_pEngine = asCreateScriptEngine( ANGELSCRIPT_VERSION );
    if( m_pEngine == nullptr )
    {
        throw NExcept::CCriticalException("Error Creating AngelScript Engine!",
            NGenFunc::FormatString("AngelScript engine could not be created.\n\n%s\nLine: %d", __FUNCTION__, __LINE__));
    }

    // We don't use call backs for every line execution so set this property to not build with line cues
    m_pEngine->SetEngineProperty( asEP_BUILD_WITHOUT_LINE_CUES, true );

    // Set the message callback to print the messages that the engine gives in case of errors
    if( m_pEngine->SetMessageCallback( asMETHOD(CScriptMgr, messageCallback), this, asCALL_THISCALL ) < 0 )
    {
        throw NExcept::CCriticalException("Error Creating AngelScript Engine!",
            NGenFunc::FormatString("AngelScript message callback could not be created.\n\n%s\nLine: %d", __FUNCTION__, __LINE__));
    }

    // Turn C++ exceptions thrown inside scripts into script exceptions with the error message
    if( m_pEngine->SetTranslateAppExceptionCallback( asMETHOD(CScriptMgr, translateException), this, asCALL_THISCALL ) < 0 )
    {
        throw NExcept::CCriticalException("Error Creating AngelScript Engine!",
            NGenFunc::FormatString("AngelScript exception callback could not be created.\n\n%s\nLine: %d", __FUNCTION__, __LINE__));
    }
}


//
//  DESC: Release all contexts and shut down the script engine.
//        Script components must recycle their contexts before this.
//
void CScriptMgr::cleanup()
{
    if( m_pEngine != nullptr )
    {
        // A script collision signal and a cleanup callback hold script functions
        CCollisionComponent2D::clearSignal();
        CScriptCleanup::Instance().clear();

        waitForThreads();

        CExclusiveLock lock( m_scriptMutex );

        // Free AI tree instances and their script objects before the engine
        // shuts down
        CAIMgr::Instance().cleanup();

        clear();

        m_scriptFunctMapMap.clear();
        m_pTypeDeclMap.clear();

        // Discards the modules and frees the engine
        m_pEngine->ShutDownAndRelease();
        m_pEngine = nullptr;
    }
}


//
//  DESC: Delete all the contexts
//
void CScriptMgr::clear()
{
    CExclusiveLock lock( m_scriptMutex );

    // Release the context pool
    for( auto iter : m_pContextPoolVec )
        iter->Release();

    for( auto iter : m_pActiveContextVec )
        iter->Release();

    m_pContextPoolVec.clear();
    m_pActiveContextVec.clear();
    m_activeContextCounter = 0;
}


//
//  DESC: Load all of the scripts of a specific group
//  PARAM: string & group - specified group of scripts to load
//
void CScriptMgr::loadGroup( const std::string & group )
{
    CExclusiveLock lock( m_scriptMutex );

    // Make sure the group we are looking has been defined in the list table file
    auto listTableIter = m_listTableMap.find( group );
    if( listTableIter == m_listTableMap.end() )
    {
        throw NExcept::CCriticalException("Script List Load Group Data Error!",
            NGenFunc::FormatString("Script list group name can't be found (%s).\n\n%s\nLine: %d", group, __FUNCTION__, __LINE__));
    }

    // Create the module if it doesn't already exist
    asIScriptModule * pScriptModule = m_pEngine->GetModule( group.c_str(), asGM_CREATE_IF_NOT_EXISTS );
    if( pScriptModule == nullptr )
    {
        throw NExcept::CCriticalException("Script List load Error!",
            NGenFunc::FormatString("Error creating script group module (%s).\n\n%s\nLine: %d", group, __FUNCTION__, __LINE__));
    }

    // Add the scripts to the module
    for( auto & iter : listTableIter->second )
        addScript( pScriptModule, iter );

    // Build all the scripts added to the module
    buildScript( pScriptModule, group );
}


//
//  DESC: Load all of the scripts of each group in the list, in order
//  PARAM: vector<string> & groupVec - groups of scripts to load
//
void CScriptMgr::loadGroupLst( const std::vector<std::string> & groupVec )
{
    for( const auto & group : groupVec )
        loadGroup( group );
}


//
//  DESC: Add the script to the module
//
void CScriptMgr::addScript( asIScriptModule * pScriptModule, const std::string & filePath )
{
    // Load the script file into a zero-terminated character array
    std::shared_ptr<char[]> spChar = NGenFunc::FileToBuf( filePath );

    // Load script into module section - the file path is it's ID
    if( pScriptModule->AddScriptSection( filePath.c_str(), spChar.get() ) < 0 )
    {
        throw NExcept::CCriticalException("Script List load Error!",
            NGenFunc::FormatString("Error loading script (%s).\n\n%s\nLine: %d", filePath, __FUNCTION__, __LINE__));
    }
}


//
//  DESC: Build all the scripts added to the module
//
void CScriptMgr::buildScript( asIScriptModule * pScriptModule, const std::string & group )
{
    // Collect this build's compiler messages for the error dialog
    m_buildMsgStr.clear();

    // Build the script
    const int error = pScriptModule->Build();
    if( error < 0 )
    {
        throw NExcept::CCriticalException("Script List build Error!",
            NGenFunc::FormatString("Error building script group (%s) with error code %d.\n\n%s\n%s\nLine: %d",
                group, error, m_buildMsgStr, __FUNCTION__, __LINE__));
    }

    m_buildMsgStr.clear();
}


//
//  DESC: Get the script context from a managed pool
//  NOTE: The receiver of this pointer is the owner if it's still
//        holding on to it when the game terminates
//
asIScriptContext * CScriptMgr::getContext()
{
    CSharedLock lock( m_scriptMutex );
    std::lock_guard<std::mutex> dataLock( m_dataMutex );

    asIScriptContext * pContext = nullptr;

    ++m_activeContextCounter;

    if( !m_pContextPoolVec.empty() )
    {
        pContext = m_pContextPoolVec.back();
        m_pContextPoolVec.pop_back();
    }
    else
    {
        pContext = m_pEngine->CreateContext();
        if( pContext == nullptr )
        {
            throw NExcept::CCriticalException("Error Creating Script Context!",
                NGenFunc::FormatString("AngelScript context could not be created.\n\n%s\nLine: %d", __FUNCTION__, __LINE__));
        }

        CStatCounter::Instance().IncScriptContexCounter();
    }

    return pContext;
}


//
//  DESC: Add the script context back to the managed pool
//
void CScriptMgr::recycleContext( asIScriptContext * pContext )
{
    CSharedLock lock( m_scriptMutex );
    std::lock_guard<std::mutex> dataLock( m_dataMutex );

    if( m_pContextPoolVec.size() < (float)m_activeContextCounter * m_maxPoolPercentage )
        m_pContextPoolVec.push_back( pContext );
    else
        pContext->Release();

    --m_activeContextCounter;
}


//
//  DESC: Get pointer to function name
//
asIScriptFunction * CScriptMgr::getPtrToFunc( const std::string & group, const std::string & name )
{
    CSharedLock lock( m_scriptMutex );
    std::lock_guard<std::mutex> dataLock( m_dataMutex );

    // Create the map group if it doesn't already exist
    auto mapMapIter = m_scriptFunctMapMap.find( group );
    if( mapMapIter == m_scriptFunctMapMap.end() )
        mapMapIter = m_scriptFunctMapMap.emplace( group, std::map<const std::string, asIScriptFunction *>() ).first;

    // See if this function pointer has already been saved
    auto mapIter = mapMapIter->second.find( name );

    // If it's not found, find the function and add it to the map
    // It's faster to keep the function pointers in a map then to use AngelScript's GetFunction call.
    if( mapIter == mapMapIter->second.end() )
    {
        asIScriptModule * pScriptModule = m_pEngine->GetModule( group.c_str(), asGM_ONLY_IF_EXISTS );
        if( pScriptModule == nullptr )
        {
            throw NExcept::CCriticalException("Error Getting Pointer to Function!",
                NGenFunc::FormatString("AngelScript module does not exist (%s, %s).\n\n%s\nLine: %d", group, name, __FUNCTION__, __LINE__));
        }

        // Try to get the pointer to the function
        asIScriptFunction * pScriptFunc = pScriptModule->GetFunctionByName( name.c_str() );
        if( pScriptFunc == nullptr )
        {
            throw NExcept::CCriticalException("Error Getting Pointer to Function!",
                NGenFunc::FormatString("AngelScript function does not exist (%s, %s).\n\n%s\nLine: %d", group, name, __FUNCTION__, __LINE__));
        }

        // Insert the function pointer into the map
        mapIter = mapMapIter->second.emplace( name, pScriptFunc ).first;
    }

    return mapIter->second;
}


//
//  DESC: Get a pointer to type declaration
//
asITypeInfo * CScriptMgr::getPtrToTypeInfo( const std::string & typeDecl )
{
    CSharedLock lock( m_scriptMutex );
    std::lock_guard<std::mutex> dataLock( m_dataMutex );

    // See if this declaration pointer has already been saved
    auto mapIter = m_pTypeDeclMap.find( typeDecl );
    if( mapIter == m_pTypeDeclMap.end() )
    {
        // Generate a type info pointer and store it for quick recall
        auto pTypeInfo = m_pEngine->GetTypeInfoByDecl( typeDecl.c_str() );
        mapIter = m_pTypeDeclMap.emplace( typeDecl, pTypeInfo ).first;
    }

    return mapIter->second;
}


//
//  DESC: Call back to display AngelScript messages
//
void CScriptMgr::messageCallback( const asSMessageInfo & msg )
{
    std::string type = "ERROR";
    if( msg.type == asMSGTYPE_WARNING )
        type = "WARN";

    else if( msg.type == asMSGTYPE_INFORMATION )
        type = "INFO";

    const std::string msgStr = NGenFunc::FormatString( "%s (%d, %d) : %s : %s",
        (msg.section != nullptr) ? msg.section : "", msg.row, msg.col, type, msg.message );

    NGenFunc::PostDebugMsg( msgStr );

    m_buildMsgStr += msgStr + "\n";
}


//
//  DESC: Call back to turn a C++ exception thrown inside a script into
//        a script exception. AngelScript calls it from inside its catch
//        block, so the exception can be rethrown and caught by type.
//
void CScriptMgr::translateException( asIScriptContext * pContext )
{
    try
    {
        throw;
    }
    catch( NExcept::CCriticalException & ex )
    {
        pContext->SetException( (ex.GetErrorTitle() + " " + ex.GetErrorMsg()).c_str() );
    }
    catch( std::exception const & ex )
    {
        pContext->SetException( ex.what() );
    }
    catch(...)
    {
        pContext->SetException( "Unknown C++ exception" );
    }
}


//
//  DESC: Get the pointer to the script engine
//
asIScriptEngine * CScriptMgr::getEnginePtr()
{
    return m_pEngine;
}


//
//  DESC: Free all of the scripts of a specific data group
//
void CScriptMgr::freeGroup( const std::string & group )
{
    CExclusiveLock lock( m_scriptMutex );
    std::lock_guard<std::mutex> dataLock( m_dataMutex );

    // Make sure the group we are looking for exists
    auto listTableIter = m_listTableMap.find( group );
    if( listTableIter == m_listTableMap.end() )
    {
        throw NExcept::CCriticalException("Script List Group Error!",
            NGenFunc::FormatString("Script group can't be found (%s).\n\n%s\nLine: %d", group, __FUNCTION__, __LINE__));
    }

    // Discard the module and free its memory.
    m_pEngine->DiscardModule( group.c_str() );

    // Erase the group from the map
    auto mapMapIter = m_scriptFunctMapMap.find( group );
    if( mapMapIter != m_scriptFunctMapMap.end() )
        m_scriptFunctMapMap.erase( mapMapIter );
}


//
//  DESC: Prepare the script function to run
//
void CScriptMgr::prepare(
    const std::string & group,
    const std::string & funcName,
    const std::vector<CScriptParam> & paramVec )
{
    CSharedLock lock( m_scriptMutex );

    prepare( group, funcName, m_pActiveContextVec, paramVec );
}

void CScriptMgr::prepare(
    const std::string & group,
    const std::string & funcName,
    std::vector<asIScriptContext *> & pContextVec,
    const std::vector<CScriptParam> & paramVec )
{
    CSharedLock lock( m_scriptMutex );

    // Get a context from the script manager pool
    pContextVec.push_back( getContext() );

    prepare( group, funcName, pContextVec.back(), paramVec );
}

void CScriptMgr::prepare(
    const std::string & group,
    const std::string & funcName,
    asIScriptContext * pContext,
    const std::vector<CScriptParam> & paramVec )
{
    CSharedLock lock( m_scriptMutex );

    prepare( getPtrToFunc( group, funcName ), pContext, paramVec );
}


//
//  DESC: Prepare a function resolved at load, without a name lookup
//
void CScriptMgr::prepare(
    asIScriptFunction * pScriptFunc,
    std::vector<asIScriptContext *> & pContextVec,
    std::span<const CScriptParam> params )
{
    CSharedLock lock( m_scriptMutex );

    // Get a context from the script manager pool
    pContextVec.push_back( getContext() );

    prepare( pScriptFunc, pContextVec.back(), params );
}

void CScriptMgr::prepare(
    asIScriptFunction * pScriptFunc,
    asIScriptContext * pContext,
    std::span<const CScriptParam> params )
{
    CSharedLock lock( m_scriptMutex );

    // Prepare the function to run
    if( pContext->Prepare( pScriptFunc ) < 0 )
    {
        throw NExcept::CCriticalException("Error Preparing Script!",
            NGenFunc::FormatString("There was an error preparing the script (%s).\n\n%s\nLine: %d", pScriptFunc->GetName(), __FUNCTION__, __LINE__));
    }

    // Pass the parameters to the script function
    for( size_t i = 0; i < params.size(); ++i )
    {
        int returnVal(0);

        if( params[i].getType() == CScriptParam::EPT_BOOL )
        {
            returnVal = pContext->SetArgByte( i, params[i].get<bool>() );
        }
        else if( params[i].getType() == CScriptParam::EPT_INT )
        {
            returnVal = pContext->SetArgDWord( i, params[i].get<int>() );
        }
        else if( params[i].getType() == CScriptParam::EPT_UINT )
        {
            returnVal = pContext->SetArgDWord( i, params[i].get<uint>() );
        }
        else if( params[i].getType() == CScriptParam::EPT_FLOAT )
        {
            returnVal = pContext->SetArgFloat( i, params[i].get<float>() );
        }
        else if( params[i].getType() == CScriptParam::EPT_REG_OBJ )
        {
            returnVal = pContext->SetArgObject( i, params[i].get<void *>() );
        }

        if( returnVal < 0 )
        {
            throw NExcept::CCriticalException("Error Setting Script Param!",
                NGenFunc::FormatString("There was an error setting the script parameter (%s).\n\n%s\nLine: %d", pScriptFunc->GetName(), __FUNCTION__, __LINE__));
        }
    }
}


//
//  DESC: Run a function to its end now on a pooled context, such as a
//        callback from C++ while another script may be running
//  PARAM: asIScriptFunction * pScriptFunc - the function to run
//         std::span<const CScriptParam> params - its arguments
//  NOTE: Throws if the script fails or suspends
//
void CScriptMgr::call( asIScriptFunction * pScriptFunc, std::span<const CScriptParam> params )
{
    CSharedLock lock( m_scriptMutex );

    asIScriptContext * pContext = getContext();

    try
    {
        prepare( pScriptFunc, pContext, params );
        executeScript( pContext );

        // A callback has to finish: there's no update to resume it
        if( pContext->GetState() == asEXECUTION_SUSPENDED )
        {
            pContext->Abort();

            throw NExcept::CCriticalException( "Error Calling Script!",
                NGenFunc::FormatString( "%s can't Suspend(): it's called from C++ and has to finish.\n\n%s\nLine: %d",
                    pScriptFunc->GetDeclaration(), __FUNCTION__, __LINE__ ) );
        }
    }
    catch( ... )
    {
        recycleContext( pContext );
        throw;
    }

    recycleContext( pContext );
}


// Defined below; used by the group call wrappers
static void ThrowIfSuspended( asIScriptContext * pContext, asIScriptFunction * pMethod );

//
//  DESC: Run a function from another script group to its end now on a
//        pooled context
//  PARAM: const std::string & group - script group (module) name
//         const std::string & funcName - function name in that group
//
void CScriptMgr::call( const std::string & group, const std::string & funcName )
{
    CSharedLock lock( m_scriptMutex );

    call( getPtrToFunc( group, funcName ) );
}


//
//  DESC: Run a boolean function from another script group to its end now on
//        a pooled context. A nonzero arg is passed as its int argument.
//  PARAM: const std::string & group - script group (module) name
//         const std::string & funcName - function name in that group
//         int arg - optional int argument (0 means the function takes none)
//  RET: the function's bool return value
//
bool CScriptMgr::callBool( const std::string & group, const std::string & funcName, int arg )
{
    CSharedLock lock( m_scriptMutex );

    asIScriptFunction * pScriptFunc = getPtrToFunc( group, funcName );
    asIScriptContext * pContext = getContext();
    bool result = false;

    try
    {
        if( arg != 0 )
        {
            const CScriptParam params[] = { CScriptParam( arg ) };
            prepare( pScriptFunc, pContext, params );
        }
        else
            prepare( pScriptFunc, pContext );

        executeScript( pContext );
        ThrowIfSuspended( pContext, pScriptFunc );
        result = (pContext->GetReturnByte() != 0);
    }
    catch( ... )
    {
        recycleContext( pContext );
        throw;
    }

    recycleContext( pContext );
    return result;
}


//
//  DESC: Prepare a script class method call, optionally on an object
//
void CScriptMgr::prepareMethod(
    asIScriptObject * pObject, asIScriptFunction * pMethod, asIScriptContext * pContext, std::span<const CScriptParam> params )
{
    CSharedLock lock( m_scriptMutex );

    prepare( pMethod, pContext, params );

    if( pObject != nullptr )
    {
        const int result = pContext->SetObject( pObject );
        if( result < 0 )
        {
            throw NExcept::CCriticalException( "Error Calling Script!",
                NGenFunc::FormatString( "There was an error setting the script object (%s, %d).\n\n%s\nLine: %d",
                    pMethod->GetDeclaration(), result, __FUNCTION__, __LINE__ ) );
        }
    }
}


//
//  DESC: Throw when a method call suspended
//
static void ThrowIfSuspended( asIScriptContext * pContext, asIScriptFunction * pMethod )
{
    if( pContext->GetState() == asEXECUTION_SUSPENDED )
    {
        pContext->Abort();

        throw NExcept::CCriticalException( "Error Calling Script!",
            NGenFunc::FormatString( "%s can't Suspend(): it's called from C++ and has to finish.\n\n%s\nLine: %d",
                pMethod->GetDeclaration(), __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Call a method on a script class object to its end
//
void CScriptMgr::callMethod( asIScriptObject * pObject, asIScriptFunction * pMethod, std::span<const CScriptParam> params )
{
    CSharedLock lock( m_scriptMutex );

    asIScriptContext * pContext = getContext();

    try
    {
        prepareMethod( pObject, pMethod, pContext, params );
        executeScript( pContext );
        ThrowIfSuspended( pContext, pMethod );
    }
    catch( ... )
    {
        recycleContext( pContext );
        throw;
    }

    recycleContext( pContext );
}


//
//  DESC: Call a method on a script class object and get its int result
//
int CScriptMgr::callIntMethod( asIScriptObject * pObject, asIScriptFunction * pMethod, std::span<const CScriptParam> params )
{
    CSharedLock lock( m_scriptMutex );

    asIScriptContext * pContext = getContext();
    int result = 0;

    try
    {
        prepareMethod( pObject, pMethod, pContext, params );
        executeScript( pContext );
        ThrowIfSuspended( pContext, pMethod );
        result = static_cast<int>(pContext->GetReturnDWord());
    }
    catch( ... )
    {
        recycleContext( pContext );
        throw;
    }

    recycleContext( pContext );
    return result;
}


//
//  DESC: Call a method on a script class object and get its bool result
//
bool CScriptMgr::callBoolMethod( asIScriptObject * pObject, asIScriptFunction * pMethod, std::span<const CScriptParam> params )
{
    CSharedLock lock( m_scriptMutex );

    asIScriptContext * pContext = getContext();
    bool result = false;

    try
    {
        prepareMethod( pObject, pMethod, pContext, params );
        executeScript( pContext );
        ThrowIfSuspended( pContext, pMethod );
        result = pContext->GetReturnByte() != 0;
    }
    catch( ... )
    {
        recycleContext( pContext );
        throw;
    }

    recycleContext( pContext );
    return result;
}


//
//  DESC: Create a script class instance with a factory
//
asIScriptObject * CScriptMgr::createScriptObject( asIScriptFunction * pFactory, std::span<const CScriptParam> params )
{
    CSharedLock lock( m_scriptMutex );

    asIScriptContext * pContext = getContext();
    asIScriptObject * pObject = nullptr;

    try
    {
        prepare( pFactory, pContext, params );
        executeScript( pContext );
        ThrowIfSuspended( pContext, pFactory );

        if( pContext->GetState() == asEXECUTION_FINISHED )
        {
            pObject = *reinterpret_cast<asIScriptObject **>(pContext->GetAddressOfReturnValue());
            if( pObject != nullptr )
                pObject->AddRef();
        }
    }
    catch( ... )
    {
        recycleContext( pContext );
        throw;
    }

    recycleContext( pContext );
    return pObject;
}


//
//  DESC: Prepare the spawn script function to run. Without a group,
//        it uses the module of the script that calls it.
//
void CScriptMgr::prepareSpawn( const std::string & funcName, const std::string & group )
{
    CSharedLock lock( m_scriptMutex );

    auto pContex = asGetActiveContext();
    if( pContex || !group.empty() )
    {
        // Get the module name
        std::string grp = group;
        if( group.empty() )
            grp = pContex->GetFunction()->GetModuleName();

        // Prepare the script function to run
        prepare( grp, funcName, m_pActiveContextVec );
    }
}


//
//  DESC: Update the scripts the manager owns, such as spawned ones
//
bool CScriptMgr::update()
{
    // Rethrow a spawnByThread() error here, on the main thread
    if( !m_spawnThreadVec.empty() )
    {
        joinThreads( false );

        std::string errorStr;
        {
            std::lock_guard<std::mutex> lock( m_threadErrorMutex );
            errorStr.swap( m_threadErrorStr );
        }

        if( !errorStr.empty() )
            throw NExcept::CCriticalException( "Error Calling Script!", errorStr );
    }

    if( !m_pActiveContextVec.empty() )
        update( m_pActiveContextVec );

    return !m_pActiveContextVec.empty();
}

void CScriptMgr::update( std::vector<asIScriptContext *> & pContextVec, const bool forcedUpdate )
{
    CSharedLock lock( m_scriptMutex );

    // This is to allow for "forced Updates" when a new script has been added.
    // A new script is always the last one in the vector
    size_t i = 0;
    if( forcedUpdate )
        i = pContextVec.size() - 1;

    // Using a for loop because it allows the m_pActiveContextVec to grow
    // while the for loop is executing as spawn contexts are added.
    // DO NOT change to a ranged for loop. It won't work.
    for( ; i < pContextVec.size(); ++i )
        executeScript( pContextVec[i] );

    auto iter = pContextVec.begin();
    while( iter != pContextVec.end() )
    {
        // Return the context to the pool if it has not been suspended
        if( (*iter)->GetState() != asEXECUTION_SUSPENDED )
        {
            recycleContext( (*iter) );
            iter = pContextVec.erase( iter );
        }
        else
        {
            ++iter;
        }
    }
}


//
//  DESC: Execute the script. Since the script can be suspended, this
//        also continues a suspended script.
//
void CScriptMgr::executeScript( asIScriptContext * pContext )
{
    CSharedLock lock( m_scriptMutex );

    // See if this context is still being used
    if( (pContext->GetState() == asEXECUTION_SUSPENDED) ||
        (pContext->GetState() == asEXECUTION_PREPARED) )
    {
        CStatCounter::Instance().IncActiveScriptContexCounter();

        // Execute the script and check for errors
        const int execReturnCode = pContext->Execute();
        if( execReturnCode == asEXECUTION_ERROR || execReturnCode == asEXECUTION_EXCEPTION )
        {
            throw NExcept::CCriticalException( "Error Calling Script!", getErrorStr( pContext ) );
        }
    }
}


//
//  DESC: Get a failed context's error with its call stack
//  PARAM: asIScriptContext * pContext - the context that failed
//  RET: std::string - the error
//
std::string CScriptMgr::getErrorStr( asIScriptContext * pContext ) const
{
    CSharedLock lock( m_scriptMutex );

    // There's no exception string when Execute() itself failed
    const char * pExceptionStr = pContext->GetExceptionString();
    std::string errorStr = NGenFunc::FormatString( "ERROR executing script (%s).",
        (pExceptionStr != nullptr) ? pExceptionStr : "execution error" );

    for( asUINT i = 0; i < pContext->GetCallstackSize(); i++ )
    {
        const char * scriptSection = nullptr;
        int column = 0;
        asIScriptFunction * func = pContext->GetFunction( i );
        const int line = pContext->GetLineNumber( i, &column, &scriptSection );

        errorStr += NGenFunc::FormatString( "\n  %s; %s; %d, %d",
            (scriptSection != nullptr) ? scriptSection : "",
            func->GetDeclaration(),
            line,
            column );
    }

    return errorStr;
}


//
//  DESC: Run a script function to its end on a new thread, on its own
//        context, since the context pool isn't thread safe. The function
//        is found here, on the main thread.
//  PARAM: const std::string & funcName - the function
//         const std::string & group - its group, or empty for the module
//                                     of the script that calls this
//
void CScriptMgr::spawnByThread( const std::string & funcName, const std::string & group )
{
    CSharedLock lock( m_scriptMutex );

    std::string grp = group;
    asIScriptContext * pCaller = asGetActiveContext();
    if( grp.empty() && (pCaller != nullptr) )
        grp = pCaller->GetFunction()->GetModuleName();

    asIScriptFunction * pScriptFunc = getPtrToFunc( grp, funcName );

    auto pSpawn = std::make_unique<SSpawnThread>();
    SSpawnThread * pRaw = pSpawn.get();

    pSpawn->thread = std::jthread( [this, pScriptFunc, pRaw]()
    {
        std::string errorStr;
        asIScriptContext * pContext = nullptr;
        bool prepared = false;
        int execReturnCode = asEXECUTION_ERROR;

        {
            CExclusiveLock lock( m_scriptMutex );
            pContext = m_pEngine->CreateContext();
            if( pContext != nullptr )
            {
                if( pContext->Prepare( pScriptFunc ) < 0 )
                    execReturnCode = asEXECUTION_ERROR;
                else
                    prepared = true;
            }
        }

        if( pContext == nullptr )
            errorStr = NGenFunc::FormatString( "Couldn't create a context for %s.", pScriptFunc->GetDeclaration() );

        else
        {
            // Run the thread's script outside the lock so the main thread can
            // keep updating while it loads. Its calls back into the manager
            // lock their engine access.
            if( prepared )
                execReturnCode = pContext->Execute();

            if( (execReturnCode == asEXECUTION_ERROR) || (execReturnCode == asEXECUTION_EXCEPTION) )
                errorStr = getErrorStr( pContext );

            else if( execReturnCode == asEXECUTION_SUSPENDED )
            {
                pContext->Abort();
                errorStr = NGenFunc::FormatString( "%s can't Suspend(): it runs on a thread and has to finish.",
                    pScriptFunc->GetDeclaration() );
            }

            {
                CExclusiveLock lock( m_scriptMutex );
                pContext->Release();
            }
        }

        if( !errorStr.empty() )
        {
            std::lock_guard<std::mutex> lock( m_threadErrorMutex );
            if( m_threadErrorStr.empty() )
                m_threadErrorStr = errorStr;
        }

        asThreadCleanup();
        pRaw->done = true;
    } );

    m_spawnThreadVec.push_back( std::move(pSpawn) );
}


//
//  DESC: Wait for the spawnByThread() threads to finish
//
void CScriptMgr::waitForThreads()
{
    joinThreads( true );
}


//
//  DESC: Join the spawnByThread() threads that are done, or all of them
//  PARAM: bool all - wait for the ones still running too
//
void CScriptMgr::joinThreads( bool all )
{
    auto iter = m_spawnThreadVec.begin();
    while( iter != m_spawnThreadVec.end() )
    {
        if( all || (*iter)->done )
        {
            (*iter)->thread.join();
            iter = m_spawnThreadVec.erase( iter );
        }
        else
        {
            ++iter;
        }
    }
}


//
//  DESC: Set the max pool percentage
//
void CScriptMgr::setMaxPoolPercentage( float poolPercentage )
{
    std::lock_guard<std::mutex> dataLock( m_dataMutex );

    m_maxPoolPercentage = poolPercentage;
}
