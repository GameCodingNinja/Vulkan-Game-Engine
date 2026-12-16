
//
//  FILE:  scriptscriptmanager.h
//  DESC:  CScriptMgr AngelScript registration
//

#ifndef __script_scriptmanager_h__
#define __script_scriptmanager_h__

namespace NScriptScriptManager
{
    // Register the ScriptMgr global. clear() isn't bound: it
    // releases every context, including the one running the script.
    void Register();
}

#endif
