
//
//  FILE:  settings.cpp
//  DESC:  game settings class
//

// Physical component dependency
#include <utilities/settings.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/savefile.h>

// Standard lib dependencies
#include <string>
#include <cstring>
#include <cmath>
#include <algorithm>

//
//  DESC: Constructor
//
CSettings::CSettings() :
    m_size(1024,768),
    m_default_size(1024,768),
    m_nativeAspectRatio(1024.f/768.f),
    m_resolution(1024,768),
    m_fullScreen(false),
    m_vSync(true),
    m_msaaSamples(1),
    m_gamePadStickDeadZone(0),
    m_viewAngle(45.f),
    m_minZdist(5.f),
    m_maxZdist(1000.f),
    m_projectionType(NDefs::EPT_PERSPECTIVE),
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
//  DESC: Load settings data from xml file
//
void CSettings::loadFromXML( const std::string & filePath )
{
    // this open and parse the XML file:
    const XMLNode mainNode = NParseHelper::openFile( filePath.c_str(), "settings" );

    if( !mainNode.isEmpty() )
    {
        const XMLNode displayListNode = mainNode.getChildNode("display");
        if( !displayListNode.isEmpty() )
        {
            // Get the attributes from the "resolution" node
            const XMLNode resolutionNode = displayListNode.getChildNode("resolution");
            if( !resolutionNode.isEmpty() )
            {
                m_size.w = std::atoi(resolutionNode.getAttribute("width"));
                m_size.h = std::atoi(resolutionNode.getAttribute("height"));

                if( resolutionNode.isAttributeSet("fullscreen") )
                    m_fullScreen = ( std::strcmp( resolutionNode.getAttribute("fullscreen"), "true" ) == 0 );
            }

            // Get the attributes from the "defaultHeight" node
            const XMLNode defResNode = displayListNode.getChildNode("defaultHeight");
            if( !defResNode.isEmpty() )
            {
                m_default_size.h = std::atof(defResNode.getAttribute("height"));
            }
        }

        // Set the native aspect ratio once from the settings file's resolution.
        // The player's saved resolution doesn't change the 2D layout.
        m_nativeAspectRatio = m_size.w / m_size.h;

        const XMLNode deviceNode = mainNode.getChildNode("device");
        if( !deviceNode.isEmpty() )
        {
            // Get the gamepad dead zone default
            const XMLNode joypadNode = deviceNode.getChildNode("joypad");
            if( !joypadNode.isEmpty() && joypadNode.isAttributeSet("stickDeadZone") )
                m_gamePadStickDeadZone = std::atoi(joypadNode.getAttribute("stickDeadZone"));

            // Get the projection info
            const XMLNode projectionNode = deviceNode.getChildNode("projection");
            if( !projectionNode.isEmpty() )
            {
                if( projectionNode.isAttributeSet("minZDist") )
                    m_minZdist = std::atof(projectionNode.getAttribute("minZDist"));

                if( projectionNode.isAttributeSet("maxZDist") )
                    m_maxZdist = std::atof(projectionNode.getAttribute("maxZDist"));

                if( projectionNode.isAttributeSet("view_angle") )
                    m_viewAngle = std::atof(projectionNode.getAttribute("view_angle"));

                if( projectionNode.isAttributeSet("projectType") &&
                    std::strcmp( projectionNode.getAttribute("projectType"), "orthographic" ) == 0 )
                    m_projectionType = NDefs::EPT_ORTHOGRAPHIC;
            }

            // Convert to radians
            m_viewAngle *= (float)defs_DEG_TO_RAD;

            // Get the VSync setting from the backbuffer node
            const XMLNode backBufferNode = deviceNode.getChildNode("backbuffer");
            if( !backBufferNode.isEmpty() )
            {
                if( backBufferNode.isAttributeSet("VSync") )
                    m_vSync = ( std::strcmp( backBufferNode.getAttribute("VSync"), "true" ) == 0 );
            }

            // Multisample anti-aliasing: 1 (off), 2, 4, or 8
            const XMLNode antiAliasingNode = deviceNode.getChildNode("antiAliasing");
            if( !antiAliasingNode.isEmpty() && antiAliasingNode.isAttributeSet("msaa") )
            {
                const std::string msaa( antiAliasingNode.getAttribute("msaa") );

                if( (msaa != "1") && (msaa != "2") && (msaa != "4") && (msaa != "8") )
                    throw NExcept::CCriticalException( "Settings Error!",
                        NGenFunc::FormatString( "<antiAliasing msaa> must be 1, 2, 4, or 8, not (%s).", msaa.c_str() ) );

                m_msaaSamples = std::stoi( msaa );
            }
        }

        const XMLNode soundNode = mainNode.getChildNode("sound");
        if( !soundNode.isEmpty() )
        {
            if( soundNode.isAttributeSet("frequency") )
                m_frequency = std::atoi(soundNode.getAttribute("frequency"));

            if( soundNode.isAttributeSet("sound_channels") )
                m_soundChannels = std::atoi(soundNode.getAttribute("sound_channels"));

            if( soundNode.isAttributeSet("chunksize") )
                m_chunkSize = std::atoi(soundNode.getAttribute("chunksize"));

            // Mixer channels per sound type, kept within 0-255
            const XMLNode channelsNode = soundNode.getChildNode("channels");
            if( !channelsNode.isEmpty() )
            {
                if( channelsNode.isAttributeSet("music") )
                    m_musicChannels = std::clamp(std::atoi(channelsNode.getAttribute("music")), 0, 255);

                if( channelsNode.isAttributeSet("ambient") )
                    m_ambientChannels = std::clamp(std::atoi(channelsNode.getAttribute("ambient")), 0, 255);

                if( channelsNode.isAttributeSet("dialog") )
                    m_dialogChannels = std::clamp(std::atoi(channelsNode.getAttribute("dialog")), 0, 255);

                if( channelsNode.isAttributeSet("effect") )
                    m_effectChannels = std::clamp(std::atoi(channelsNode.getAttribute("effect")), 0, 255);
            }
        }

        // The player's choices in the save file replace the defaults above
        CSaveFile::Instance().load();
        loadFromSaveFile();
    }

    // The windowed size the player picks in the settings menu
    m_resolution = m_size;

    calcRatio();
}


