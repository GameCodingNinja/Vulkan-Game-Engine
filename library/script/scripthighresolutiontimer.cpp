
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
    //  DESC: Register the class with AngelScript. calcElapsedTime isn't
    //        registered: CGame calls it once per frame, and a script call
    //        would corrupt the frame time. CHighResTimer has no
    //        timerStart or timerStop.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CHighResTimer", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CHighResTimer", "double getElapsedTime()", WRAP_MFN(CHighResTimer, GetElapsedTime), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CHighResTimer", "double getTime()",        WRAP_MFN(CHighResTimer, GetTime),        asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CHighResTimer HighResTimer", &CHighResTimer::Instance()) );
    }
}
