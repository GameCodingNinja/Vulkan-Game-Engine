
//
//  FILE:  jsonparsehelper.cpp
//  DESC:  General JSON parse helper functions
//

// Physical component dependency
#include <utilities/jsonparsehelper.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cmath>
#include <memory>

namespace NJsonParseHelper
{
    namespace
    {
        //
        //  DESC: Throw an error naming the member and its context
        //
        void ThrowMemberError( const std::string & context, const char * name, const std::string & msg )
        {
            throw NExcept::CCriticalException( "JSON Parse Error!",
                NGenFunc::FormatString( "%s (%s.%s)\n\n%s\nLine: %d",
                    msg, context, name, __FUNCTION__, __LINE__ ) );
        }

        //
        //  DESC: Get a member for the optional loaders, which throw if the
        //        document isn't an object
        //
        const Json * findMember( const Json & json, const char * name, const std::string & context )
        {
            if( !json.is_object() )
            {
                throw NExcept::CCriticalException( "JSON Parse Error!",
                    NGenFunc::FormatString( "JSON value is not an object (%s)\n\n%s\nLine: %d",
                        context, __FUNCTION__, __LINE__ ) );
            }

            const Json * pResult = nullptr;
            const auto iter = json.find( name );
            if( iter != json.end() )
                pResult = &(*iter);

            return pResult;
        }
    }

    //
    //  DESC: Open a JSON file and count the load
    //  PARAM: const std::string & filePath - path of the JSON file
    //  RET: the parsed document
    //
    Json openFile( const std::string & filePath )
    {
        // Read through FileToBuf() so the load counts for the loading bar
        const std::shared_ptr<char[]> spBuffer = NGenFunc::FileToBuf( filePath );

        Json result;
        try
        {
            result = Json::parse( spBuffer.get() );
        }
        catch( const Json::exception & ex )
        {
            throw NExcept::CCriticalException( "JSON Parse Error!",
                NGenFunc::FormatString( "Error parsing JSON file (%s): %s\n\n%s\nLine: %d",
                    filePath, ex.what(), __FUNCTION__, __LINE__ ) );
        }

        return result;
    }


