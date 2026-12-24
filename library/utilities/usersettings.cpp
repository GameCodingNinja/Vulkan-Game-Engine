
//
//  FILE:  usersettings.cpp
//  DESC:  The game save file: player choices such as the window size,
//         full screen, and key bindings
//

// Physical component dependency
#include <utilities/usersettings.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

namespace
{
    // The save version. Raise it only for a breaking change: it drops
    // the player's saved choices.
    const int SAVE_VERSION = 1;

    // The save file sits with the game data, which works on every platform
    const char * USER_SETTINGS_FILE_PATH = "data/settings/usersettings.json";
}

//
//  DESC: Constructor
//
CUserSettings::CUserSettings()
{
    createEmpty();
}


//
//  DESC: Start an empty save
//
void CUserSettings::createEmpty()
{
    m_root = NJsonParseHelper::Json::object();
    m_root["version"] = SAVE_VERSION;
}


//
//  DESC: Read the save file. A missing, unreadable, or older version
//        file starts empty.
//
void CUserSettings::load()
{
    m_filePath = USER_SETTINGS_FILE_PATH;

    createEmpty();

    if( std::filesystem::exists( m_filePath ) )
    {
        try
        {
            NJsonParseHelper::Json json = NJsonParseHelper::openFile( m_filePath );

            if( !json.is_object() )
            {
                NGenFunc::PostDebugMsg( "Save file can't be read, starting over (" + m_filePath + ")" );
                return;
            }

            const auto versionIter = json.find( "version" );
            if( (versionIter == json.end()) || !versionIter->is_number_integer() ||
                (versionIter->get<int>() != SAVE_VERSION) )
            {
                NGenFunc::PostDebugMsg( "Save file version changed, starting over (" + m_filePath + ")" );
                return;
            }

            m_root = std::move( json );
        }
        catch( NExcept::CCriticalException & ex )
        {
            NGenFunc::PostDebugMsg( "Save file can't be read, starting over (" + m_filePath + "): " + ex.GetErrorMsg() );
        }
    }
}


//
//  DESC: Get a top level node, or null if the save has none.
//
const NJsonParseHelper::Json * CUserSettings::getNode( const char * pName ) const
{
    if( !m_root.is_object() )
        return nullptr;

    const auto iter = m_root.find( pName );
    return (iter != m_root.end()) ? &(*iter) : nullptr;
}


//
//  DESC: Replace a top level node with an empty object and return it
//
NJsonParseHelper::Json & CUserSettings::replaceNode( const char * pName )
{
    m_root[pName] = NJsonParseHelper::Json::object();
    return m_root[pName];
}


//
//  DESC: Write the save file. A failure is reported, not thrown, so a
//        full disk can't stop the game.
//
void CUserSettings::save()
{
    if( !m_filePath.empty() )
    {
        std::error_code errorCode;
        std::filesystem::create_directories( std::filesystem::path( m_filePath ).parent_path(), errorCode );

        std::ofstream file( m_filePath, std::ios::binary | std::ios::trunc );
        if( file )
        {
            file << m_root.dump( 4 ) << '\n';
            file.close();
        }

        if( errorCode || !file )
            NGenFunc::PostDebugMsg( "Save file can't be written (" + m_filePath + ")" );
    }
}


//
//  DESC: Get the save file path
//
const std::string & CUserSettings::getFilePath() const
{
    return m_filePath;
}
