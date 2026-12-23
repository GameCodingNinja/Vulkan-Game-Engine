
//
//  FILE:  scriptsprite.h
//  DESC:  CSprite AngelScript registration
//

#ifndef __script_sprite_h__
#define __script_sprite_h__

namespace NScriptSprite
{
    // Register the class with AngelScript
    void Register();

    // Register the prepare overload that takes a strategy and a bool.
    // Call after CStrategy is registered.
    void RegisterStrategyPrepare( const char * pType );
}

#endif
