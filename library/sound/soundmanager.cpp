
//
//  FILE:  soundmanager.cpp
//  DESC:  Sound Manager class singleton — XML-driven group
//         loading, sound IDs, playlist IDs, bus routing
//

// Physical component dependency
#include <sound/soundmanager.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <sound/mixengine.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/settings.h>
#include <utilities/highresolutiontimer.h>

// Standard lib dependencies
#include <cstring>


//
//  DESC: Constructor
//
CSoundMgr::CSoundMgr() :
    m_initialized( false ),
    m_allPaused( false ),
    m_enabled( true ),
    m_typeEnabled{ true, true, true, true }
{
}


//
//  DESC: Destructor
//
CSoundMgr::~CSoundMgr()
{
}


//
//  DESC: Initialize the mix engine
//
void CSoundMgr::init()
{
    const CSettings & settings = CSettings::Instance();

    // Pool sizes indexed by NDefs::EMixBus: music, ambient, dialog, effect
    const std::array<uint16_t, NDefs::MIX_BUS_MAX> poolSizes = {
        static_cast<uint16_t>( settings.getMusicChannelCount() ),
        static_cast<uint16_t>( settings.getAmbientChannelCount() ),
        static_cast<uint16_t>( settings.getDialogChannelCount() ),
        static_cast<uint16_t>( settings.getEffectChannelCount() ) };

    CMixEngine::Instance().init(
        settings.getFrequency(), settings.getSoundChannels(), settings.getChunkSize(), poolSizes );

    // Restore the saved sound switches
    m_enabled = settings.getSoundEnabled();
    m_typeEnabled[NDefs::MUSIC]   = settings.getSoundMusicEnabled();
    m_typeEnabled[NDefs::AMBIENT] = settings.getSoundAmbientEnabled();
    m_typeEnabled[NDefs::DIALOG]  = settings.getSoundDialogEnabled();
    m_typeEnabled[NDefs::EFFECT]  = settings.getSoundEffectEnabled();

    m_initialized = true;
}


//
//  DESC: Stop, free all sounds, and shut down the mix engine
//
void CSoundMgr::cleanup()
{
    if( m_initialized )
    {
        // Stop every channel first, including playlist copies' voices,
        // so nothing plays data freed below
        CMixEngine::Instance().stopAll();

        // Free all sounds in all groups
        for( auto & mapMapIter : m_soundMapMap )
        {
            for( auto & mapIter : mapMapIter.second )
            {
                mapIter.second.free();
            }
        }

        m_soundMapMap.clear();
        m_playListMapMap.clear();
        m_channelMap.clear();

        CMixEngine::Instance().shutdown();
        m_initialized = false;
    }
}


