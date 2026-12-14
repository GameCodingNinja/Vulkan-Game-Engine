
//
//  FILE:  soundchannel.cpp
//  DESC:  Named sound channel: the one sound playing for a
//         purpose (such as the game's "music"), plus sounds
//         saved by name to come back to. CSoundMgr owns the
//         channels.
//

// Physical component dependency
#include <sound/soundchannel.h>


//
//  DESC: Add the name, so saving under it later adds nothing to the map
//
void CSoundChannel::registerName( const std::string & name )
{
    m_memoryMap.emplace( name, nullptr );
}


//
//  DESC: Save the channel's sound under the name
//
void CSoundChannel::remember( const std::string & name )
{
    m_memoryMap[name] = m_pSound;
}


//
//  DESC: Get the sound saved under the name (nullptr when none) and
//        clear the name
//
CSound * CSoundChannel::take( const std::string & name )
{
    CSound * pSound = nullptr;

    auto iter = m_memoryMap.find( name );
    if( iter != m_memoryMap.end() )
    {
        pSound = iter->second;
        iter->second = nullptr;
    }

    return pSound;
}


//
//  DESC: Forget the saved sounds
//
void CSoundChannel::clearMemory()
{
    for( auto & iter : m_memoryMap )
        iter.second = nullptr;
}


//
//  DESC: Forget the sound, as the channel's sound and under every name
//
void CSoundChannel::forget( const CSound * pSound )
{
    if( m_pSound == pSound )
        m_pSound = nullptr;

    for( auto & iter : m_memoryMap )
    {
        if( iter.second == pSound )
            iter.second = nullptr;
    }
}
