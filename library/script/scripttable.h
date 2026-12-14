
//
//  FILE:  scripttable.h
//  DESC:  An object's scripts from its <scriptList>, with the
//         function pointers resolved at load
//

#ifndef __script_table_h__
#define __script_table_h__

// Standard lib dependencies
#include <string>
#include <string_view>
#include <vector>
#include <span>

// Forward declaration(s)
class asIScriptFunction;
struct XMLNode;

class CScriptTable
{
public:

    struct SScript
    {
        // The key the object prepares the script by, such as "active"
        std::string key;

        // The function to run. Null for a fixed key without a script.
        asIScriptFunction * pFunc = nullptr;

        // Prepare it when the object inits
        bool prepareOnInit = false;

        // Run it once as soon as it's prepared
        bool forceUpdate = false;
    };

    // Load the <scriptList> child of a node. Each fixed key takes the index of
    // its position, so the owner can prepare it with no lookup; other keys
    // follow in file order. A script without a group attribute uses defaultGroup.
    // The script groups must be loaded first. Throws on bad data, naming context.
    void loadFromXML(
        const XMLNode & xmlNode,
        const std::string & defaultGroup,
        const std::string & context,
        std::span<const std::string_view> fixedKeys = {} );

    // Get the index of a key, or -1 if there's none
    int find( std::string_view key ) const;

    // Get the script at an index. Its pFunc is null when a fixed key has no script.
    const SScript & get( size_t index ) const;

    // Get the number of scripts, including the fixed keys
    size_t size() const;

private:

    // The scripts, fixed keys first
    std::vector<SScript> m_scriptVec;
};

#endif
