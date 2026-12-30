
//
//  FILE:  menusettings.as
//  DESC:  The sound check boxes of the settings menu. Each init script
//         shows the saved setting, and each execute script saves the new
//         one and applies it to the sound manager.
//

//
//  DESC: Show the saved master sound setting
//
void SoundCheckBox_InitStatus( uiControl &control )
{
    control.setToggleState( Settings.getSoundEnabled() );
}

//
//  DESC: Save the master sound setting, and enable or disable the rest
//
void SoundCheckBox_execute( uiControl &control )
{
    const bool enabled = control.getToggleState();

    Settings.setSoundEnabled( enabled );
    Settings.saveSettings();

    CMenu @menu = MenuMgr.getMenu( "settings_menu" );

    if( enabled )
    {
        menu.getControl( "sound_effect_check_box" ).changeState( NControlState::INACTIVE );
        menu.getControl( "sound_music_check_box" ).changeState( NControlState::INACTIVE );
        menu.getControl( "sound_dialog_check_box" ).changeState( NControlState::INACTIVE );

        // The engine sound manager has explicit switches where JavaScript
        // reads the saved sound settings each time it plays.
        SoundMgr.setEnabled( true );
        SoundMgr.play( "(music)", "LOOP_Synthetic_Humanity", true );
    }
    else
    {
        menu.getControl( "sound_effect_check_box" ).changeState( NControlState::DISABLE );
        menu.getControl( "sound_music_check_box" ).changeState( NControlState::DISABLE );
        menu.getControl( "sound_dialog_check_box" ).changeState( NControlState::DISABLE );

        SoundMgr.setEnabled( false );
        SoundMgr.stopGroup( "(music)" );
    }
}

//
//  DESC: Show the saved sound effects setting
//
void SoundEffectCheckBox_InitStatus( uiControl &control )
{
    if( !Settings.getSoundEnabled() )
        control.changeState( NControlState::DISABLE );

    control.setToggleState( Settings.getSoundEffectEnabled() );
}

//
//  DESC: Save and apply the sound effects setting
//
void SoundEffectCheckBox_execute( uiControl &control )
{
    Settings.setSoundEffectEnabled( control.getToggleState() );
    Settings.saveSettings();
    SoundMgr.setTypeEnabled( NDefs::EFFECT, control.getToggleState() );
}

//
//  DESC: Show the saved music setting
//
void SoundMusicCheckBox_InitStatus( uiControl &control )
{
    if( !Settings.getSoundEnabled() )
        control.changeState( NControlState::DISABLE );

    control.setToggleState( Settings.getSoundMusicEnabled() );
}

//
//  DESC: Save the music setting, and start or stop the menu music
//
void SoundMusicCheckBox_execute( uiControl &control )
{
    const bool enabled = control.getToggleState();

    Settings.setSoundMusicEnabled( enabled );
    Settings.saveSettings();
    SoundMgr.setTypeEnabled( NDefs::MUSIC, enabled );

    if( enabled )
        SoundMgr.play( "(music)", "LOOP_Synthetic_Humanity", true );
    else
        SoundMgr.stopGroup( "(music)" );
}

//
//  DESC: Show the saved dialog setting
//
void SoundDialogCheckBox_InitStatus( uiControl &control )
{
    if( !Settings.getSoundEnabled() )
        control.changeState( NControlState::DISABLE );

    control.setToggleState( Settings.getSoundDialogEnabled() );
}

//
//  DESC: Save and apply the dialog setting
//
void SoundDialogCheckBox_execute( uiControl &control )
{
    Settings.setSoundDialogEnabled( control.getToggleState() );
    Settings.saveSettings();
    SoundMgr.setTypeEnabled( NDefs::DIALOG, control.getToggleState() );
}
