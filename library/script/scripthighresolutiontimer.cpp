
//
//  FILE:  scripthighresolutiontimer.cpp
//  DESC:  CHighResTimer AngelScript registration
//

// Physical component dependency
#include <script/scripthighresolutiontimer.h>

// Game lib dependencies
#include <utilities/highresolutiontimer.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptHighResolutionTimer
{
    //
    //  DESC: Register the class with AngelScript. A game written in script
    //        calls calcElapsedTime() once per frame; a game whose C++
    //        loop calls it must not.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CHighResTimer", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CHighResTimer", "double getElapsedTime()", WRAP_MFN(CHighResTimer, GetElapsedTime), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CHighResTimer", "double getTimeScale()",   WRAP_MFN(CHighResTimer, GetTimeScale),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CHighResTimer", "double getTime()",        WRAP_MFN(CHighResTimer, GetTime),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CHighResTimer", "void calcElapsedTime()",  WRAP_MFN(CHighResTimer, CalcElapsedTime), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CHighResTimer", "void restart()",          WRAP_MFN(CHighResTimer, Restart),        asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CHighResTimer HighResTimer", &CHighResTimer::Instance()) );
    }
}