//
//  DESC: Load the player's choices from the save file
//
void CSettings::loadFromSaveFile()
{
    const XMLNode displayNode = CSaveFile::Instance().getNode("display");
    if( !displayNode.isEmpty() )
    {
        const int width = displayNode.isAttributeSet("width") ? std::atoi(displayNode.getAttribute("width")) : 0;
        const int height = displayNode.isAttributeSet("height") ? std::atoi(displayNode.getAttribute("height")) : 0;

        // Keep the default for a size too small to use
        if( (width >= MIN_WINDOW_SIZE) && (height >= MIN_WINDOW_SIZE) )
            m_size = CSize<float>( width, height );

        if( displayNode.isAttributeSet("fullscreen") )
            m_fullScreen = ( std::strcmp( displayNode.getAttribute("fullscreen"), "true" ) == 0 );
    }

    const XMLNode gamepadNode = CSaveFile::Instance().getNode("gamepad");
    if( !gamepadNode.isEmpty() && gamepadNode.isAttributeSet("stickDeadZone") )
        m_gamePadStickDeadZone = std::atoi(gamepadNode.getAttribute("stickDeadZone"));
}


//
//  DESC: Calculate the ratios
//
void CSettings::calcRatio()
{
    // Height and width screen ratio for perspective projection
    m_screenAspectRatio.w = m_size.w / m_size.h;
    m_screenAspectRatio.h = m_size.h / m_size.w;

    // NOTE: The default width is based on the current aspect ratio, rounded
    // to the nearest pixel so 2D art draws 1:1 when the window is the default height
    m_default_size.w = std::floor((m_screenAspectRatio.w * m_default_size.h) + 0.5f);

    // Get half the size for use with screen boundaries
    m_default_size_half = m_default_size / 2.f;

    // Screen size divided by two
    m_size_half = m_size / 2.f;

    // Pre-calculate the aspect ratios for orthographic projection
    m_orthoAspectRatio.h = m_size.h / m_default_size.h;
    m_orthoAspectRatio.w = m_size.w / m_default_size.w;

    // Ratio for devices (mice) to correctly calculate movement
    // between the default height and actual height
    m_deviceRatio = m_default_size.h / m_size.h;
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
//  DESC: Get the default size
//
const CSize<float> & CSettings::getDefaultSize() const
{
    return m_default_size;
}

//
//  DESC: Get the default size in half
//
const CSize<float> & CSettings::getDefaultSizeHalf() const
{
    return m_default_size_half;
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
//  DESC: Get the projection type
//
NDefs::EProjectionType CSettings::getProjectionType() const
{
    return m_projectionType;
}

//
//  DESC: Save the player's choices (resolution, full screen, and dead zone)
//        to the save file. settings.cfg is never written.
//
void CSettings::saveSettings()
{
    XMLNode displayNode = CSaveFile::Instance().replaceNode("display");
    displayNode.addAttribute( "width", std::to_string((int)m_resolution.w).c_str() );
    displayNode.addAttribute( "height", std::to_string((int)m_resolution.h).c_str() );
    displayNode.addAttribute( "fullscreen", m_fullScreen ? "true" : "false" );

    XMLNode gamepadNode = CSaveFile::Instance().replaceNode("gamepad");
    gamepadNode.addAttribute( "stickDeadZone", std::to_string(m_gamePadStickDeadZone).c_str() );

    CSaveFile::Instance().save();
}
