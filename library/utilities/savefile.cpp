
//
//  FILE:  savefile.cpp
//  DESC:  The game save file: player choices such as the window size,
//         full screen, and key bindings
//

// Physical component dependency
#include <utilities/savefile.h>

// Game lib dependencies
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>
#include <filesystem>
#include <system_error>

namespace
{
    // The top node name and the version. Raise the version only for a
    // breaking change: it drops the player's saved choices.
    const char * SAVE_NODE = "saveFile";
    const char * SAVE_VERSION = "1";

    // The save file sits with the game data, which works on every platform
    const char * SAVE_FILE_PATH = "data/saves/save.xml";
}

//
//  DESC: Constructor
//
CSaveFile::CSaveFile()
{
    createEmpty();
}


//
//  DESC: Start an empty save
//
void CSaveFile::createEmpty()
{
    m_mainNode = XMLNode::createXMLTopNode( SAVE_NODE );
    m_mainNode.addAttribute( "version", SAVE_VERSION );
}


//
//  DESC: Read the save file. A missing, unreadable, or older version
//        file starts empty.
//
void CSaveFile::load()
{
    m_filePath = SAVE_FILE_PATH;

    createEmpty();

    if( std::filesystem::exists( m_filePath ) )
    {
        XMLResults results;
        const XMLNode xmlNode = XMLNode::parseFile( m_filePath.c_str(), SAVE_NODE, &results );

        if( results.error != eXMLErrorNone )
        {
            NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Save file can't be read, starting over (%s, line %d: %s)",
                m_filePath, results.nLine, XMLNode::getError( results.error ) ) );
        }
        else if( !xmlNode.isAttributeSet( "version" ) || (std::strcmp( xmlNode.getAttribute( "version" ), SAVE_VERSION ) != 0) )
        {
            NGenFunc::PostDebugMsg( "Save file version changed, starting over (" + m_filePath + ")" );
        }
        else
        {
            m_mainNode = xmlNode;
        }
    }
}


//
//  DESC: Get a top level node. Empty if the save has none.
//
XMLNode CSaveFile::getNode( const char * pName ) const
{
    return m_mainNode.getChildNode( pName );
}


//
//  DESC: Replace a top level node with an empty one and return it
//
XMLNode CSaveFile::replaceNode( const char * pName )
{
    XMLNode oldNode = m_mainNode.getChildNode( pName );
    if( !oldNode.isEmpty() )
        oldNode.deleteNodeContent();

    return m_mainNode.addChild( pName );
}


//
//  DESC: Write the save file. A failure is reported, not thrown, so a
//        full disk can't stop the game.
//
void CSaveFile::save()
{
    if( !m_filePath.empty() )
    {
        std::error_code errorCode;
        std::filesystem::create_directories( std::filesystem::path( m_filePath ).parent_path(), errorCode );

        const XMLError error = m_mainNode.writeToFile( m_filePath.c_str(), "utf-8" );
        if( errorCode || (error != eXMLErrorNone) )
            NGenFunc::PostDebugMsg( "Save file can't be written (" + m_filePath + ")" );
    }
}


//
//  DESC: Get the save file path
//
const std::string & CSaveFile::getFilePath() const
{
    return m_filePath;
}
