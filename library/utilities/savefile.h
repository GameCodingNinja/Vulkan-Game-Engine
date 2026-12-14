
//
//  FILE:  savefile.h
//  DESC:  The game save file: player choices such as the window size,
//         full screen, and key bindings. It lives in data/saves/save.xml,
//         never in data/settings/settings.cfg.
//

#ifndef __save_file_h__
#define __save_file_h__

// Game lib dependencies
#include <utilities/xmlParser.h>

// Standard lib dependencies
#include <string>

class CSaveFile
{
public:

    // Get the instance of the singleton class
    static CSaveFile & Instance()
    {
        static CSaveFile saveFile;
        return saveFile;
    }

    // Read data/saves/save.xml. A missing, unreadable, or older version
    // file starts empty and is replaced by the next save.
    void load();

    // Get a top level node. Empty if the save has none.
    XMLNode getNode( const char * pName ) const;

    // Replace a top level node with an empty one and return it
    XMLNode replaceNode( const char * pName );

    // Write the save file. A failure is reported, not thrown.
    void save();

    // Get the save file path
    const std::string & getFilePath() const;

private:

    CSaveFile();
    ~CSaveFile(){}

    // Start an empty save
    void createEmpty();

private:

    // The save file's top node
    XMLNode m_mainNode;

    // The save file path
    std::string m_filePath;
};

#endif
