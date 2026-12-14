
//
//  FILE:  fontmanager.h
//  DESC:  Loads the fonts in a font list and holds them by name
//

#ifndef __font_manager_h__
#define __font_manager_h__

// Game lib dependencies
#include <2d/font.h>

// Standard lib dependencies
#include <string>
#include <map>

class CFontMgr
{
public:

    // Get the instance of the singleton class
    static CFontMgr & Instance()
    {
        static CFontMgr fontMgr;
        return fontMgr;
    }

    // Load the fonts in a font list file
    void load( const std::string & filePath );

    // Get the font. Throws if it isn't loaded.
    const CFont & getFont( const std::string & name ) const;

    // Get the texture group the fonts load into
    const std::string & getGroup() const;

private:

    CFontMgr(){}
    ~CFontMgr(){}

    // Fonts by name
    std::map< const std::string, CFont > m_fontMap;

    // Texture group
    std::string m_group;
};

#endif
