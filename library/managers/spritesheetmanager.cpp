
//
//  FILE:  spritesheetmanager.cpp
//  DESC:  Holds loaded sprite sheet data so the same XML file
//         is only parsed once
//

// Physical component dependency
#include <managers/spritesheetmanager.h>

//
//  DESC: Load the sprite sheet from an XML file, or get the one already loaded
//  PARAM: const std::string & filePath - sprite sheet XML file
//  RET: const CSpriteSheet & - the sprite sheet
//
const CSpriteSheet & CSpriteSheetMgr::load( const std::string & filePath )
{
    auto mapIter = m_spriteSheetMap.find( filePath );
    if( mapIter == m_spriteSheetMap.end() )
    {
        mapIter = m_spriteSheetMap.emplace( filePath, CSpriteSheet() ).first;
        mapIter->second.load( filePath );
    }

    return mapIter->second;
}


//
//  DESC: Free all the sprite sheet data
//
void CSpriteSheetMgr::clear()
{
    m_spriteSheetMap.clear();
}
