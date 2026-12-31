
//
//  FILE:  settings.cpp
//  DESC:  game settings class
//

// Physical component dependency
#include <utilities/settings.h>

// Game lib dependencies
#include <utilities/jsonparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/usersettings.h>

// Standard lib dependencies
#include <string>
#include <cstring>
#include <cmath>
#include <algorithm>

namespace
{
    //
    //  DESC: Read a whole number from a save node, or the default when
    //        it isn't set
    //
    int GetSaveInt( const NJsonParseHelper::Json & node, const char * pName, int defaultValue )
    {
        const auto iter = node.find( pName );
        if( (iter == node.end()) || !iter->is_number_integer() )
            return defaultValue;

        return iter->get<int>();
    }

    //
    //  DESC: Read a boolean from a save node, or the default when
    //        it isn't set
    //
    bool GetSaveBool( const NJsonParseHelper::Json & node, const char * pName, bool defaultValue )
    {
        const auto iter = node.find( pName );
        if( (iter == node.end()) || !iter->is_boolean() )
            return defaultValue;

        return iter->get<bool>();
    }
}

//
//  DESC: Constructor
//
CSettings::CSettings() :
    m_size(1024,768),
    m_deviceSize(1024,768),
    m_deviceSizeHalf(512,384),
    m_nativeAspectRatio(1024.f/768.f),
    m_resolution(1024,768),
    m_fullScreen(false),
    m_vSync(true),
    m_msaaSamples(1),
    m_hideDuringGamePlay(false),
    m_lockToWindow(false),
    m_gamePadStickDeadZone(0),
    m_soundEnabled(true),
    m_soundMusicEnabled(true),
    m_soundAmbientEnabled(true),
    m_soundDialogEnabled(true),
    m_soundEffectEnabled(true),
    m_viewAngle(45.f * (float)defs_DEG_TO_RAD),
    m_minZdist(5.f),
    m_maxZdist(1000.f),
    m_frequency(44100),
    m_soundChannels(2),
    m_chunkSize(1024),
    m_musicChannels(4),
    m_ambientChannels(0),
    m_dialogChannels(0),
    m_effectChannels(16)
{
}


//
//  DESC: destructor
//
CSettings::~CSettings()
{
}


