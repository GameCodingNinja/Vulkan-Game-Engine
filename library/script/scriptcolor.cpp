
//
//  FILE:  scriptcolor.cpp
//  DESC:  CColor AngelScript registration
//

// Physical component dependency
#include <script/scriptcolor.h>

// Game lib dependencies
#include <common/color.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

// Standard lib dependencies
#include <new>

namespace NScriptColor
{
    typedef CColor<float> CColorF;

    //
    //  DESC: Constructor
    //
    void Constructor(void * thisPointer)
    {
        new(thisPointer) CColorF();
    }

    //
    //  DESC: Copy Constructor. Converts like the Vulkan engine's CColor
    //        copy constructor did.
    //
    void CopyConstructor(const CColorF & other, void * pThisPointer)
    {
        CColorF * pColor = new(pThisPointer) CColorF(other);
        pColor->convert();
    }

    //
    //  DESC: Constructor from floats. Converts 0-255 values to 0-1 like the
    //        Vulkan engine's CColor constructor did. convert() only scales
    //        channels above 1.5, so 0-1 values pass through.
    //
    void ConstructorFromFloats(float r, float g, float b, float a, void * pThisPointer)
    {
        CColorF * pColor = new(pThisPointer) CColorF(r, g, b, a);
        pColor->convert();
    }

    //
    //  DESC: Destructor
    //
    void Destructor(void * pThisPointer)
    {
        ((CColorF*)pThisPointer)->~CColorF();
    }

    //
    //  DESC: Register the class with AngelScript
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type. asGetTypeTraits reads the flags from our class, so native
        // calls pass and return it the way the compiler does.
        Throw( pEngine->RegisterObjectType("CColor", sizeof(CColorF), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<CColorF>() | asOBJ_APP_CLASS_ALLFLOATS ) );

        // Register the object constructor
        Throw( pEngine->RegisterObjectBehaviour("CColor", asBEHAVE_CONSTRUCT, "void f()",                           WRAP_OBJ_LAST(Constructor),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectBehaviour("CColor", asBEHAVE_CONSTRUCT, "void f(const CColor & in)",          WRAP_OBJ_LAST(CopyConstructor),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectBehaviour("CColor", asBEHAVE_CONSTRUCT, "void f(float, float, float, float)", WRAP_OBJ_LAST(ConstructorFromFloats), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectBehaviour("CColor", asBEHAVE_DESTRUCT,  "void f()",                           WRAP_OBJ_LAST(Destructor),            asCALL_GENERIC) );

        // assignment operator
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor & opAssign(const CColor & in)", WRAP_MFN_PR(CColorF, operator =, (const CColorF &), CColorF &), asCALL_GENERIC) );

        // binary operators
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opAdd ( const CColor & in )", WRAP_MFN_PR(CColorF, operator +, (const CColorF &) const, CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opSub ( const CColor & in )", WRAP_MFN_PR(CColorF, operator -, (const CColorF &) const, CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opMul ( const CColor & in )", WRAP_MFN_PR(CColorF, operator *, (const CColorF &) const, CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opDiv ( const CColor & in )", WRAP_MFN_PR(CColorF, operator /, (const CColorF &) const, CColorF), asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opAdd ( float )", WRAP_MFN_PR(CColorF, operator +, (float) const, CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opSub ( float )", WRAP_MFN_PR(CColorF, operator -, (float) const, CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opMul ( float )", WRAP_MFN_PR(CColorF, operator *, (float) const, CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opDiv ( float )", WRAP_MFN_PR(CColorF, operator /, (float) const, CColorF), asCALL_GENERIC) );

        // compound assignment operators
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opAddAssign ( const CColor & in )", WRAP_MFN_PR(CColorF, operator +=, (const CColorF &), CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opSubAssign ( const CColor & in )", WRAP_MFN_PR(CColorF, operator -=, (const CColorF &), CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opMulAssign ( const CColor & in )", WRAP_MFN_PR(CColorF, operator *=, (const CColorF &), CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opDivAssign ( const CColor & in )", WRAP_MFN_PR(CColorF, operator /=, (const CColorF &), CColorF), asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opAddAssign ( float )", WRAP_MFN_PR(CColorF, operator +=, (float), CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opSubAssign ( float )", WRAP_MFN_PR(CColorF, operator -=, (float), CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opMulAssign ( float )", WRAP_MFN_PR(CColorF, operator *=, (float), CColorF), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "CColor opDivAssign ( float )", WRAP_MFN_PR(CColorF, operator /=, (float), CColorF), asCALL_GENERIC) );

        // Register property
        Throw( pEngine->RegisterObjectProperty("CColor", "float r", asOFFSET(CColorF, r)) );
        Throw( pEngine->RegisterObjectProperty("CColor", "float g", asOFFSET(CColorF, g)) );
        Throw( pEngine->RegisterObjectProperty("CColor", "float b", asOFFSET(CColorF, b)) );
        Throw( pEngine->RegisterObjectProperty("CColor", "float a", asOFFSET(CColorF, a)) );

        // Class members
        Throw( pEngine->RegisterObjectMethod("CColor", "void set( float r, float g, float b, float a )",       WRAP_MFN(CColorF, set),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "void transformHSV( float hue, float sat, float val )", WRAP_MFN(CColorF, transformHSV), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CColor", "void convert()",                                       WRAP_MFN(CColorF, convert),      asCALL_GENERIC) );
    }
}
