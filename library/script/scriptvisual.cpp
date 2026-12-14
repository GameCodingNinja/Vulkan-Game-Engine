
//
//  FILE:  scriptvisual.cpp
//  DESC:  CVisual AngelScript registration. A CVisual sets the color the
//         renderer multiplies the finished frame by, for screen fades.
//

// Physical component dependency
#include <script/scriptvisual.h>

// Game lib dependencies
#include <common/color.h>
#include <softwareRender/softwareRender.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptVisual
{
    // The script's CVisual holds nothing; its calls go to the renderer,
    // which owns the one additive color, as Vulkan's device does
    struct CVisual {};

    //
    //  DESC: Set the additive color
    //
    void SetAdditiveColor1( const CColor<float> & color, CVisual & )
    {
        CSoftwareRender::Instance().setAdditiveColor( color );
    }

    void SetAdditiveColor2( float r, float g, float b, float a, CVisual & )
    {
        CSoftwareRender::Instance().setAdditiveColor( CColor<float>( r, g, b, a ) );
    }

    //
    //  DESC: Get the additive color
    //
    const CColor<float> & GetAdditiveColor( CVisual & )
    {
        return CSoftwareRender::Instance().getAdditiveColor();
    }

    //
    //  DESC: Register the class with AngelScript. Register CColor first.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        Throw( pEngine->RegisterObjectType("CVisual", sizeof(CVisual), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<CVisual>() ) );

        Throw( pEngine->RegisterObjectMethod("CVisual", "void setAdditiveColor(const CColor &in)",           WRAP_OBJ_LAST(SetAdditiveColor1), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CVisual", "void setAdditiveColor(float, float, float, float)", WRAP_OBJ_LAST(SetAdditiveColor2), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CVisual", "const CColor & getAdditiveColor() const",           WRAP_OBJ_LAST(GetAdditiveColor),  asCALL_GENERIC) );
    }
}
