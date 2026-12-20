
//
//  FILE:  scriptphysics.cpp
//  DESC:  Physics AngelScript registration, with the Vulkan engine's names.
//         The sprite calls forward to the sprite's physics component; every
//         one but hasPhysics() throws on a sprite with no body.
//

// Physical component dependency
#include <script/scriptphysics.h>

// Game lib dependencies
#include <physics/physicscomponent2d.h>
#include <physics/physicsworld2d.h>
#include <physics/physicsworldmanager2d.h>
#include <sprite/sprite.h>
#include <objectdata/iobjectdata.h>
#include <common/point.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptobject.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptPhysics
{
    using NScriptObject::CObjectRef;
    using NScriptObject::Get;

    //
    //  DESC: Get the sprite's physics component. Throws when it has none.
    //
    CPhysicsComponent2D & GetComponent( CSprite & sprite )
    {
        CPhysicsComponent2D * pComponent = sprite.getPhysicsComponent();
        if( pComponent == nullptr )
        {
            throw NExcept::CCriticalException( "Physics Error!",
                NGenFunc::FormatString( "Sprite (%s, %s) has no physics body.\n\n%s\nLine: %d",
                    sprite.GetObjectData().GetGroup(), sprite.GetObjectData().GetName(), __FUNCTION__, __LINE__ ) );
        }

        return *pComponent;
    }

    CPhysicsComponent2D & GetComponent( CObjectRef & sprite )
    {
        return GetComponent( Get<CSprite>( sprite ) );
    }

    //
    //  DESC: Sprite wrappers
    //
    void SetLinearVelocity( float x, float y, CObjectRef & sprite )                  { GetComponent( sprite ).setLinearVelocity( x, y ); }
    void SetAngularVelocity( float value, CObjectRef & sprite )                      { GetComponent( sprite ).setAngularVelocity( value ); }
    float GetAngularVelocity( CObjectRef & sprite )                                  { return GetComponent( sprite ).getAngularVelocity(); }
    void ApplyLinearImpulse( float x, float y, bool wake, CObjectRef & sprite )      { GetComponent( sprite ).applyLinearImpulse( x, y, wake ); }
    void ApplyForce( float x, float y, bool wake, CObjectRef & sprite )              { GetComponent( sprite ).applyForce( x, y, wake ); }
    void ApplyAngularImpulse( float value, bool wake, CObjectRef & sprite )          { GetComponent( sprite ).applyAngularImpulse( value, wake ); }
    void ApplyTorque( float value, bool wake, CObjectRef & sprite )                  { GetComponent( sprite ).applyTorque( value, wake ); }
    void SetAwake( bool awake, CObjectRef & sprite )                                 { GetComponent( sprite ).setAwake( awake ); }
    bool IsAwake( CObjectRef & sprite )                                              { return GetComponent( sprite ).isAwake(); }
    bool IsEnabled( CObjectRef & sprite )                                            { return GetComponent( sprite ).isEnabled(); }
    bool HasPhysics( CObjectRef & sprite )                                           { return Get<CSprite>( sprite ).getPhysicsComponent() != nullptr; }

    CPoint<float> GetLinearVelocity( CObjectRef & sprite )
    {
        const b2Vec2 velocity = GetComponent( sprite ).getLinearVelocity();
        return CPoint<float>( velocity.x, velocity.y );
    }

    //
    //  DESC: setPhysicsTransform takes four arguments plus the sprite, more
    //        than the autowrapper handles
    //
    void SetTransform( asIScriptGeneric * pScriptGen )
    {
        CPhysicsComponent2D & component = GetComponent( *static_cast<CObjectRef *>(pScriptGen->GetObject()) );
        component.setTransform( pScriptGen->GetArgFloat(0), pScriptGen->GetArgFloat(1), pScriptGen->GetArgFloat(2), pScriptGen->GetArgByte(3) != 0 );
    }

    //
    //  DESC: World manager wrappers
    //
    void LoadListTableFromXML( const std::string & filePath, CPhysicsWorldMgr2D & rMgr )    { rMgr.LoadListTableFromXML( filePath ); }
    void LoadListTableFromJSON( const std::string & filePath, CPhysicsWorldMgr2D & rMgr )    { rMgr.LoadListTableFromJSON( filePath ); }

    //
    //  DESC: Register the physics calls
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // A world's contact listener: the two sprites whose shapes began or
        // ended touching, a sensor's sprite first
        Throw( pEngine->RegisterFuncdef( "void ContactListener(CSprite &, CSprite &)" ) );

        Throw( pEngine->RegisterObjectMethod("CSprite", "void setPhysicsTransform(float x, float y, float angle = 0, bool resetVelocity = true)", asFUNCTION(SetTransform), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setLinearVelocity(float x, float y)",                     WRAP_OBJ_LAST(SetLinearVelocity),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "CPoint getLinearVelocity()",                                   WRAP_OBJ_LAST(GetLinearVelocity),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setAngularVelocity(float)",                               WRAP_OBJ_LAST(SetAngularVelocity),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "float getAngularVelocity()",                                   WRAP_OBJ_LAST(GetAngularVelocity),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void applyLinearImpulse(float x, float y, bool wake = false)",  WRAP_OBJ_LAST(ApplyLinearImpulse),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void applyForce(float x, float y, bool wake = false)",          WRAP_OBJ_LAST(ApplyForce),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void applyAngularImpulse(float, bool wake = false)",           WRAP_OBJ_LAST(ApplyAngularImpulse), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void applyTorque(float, bool wake = false)",                   WRAP_OBJ_LAST(ApplyTorque),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "void setPhysicsAwake(bool)",                                   WRAP_OBJ_LAST(SetAwake),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "bool isPhysicsAwake()",                                        WRAP_OBJ_LAST(IsAwake),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "bool isPhysicsEnabled()",                                      WRAP_OBJ_LAST(IsEnabled),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSprite", "bool hasPhysics()",                                            WRAP_OBJ_LAST(HasPhysics),          asCALL_GENERIC) );

        // A world. A handle to one is only good until its group is destroyed.
        Throw( pEngine->RegisterObjectType("CPhysicsWorld2D", 0, asOBJ_REF|asOBJ_NOCOUNT) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorld2D", "void fixedTimeStep()",    WRAP_MFN(CPhysicsWorld2D, fixedTimeStep),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorld2D", "void variableTimeStep()", WRAP_MFN(CPhysicsWorld2D, variableTimeStep), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorld2D", "void setActive(bool)",    WRAP_MFN(CPhysicsWorld2D, setActive),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorld2D", "bool isActive()",         WRAP_MFN(CPhysicsWorld2D, isActive),         asCALL_GENERIC) );

        // The world manager
        Throw( pEngine->RegisterObjectType("CPhysicsWorldManager2D", 0, asOBJ_REF|asOBJ_NOCOUNT) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorldManager2D", "void loadListTableFromXML(const string &in)",  WRAP_OBJ_LAST(LoadListTableFromXML),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorldManager2D", "void loadListTableFromJSON(const string &in)", WRAP_OBJ_LAST(LoadListTableFromJSON), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorldManager2D", "void createWorld(const string &in)",           WRAP_MFN(CPhysicsWorldMgr2D, LoadGroup),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorldManager2D", "void destroyWorld(const string &in)",          WRAP_MFN(CPhysicsWorldMgr2D, FreeGroup),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorldManager2D", "CPhysicsWorld2D & getWorld(const string &in)", WRAP_MFN(CPhysicsWorldMgr2D, getWorld),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPhysicsWorldManager2D", "void clear()",                                 WRAP_MFN(CPhysicsWorldMgr2D, clear),        asCALL_GENERIC) );
        Throw( pEngine->RegisterGlobalProperty("CPhysicsWorldManager2D PhysicsWorldManager2D", &CPhysicsWorldMgr2D::Instance()) );
    }
}
