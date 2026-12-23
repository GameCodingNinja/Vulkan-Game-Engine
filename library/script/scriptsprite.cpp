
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
#include <strategy/strategy.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptobject.h>
#include <script/scriptparam.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptSprite
{
    using NScriptObject::CObjectRef;

    //
    //  DESC: Get the object a script method was called on
    //  PARAM: asIScriptGeneric * pScriptGen - the generic call
    //
    CObject & GetScriptObject( asIScriptGeneric * pScriptGen )
    {
        return NScriptObject::Get<CObject>( *static_cast<CObjectRef *>(pScriptGen->GetObject()) );
    }

    //
    //  DESC: Get the script key argument (index 0)
    //  PARAM: asIScriptGeneric * pScriptGen - the generic call
    //
    const std::string & GetScriptKey( asIScriptGeneric * pScriptGen )
    {
        return *static_cast<const std::string *>(pScriptGen->GetArgAddress(0));
    }

    //
    //  DESC: Get a sprite argument's script handle for a script parameter
    //  PARAM: asIScriptGeneric * pScriptGen - the generic call
    //         int index - argument index
    //
    CScriptRef<CObject> * GetSpriteArg( asIScriptGeneric * pScriptGen, int index )
    {
        return NScriptObject::Get<CSprite>( *static_cast<CObjectRef *>(pScriptGen->GetArgAddress(index)) ).getScriptRef();
    }

    //
    //  DESC: Get a strategy argument's script handle for a script parameter
    //  PARAM: asIScriptGeneric * pScriptGen - the generic call
    //         int index - argument index
    //
    CScriptRef<CObject> * GetStrategyArg( asIScriptGeneric * pScriptGen, int index )
    {
        return NScriptObject::Get<CStrategy>( *static_cast<CObjectRef *>(pScriptGen->GetArgAddress(index)) ).getScriptRef();
    }

    //
    //  DESC: Prepare a script with extra parameters
    //
    void PrepareWithParams( asIScriptGeneric * pScriptGen, CScriptParam * pParams, size_t count )
    {
        const bool result = GetScriptObject(pScriptGen).prepare(
            GetScriptKey(pScriptGen), std::span<const CScriptParam>( pParams, count ) );
        pScriptGen->SetReturnByte( result ? 1 : 0 );
    }

    void Prepare( asIScriptGeneric * pScriptGen )
    {
        const bool result = GetScriptObject(pScriptGen).prepare( GetScriptKey(pScriptGen) );
        pScriptGen->SetReturnByte( result ? 1 : 0 );
    }

    void PrepareSprite( asIScriptGeneric * pScriptGen )
    {
        CScriptParam param( GetSpriteArg(pScriptGen, 1) );
        PrepareWithParams( pScriptGen, &param, 1 );
    }

    void PrepareTwoSprites( asIScriptGeneric * pScriptGen )
    {
        CScriptParam paramAry[] = {
            CScriptParam( GetSpriteArg(pScriptGen, 1) ),
            CScriptParam( GetSpriteArg(pScriptGen, 2) ) };
        PrepareWithParams( pScriptGen, paramAry, 2 );
    }

    void PrepareTwoSpritesTwoFloats( asIScriptGeneric * pScriptGen )
    {
        CScriptParam paramAry[] = {
            CScriptParam( GetSpriteArg(pScriptGen, 1) ),
            CScriptParam( GetSpriteArg(pScriptGen, 2) ),
            CScriptParam( pScriptGen->GetArgFloat(3) ),
            CScriptParam( pScriptGen->GetArgFloat(4) ) };
        PrepareWithParams( pScriptGen, paramAry, 4 );
    }

    void PrepareTwoSpritesStrategyBool( asIScriptGeneric * pScriptGen )
    {
        CScriptParam paramAry[] = {
            CScriptParam( GetSpriteArg(pScriptGen, 1) ),
            CScriptParam( GetSpriteArg(pScriptGen, 2) ),
            CScriptParam( GetStrategyArg(pScriptGen, 3) ),
            CScriptParam( pScriptGen->GetArgByte(4) != 0 ) };
        PrepareWithParams( pScriptGen, paramAry, 4 );
    }

    void PrepareFloat( asIScriptGeneric * pScriptGen )
    {
        CScriptParam param( pScriptGen->GetArgFloat(1) );
        PrepareWithParams( pScriptGen, &param, 1 );
    }

    void PrepareSpriteFloat( asIScriptGeneric * pScriptGen )
    {
        CScriptParam paramAry[] = {
            CScriptParam( GetSpriteArg(pScriptGen, 1) ),
            CScriptParam( pScriptGen->GetArgFloat(2) ) };
        PrepareWithParams( pScriptGen, paramAry, 2 );
    }

    void PrepareSpriteTwoFloats( asIScriptGeneric * pScriptGen )
    {
        CScriptParam paramAry[] = {
            CScriptParam( GetSpriteArg(pScriptGen, 1) ),
            CScriptParam( pScriptGen->GetArgFloat(2) ),
            CScriptParam( pScriptGen->GetArgFloat(3) ) };
        PrepareWithParams( pScriptGen, paramAry, 3 );
    }

    void StopAndRecycle( asIScriptGeneric * pScriptGen )
    {
        const bool result = GetScriptObject(pScriptGen).stopAndRecycle( GetScriptKey(pScriptGen) );
        pScriptGen->SetReturnByte( result ? 1 : 0 );
    }

    void StopAndRestart( asIScriptGeneric * pScriptGen )
    {
        const bool result = GetScriptObject(pScriptGen).stopAndRestart( GetScriptKey(pScriptGen) );
        pScriptGen->SetReturnByte( result ? 1 : 0 );
    }

    void ResetAndRecycle( asIScriptGeneric * pScriptGen )
    {
        GetScriptObject(pScriptGen).resetAndRecycle();
    }

    //
    //  DESC: Register the dynamic script calls on CObject and CSprite
    //  PARAM: asIScriptEngine * pEngine - the script engine
    //         const char * pType - the registered script type
    //
    void RegisterScriptCalls( asIScriptEngine * pEngine, const char * pType )
    {
        using NScriptGlobals::Throw;

        Throw( pEngine->RegisterObjectMethod(pType, "bool prepare(const string &in)", asFUNCTION(Prepare), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool prepare(const string &in, CSprite &)", asFUNCTION(PrepareSprite), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool prepare(const string &in, CSprite &, CSprite &)", asFUNCTION(PrepareTwoSprites), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool prepare(const string &in, CSprite &, CSprite &, float, float)", asFUNCTION(PrepareTwoSpritesTwoFloats), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool prepare(const string &in, float)", asFUNCTION(PrepareFloat), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool prepare(const string &in, CSprite &, float)", asFUNCTION(PrepareSpriteFloat), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool prepare(const string &in, CSprite &, float, float)", asFUNCTION(PrepareSpriteTwoFloats), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool stopAndRecycle(const string &in)", asFUNCTION(StopAndRecycle), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool stopAndRestart(const string &in)", asFUNCTION(StopAndRestart), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void resetAndRecycle()", asFUNCTION(ResetAndRecycle), asCALL_GENERIC) );
    }

    //
    //  DESC: Register the prepare overload that takes a strategy and a bool.
    //        Called once CStrategy is registered.
    //  PARAM: const char * pType - the registered script type
    //
    void RegisterStrategyPrepare( const char * pType )
    {
        using NScriptGlobals::Throw;

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        Throw( pEngine->RegisterObjectMethod(pType, "bool prepare(const string &in, CSprite &, CSprite &, CStrategy &, bool = true)", asFUNCTION(PrepareTwoSpritesStrategyBool), asCALL_GENERIC) );
    }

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

        // Dynamic scripts and size
        RegisterScriptCalls( pEngine, "CObject" );
        RegisterScriptCalls( pEngine, "CSprite" );
        Throw( pEngine->RegisterObjectMethod("CSprite", "CSize getSize() const",                            WRAP_REF(CSprite, &CSprite::getSize),          asCALL_GENERIC) );

        // Frames
        Throw( pEngine->RegisterObjectMethod("CSprite", "uint getFrameCount() const",                       WRAP_REF(CSprite, &CSprite::getFrameCount),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setFrame(uint)",                              WRAP_REF(CSprite, &CSprite::setFrame),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "uint getCurrentFrame() const",                     WRAP_REF(CSprite, &CSprite::getCurrentFrame),  asCALL_GENERIC) );

        // Font sprites
        Throw( pEngine->RegisterObjectMethod("CSprite", "void createFontString(const string &in)",          WRAP_REF(CSprite, &CSprite::createFontString), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "const string & getFontString() const",             WRAP_REF(CSprite, &CSprite::getFontString),    asCALL_GENERIC) );
    }
}
