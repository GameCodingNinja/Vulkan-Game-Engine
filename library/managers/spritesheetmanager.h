
//
//  FILE:  spritesheetmanager.h
//  DESC:  Holds loaded sprite sheet data so the same XML file
//         is only parsed once
//

#ifndef __sprite_sheet_manager_h__
#define __sprite_sheet_manager_h__

// Game lib dependencies
#include <sprite/spritesheet.h>

// Standard lib dependencies
#include <string>
#include <map>

class CSpriteSheetMgr
{
public:

    // Get the instance of the singleton class
    static CSpriteSheetMgr & Instance()
    {
        static CSpriteSheetMgr spriteSheetMgr;
        return spriteSheetMgr;
    }

    // Load the sprite sheet from an XML file, or get the one already loaded
    const CSpriteSheet & load( const std::string & filePath );

    // Free all the sprite sheet data
    void clear();

private:

    // Constructor/Destructor
    CSpriteSheetMgr(){}
    ~CSpriteSheetMgr(){}

    // Map of loaded sprite sheets by file path
    std::map< const std::string, CSpriteSheet > m_spriteSheetMap;
};

#endif
