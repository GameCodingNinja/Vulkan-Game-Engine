
//
//  FILE:  scriptsprite.cpp
//  DESC:  CSprite AngelScript registration, and the CObject
//         type that object node scripts receive. Colors and alpha
//         are 0.0-1.0; an alpha over 1.5 is read as 0-255.
//  NOTE:  Font calls on a sprite that isn't a font throw, which
//         becomes a script exception through the script manager.
//

// Physical component dependency
#include <script/scriptsprite.h>

// Game lib dependencies
#include <sprite/sprite.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptobject.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptSprite
{
    //
    //  DESC: Register the class with AngelScript. Register CColor and CPoint first.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // The object an object node's script receives: visibility and transforms
        // Both are counted: their handles are the object's proxy
        NScriptObject::RegisterCountedType( pEngine, "CObject" );
        NScriptObject::Register( pEngine, "CObject", true );

        // Register type
        NScriptObject::RegisterCountedType( pEngine, "CSprite" );

        // Color and alpha
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setColor(const CColor &in)",                  WRAP_REF(CSprite, static_cast<void (CSprite::*)(const CColor<float> &)>(&CSprite::setColor)),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setColor(float, float, float, float)",        WRAP_REF(CSprite, static_cast<void (CSprite::*)(float, float, float, float)>(&CSprite::setColor)),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "const CColor & getColor() const",                  WRAP_REF(CSprite, &CSprite::getColor),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setDefaultColor()",                           WRAP_REF(CSprite, &CSprite::setDefaultColor),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "const CColor & getDefaultColor() const",           WRAP_REF(CSprite, &CSprite::getDefaultColor),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setAlpha(float, bool allowToExceed = false)", WRAP_REF(CSprite, &CSprite::setAlpha),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "float getAlpha() const",                           WRAP_REF(CSprite, &CSprite::getAlpha),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setDefaultAlpha()",                           WRAP_REF(CSprite, &CSprite::setDefaultAlpha),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "float getDefaultAlpha() const",                    WRAP_REF(CSprite, &CSprite::getDefaultAlpha),  asCALL_GENERIC) );

        // Visibility and transforms
        NScriptObject::Register( pEngine, "CSprite", true );

        // Frames
        Throw( pEngine->RegisterObjectMethod("CSprite", "uint getFrameCount() const",                       WRAP_REF(CSprite, &CSprite::getFrameCount),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setFrame(uint)",                              WRAP_REF(CSprite, &CSprite::setFrame),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "uint getCurrentFrame() const",                     WRAP_REF(CSprite, &CSprite::getCurrentFrame),  asCALL_GENERIC) );

        // Font sprites
        Throw( pEngine->RegisterObjectMethod("CSprite", "void createFontString(const string &in)",          WRAP_REF(CSprite, &CSprite::createFontString), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "const string & getFontString() const",             WRAP_REF(CSprite, &CSprite::getFontString),    asCALL_GENERIC) );
    }
}
