//
//  FILE NAME:  deadzoneslider.as
//

final class CDeadZoneSlider
{
    // control handle
    uiControl @mControl;

    //
    //  Constructor
    //
    CDeadZoneSlider( uiControl & control )
    {
        @mControl = control;
    }

    //
    //  Has this button changed?
    //
    bool hasChanged()
    {
        return int(mControl.getSliderPosValue()) != Settings.getGamePadStickDeadZone();
    }

    //
    //  Set the dead zone value
    //
    void setGamePadStickDeadZone()
    {
        Settings.setGamePadStickDeadZone( int(mControl.getSliderPosValue()) );
    }
};

CDeadZoneSlider @gDeadZoneSlider;

//
//  Handle init status of dead zone slider
//
void DeadZoneSlider_InitStatus( uiControl & control )
{
    @gDeadZoneSlider = CDeadZoneSlider( control );

    // JavaScript stores stickDeadZone as a 0-1 fraction and sets the slider
    // to stickDeadZone * 100. This engine's Settings stores the 0-70 percent.
    control.setSliderPosValue( float(Settings.getGamePadStickDeadZone()) );
}

//
//  Handle execute of dead zone slider
//
void DeadZoneSlider_execute( uiControl & control )
{
    // JavaScript truncates the slider value and stores it as a 0-1 fraction.
    // This engine's Settings stores the truncated 0-70 percent.
    Settings.setGamePadStickDeadZone( int(control.getSliderPosValue()) );
    Settings.saveSettings();
    gApplyBtn.enableIfChanged();
}
