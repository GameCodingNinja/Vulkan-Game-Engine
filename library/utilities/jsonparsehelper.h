
//
//  FILE:  jsonparsehelper.h
//  DESC:  General JSON parse helper functions
//

#ifndef __json_parse_helper_h__
#define __json_parse_helper_h__

// Third party dependencies
// nlohmann/json uses std::is_trivial, which C++26 deprecates
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <utilities/json.hpp>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// Standard lib dependencies
#include <cstdint>
#include <initializer_list>
#include <string>

namespace NJsonParseHelper
{
    // A parsed JSON document, as XMLNode is for XML
    using Json = nlohmann::json;

    // Open a JSON file and count the load
    Json openFile( const std::string & filePath );

    // Strict member helpers. Each throws a CCriticalException naming the
    // member and the context (such as file and group) when the data is bad.

    // Throw if the object has a member that is not in the allowed list
    void checkMembers( const Json & json, std::initializer_list<const char *> allowed, const std::string & context );

    // Get a member that must be there
    const Json & getMember( const Json & json, const char * name, const std::string & context );

    // Get an optional object member, or null when it isn't there.
    // Throws if it's there but not an object.
    const Json * getOptionalObject( const Json & json, const char * name, const std::string & context );

    // Get an optional array member, or null when it isn't there.
    // Throws if it's there but not an array.
    const Json * getOptionalArray( const Json & json, const char * name, const std::string & context );

    // Load a string member
    std::string loadString( const Json & json, const char * name, const std::string & context );

    // Load a true/false member, written as a JSON bool or as the string
    // "true"/"false" as the JavaScript engine writes some of them, or the
    // default when it is not set
    bool loadBool( const Json & json, const char * name, bool defaultValue, const std::string & context );

    // Load a number within [minValue, maxValue], or the default when it is not set
    float loadFloat( const Json & json, const char * name, float defaultValue, float minValue, float maxValue, const std::string & context );

    // Load a whole number within [minValue, maxValue], or the default when it is not set
    int loadInt( const Json & json, const char * name, int defaultValue, int minValue, int maxValue, const std::string & context );
}

#endif
