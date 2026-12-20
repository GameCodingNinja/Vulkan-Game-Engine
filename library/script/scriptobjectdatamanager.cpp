
//
//  FILE:  scriptobjectdatamanager.cpp
//  DESC:  CObjectDataMgr AngelScript registration
//

// Physical component dependency
#include <script/scriptobjectdatamanager.h>

// Game lib dependencies
#include <objectdata/objectdatamanager.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>
#include <scriptarray/scriptarray.h>

namespace NScriptObjectDataManager
{
    //
    //  DESC: Load the XML list table
    //  PARAM: const std::string & filePath - list table file
    //         CObjectDataMgr & rMgr - the object data manager
    //
    void LoadListTableFromXML( const std::string & filePath, CObjectDataMgr & rMgr )
    {
        rMgr.LoadListTableFromXML( filePath );
    }

    //
    //  DESC: Load the JSON list table
    //  PARAM: const std::string & filePath - list table file
    //         CObjectDataMgr & rMgr - the object data manager
    //
    void LoadListTableFromJSON( const std::string & filePath, CObjectDataMgr & rMgr )
    {
        rMgr.LoadListTableFromJSON( filePath );
    }

    //
    //  DESC: Call a group function for each group in a list
    //  PARAM: const CScriptArray & groupAry - group names
    //         CObjectDataMgr & rMgr - the object data manager
    //
    template<auto FUNC>
    void ForEachGroup( const CScriptArray & groupAry, CObjectDataMgr & rMgr )
    {
        for( asUINT i = 0; i < groupAry.GetSize(); ++i )
            (rMgr.*FUNC)( *static_cast<const std::string *>(groupAry.At( i )) );
    }

    //
    //  DESC: Register the class with AngelScript
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CObjectDataMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CObjectDataMgr", "void loadListTableFromXML(const string &in)",  WRAP_OBJ_LAST(LoadListTableFromXML),                         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CObjectDataMgr", "void loadListTableFromJSON(const string &in)", WRAP_OBJ_LAST(LoadListTableFromJSON),                        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CObjectDataMgr", "void loadGroup(const string &in)",             WRAP_MFN(CObjectDataMgr, LoadGroup),                         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CObjectDataMgr", "void loadGroupLst(const array<string> &in)",   WRAP_OBJ_LAST(ForEachGroup<&CObjectDataMgr::LoadGroup>),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CObjectDataMgr", "void freeGroup(const string &in)",             WRAP_MFN(CObjectDataMgr, FreeGroup),                         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CObjectDataMgr", "void freeGroupLst(const array<string> &in)",   WRAP_OBJ_LAST(ForEachGroup<&CObjectDataMgr::FreeGroup>),     asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CObjectDataMgr ObjectDataMgr", &CObjectDataMgr::Instance()) );
    }
}
