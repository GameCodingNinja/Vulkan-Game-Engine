
//
//  FILE:  scriptglobals.cpp
//  DESC:  Global function registration
//

// Physical component dependency
#include <script/scriptglobals.h>

// Game lib dependencies
#include <utilities/genfunc.h>
#include <utilities/exceptionhandling.h>
#include <script/scriptmanager.h>

// Standard lib dependencies
#include <random>
#include <string>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptGlobals
{
    std::default_random_engine defaultGenerator(std::random_device{}());

    //
    //  DESC: Generate a random number
    //  PARAM: int min, int max
    //
    void RandInt( asIScriptGeneric * pScriptGen )
    {
        const int min = pScriptGen->GetArgDWord(0);
        const int max = pScriptGen->GetArgDWord(1);

        std::uniform_int_distribution<int> randInt(min, max);

        pScriptGen->SetReturnDWord( randInt(defaultGenerator) );
    }

    void RandFloat( asIScriptGeneric * pScriptGen )
    {
        const float min = pScriptGen->GetArgFloat(0);
        const float max = pScriptGen->GetArgFloat(1);

        std::uniform_real_distribution<float> randFloat(min, max);

        pScriptGen->SetReturnFloat( randFloat(defaultGenerator) );
    }

    //
    //  DESC: Throw an exception for values less then 0
    //
    void Throw( int value )
    {
        if( value < 0 )
        {
            throw NExcept::CCriticalException("Error Registering AngelScript Function!",
                NGenFunc::FormatString("Function could not be registered (error %d). See the debug output for the declaration.\n\n%s\nLine: %d",
                    value, __FUNCTION__, __LINE__));
        }
    }

    //
    //  DESC: Suspend the script to the game loop
    //
    void Suspend( asIScriptGeneric * pScriptGen )
    {
        asIScriptContext *ctx = asGetActiveContext();

        // Suspend the context so the game loop can resumed
        if( ctx )
            ctx->Suspend();
    }

    //
    //  DESC: Dispatch Even Wrapper
    //  PARAM: int return; int type, int code
    //
    void DispatchEvent( asIScriptGeneric * pScriptGen )
    {
        const int type = pScriptGen->GetArgDWord(0);
        const int code = pScriptGen->GetArgDWord(1);

        pScriptGen->SetReturnDWord( NGenFunc::DispatchEvent( type, code ) );
    }

    //
    //  DESC: Spawn Wrapper. Runs the function on the main thread.
    //  PARAM: const std::string & funcName, const std::string & group
    //
    void Spawn( asIScriptGeneric * pScriptGen )
    {
        const std::string *funcName = reinterpret_cast<std::string*>(pScriptGen->GetArgAddress(0));
        const std::string *group = reinterpret_cast<std::string*>(pScriptGen->GetArgAddress(1));

        CScriptMgr::Instance().prepareSpawn( *funcName, *group );
    }

    //
    //  DESC: SpawnByThread Wrapper. Runs the function to its end on a new
    //        thread.
    //  PARAM: const std::string & funcName, const std::string & group
    //
    void SpawnByThread( asIScriptGeneric * pScriptGen )
    {
        const std::string *funcName = reinterpret_cast<std::string*>(pScriptGen->GetArgAddress(0));
        const std::string *group = reinterpret_cast<std::string*>(pScriptGen->GetArgAddress(1));

        CScriptMgr::Instance().spawnByThread( *funcName, *group );
    }

    //
    //  DESC: Calculate the CRC16 of a string (menu action/event convention)
    //
    int CalcCRC16Script( const std::string & str )
    {
        return static_cast<int>(NGenFunc::CalcCRC16( str ));
    }

    //
    //  DESC: Register the global functions. Register the string add-on first.
    //
    void Register()
    {
        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        Throw( pEngine->RegisterGlobalFunction("int RandInt(int, int)", asFUNCTION(RandInt), asCALL_GENERIC) );
        Throw( pEngine->RegisterGlobalFunction("float RandFloat(float, float)", asFUNCTION(RandFloat), asCALL_GENERIC) );
        Throw( pEngine->RegisterGlobalFunction("void Print(string &in)", WRAP_FN(NGenFunc::PostDebugMsg), asCALL_GENERIC) );
        Throw( pEngine->RegisterGlobalFunction("void Suspend()", asFUNCTION(Suspend), asCALL_GENERIC) );
        // NGenFunc::DispatchEvent also takes two data pointers, which scripts can't pass
        Throw( pEngine->RegisterGlobalFunction("int DispatchEvent(int type, int code = 0)", asFUNCTION(DispatchEvent), asCALL_GENERIC) );
        Throw( pEngine->RegisterGlobalFunction("void Spawn(string &in, string &in = '')", asFUNCTION(Spawn), asCALL_GENERIC) );
        Throw( pEngine->RegisterGlobalFunction("void SpawnByThread(string &in, string &in = '')", asFUNCTION(SpawnByThread), asCALL_GENERIC) );
        Throw( pEngine->RegisterGlobalFunction("int GetLoadCount()", WRAP_FN(NGenFunc::GetLoadCount), asCALL_GENERIC) );
        Throw( pEngine->RegisterGlobalFunction("int CalcCRC16(string &in)", WRAP_FN(CalcCRC16Script), asCALL_GENERIC) );
    }
}
