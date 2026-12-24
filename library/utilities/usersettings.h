
//
//  FILE:  usersettings.h
//  DESC:  The game save file: player choices such as the window size,
//         full screen, and key bindings. It lives in data/settings/usersettings.json,
//         never in data/settings/settings.json.
//

#ifndef __user_settings_h__
#define __user_settings_h__

// Game lib dependencies
#include <utilities/jsonparsehelper.h>

// Standard lib dependencies
#include <string>

class CUserSettings
{
public:

    // Get the instance of the singleton class
    static CUserSettings & Instance()
    {
        static CUserSettings userSettings;
        return userSettings;
    }

    // Read data/settings/usersettings.json. A missing, unreadable, or older version
    // file starts empty and is replaced by the next save.
    void load();

    // Get a top level node, or null if the save has none.
    const NJsonParseHelper::Json * getNode( const char * pName ) const;

    // Replace a top level node with an empty object and return it
    NJsonParseHelper::Json & replaceNode( const char * pName );

    // Write the save file. A failure is reported, not thrown.
    void save();

    // Get the save file path
    const std::string & getFilePath() const;

private:

    CUserSettings();
    ~CUserSettings(){}

    // Start an empty save
    void createEmpty();

private:

    // The save file's root object
    NJsonParseHelper::Json m_root;

    // The save file path
    std::string m_filePath;
};

#endif