//
//  DESC: Load all sounds of a specific group
//
void CSoundMgr::loadGroup( const std::string & group )
{
    if( !m_initialized )
        return;

    // Make sure the group has been defined in the list table file
    auto listTableIter = m_listTableMap.find( group );
    if( listTableIter == m_listTableMap.end() )
        throw NExcept::CCriticalException( "Sound List Load Group Data Error!",
            NGenFunc::FormatString( "Sound list group name can't be found (%s).\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );

    // Load the group data if it doesn't already exist
    if( m_soundMapMap.find( group ) == m_soundMapMap.end() )
    {
        for( auto & iter : listTableIter->second )
            load( group, iter );
    }
    else
    {
        throw NExcept::CCriticalException( "Sound Data List Load Error!",
            NGenFunc::FormatString( "Sound data list group has already been loaded (%s).\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Load sounds from an XML file for a group
//
void CSoundMgr::load( const std::string & group, const std::string & filePath )
{
    // Open and parse the XML file
    const XMLNode mainNode = NParseHelper::openFile( filePath.c_str(), "soundList" );

    // Create a new map inside of our map and get an iterator into it
    auto soundMapIter = m_soundMapMap.emplace( group, std::map<const std::string, CSound>() ).first;

    // Get the node to the sound files
    const XMLNode soundFilesNode = mainNode.getChildNode( "soundFiles" );

    for( int i = 0; i < soundFilesNode.nChildNode(); ++i )
    {
        // Get the node
        const XMLNode loadNode = soundFilesNode.getChildNode( i );

        // Get the id
        const std::string id = loadNode.isAttributeSet( "id" ) ? loadNode.getAttribute( "id" ) : "";
        const std::string context = NGenFunc::FormatString( "%s, group %s, id \"%s\"", filePath, group, id );

        if( std::strcmp( loadNode.getName(), "load" ) != 0 )
            throw NExcept::CCriticalException( "Sound Load Error!",
                NGenFunc::FormatString( "Unknown element <%s> in <soundFiles>; use <load> (%s).\n\n%s\nLine: %d",
                    loadNode.getName(), context, __FUNCTION__, __LINE__ ) );

        if( id.empty() )
            throw NExcept::CCriticalException( "Sound Load Error!",
                NGenFunc::FormatString( "Sound is missing the id attribute (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );

        // Add the sound data to the map
        auto iter = soundMapIter->second.emplace( id, CSound() );

        // Check for duplicate id names
        if( !iter.second )
        {
            throw NExcept::CCriticalException( "Sound Load Error!",
                NGenFunc::FormatString( "Duplicate sound id (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }

        // Load the sound file
        iter.first->second.loadFromXML( loadNode, context );
    }

    // Get the node to the play lists
    const XMLNode playListSetNode = mainNode.getChildNode( "playlistSet" );
    if( !playListSetNode.isEmpty() )
    {
        // Create a new map inside of our map
        auto playListMapIter = m_playListMapMap.emplace(
            group, std::map<const std::string, CPlayList>() ).first;

        for( int i = 0; i < playListSetNode.nChildNode(); ++i )
        {
            // Get the play list node
            const XMLNode playListNode = playListSetNode.getChildNode( i );

            // Get the id
            const std::string id = playListNode.isAttributeSet( "id" ) ? playListNode.getAttribute( "id" ) : "";
            const std::string context = NGenFunc::FormatString( "%s, group %s, playlist \"%s\"", filePath, group, id );

            if( std::strcmp( playListNode.getName(), "playList" ) != 0 )
                throw NExcept::CCriticalException( "Playlist Load Error!",
                    NGenFunc::FormatString( "Unknown element <%s> in <playlistSet>; use <playList> (%s).\n\n%s\nLine: %d",
                        playListNode.getName(), context, __FUNCTION__, __LINE__ ) );

            if( id.empty() )
                throw NExcept::CCriticalException( "Playlist Load Error!",
                    NGenFunc::FormatString( "Playlist is missing the id attribute (%s).\n\n%s\nLine: %d",
                        context, __FUNCTION__, __LINE__ ) );

            // Add the playlist data to the map
            auto iter = playListMapIter->second.emplace( id, CPlayList() );

            // Check for duplicate names
            if( !iter.second )
            {
                throw NExcept::CCriticalException( "Playlist Load Error!",
                    NGenFunc::FormatString( "Duplicate playlist id (%s).\n\n%s\nLine: %d",
                        context, __FUNCTION__, __LINE__ ) );
            }

            iter.first->second.loadFromXML( playListNode, context, group );
        }
    }
}


//
//  DESC: Free a sound group
//
void CSoundMgr::freeGroup( const std::string & group )
{
    // A playlist in another group can't be left with this group's freed sounds
    for( auto & playLstMapIter : m_playListMapMap )
    {
        if( playLstMapIter.first != group )
        {
            for( auto & playLstIter : playLstMapIter.second )
            {
                if( playLstIter.second.usesGroup( group ) )
                    throw NExcept::CCriticalException( "Sound Group Error!",
                        NGenFunc::FormatString( "Can't free sound group %s while playlist %s in group %s uses it.\n\n%s\nLine: %d",
                            group, playLstIter.first, playLstMapIter.first, __FUNCTION__, __LINE__ ) );
            }
        }
    }

    // Stop the group's script playlists, and the sounds they hold in any group
    auto runMapIter = m_playListMapMap.find( group );
    if( runMapIter != m_playListMapMap.end() )
    {
        for( auto & playLstIter : runMapIter->second )
        {
            if( playLstIter.second.isScript() )
                playLstIter.second.stop();
        }
    }

    // Free the sound group if it exists
    auto soundMapIter = m_soundMapMap.find( group );
    if( soundMapIter != m_soundMapMap.end() )
    {
        // Free all the sounds in this group, and forget them in every channel
        // and script
        for( auto & mapIter : soundMapIter->second )
        {
            forgetSound( &mapIter.second );
            mapIter.second.free();
        }

        m_soundMapMap.erase( soundMapIter );
    }

    // Free the playlist group if it exists. Its sounds are copies with their
    // own voices, so forget and free those too; a copy still playing would
    // otherwise outlive its sound data.
    auto playLstMapIter = m_playListMapMap.find( group );
    if( playLstMapIter != m_playListMapMap.end() )
    {
        for( auto & playLstIter : playLstMapIter->second )
        {
            for( CSound & sound : playLstIter.second.getSounds() )
            {
                forgetSound( &sound );
                sound.free();
            }
        }

        m_playListMapMap.erase( playLstMapIter );
    }
}


//
//  DESC: Forget a sound being freed in every channel and every script
//        playlist, which can hold sounds from any group
//
void CSoundMgr::forgetSound( const CSound * pSound )
{
    for( auto & channelIter : m_channelMap )
        channelIter.second.forget( pSound );

    for( auto & playLstMapIter : m_playListMapMap )
    {
        for( auto & playLstIter : playLstMapIter.second )
            playLstIter.second.forget( pSound );
    }
}


//
//  DESC: Find a playlist, or nullptr when the ID isn't a playlist
//
CPlayList * CSoundMgr::findPlayList( const std::string & group, const std::string & playLstID )
{
    CPlayList * pPlayList = nullptr;

    auto playListMapIter = m_playListMapMap.find( group );
    if( playListMapIter != m_playListMapMap.end() )
    {
        auto iter = playListMapIter->second.find( playLstID );
        if( iter != playListMapIter->second.end() )
            pPlayList = &iter->second;
    }

    return pPlayList;
}


//
//  DESC: Get a sound — checks playlists first, then individual sounds.
//        This allows a playlist ID to be used interchangeably with
//        a sound ID — callers don't need to know the difference.
//
CSound & CSoundMgr::getSound( const std::string & group, const std::string & soundID )
{
    if( !m_initialized )
        return m_null_sound;

    // Check if this is a playlist sound ID
    auto playListMapIter = m_playListMapMap.find( group );
    if( playListMapIter != m_playListMapMap.end() )
    {
        auto iter = playListMapIter->second.find( soundID );
        if( iter != playListMapIter->second.end() )
            return iter->second.getSound();
    }

    // Fall back to individual sound lookup
    auto soundMapIter = m_soundMapMap.find( group );
    if( soundMapIter == m_soundMapMap.end() )
    {
        NGenFunc::PostDebugMsg( NGenFunc::FormatString(
            "Sound group can't be found (%s).", group ) );
        return m_null_sound;
    }

    auto iter = soundMapIter->second.find( soundID );
    if( iter == soundMapIter->second.end() )
    {
        NGenFunc::PostDebugMsg( NGenFunc::FormatString(
            "Sound ID can't be found (%s - %s).", group, soundID ) );
        return m_null_sound;
    }

    return iter->second;
}


//
//  DESC: Get a playlist directly
//
CPlayList & CSoundMgr::getPlayList( const std::string & group, const std::string & playLstID )
{
    auto playListMapIter = m_playListMapMap.find( group );
    if( playListMapIter != m_playListMapMap.end() )
    {
        auto iter = playListMapIter->second.find( playLstID );
        if( iter != playListMapIter->second.end() )
            return iter->second;
    }

    return m_null_playLst;
}


//
//  DESC: Get the sound a group and ID name: a playlist's sound played
//        last, or the individual sound. A script playlist throws.
//
CSound & CSoundMgr::getCurrentSound( const std::string & group, const std::string & soundID )
{
    CPlayList * pPlayList = findPlayList( group, soundID );
    return (pPlayList != nullptr) ? pPlayList->getCurrentSound() : getSound( group, soundID );
}


//
//  DESC: Play a sound. A playlist plays its next sound.
//
void CSoundMgr::play( const std::string & group, const std::string & soundID, bool loop, bool resetVolume )
{
    CPlayList * pPlayList = findPlayList( group, soundID );
    if( pPlayList != nullptr )
        pPlayList->play( loop, resetVolume );
    else
        getSound( group, soundID ).play( loop, resetVolume );
}


//
//  DESC: Pause, resume, or stop a sound. A script playlist freezes,
//        continues, or stops.
//
void CSoundMgr::pause( const std::string & group, const std::string & soundID )
{
    CPlayList * pPlayList = findPlayList( group, soundID );
    if( pPlayList != nullptr )
        pPlayList->pause();
    else
        getSound( group, soundID ).pause();
}

void CSoundMgr::resume( const std::string & group, const std::string & soundID )
{
    CPlayList * pPlayList = findPlayList( group, soundID );
    if( pPlayList != nullptr )
        pPlayList->resume();
    else
        getSound( group, soundID ).resume();
}

void CSoundMgr::stop( const std::string & group, const std::string & soundID )
{
    CPlayList * pPlayList = findPlayList( group, soundID );
    if( pPlayList != nullptr )
        pPlayList->stop();
    else
        getSound( group, soundID ).stop();
}


//
//  DESC: Set/Get volume for a sound
//
void CSoundMgr::setVolume( const std::string & group, const std::string & soundID, float volume )
{
    getCurrentSound( group, soundID ).setVolume( volume );
}

float CSoundMgr::getVolume( const std::string & group, const std::string & soundID )
{
    return getCurrentSound( group, soundID ).getVolume();
}


//
//  DESC: Fade a sound to the volume over time (ms)
//
void CSoundMgr::fadeTo( const std::string & group, const std::string & soundID, float volume, uint32_t time,
                        NDefs::ESoundFadeEnd endAction )
{
    getCurrentSound( group, soundID ).fadeTo( volume, time, endAction );
}


//
//  DESC: Is a sound playing? Is it paused?
//
bool CSoundMgr::isPlaying( const std::string & group, const std::string & soundID )
{
    CPlayList * pPlayList = findPlayList( group, soundID );
    return (pPlayList != nullptr) ? pPlayList->isPlaying() : getSound( group, soundID ).isPlaying();
}

bool CSoundMgr::isPaused( const std::string & group, const std::string & soundID )
{
    CPlayList * pPlayList = findPlayList( group, soundID );
    return (pPlayList != nullptr) ? pPlayList->isPaused() : getSound( group, soundID ).isPaused();
}


//
//  DESC: Crossfade from one sound to another over time (ms). Either
//        can be nullptr.
//
void CSoundMgr::crossfade( CSound * pFromSnd, CSound * pToSnd, uint32_t time,
                           NDefs::ESoundFadeEnd fromEndAction, bool loop )
{
    if( pFromSnd != nullptr )
        pFromSnd->fadeTo( 0.0f, time, fromEndAction );

    if( pToSnd != nullptr )
    {
        if( !pToSnd->isPlaying() )
            pToSnd->playOrResume( loop );

        pToSnd->fadeTo( pToSnd->getDefaultVolume(), time );
    }
}


//
//  DESC: Get the named channel, adding it the first time
//
CSoundChannel & CSoundMgr::getChannel( const std::string & channel )
{
    return m_channelMap[channel];
}


//
//  DESC: Make the sound the channel's sound, crossfading from the one
//        it has over time (ms)
//
void CSoundMgr::playOnChannel( const std::string & channel, CSound & sound, uint32_t time,
                               NDefs::ESoundFadeEnd fromEndAction, bool loop, bool reset )
{
    CSoundChannel & soundChannel = getChannel( channel );
    CSound * pOldSound = soundChannel.getSound();

    if( !sound.isTypeEnabled() )
    {
        // Type turned off: only make it the channel's sound, so it's the one
        // that plays when the type is turned back on. The old sound gets the
        // volume its fade-out would have left (0), so it fades in when it
        // comes back.
        if( (pOldSound != nullptr) && (pOldSound != &sound) )
            pOldSound->setVolume( 0.0f );
    }
    else
    {
        if( reset )
            sound.stop();

        if( (pOldSound != nullptr) && (pOldSound != &sound) )
        {
            crossfade( pOldSound, &sound, time, fromEndAction, loop );
        }
        else
        {
            if( !sound.isPlaying() )
                sound.playOrResume( loop );

            sound.fadeTo( sound.getDefaultVolume(), time );
        }
    }

    soundChannel.setSound( &sound );
}


//
//  DESC: Get/Set the channel's sound (nullptr when none)
//
CSound * CSoundMgr::getChannelSound( const std::string & channel ) const
{
    CSound * pSound = nullptr;

    auto iter = m_channelMap.find( channel );
    if( iter != m_channelMap.end() )
        pSound = iter->second.getSound();

    return pSound;
}

void CSoundMgr::setChannelSound( const std::string & channel, CSound * pSound )
{
    getChannel( channel ).setSound( pSound );
}


//
//  DESC: Forget the sounds saved in every channel, or in one channel
//
void CSoundMgr::clearChannelMemory()
{
    for( auto & iter : m_channelMap )
        iter.second.clearMemory();
}

void CSoundMgr::clearChannelMemory( const std::string & channel )
{
    auto iter = m_channelMap.find( channel );
    if( iter != m_channelMap.end() )
        iter->second.clearMemory();
}


//
//  DESC: Update timed sound behavior. Call once per frame.
//
void CSoundMgr::update()
{
    // Advance the running script playlists, unless pauseAll() stopped their
    // clocks. Their fades run on the audio thread.
    if( !m_allPaused )
    {
        const float elapsedTime = CHighResTimer::Instance().GetElapsedTime();

        for( auto & playLstMapIter : m_playListMapMap )
        {
            for( auto & playLstIter : playLstMapIter.second )
            {
                if( playLstIter.second.isRunning() )
                    playLstIter.second.update( elapsedTime );
            }
        }
    }
}


//
//  DESC: Stop a group: its running script playlists (and the sounds
//        they hold, in any group), its sounds, and the copies its
//        random and sequential playlists play
//
void CSoundMgr::stopGroup( const std::string & group )
{
    auto playLstMapIter = m_playListMapMap.find( group );
    if( playLstMapIter != m_playListMapMap.end() )
    {
        for( auto & playLstIter : playLstMapIter->second )
        {
            CPlayList & playList = playLstIter.second;

            // A random or sequential playlist plays its own copies
            if( !playList.isScript() )
            {
                for( CSound & sound : playList.getSounds() )
                    sound.stop();
            }
            else if( playList.isRunning() )
            {
                playList.stop();
            }
        }
    }

    auto soundMapIter = m_soundMapMap.find( group );
    if( soundMapIter != m_soundMapMap.end() )
    {
        for( auto & soundIter : soundMapIter->second )
            soundIter.second.stop();
    }
}


//
//  DESC: Pause the playing looping sounds of a group, such as when the
//        pause menu opens. The group's running script playlists freeze.
//
void CSoundMgr::pauseLoopingSounds( const std::string & group )
{
    // Playlists first: the sounds they pause aren't playing, so
    // pauseLooping() leaves them to the playlist
    auto playLstMapIter = m_playListMapMap.find( group );
    if( playLstMapIter != m_playListMapMap.end() )
    {
        for( auto & playLstIter : playLstMapIter->second )
        {
            CPlayList & playList = playLstIter.second;

            // A random or sequential playlist plays its own copies
            if( !playList.isScript() )
            {
                for( CSound & sound : playList.getSounds() )
                    sound.pauseLooping();
            }
            else if( playList.isRunning() )
            {
                playList.pause();
            }
        }
    }

    auto soundMapIter = m_soundMapMap.find( group );
    if( soundMapIter != m_soundMapMap.end() )
    {
        for( auto & soundIter : soundMapIter->second )
            soundIter.second.pauseLooping();
    }
}


//
//  DESC: Resume what pauseLoopingSounds() paused, unless it was stopped
//        or replayed since
//
void CSoundMgr::resumeLoopingSounds( const std::string & group )
{
    auto soundMapIter = m_soundMapMap.find( group );
    if( soundMapIter != m_soundMapMap.end() )
    {
        for( auto & soundIter : soundMapIter->second )
            soundIter.second.resumeLooping();
    }

    auto playLstMapIter = m_playListMapMap.find( group );
    if( playLstMapIter != m_playListMapMap.end() )
    {
        for( auto & playLstIter : playLstMapIter->second )
        {
            CPlayList & playList = playLstIter.second;

            if( !playList.isScript() )
            {
                for( CSound & sound : playList.getSounds() )
                    sound.resumeLooping();
            }
            else if( playList.isRunning() )
            {
                playList.resume();
            }
        }
    }
}


//
//  DESC: Is the group loaded?
//
bool CSoundMgr::isGroupLoaded( const std::string & group ) const
{
    return m_soundMapMap.contains( group );
}


//
//  DESC: Find a loaded sound, or nullptr when there's none
//
CSound * CSoundMgr::findSound( const std::string & group, const std::string & soundID )
{
    CSound * pSound = nullptr;

    auto soundMapIter = m_soundMapMap.find( group );
    if( soundMapIter != m_soundMapMap.end() )
    {
        auto iter = soundMapIter->second.find( soundID );
        if( iter != soundMapIter->second.end() )
            pSound = &iter->second;
    }

    return pSound;
}


//
//  DESC: Turn all sound on or off. Sounds already playing keep
//        playing; new plays and resumes are blocked while off.
//
void CSoundMgr::setEnabled( bool enabled )
{
    m_enabled = enabled;
}

bool CSoundMgr::isEnabled() const
{
    return m_enabled;
}


//
//  DESC: Turn one sound type on or off. Same rules as setEnabled().
//
void CSoundMgr::setTypeEnabled( NDefs::EMixBus type, bool enabled )
{
    if( type < NDefs::MIX_BUS_MAX )
        m_typeEnabled[type] = enabled;
}

bool CSoundMgr::isTypeEnabled( NDefs::EMixBus type ) const
{
    return (type < NDefs::MIX_BUS_MAX) && m_typeEnabled[type];
}


//
//  DESC: Pause, resume, or stop every sound of one type
//
void CSoundMgr::pauseType( NDefs::EMixBus type )
{
    CMixEngine::Instance().pauseBus( type );
}

void CSoundMgr::resumeType( NDefs::EMixBus type )
{
    CMixEngine::Instance().resumeBus( type );
}

void CSoundMgr::stopType( NDefs::EMixBus type )
{
    CMixEngine::Instance().stopBus( type );
}


//
//  DESC: Stream controls. These act on the music type.
//
bool CSoundMgr::isStreamPlaying() const
{
    return CMixEngine::Instance().isBusPlaying( NDefs::MUSIC );
}

bool CSoundMgr::isStreamPaused() const
{
    return CMixEngine::Instance().isBusPaused( NDefs::MUSIC );
}

void CSoundMgr::stopStream()
{
    stopType( NDefs::MUSIC );
}

void CSoundMgr::pauseStream()
{
    pauseType( NDefs::MUSIC );
}

void CSoundMgr::resumeStream()
{
    resumeType( NDefs::MUSIC );
}


//
//  DESC: Stop all playing sounds
//
void CSoundMgr::stopAllSound()
{
    CMixEngine::Instance().stopAll();
}


//
//  DESC: Pause all playing sounds
//
void CSoundMgr::pauseAll()
{
    CMixEngine::Instance().pauseAll();

    // Script clocks stop too, so no step starts while everything is paused
    m_allPaused = true;
}


//
//  DESC: Resume all sounds paused by pauseAll
//
void CSoundMgr::resumeAll()
{
    CMixEngine::Instance().resumeAll();
    m_allPaused = false;
}