//
//  DESC: Load settings data from a JSON file, as the JavaScript engine's
//        settings object with this engine's settings added
//
void CSettings::loadFromJSON( const std::string & filePath )
{
    const NJsonParseHelper::Json json = NJsonParseHelper::openFile( filePath );

    if( !json.is_object() )
    {
        throw NExcept::CCriticalException( "Settings Error!",
            NGenFunc::FormatString( "JSON settings is not an object (%s).", filePath.c_str() ) );
    }

    // Display resolution, the starting window size
    const NJsonParseHelper::Json * pDisplay = NJsonParseHelper::getOptionalObject( json, "display", filePath );
    if( pDisplay != nullptr )
    {
        const NJsonParseHelper::Json * pResolution = NJsonParseHelper::getOptionalObject( *pDisplay, "resolution", filePath );
        if( pResolution != nullptr )
        {
            m_size.w = (float)NJsonParseHelper::loadInt( *pResolution, "width", (int)m_size.w, 1, 32768, filePath );
            m_size.h = (float)NJsonParseHelper::loadInt( *pResolution, "height", (int)m_size.h, 1, 32768, filePath );
            m_fullScreen = NJsonParseHelper::loadBool( *pResolution, "fullscreen", m_fullScreen, filePath );
        }
    }

    const NJsonParseHelper::Json * pDevice = NJsonParseHelper::getOptionalObject( json, "device", filePath );
    if( pDevice != nullptr )
    {
        const NJsonParseHelper::Json * pCursor = NJsonParseHelper::getOptionalObject( *pDevice, "cursor", filePath );
        if( pCursor != nullptr )
        {
            m_hideDuringGamePlay = NJsonParseHelper::loadBool( *pCursor, "hideDuringGamePlay", m_hideDuringGamePlay, filePath );
            m_lockToWindow = NJsonParseHelper::loadBool( *pCursor, "lockToWindow", m_lockToWindow, filePath );
        }

        // The device (2D design) resolution, which sets the native aspect ratio
        const NJsonParseHelper::Json * pResolution = NJsonParseHelper::getOptionalObject( *pDevice, "resolution", filePath );
        if( pResolution != nullptr )
        {
            m_deviceSize.w = (float)NJsonParseHelper::loadInt( *pResolution, "width", (int)m_deviceSize.w, 1, 32768, filePath );
            m_deviceSize.h = (float)NJsonParseHelper::loadInt( *pResolution, "height", (int)m_deviceSize.h, 1, 32768, filePath );
        }

        const NJsonParseHelper::Json * pProjection = NJsonParseHelper::getOptionalObject( *pDevice, "projection", filePath );
        if( pProjection != nullptr )
        {
            m_minZdist = NJsonParseHelper::loadFloat( *pProjection, "minZDist", m_minZdist, 0.f, 1.0e9f, filePath );
            m_maxZdist = NJsonParseHelper::loadFloat( *pProjection, "maxZDist", m_maxZdist, 0.f, 1.0e9f, filePath );

            if( pProjection->contains( "view_angle" ) )
            {
                m_viewAngle = NJsonParseHelper::loadFloat( *pProjection, "view_angle", m_viewAngle, 0.f, 360.f, filePath );
                m_viewAngle *= (float)defs_DEG_TO_RAD;
            }
        }

        const NJsonParseHelper::Json * pBackbuffer = NJsonParseHelper::getOptionalObject( *pDevice, "backbuffer", filePath );
        if( pBackbuffer != nullptr )
            m_vSync = NJsonParseHelper::loadBool( *pBackbuffer, "VSync", m_vSync, filePath );

        // Multisample anti-aliasing: 1 (off), 2, 4, or 8
        const NJsonParseHelper::Json * pAntiAliasing = NJsonParseHelper::getOptionalObject( *pDevice, "antiAliasing", filePath );
        if( (pAntiAliasing != nullptr) && pAntiAliasing->contains( "msaa" ) )
        {
            const int msaa = NJsonParseHelper::loadInt( *pAntiAliasing, "msaa", m_msaaSamples, 1, 8, filePath );

            if( (msaa != 1) && (msaa != 2) && (msaa != 4) && (msaa != 8) )
            {
                throw NExcept::CCriticalException( "Settings Error!",
                    NGenFunc::FormatString( "<antiAliasing msaa> must be 1, 2, 4, or 8, not (%d).", msaa ) );
            }

            m_msaaSamples = msaa;
        }

        // The JavaScript engine's dead zone is a 0-1 fraction, this engine's a percentage
        const NJsonParseHelper::Json * pGamepad = NJsonParseHelper::getOptionalObject( *pDevice, "gamepad", filePath );
        if( (pGamepad != nullptr) && pGamepad->contains( "stickDeadZone" ) )
        {
            const float fraction = NJsonParseHelper::loadFloat( *pGamepad, "stickDeadZone", 0.f, 0.f, 1.f, filePath );
            m_gamePadStickDeadZone = (int)std::lround( fraction * 100.f );
        }
    }

    const NJsonParseHelper::Json * pSound = NJsonParseHelper::getOptionalObject( json, "sound", filePath );
    if( pSound != nullptr )
    {
        m_frequency = NJsonParseHelper::loadInt( *pSound, "frequency", m_frequency, 1000, 384000, filePath );
        m_soundChannels = NJsonParseHelper::loadInt( *pSound, "sound_channels", m_soundChannels, 1, 2, filePath );
        m_chunkSize = NJsonParseHelper::loadInt( *pSound, "chunksize", m_chunkSize, 1, 65536, filePath );

        // Mixer channels per sound type, kept within 0-255
        const NJsonParseHelper::Json * pChannels = NJsonParseHelper::getOptionalObject( *pSound, "channels", filePath );
        if( pChannels != nullptr )
        {
            m_musicChannels = std::clamp( NJsonParseHelper::loadInt( *pChannels, "music", m_musicChannels, 0, 255, filePath ), 0, 255 );
            m_ambientChannels = std::clamp( NJsonParseHelper::loadInt( *pChannels, "ambient", m_ambientChannels, 0, 255, filePath ), 0, 255 );
            m_dialogChannels = std::clamp( NJsonParseHelper::loadInt( *pChannels, "dialog", m_dialogChannels, 0, 255, filePath ), 0, 255 );
            m_effectChannels = std::clamp( NJsonParseHelper::loadInt( *pChannels, "effect", m_effectChannels, 0, 255, filePath ), 0, 255 );
        }
    }

    postLoad();

    // The windowed size the player picks in the settings menu
    m_resolution = m_size;

    calcRatio();
}


//
//  DESC: Finish a load: the aspect ratio from the device size, then the
//        player's choices from the save file
//
void CSettings::postLoad()
{
    // The native aspect ratio comes only from the device resolution, so the
    // window size, saved or resized, doesn't change the 2D layout
    m_nativeAspectRatio = m_deviceSize.w / m_deviceSize.h;
    m_deviceSizeHalf = m_deviceSize / 2.f;

    // The player's choices in the save file replace the defaults above
    CUserSettings::Instance().load();
    loadFromSaveFile();
}


