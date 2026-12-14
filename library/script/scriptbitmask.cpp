
//
//  FILE:  scriptbitmask.cpp
//  DESC:  CBitmask AngelScript registration
//

// Physical component dependency
#include <script/scriptbitmask.h>

// Game lib dependencies
#include <common/bitmask.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptBitmask
{
    //
    //  DESC: The script declares these as returning int
    //
    int GetIncluding( uint args, CBitmask & rBitmask )
    {
        return static_cast<int>( rBitmask.GetIncluding( args ) );
    }

    int GetExcluding( uint args, CBitmask & rBitmask )
    {
        return static_cast<int>( rBitmask.GetExcluding( args ) );
    }

    //
    //  DESC: Register the class with AngelScript. CBitmask has no isEmpty(),
    //        so the Vulkan engine's isEmpty isn't registered.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType(  "CBitmask", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CBitmask", "void add(uint)",             WRAP_MFN(CBitmask, Add),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CBitmask", "void remove(uint)",          WRAP_MFN(CBitmask, Remove),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CBitmask", "void removeAllExcept(uint)", WRAP_MFN(CBitmask, RemoveAllExcept), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CBitmask", "void clear()",               WRAP_MFN(CBitmask, Clear),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CBitmask", "bool isSet(uint)",           WRAP_MFN(CBitmask, IsSet),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CBitmask", "bool areAllSet(uint)",       WRAP_MFN(CBitmask, AreAllSet),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CBitmask", "int getIncluding(uint)",     WRAP_OBJ_LAST(GetIncluding),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CBitmask", "int getExcluding(uint)",     WRAP_OBJ_LAST(GetExcluding),         asCALL_GENERIC) );
    }
}
