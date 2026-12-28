//
//  FILE:  scripttimer.cpp
//  DESC:  CTimer AngelScript registration
//

// Physical component dependency
#include <script/scripttimer.h>

// Game lib dependencies
#include <utilities/timer.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

// Standard lib dependencies
#include <new>

namespace NScriptTimer
{
    //
    //  DESC: Constructor
    //
    void Constructor(void * thisPointer)
    {
        new(thisPointer) CTimer();
    }

    void ConstructorFromParam(double interval, bool startExpired, void * pThisPointer)
    {
        new(pThisPointer) CTimer(interval, startExpired);
    }

    //
    //  DESC: Destructor
    //
    void Destructor(void * pThisPointer)
    {
        ((CTimer*)pThisPointer)->~CTimer();
    }

    //
    //  DESC: Register the class with AngelScript. Scripts own their timers
    //        and can't copy them, like C++. The API matches the JavaScript
    //        engine's Timer.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CTimer", sizeof(CTimer), asOBJ_VALUE | asGetTypeTraits<CTimer>() ) );

        // Register the object constructor
        Throw( pEngine->RegisterObjectBehaviour("CTimer", asBEHAVE_CONSTRUCT, "void f()",                       WRAP_OBJ_LAST(Constructor),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectBehaviour("CTimer", asBEHAVE_CONSTRUCT, "void f(double, bool s = false)", WRAP_OBJ_LAST(ConstructorFromParam), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectBehaviour("CTimer", asBEHAVE_DESTRUCT,  "void f()",                       WRAP_OBJ_LAST(Destructor),           asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CTimer", "void setExpired()",                        WRAP_MFN(CTimer, SetExpired),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "bool expired(bool resetOnExpire = false, bool disableOnExpire = false)", WRAP_MFN(CTimer, Expired), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "void reset(double interval = -1)",         WRAP_MFN(CTimer, Reset),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "void set(double interval)",                WRAP_MFN(CTimer, Set),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "void disable(bool disabled = true)",       WRAP_MFN(CTimer, Disable),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "void pause()",                             WRAP_MFN(CTimer, Pause),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "void resume()",                            WRAP_MFN(CTimer, Resume),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "double getElapsedTime()",                  WRAP_MFN(CTimer, GetElapsedTime),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "void setDisableValue(bool value)",         WRAP_MFN(CTimer, SetDisableValue), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "double getInterval() const",               WRAP_MFN(CTimer, GetInterval),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "void setInterval(double interval)",        WRAP_MFN(CTimer, SetInterval),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "bool isDisabled() const",                  WRAP_MFN(CTimer, IsDisabled),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CTimer", "bool isPaused() const",                    WRAP_MFN(CTimer, IsPaused),        asCALL_GENERIC) );
    }
}
