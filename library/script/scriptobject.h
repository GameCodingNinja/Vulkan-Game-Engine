
//
//  FILE:  scriptobject.h
//  DESC:  Registers the CObject visible, position, rotation, and scale
//         methods on a script type, with the Vulkan engine's names.
//         Also holds the counted handle helpers for CObject types:
//         their script handles are the object's CScriptRef proxy, so a
//         handle kept after the object is freed throws when used.
//

#ifndef __script_object_h__
#define __script_object_h__

// Game lib dependencies
#include <common/object.h>
#include <script/scriptglobals.h>
#include <script/scriptref.h>
#include <utilities/exceptionhandling.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptObject
{
    // Scripts hold a counted object's proxy, never the object
    using CObjectRef = CScriptRef<CObject>;

    //
    //  DESC: Get a handle's object. Throws once the object is freed.
    //  PARAM: CObjectRef & ref - the handle's proxy
    //  RET: T & - the object as its script type's class
    //
    template<class T>
    T & Get( CObjectRef & ref )
    {
        if( ref.get() == nullptr )
            throw NExcept::CCriticalException( "Script Object Error!",
                "Script handle (CSprite, CObject, CStrategy, or uiControl) used after its object was destroyed." );

        return *static_cast<T *>(ref.get());
    }

    //
    //  DESC: Make a handle to return to a script. The script owns the reference.
    //  PARAM: CObject * pObject - the object, or null
    //  RET: CObjectRef * - its proxy, or null
    //
    inline CObjectRef * ToRef( CObject * pObject )
    {
        CObjectRef * pRef = nullptr;

        if( pObject != nullptr )
        {
            pRef = pObject->getScriptRef();
            pRef->addRef();
        }

        return pRef;
    }

    //
    //  DESC: Calls member function M on the object behind a proxy, as T.
    //        WRAP_REF() registers it as an object-last generic call.
    //
    template<class T, auto M>
    struct SRef;

    template<class T, class C, class R, class... A, R (C::*M)(A...)>
    struct SRef<T, M>
    {
        static R call( A... args, CObjectRef & ref )
        { return (Get<T>( ref ).*M)( args... ); }
    };

    template<class T, class C, class R, class... A, R (C::*M)(A...) const>
    struct SRef<T, M>
    {
        static R call( A... args, CObjectRef & ref )
        { return (Get<T>( ref ).*M)( args... ); }
    };
}

// Register member function M of T on a counted type, through its proxy
#define WRAP_REF(T, M) WRAP_OBJ_LAST( (NScriptObject::SRef<T, M>::call) )

namespace NScriptObject
{
    //
    //  DESC: Register the methods on a type whose C++ class derives from
    //        CObject. Register CPoint first.
    //  PARAM: asIScriptEngine * pEngine - the script engine
    //         const char * pType - the script type
    //         bool counted - is the type's handle the counted proxy?
    //
    inline void Register( asIScriptEngine * pEngine, const char * pType, bool counted )
    {
        using namespace NScriptGlobals; // Used for Throw

        // A CObject member function, called on the proxy's object or on the object itself
        #define OBJ_FN(M) (counted ? WRAP_REF(CObject, M) : asFUNCTION((::gw::Wrapper<decltype(M)>::TMPL f< M >)))
        #define OBJ_PR(name, Parameters, ReturnType) static_cast<ReturnType (CObject::*)Parameters>(&CObject::name)

        Throw( pEngine->RegisterObjectMethod(pType, "void setVisible(bool)",                                 OBJ_FN(&CObject::setVisible), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "bool isVisible() const",                                OBJ_FN(&CObject::isVisible),  asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod(pType, "void setPos(CPoint &in)",                               OBJ_FN(OBJ_PR(setPos, (const CPoint<float> &), void)),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void setPos(float x = 0, float y = 0, float z = 0)",    OBJ_FN(OBJ_PR(setPos, (float, float, float), void)),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void incPos(CPoint &in)",                               OBJ_FN(OBJ_PR(incPos, (const CPoint<float> &), void)),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void incPos(float x = 0, float y = 0, float z = 0)",    OBJ_FN(OBJ_PR(incPos, (float, float, float), void)),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "const CPoint & getPos() const",                         OBJ_FN(&CObject::getPos),                                        asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod(pType, "void setRot(CPoint &in, bool convertToRadians = true)", OBJ_FN(OBJ_PR(setRot, (const CPoint<float> &, bool), void)),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void setRot(float x = 0, float y = 0, float z = 0, bool convertToRadians = true)", OBJ_FN(OBJ_PR(setRot, (float, float, float, bool), void)), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void incRot(CPoint &in, bool convertToRadians = true)", OBJ_FN(OBJ_PR(incRot, (const CPoint<float> &, bool), void)),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void incRot(float x = 0, float y = 0, float z = 0, bool convertToRadians = true)", OBJ_FN(OBJ_PR(incRot, (float, float, float, bool), void)), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "const CPoint & getRot() const",                         OBJ_FN(&CObject::getRot),                                        asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod(pType, "void setScale(CPoint &in)",                             OBJ_FN(OBJ_PR(setScale, (const CPoint<float> &), void)),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void setScale(float x = 1, float y = 1, float z = 1)",  OBJ_FN(OBJ_PR(setScale, (float, float, float), void)),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void incScale(CPoint &in)",                             OBJ_FN(OBJ_PR(incScale, (const CPoint<float> &), void)),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void incScale(float x = 1, float y = 1, float z = 1)",  OBJ_FN(OBJ_PR(incScale, (float, float, float), void)),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "const CPoint & getScale() const",                       OBJ_FN(&CObject::getScale),                                      asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod(pType, "void transform()",                                      OBJ_FN(OBJ_PR(transform, (), void)),                             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "void forceTransform()",                                 OBJ_FN(&CObject::forceTransform),                                asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "const CPoint & getTransPos() const",                    OBJ_FN(&CObject::getTransPos),                                   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod(pType, "CPoint transformPoint(const CPoint &in) const",         OBJ_FN(&CObject::transformPoint),                                asCALL_GENERIC) );

        #undef OBJ_FN
        #undef OBJ_PR
    }

    //
    //  DESC: Register a counted CObject type: a ref type whose handles are
    //        the object's proxy
    //  PARAM: asIScriptEngine * pEngine - the script engine
    //         const char * pType - the script type
    //
    inline void RegisterCountedType( asIScriptEngine * pEngine, const char * pType )
    {
        using namespace NScriptGlobals; // Used for Throw

        Throw( pEngine->RegisterObjectType( pType, 0, asOBJ_REF) );
        Throw( pEngine->RegisterObjectBehaviour(pType, asBEHAVE_ADDREF,  "void f()", WRAP_MFN(CObjectRef, addRef),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectBehaviour(pType, asBEHAVE_RELEASE, "void f()", WRAP_MFN(CObjectRef, release), asCALL_GENERIC) );
    }
}

#endif
