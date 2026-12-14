
//
//  FILE:  scriptglobals.h
//  DESC:  Global function registration
//

#ifndef __script_globals_h__
#define __script_globals_h__

namespace NScriptGlobals
{
    // Throw an exception for an AngelScript registration result less than 0
    void Throw( int value );

    // Register the global functions
    void Register();
}

#endif