//
//  DESC: Load the player's choices from the save file
//
void CSettings::loadFromSaveFile()
{
    const NJsonParseHelper::Json * pDisplay = CUserSettings::Instance().getNode("display");
    if( (pDisplay != nullptr) && pDisplay->is_object() )
    {
        const int width = GetSaveInt( *pDisplay, "width", 0 );
        const int height = GetSaveInt( *pDisplay, "height", 0 );

        // Keep the default for a size too small to use
        if( (width >= MIN_WINDOW_SIZE) && (height >= MIN_WINDOW_SIZE) )
            m_size = CSize<float>( width, height );

        m_fullScreen = GetSaveBool( *pDisplay, "fullscreen", m_fullScreen );
    }

    const NJsonParseHelper::Json * pGamepad = CUserSettings::Instance().getNode("gamepad");
    if( (pGamepad != nullptr) && pGamepad->is_object() )
    {
        const auto iter = pGamepad->find( "stickDeadZone" );
        if( (iter != pGamepad->end()) && iter->is_number() )
        {
            double fraction = iter->get<double>();
            if( iter->is_number_integer() )
                fraction /= 100.0;

            m_gamePadStickDeadZone = (int)std::lround( std::clamp( fraction, 0.0, 1.0 ) * 100.0 );
        }
    }

    const NJsonParseHelper::Json * pSound = CUserSettings::Instance().getNode("sound");
    if( (pSound != nullptr) && pSound->is_object() )
    {
        m_soundEnabled = GetSaveBool( *pSound, "enabled", m_soundEnabled );
        m_soundMusicEnabled = GetSaveBool( *pSound, "music", m_soundMusicEnabled );
        m_soundAmbientEnabled = GetSaveBool( *pSound, "ambient", m_soundAmbientEnabled );
        m_soundDialogEnabled = GetSaveBool( *pSound, "dialog", m_soundDialogEnabled );
        m_soundEffectEnabled = GetSaveBool( *pSound, "effect", m_soundEffectEnabled );
    }
}


//
//  DESC: Calculate the ratios
//
void CSettings::calcRatio()
{
    // Height and width screen ratio for perspective projection
    m_screenAspectRatio.w = m_size.w / m_size.h;
    m_screenAspectRatio.h = m_size.h / m_size.w;

    // Screen size divided by two
    m_size_half = m_size / 2.f;

    // Pre-calculate the aspect ratios for orthographic projection
    m_orthoAspectRatio.h = m_size.h / m_deviceSize.h;
    m_orthoAspectRatio.w = m_size.w / m_deviceSize.w;

    // Ratio for devices (mice) to correctly calculate movement
    // between the device height and actual height
    m_deviceRatio = m_deviceSize.h / m_size.h;
}


//
//  DESC: Get/Set game window size
//
const CSize<float> & CSettings::getSize() const
{
    return m_size;
}

void CSettings::setSize( const CSize<float> & size )
{
    m_size = size;
}

//
//  DESC: Get game window size / 2
//
const CSize<float> & CSettings::getSizeHalf() const
{
    return m_size_half;
}

//
//  DESC: Get the view angle
//
float CSettings::getViewAngle() const
{
    return m_viewAngle;
}

//
//  DESC: Get the minimum z distance
//
float CSettings::getMinZdist() const
{
    return m_minZdist;
}

//
//  DESC: Get the maximum z distance
//
float CSettings::getMaxZdist() const
{
    return m_maxZdist;
}

//
//  DESC: Get the device (2D design) size
//
const CSize<float> & CSettings::getDeviceSize() const
{
    return m_deviceSize;
}

//
//  DESC: Get half the device size
//
const CSize<float> & CSettings::getDeviceSizeHalf() const
{
    return m_deviceSizeHalf;
}

//
//  DESC: Height and width screen ratio for orthographic objects
//        The difference between screen and the default size
//
const CSize<float> & CSettings::getOrthoAspectRatio() const
{
    return m_orthoAspectRatio;
}

//
//  DESC: Height and width screen ratio for perspective projection
//
const CSize<float> & CSettings::getScreenAspectRatio() const
{
    return m_screenAspectRatio;
}

//
//  DESC: Get the screen ratio (ortho aspect ratio - legacy alias)
//
const CSize<float> & CSettings::getScreenRatio() const
{
    return m_orthoAspectRatio;
}

