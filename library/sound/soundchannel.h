
//
//  FILE:  soundchannel.h
//  DESC:  Named sound channel: the one sound playing for a
//         purpose (such as the game's "music"), plus sounds
//         saved by name to come back to. CSoundMgr owns the
//         channels.
//

#ifndef __sound_channel_h__
#define __sound_channel_h__

// Standard lib dependencies
#include <map>
#include <string>

// Forward declaration(s)
class CSound;

class CSoundChannel
{
public:

    // Get/Set the channel's sound (nullptr when none)
    CSound * getSound() const { return m_pSound; }
    void setSound( CSound * pSound ) { m_pSound = pSound; }

    // Add the name, so saving under it later adds nothing to the map
    void registerName( const std::string & name );

    // Save the channel's sound under the name
    void remember( const std::string & name );

    // Get the sound saved under the name (nullptr when none) and clear the name
    CSound * take( const std::string & name );

    // Forget the saved sounds (such as on a game restart)
    void clearMemory();

    // Forget the sound, as the channel's sound and under every name (such
    // as when its group is freed)
    void forget( const CSound * pSound );

private:

    // The channel's sound
    CSound * m_pSound = nullptr;

    // Sounds saved by name (nullptr when none saved)
    std::map<std::string, CSound *> m_memoryMap;
};

#endif
