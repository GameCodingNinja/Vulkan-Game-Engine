
//
//  FILE:  scriptcollision.cpp
//  DESC:  Sprite collision AngelScript registration. The collision calls
//         are CSprite methods that forward to the sprite's collision
//         component; every one but hasCollision() throws on a sprite with
//         no collision data. SetCollisionSignal() points the collision
//         signal slot at a script function.
//

// Physical component dependency
#include <script/scriptcollision.h>

// Game lib dependencies
#include <collision/collisioncomponent2d.h>
#include <sprite/sprite.h>
#include <strategy/strategy.h>
#include <objectdata/iobjectdata.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptparam.h>
#include <script/scriptobject.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptCollision
{
    //
    //  DESC: The collision signal slot's call to a script function. It holds
    //        a reference to the function, so clearing or replacing the slot
    //        releases it.
    //
    class CScriptSignal
    {
    public:

        CScriptSignal( asIScriptFunction * pFunc ) : m_pFunc( pFunc )        { m_pFunc->AddRef(); }
        CScriptSignal( const CScriptSignal & obj ) : m_pFunc( obj.m_pFunc )  { m_pFunc->AddRef(); }
        ~CScriptSignal()                                                     { m_pFunc->Release(); }
        CScriptSignal & operator=( const CScriptSignal & ) = delete;

        void operator()( CSprite & checker, CSprite & hit ) const
        {
            const CScriptParam params[] = { CScriptParam( checker.getScriptRef() ), CScriptParam( hit.getScriptRef() ) };
            CScriptMgr::Instance().call( m_pFunc, params );
        }

    private:

        asIScriptFunction * m_pFunc;
    };

    //
    //  DESC: Get the sprite's collision component. Throws when it has none.
    //
    CCollisionComponent2D & GetComponent( CSprite & sprite )
    {
        CCollisionComponent2D * pComponent = sprite.getCollisionComponent();

        if( pComponent == nullptr )
        {
            throw NExcept::CCriticalException( "Collision Error!",
                NGenFunc::FormatString( "Sprite (%s, %s) has no collision data.\n\n%s\nLine: %d",
                    sprite.GetObjectData().GetGroup(), sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
        }

        return *pComponent;
    }

    //
    //  DESC: Wrappers
    //
    using NScriptObject::CObjectRef;
    using NScriptObject::Get;

    CObjectRef * CheckForCollision( CObjectRef & strategy, bool checkChildren, CObjectRef & sprite )
    { return NScriptObject::ToRef( GetComponent( Get<CSprite>( sprite ) ).checkForCollision( Get<CStrategy>( strategy ), checkChildren ) ); }

    void OffsetCollision( float x, float y, CObjectRef & sprite )      { GetComponent( Get<CSprite>( sprite ) ).offsetTransform( x, y ); }
    void SetCollisionEnable( bool enable, CObjectRef & sprite )       { GetComponent( Get<CSprite>( sprite ) ).setEnable( enable ); }
    bool IsCollisionEnabled( CObjectRef & sprite )                    { return GetComponent( Get<CSprite>( sprite ) ).isEnabled(); }
    bool HasCollision( CObjectRef & sprite )                          { return Get<CSprite>( sprite ).getCollisionComponent() != nullptr; }
    void SetFilterMaskBits( uint bits, CObjectRef & sprite )          { GetComponent( Get<CSprite>( sprite ) ).setFilterMaskBits( bits ); }
    uint GetFilterMaskBits( CObjectRef & sprite )                     { return GetComponent( Get<CSprite>( sprite ) ).getFilterMaskBits(); }
    uint GetPolygonCount( CObjectRef & sprite )                       { return (uint)GetComponent( Get<CSprite>( sprite ) ).getPolygonCount(); }
    uint GetPolygonPointCount( uint polygon, CObjectRef & sprite )    { return (uint)GetComponent( Get<CSprite>( sprite ) ).getPolygonPointCount( polygon ); }
    CPoint<float> GetPolygonPoint( uint polygon, uint point, CObjectRef & sprite ) { return GetComponent( Get<CSprite>( sprite ) ).getPolygonPoint( polygon, point ); }

    //
    //  DESC: sweepForCollision takes five arguments, more than the
    //        autowrapper handles
    //
    void SweepForCollision( asIScriptGeneric * pScriptGen )
    {
        CStrategy & strategy = Get<CStrategy>( *static_cast<CObjectRef *>(pScriptGen->GetArgAddress(0)) );
        const float moveX = pScriptGen->GetArgFloat(1);
        const float moveY = pScriptGen->GetArgFloat(2);
        const float maxStep = pScriptGen->GetArgFloat(3);
        const bool checkChildren = pScriptGen->GetArgByte(4) != 0;
        CSprite & sprite = Get<CSprite>( *static_cast<CObjectRef *>(pScriptGen->GetObject()) );

        // The returned handle carries the reference ToRef() adds
        pScriptGen->SetReturnAddress( NScriptObject::ToRef( GetComponent( sprite ).sweepForCollision( strategy, moveX, moveY, maxStep, checkChildren ) ) );
    }

    //
    //  DESC: Point the collision signal at a script function, or clear it with null
    //  NOTE: The argument isn't an auto handle, so this call owns its
    //        reference and releases it; the slot holds its own
    //
    void SetCollisionSignal( asIScriptGeneric * pScriptGen )
    {
        asIScriptFunction * pFunc = static_cast<asIScriptFunction *>(pScriptGen->GetArgObject(0));

        if( pFunc != nullptr )
        {
            CCollisionComponent2D::setSignal( CScriptSignal( pFunc ) );
            pFunc->Release();
        }
        else
        {
            CCollisionComponent2D::clearSignal();
        }
    }

    //
    //  DESC: Register the collision calls on CSprite and the collision
    //        signal. Register CSprite and CStrategy first.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        Throw( pEngine->RegisterObjectMethod("CSprite", "CSprite @ checkForCollision(CStrategy &, bool checkChildren = false)", WRAP_OBJ_LAST(CheckForCollision), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "CSprite @ sweepForCollision(CStrategy &, float moveX, float moveY, float maxStep, bool checkChildren = false)", asFUNCTION(SweepForCollision), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void offsetCollision(float x, float y = 0)", WRAP_OBJ_LAST(OffsetCollision),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setCollisionEnable(bool)",              WRAP_OBJ_LAST(SetCollisionEnable), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "bool isCollisionEnabled()",                  WRAP_OBJ_LAST(IsCollisionEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "bool hasCollision()",                        WRAP_OBJ_LAST(HasCollision),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setCollisionFilterMaskBits(uint)",      WRAP_OBJ_LAST(SetFilterMaskBits),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "uint getCollisionFilterMaskBits() const",    WRAP_OBJ_LAST(GetFilterMaskBits),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "uint getCollisionPolygonCount() const",      WRAP_OBJ_LAST(GetPolygonCount),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "uint getCollisionPolygonPointCount(uint) const", WRAP_OBJ_LAST(GetPolygonPointCount), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "CPoint getCollisionPolygonPoint(uint, uint) const", WRAP_OBJ_LAST(GetPolygonPoint),  asCALL_GENERIC) );

        // The collision signal: the sprite that checked, then the sprite it hit
        Throw( pEngine->RegisterFuncdef( "void CollisionSignal(CSprite &, CSprite &)" ) );
        Throw( pEngine->RegisterGlobalFunction( "void SetCollisionSignal(CollisionSignal @)", asFUNCTION(SetCollisionSignal), asCALL_GENERIC ) );
    }
}