//
//  DESC: Get the device ratio
//
float CSettings::getDeviceRatio() const
{
    return m_deviceRatio;
}

//
//  DESC: Get the native aspect ratio (fixed at startup)
//
float CSettings::getNativeAspectRatio() const
{
    return m_nativeAspectRatio;
}

//
//  DESC: Get/Set VSync
//
bool CSettings::getVSync() const
{
    return m_vSync;
}

void CSettings::setVSync( bool value )
{
    m_vSync = value;
}

//
//  DESC: Get the multisample anti-aliasing samples per pixel (1 is off)
//
int CSettings::getMsaaSamples() const
{
    return m_msaaSamples;
}

//
//  DESC: Get/Set full screen
//
bool CSettings::getFullScreen() const
{
    return m_fullScreen;
}

void CSettings::setFullScreen( bool value )
{
    m_fullScreen = value;
}

//
//  DESC: Get/Set the windowed size the player picked. Full screen fills
//        the desktop instead.
//
const CSize<float> & CSettings::getResolution() const
{
    return m_resolution;
}

void CSettings::setResolution( const CSize<float> & size )
{
    m_resolution = size;
}

//
//  DESC: Get the developer-only cursor settings
//
bool CSettings::getHideDuringGamePlay() const
{
    return m_hideDuringGamePlay;
}

bool CSettings::getLockToWindow() const
{
    return m_lockToWindow;
}

//
//  DESC: Get/Set the gamepad stick dead zone, as a percentage
//
int CSettings::getGamePadStickDeadZone() const
{
    return m_gamePadStickDeadZone;
}

void CSettings::setGamePadStickDeadZone( int value )
{
    m_gamePadStickDeadZone = value;
}

//
//  DESC: Get/Set the master and per-type sound switches
//
bool CSettings::getSoundEnabled() const
{
    return m_soundEnabled;
}

void CSettings::setSoundEnabled( bool value )
{
    m_soundEnabled = value;
}

bool CSettings::getSoundMusicEnabled() const
{
    return m_soundMusicEnabled;
}

void CSettings::setSoundMusicEnabled( bool value )
{
    m_soundMusicEnabled = value;
}

bool CSettings::getSoundAmbientEnabled() const
{
    return m_soundAmbientEnabled;
}

void CSettings::setSoundAmbientEnabled( bool value )
{
    m_soundAmbientEnabled = value;
}

bool CSettings::getSoundDialogEnabled() const
{
    return m_soundDialogEnabled;
}

void CSettings::setSoundDialogEnabled( bool value )
{
    m_soundDialogEnabled = value;
}

bool CSettings::getSoundEffectEnabled() const
{
    return m_soundEffectEnabled;
}

void CSettings::setSoundEffectEnabled( bool value )
{
    m_soundEffectEnabled = value;
}

//
//  DESC: Get the sound device settings
//
int CSettings::getFrequency() const
{
    return m_frequency;
}

int CSettings::getSoundChannels() const
{
    return m_soundChannels;
}

int CSettings::getChunkSize() const
{
    return m_chunkSize;
}

//
//  DESC: Get the number of mixer channels for each sound type
//
int CSettings::getMusicChannelCount() const
{
    return m_musicChannels;
}

int CSettings::getAmbientChannelCount() const
{
    return m_ambientChannels;
}

int CSettings::getDialogChannelCount() const
{
    return m_dialogChannels;
}

int CSettings::getEffectChannelCount() const
{
    return m_effectChannels;
}

//
//  DESC: Save the player's choices (resolution, full screen, dead zone, and
//        sound switches) to the save file. settings.cfg is never written.
//
void CSettings::saveSettings()
{
    NJsonParseHelper::Json & displayNode = CUserSettings::Instance().replaceNode("display");
    displayNode["width"] = (int)m_resolution.w;
    displayNode["height"] = (int)m_resolution.h;
    displayNode["fullscreen"] = m_fullScreen;

    NJsonParseHelper::Json & gamepadNode = CUserSettings::Instance().replaceNode("gamepad");
    gamepadNode["stickDeadZone"] = m_gamePadStickDeadZone / 100.0;

    NJsonParseHelper::Json & soundNode = CUserSettings::Instance().replaceNode("sound");
    soundNode["enabled"] = m_soundEnabled;
    soundNode["music"] = m_soundMusicEnabled;
    soundNode["ambient"] = m_soundAmbientEnabled;
    soundNode["dialog"] = m_soundDialogEnabled;
    soundNode["effect"] = m_soundEffectEnabled;

    CUserSettings::Instance().save();
}
