
//
//  FILE:  scriptcleanup.h
//  DESC:  A script cleanup callback: a function from one script group
//         (an AngelScript module) that another group can call through
//         C++. The groups are separate modules and can't call each other.
//

#ifndef __script_cleanup_h__
#define __script_cleanup_h__

// Forward declaration(s)
class asIScriptFunction;

class CScriptCleanup
{
public:

    static CScriptCleanup & Instance();

    ~CScriptCleanup();

    // Set the function, holding a reference to it, or clear it
    void set( asIScriptFunction * pFunc );
    void clear();

    // Run the function to its end
    void call();

private:

    CScriptCleanup() = default;
    CScriptCleanup( const CScriptCleanup & ) = delete;
    CScriptCleanup & operator=( const CScriptCleanup & ) = delete;

    asIScriptFunction * m_pFunc = nullptr;
};

namespace NScriptCleanup
{
    // Register the funcdef, the type, and its methods
    void Register();
}

#endif
