
//
//  FILE:  scriptdevice.cpp
//  DESC:  CDevice AngelScript registration
//

// Physical component dependency
#include <script/scriptdevice.h>

// Game lib dependencies
#include <system/device.h>
#include <vulkan/vulkanrender.h>
#include <strategy/strategymanager.h>
#include <gui/menumanager.h>
#include <utilities/settings.h>
#include <utilities/exceptionhandling.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>
#include <scriptarray/scriptarray.h>

namespace NScriptDevice
{
    //
    //  DESC: Get the window sizes the player can pick, smallest first
    //
    void GetScreenResolutions( asIScriptGeneric * pScriptGen )
    {
        const std::vector< CSize<int> > resVec = CDevice::Instance().GetScreenResolutions();

        asITypeInfo * pArrayType = CScriptMgr::Instance().getPtrToTypeInfo( "array<CSize>" );
        CScriptArray * pArray = CScriptArray::Create( pArrayType, (asUINT)resVec.size() );

        for( size_t i = 0; i < resVec.size(); ++i )
        {
            CSize<float> size( resVec[i] );
            pArray->SetValue( (asUINT)i, &size );
        }

        // The return holds its own reference to a handle, so give up the one Create() made
        pScriptGen->SetReturnObject( pArray );
        pArray->Release();
    }

    //
    //  DESC: Throw when a frame call is made during a strategy pass
    //
    void CheckPass()
    {
        if( CStrategyMgr::Instance().isInPass() )
            throw NExcept::CCriticalException( "Device Error!",
                "StrategyMgr update(), transform(), render(), clear(), and Device frame calls can't be called during a strategy pass." );
    }

    //
    //  DESC: Start a frame the script draws itself: the strategies and menus
    //        are rendered by the script before endFrame().
    //
    void BeginFrame( CDevice & )
    {
        CheckPass();
        CVulkanRender::Instance().beginFrame();
    }

    //
    //  DESC: Finish a frame started with beginFrame()
    //
    void EndFrame( CDevice & )
    {
        CheckPass();
        CVulkanRender::Instance().endFrame();
    }

    //
    //  DESC: Render a frame: the active strategies, then the menus, as the
    //        Vulkan engine's Device.render() does. Throws during a
    //        strategy pass.
    //
    void Render( CDevice & )
    {
        CheckPass();

        CVulkanRender::Instance().beginFrame();
        CStrategyMgr::Instance().render();
        CMenuMgr::Instance().render();
        CVulkanRender::Instance().endFrame();
    }

    //
    //  DESC: Set a 2D viewport from a design-space rect (x, y, width,
    //        height, from the top left). The rect is mapped through the
    //        aspect-locked display rect to window pixels, as the JavaScript
    //        engine's radar strip maps its camera pass.
    //
    void SetViewport( asIScriptGeneric * pScriptGen )
    {
        const float x = pScriptGen->GetArgFloat(0);
        const float y = pScriptGen->GetArgFloat(1);
        const float width = pScriptGen->GetArgFloat(2);
        const float height = pScriptGen->GetArgFloat(3);

        const CSize<float> & deviceSize = CSettings::Instance().getDeviceSize();
        const CSize<float> & halfDisplay = CVulkanRender::Instance().getHalfDisplay();
        const CSize<float> & displayOffset = CVulkanRender::Instance().getDisplayOffset();

        const float scaleX = (halfDisplay.w * 2.f) / deviceSize.w;
        const float scaleY = (halfDisplay.h * 2.f) / deviceSize.h;

        CRect<float> rect(
            displayOffset.w + x * scaleX,
            displayOffset.h + y * scaleY,
            displayOffset.w + (x + width) * scaleX,
            displayOffset.h + (y + height) * scaleY );

        CVulkanRender::Instance().setViewport( rect );
    }

    //
    //  DESC: Restore the full 2D display viewport
    //
    void ClearViewport( CDevice & )
    {
        CVulkanRender::Instance().clearViewport();
    }

    //
    //  DESC: Register the class with AngelScript. Register CSize first.
    //        The game creates the device, so the Vulkan engine's create
    //        isn't registered; its other missing methods are Vulkan only.
    //        The window answers size changes with EVENT_WINDOW_RESIZE.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CDevice", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CDevice", "void showWindow(bool visible = true)", WRAP_MFN(CDevice, ShowWindow),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CDevice", "void setFullScreen(bool)",             WRAP_MFN(CDevice, SetFullScreen), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CDevice", "void changeResolution(const CSize &in, bool)", WRAP_MFN(CDevice, ChangeResolution), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CDevice", "void render()",                         WRAP_OBJ_LAST(Render),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CDevice", "void beginFrame()",                     WRAP_OBJ_LAST(BeginFrame),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CDevice", "void endFrame()",                       WRAP_OBJ_LAST(EndFrame),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CDevice", "void setViewport(float, float, float, float)", asFUNCTION(SetViewport),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CDevice", "void clearViewport()",                  WRAP_OBJ_LAST(ClearViewport),     asCALL_GENERIC) );

        Throw( pEngine->RegisterGlobalFunction("array<CSize> @ GetScreenResolutions()", asFUNCTION(GetScreenResolutions), asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CDevice Device", &CDevice::Instance()) );
    }
}