    //
    //  DESC: Throw if the object has a member that is not in the allowed list
    //  PARAM: const Json & json - document to check
    //         std::initializer_list<const char *> allowed - allowed member names
    //         const std::string & context - what is being loaded, for the error
    //
    void checkMembers( const Json & json, std::initializer_list<const char *> allowed, const std::string & context )
    {
        if( !json.is_object() )
        {
            throw NExcept::CCriticalException( "JSON Parse Error!",
                NGenFunc::FormatString( "JSON value is not an object (%s)\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }

        for( auto iter = json.begin(); iter != json.end(); ++iter )
        {
            bool found = false;
            for( const char * pAllowed : allowed )
            {
                if( iter.key() == pAllowed )
                {
                    found = true;
                    break;
                }
            }

            if( !found )
            {
                throw NExcept::CCriticalException( "JSON Parse Error!",
                    NGenFunc::FormatString( "Unknown member (%s.%s)\n\n%s\nLine: %d",
                        context, iter.key(), __FUNCTION__, __LINE__ ) );
            }
        }
    }


    //
    //  DESC: Get a member that must be there
    //  PARAM: const Json & json - document to read
    //         const char * name - member name
    //         const std::string & context - what is being loaded, for the error
    //  RET: the member
    //
    const Json & getMember( const Json & json, const char * name, const std::string & context )
    {
        static const Json emptyJson;

        const Json * pMember = findMember( json, name, context );
        if( pMember == nullptr )
        {
            ThrowMemberError( context, name, "Missing member" );
            return emptyJson;
        }

        return *pMember;
    }


    //
    //  DESC: Get an optional object member, or null when it isn't there
    //  PARAM: const Json & json - document to read
    //         const char * name - member name
    //         const std::string & context - what is being loaded, for the error
    //  RET: the member, or null
    //
    const Json * getOptionalObject( const Json & json, const char * name, const std::string & context )
    {
        const Json * pMember = findMember( json, name, context );

        if( (pMember != nullptr) && !pMember->is_object() )
            ThrowMemberError( context, name, "Member is not an object" );

        return pMember;
    }


    //
    //  DESC: Get an optional array member, or null when it isn't there
    //  PARAM: const Json & json - document to read
    //         const char * name - member name
    //         const std::string & context - what is being loaded, for the error
    //  RET: the member, or null
    //
    const Json * getOptionalArray( const Json & json, const char * name, const std::string & context )
    {
        const Json * pMember = findMember( json, name, context );

        if( (pMember != nullptr) && !pMember->is_array() )
            ThrowMemberError( context, name, "Member is not an array" );

        return pMember;
    }


    //
    //  DESC: Load a string member
    //  PARAM: const Json & json - document to read
    //         const char * name - member name
    //         const std::string & context - what is being loaded, for the error
    //  RET: the string
    //
    std::string loadString( const Json & json, const char * name, const std::string & context )
    {
        const Json & member = getMember( json, name, context );

        if( !member.is_string() )
            ThrowMemberError( context, name, "Member is not a string" );

        return member.get<std::string>();
    }


    //
    //  DESC: Load a true/false member, written as a JSON bool or as the
    //        string "true"/"false", or the default when it is not set
    //  PARAM: const Json & json - document to read
    //         const char * name - member name
    //         bool defaultValue - value when the member is not there
    //         const std::string & context - what is being loaded, for the error
    //  RET: the bool
    //
    bool loadBool( const Json & json, const char * name, bool defaultValue, const std::string & context )
    {
        bool result = defaultValue;

        const Json * pMember = findMember( json, name, context );
        if( pMember != nullptr )
        {
            if( pMember->is_boolean() )
            {
                result = pMember->get<bool>();
            }
            else if( pMember->is_string() )
            {
                const std::string value = pMember->get<std::string>();
                if( value == "true" )
                    result = true;
                else if( value == "false" )
                    result = false;
                else
                    ThrowMemberError( context, name, "Member is not true or false" );
            }
            else
            {
                ThrowMemberError( context, name, "Member is not a bool" );
            }
        }

        return result;
    }


    //
    //  DESC: Load a number within [minValue, maxValue], or the default
    //        when it is not set
    //  PARAM: const Json & json - document to read
    //         const char * name - member name
    //         float defaultValue - value when the member is not there
    //         float minValue - smallest allowed value
    //         float maxValue - largest allowed value
    //         const std::string & context - what is being loaded, for the error
    //  RET: the number
    //
    float loadFloat( const Json & json, const char * name, float defaultValue, float minValue, float maxValue, const std::string & context )
    {
        float result = defaultValue;

        const Json * pMember = findMember( json, name, context );
        if( pMember != nullptr )
        {
            if( !pMember->is_number() )
                ThrowMemberError( context, name, "Member is not a number" );

            result = pMember->get<float>();

            if( !std::isfinite( result ) || (result < minValue) || (result > maxValue) )
            {
                ThrowMemberError( context, name,
                    NGenFunc::FormatString( "Number is not in [%g, %g]", minValue, maxValue ) );
            }
        }

        return result;
    }


    //
    //  DESC: Load a whole number within [minValue, maxValue], or the
    //        default when it is not set
    //  PARAM: const Json & json - document to read
    //         const char * name - member name
    //         int defaultValue - value when the member is not there
    //         int minValue - smallest allowed value
    //         int maxValue - largest allowed value
    //         const std::string & context - what is being loaded, for the error
    //  RET: the number
    //
    int loadInt( const Json & json, const char * name, int defaultValue, int minValue, int maxValue, const std::string & context )
    {
        int result = defaultValue;

        const Json * pMember = findMember( json, name, context );
        if( pMember != nullptr )
        {
            if( !pMember->is_number_integer() )
                ThrowMemberError( context, name, "Member is not a whole number" );

            result = pMember->get<int>();

            if( (result < minValue) || (result > maxValue) )
            {
                ThrowMemberError( context, name,
                    NGenFunc::FormatString( "Number is not in [%d, %d]", minValue, maxValue ) );
            }
        }

        return result;
    }
}
