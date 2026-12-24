
//
//  FILE:  settings.h
//  DESC:  game settings class
//

#pragma once

// Standard lib dependencies
#include <string>

// Game lib dependencies
#include <common/size.h>
#include <common/defs.h>

class CSettings
{
public:

    // Get the instance of the singleton class
    static CSettings & Instance()
    {
        static CSettings settings;
        return settings;
    }

    // The smallest window width or height a save file can set
    static constexpr int MIN_WINDOW_SIZE = 320;

    // Save the player's choices (resolution, full screen, dead zone, and
    // sound switches) to the save file
    void saveSettings();

    // Load settings data from a JSON file, then the player's choices from
    // the save file
    void loadFromJSON( const std::string & filePath );

    // Get game window size
    const CSize<float> & getSize() const;
    const CSize<float> & getSizeHalf() const;

    // Get the device (2D design) size from settings.cfg, which sets the native aspect ratio
    const CSize<float> & getDeviceSize() const;
    const CSize<float> & getDeviceSizeHalf() const;
    void setSize( const CSize<float> & size );

    // Get the view angle
    float getViewAngle() const;

    // Get the minimum z distance
    float getMinZdist() const;

    // Get the maximum z distance
    float getMaxZdist() const;

    // Height and width screen ratio for orthographic objects
    const CSize<float> & getOrthoAspectRatio() const;

    // Height and width screen ratio for perspective projection
    const CSize<float> & getScreenAspectRatio() const;

    // Get the screen ratio (ortho aspect ratio)
    const CSize<float> & getScreenRatio() const;

    // Get ratios
    float getDeviceRatio() const;

    // Get the native aspect ratio (fixed at startup, never changes)
    float getNativeAspectRatio() const;

    // Get/Set VSync
    bool getVSync() const;
    void setVSync( bool value );

    // Get the multisample anti-aliasing samples per pixel (1 is off)
    int getMsaaSamples() const;

    // Get/Set full screen
    bool getFullScreen() const;
    void setFullScreen( bool value );

    // Get/Set the windowed size the player picked. getSize() is the current window size.
    const CSize<float> & getResolution() const;
    void setResolution( const CSize<float> & size );

    // Get the developer-only cursor settings (loaded from settings.json)
    bool getHideDuringGamePlay() const;
    bool getLockToWindow() const;

    // Get/Set the gamepad stick dead zone, as a percentage
    int getGamePadStickDeadZone() const;
    void setGamePadStickDeadZone( int value );

    // Get/Set the master and per-type sound switches
    bool getSoundEnabled() const;
    void setSoundEnabled( bool value );

    bool getSoundMusicEnabled() const;
    void setSoundMusicEnabled( bool value );

    bool getSoundAmbientEnabled() const;
    void setSoundAmbientEnabled( bool value );

    bool getSoundDialogEnabled() const;
    void setSoundDialogEnabled( bool value );

    bool getSoundEffectEnabled() const;
    void setSoundEffectEnabled( bool value );

    // Get the sound device settings
    int getFrequency() const;
    int getSoundChannels() const;
    int getChunkSize() const;

    // Get the number of mixer channels for each sound type
    int getMusicChannelCount() const;
    int getAmbientChannelCount() const;
    int getDialogChannelCount() const;
    int getEffectChannelCount() const;

    // Calculate the ratio
    void calcRatio();

private:

    // Constructor
    CSettings();

    // Destructor
    virtual ~CSettings();

    // Load the player's choices from the save file
    void loadFromSaveFile();

    // Finish a load: the aspect ratio from the device size, then the
    // player's choices from the save file
    void postLoad();

private:

    // with and height of game window
    CSize<float> m_size;
    CSize<float> m_size_half;

    // Device (2D design) size and half of it
    CSize<float> m_deviceSize;
    CSize<float> m_deviceSizeHalf;

    // Height and width screen ratio for perspective projection
    CSize<float> m_screenAspectRatio;

    // Pre-calculated aspect ratios for orthographic projection
    CSize<float> m_orthoAspectRatio;

    // Ratio for devices (mice) to correctly calculate movement
    // between the device height and actual height
    float m_deviceRatio;

    // Native aspect ratio (w/h) from the device resolution — never changes
    float m_nativeAspectRatio;

    // The windowed size the player picked
    CSize<float> m_resolution;

    // Full screen flag loaded from file
    bool m_fullScreen;

    // VSync flag
    bool m_vSync;

    // Multisample anti-aliasing samples per pixel (1 is off)
    int m_msaaSamples;

    // Developer-only cursor settings
    bool m_hideDuringGamePlay;
    bool m_lockToWindow;

    // Gamepad stick dead zone, as a percentage
    int m_gamePadStickDeadZone;

    // Master and per-type sound switches
    bool m_soundEnabled;
    bool m_soundMusicEnabled;
    bool m_soundAmbientEnabled;
    bool m_soundDialogEnabled;
    bool m_soundEffectEnabled;

    // view angle
    float m_viewAngle;

    // minimum Z distance
    float m_minZdist;

    // maximum Z distance
    float m_maxZdist;

    // Sound device settings
    int m_frequency;
    int m_soundChannels;
    int m_chunkSize;

    // Mixer channels for each sound type
    int m_musicChannels;
    int m_ambientChannels;
    int m_dialogChannels;
    int m_effectChannels;

};
