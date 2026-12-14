
//
//  FILE:  scriptcomponent.h
//  DESC:  Class for handling the scripting
//

#ifndef __script_component_h__
#define __script_component_h__

// Game lib dependencies
#include <script/scriptparam.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <span>

// Forward declaration(s)
class asIScriptContext;
class asIScriptFunction;

class CScriptComponent
{
public:

    // Constructor
    CScriptComponent();

    // Destructor
    virtual ~CScriptComponent();

    CScriptComponent( const CScriptComponent & ) = delete;
    CScriptComponent & operator=( const CScriptComponent & ) = delete;

    // Prepare the script function to run
    void prepare(
        const std::string & group,
        const std::string & funcName,
        const std::vector<CScriptParam> & paramVec = std::vector<CScriptParam>() );

    // Prepare a function resolved at load, without a name lookup
    void prepare( asIScriptFunction * pScriptFunc, std::span<const CScriptParam> params = {} );

    // Update the script
    void update( const bool forcedUpdate = false );

    // Reset the contexts and recycle
    void resetAndRecycle();

    // Stop a function if it is being called and recycle it
    void stopAndRecycle( const std::string & funcName );

    // Stop a function if it is being called and restart it
    void stopAndRestart(
        const std::string & group,
        const std::string & funcName,
        const std::vector<CScriptParam> & paramVec = std::vector<CScriptParam>() );

    // Is this component active?
    bool isActive();

private:

    // dynamic context vector
    // NOTE: This class does not own the pointer
    std::vector<asIScriptContext *> m_pContextVec;
};

#endif
