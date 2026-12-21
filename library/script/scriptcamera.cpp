
//
//  FILE:  scriptcamera.cpp
//  DESC:  CCamera and CCameraMgr AngelScript registration
//

// Physical component dependency
#include <script/scriptcamera.h>

// Game lib dependencies
#include <common/camera.h>
#include <managers/cameramanager.h>
#include <strategy/strategy.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptobject.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptCamera
{
    using NScriptObject::CObjectRef;

    //
    //  DESC: Strategy rendering with an explicit camera. Registered here
    //        because CStrategy is registered before CCamera exists.
    //
    void StrategyRenderCamera( const CCamera & camera, CObjectRef & strategy )
    {
        NScriptObject::Get<CStrategy>( strategy ).render( camera );
    }

    CCamera & StrategyGetCamera( CObjectRef & strategy )
    {
        return NScriptObject::Get<CStrategy>( strategy ).getCamera();
    }

    //
    //  DESC: Register the classes with AngelScript
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // The camera, with the CObject visibility and transform calls
        Throw( pEngine->RegisterObjectType( "CCamera", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        NScriptObject::Register( pEngine, "CCamera", false );

        Throw( pEngine->RegisterObjectMethod("CCamera", "CPoint toOrthoCoord(const CPoint &in) const",  WRAP_MFN(CCamera, toOrthoCoord),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCamera", "CPoint toScreenCoord(const CPoint &in) const", WRAP_MFN(CCamera, toScreenCoord), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCamera", "bool inView(const CPoint &in, float radius) const", WRAP_MFN(CCamera, inView),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCamera", "bool inViewX(const CPoint &in, float radius) const", WRAP_MFN(CCamera, inViewX),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCamera", "bool inViewY(const CPoint &in, float radius) const", WRAP_MFN(CCamera, inViewY),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCamera", "bool inViewWrapped(const CPoint &in, float radius, float wrapSpan) const", WRAP_MFN(CCamera, inViewWrapped), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCamera", "CSize getProjSize() const",                    WRAP_MFN(CCamera, getProjSize),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCamera", "void reset()",                                 WRAP_MFN(CCamera, reset),         asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CStrategy", "void render(const CCamera &in)",             WRAP_OBJ_LAST(StrategyRenderCamera), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "CCamera & getCamera()",                      WRAP_OBJ_LAST(StrategyGetCamera),    asCALL_GENERIC) );

        // The camera manager as the CameraMgr global
        Throw( pEngine->RegisterObjectType( "CCameraMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CCameraMgr", "CCamera & getDefault()",                     WRAP_MFN(CCameraMgr, getDefault),              asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCameraMgr", "CCamera & get(const string &in)",            WRAP_MFN(CCameraMgr, get),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCameraMgr", "void addToTransList(const string &in)",      WRAP_MFN(CCameraMgr, addToTransList),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCameraMgr", "void removeFromTransList(const string &in)", WRAP_MFN(CCameraMgr, removeFromTransList),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCameraMgr", "void clearTransList()",                      WRAP_MFN(CCameraMgr, clearTransList),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCameraMgr", "void transform()",                           WRAP_MFN(CCameraMgr, transform),               asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCameraMgr", "void rebuildProjectionMatrix()",             WRAP_MFN(CCameraMgr, rebuildProjectionMatrix), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CCameraMgr", "void reset()",                               WRAP_MFN(CCameraMgr, reset),                   asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CCameraMgr CameraMgr", &CCameraMgr::Instance()) );
    }
}
