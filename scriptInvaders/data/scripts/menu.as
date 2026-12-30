
//
//  FILE:  menu.as
//  DESC:  Scripts for controlling and animating the menu interface,
//         from the Vulkan engine's menu.as
//

/************************************************************************
*    DESC:  Menu transition in script
************************************************************************/
void Menu_TransIn( CMenu & menu )
{
    menu.setAlpha( 0.f );
    menu.setVisible( true );
    
    AlphaTo( 250, 1.f, menu );
    
    DispatchEvent( NMenuEvent::TRANS_IN, NTransCode::END, menu );
}


/************************************************************************
*    DESC:  Menu transition out script
************************************************************************/
void Menu_TransOut( CMenu & menu )
{
    menu.setVisible( true );

    AlphaTo( 250, 0.f, menu );

    DispatchEvent( NMenuEvent::TRANS_OUT, NTransCode::END, menu );
}


/************************************************************************
*    DESC:  Menu function to fade the alpha
************************************************************************/
void AlphaTo( float time, float final, CMenu & menu )
{
    float current = menu.getAlpha();
    float inc = (final - current) / time;

    while( true )
    {
        time -= HighResTimer.getElapsedTime();

        if( time < 0 )
        {
            menu.setAlpha( final );
            break;
        }

        current += inc * HighResTimer.getElapsedTime();
        menu.setAlpha( current );
        Suspend();
    }
}


/************************************************************************
*    DESC:  Menu transition in script, shown at once
************************************************************************/
void Menu_Show( CMenu & menu )
{
    menu.setAlpha( 1.f );
    menu.setVisible( true );

    DispatchEvent( NMenuEvent::TRANS_IN, NTransCode::END, menu );
}


/************************************************************************
*    DESC:  Menu transition out script, hidden at once
************************************************************************/
void Menu_Hide( CMenu & menu )
{
    menu.setAlpha( 1.f );
    menu.setVisible( false );

    DispatchEvent( NMenuEvent::TRANS_OUT, NTransCode::END, menu );
}



/************************************************************************
*    DESC:  Sound to play when the menu control becomes active
************************************************************************/
void Control_OnActive( uiControl & control )
{
    SoundMgr.play( "(menu)", "active" );
}


/************************************************************************
*    DESC:  Sound to play when the menu control is selected
************************************************************************/
void Control_OnSelect( uiControl & control )
{
    SoundMgr.play( "(menu)", "select" );
}


/************************************************************************
*    DESC:  Script for setting the look of the disabled state
************************************************************************/
void Control_Disabled( CSprite & sprite )
{
    CColor color = sprite.getDefaultColor();
    color.transformHSV( 0, 0, 1 );

    sprite.setColor( color );
}


/************************************************************************
*    DESC:  Script for setting the look of the inactive state
************************************************************************/
void Control_Inactive( CSprite & sprite )
{
    sprite.setDefaultColor();
}


/************************************************************************
*    DESC:  Script for setting the look of the hidden state
************************************************************************/
void Control_Hidden( CSprite & sprite )
{
    sprite.setVisible( false );
}


/************************************************************************
*    DESC:  Script for animating the look of the active state
************************************************************************/
void Ctrl_Active( CSprite & sprite, float hiHSV, float lowHSV )
{
    sprite.setVisible( true );

    CColor hiColor = sprite.getDefaultColor();
    hiColor.transformHSV( 0, 1, hiHSV );

    CColor lowColor = sprite.getDefaultColor();
    lowColor.transformHSV( 0, 1, lowHSV );

    while(true)
    {
        NSpriteUtils::ColorTo( 500, hiColor, sprite );
        Suspend();
        NSpriteUtils::ColorTo( 500, lowColor, sprite );
        Suspend();
    }
}

void Control_Active( CSprite & sprite )
{
    Ctrl_Active( sprite, 1.3, .5 );
}

void Control_Solid_Active( CSprite & sprite )
{
    Ctrl_Active( sprite, 1.1, .5 );
}


/************************************************************************
*    DESC:  Script for animating the look of the selected state
************************************************************************/
void Ctrl_Selected( CSprite & sprite, float hiHSV, float lowHSV )
{
    sprite.setVisible( true );

    CColor hiColor = sprite.getDefaultColor();
    hiColor.transformHSV( 0, 1, hiHSV );

    CColor lowColor = sprite.getDefaultColor();
    lowColor.transformHSV( 0, 1, lowHSV );

    sprite.setColor( hiColor );

    NSpriteUtils::ColorTo( 120, lowColor, sprite );
    Suspend();
    NSpriteUtils::ColorTo( 100, hiColor, sprite );
}


/************************************************************************
*    DESC:  Animates the selected state and sends a message
************************************************************************/
void Control_Selected_Dispatch_Exe( CSprite & sprite )
{
    Ctrl_Selected( sprite, 1.7, .6 );

    sprite.setColor( sprite.getDefaultColor() );

    DispatchEvent( NMenuEvent::SELECT_EXECUTE );
}

void Control_Selected_Dispatch_Exe_Act( CSprite & sprite )
{
    Ctrl_Selected( sprite, 1.7, .6 );

    sprite.setColor( sprite.getDefaultColor() );

    DispatchEvent( NMenuEvent::SELECT_EXECUTE );
    DispatchEvent( NMenuEvent::REACTIVATE );
}

void Control_Selected_Visible( CSprite & sprite )
{
    Ctrl_Selected( sprite, 1.7, .6 );

    sprite.setColor( sprite.getDefaultColor() );
}


/************************************************************************
*    DESC:  Animates the selected state for solid
************************************************************************/
void Control_Solid_Selected_visible( CSprite & sprite )
{
    Ctrl_Selected( sprite, 1.5, .6 );

    sprite.setColor( sprite.getDefaultColor() );
}

void Control_Selected( CSprite & sprite )
{
    Ctrl_Selected( sprite, 1.7, .6 );

    sprite.setVisible( false );
}

void Control_Solid_Selected( CSprite & sprite )
{
    Ctrl_Selected( sprite, 1.5, .6 );

    sprite.setVisible( false );
}


/************************************************************************
*    DESC:  Animates the selected state and sets final color to white
************************************************************************/
void Control_Selected_frame_highlight( CSprite & sprite )
{
    Ctrl_Selected( sprite, 1.7, .6 );

    sprite.setColor( 1, 1, 1, 1 );
}


/************************************************************************
*    DESC:  Fast display of selected state
************************************************************************/
void Ctrl_Fast_Selected( CSprite & sprite, float hiHSV )
{
    sprite.setVisible( true );

    CColor hiColor = sprite.getDefaultColor();
    hiColor.transformHSV( 0, 1, hiHSV );

    sprite.setColor( hiColor );
}

// The JavaScript fast-selected scripts decrement 80 ms on each update and
// finish on the frame it drops below zero, without an extra frame like Hold.
void FastSelectedHold()
{
    float time = 80;

    while( true )
    {
        time -= HighResTimer.getElapsedTime();

        if( time < 0 )
            return;

        Suspend();
    }
}

void Control_Fast_Face_Selected_Act( CSprite & sprite )
{
    Ctrl_Fast_Selected( sprite, 1.7 );

    FastSelectedHold();

    sprite.setDefaultColor();

    DispatchEvent( NMenuEvent::REACTIVATE );
}

void Control_Fast_Face_Selected_Exe_Act( CSprite & sprite )
{
    Ctrl_Fast_Selected( sprite, 1.7 );

    FastSelectedHold();

    sprite.setDefaultColor();

    DispatchEvent( NMenuEvent::SELECT_EXECUTE );
    DispatchEvent( NMenuEvent::REACTIVATE );
}

void Control_Fast_Selected( CSprite & sprite )
{
    Ctrl_Fast_Selected( sprite, 1.7 );

    FastSelectedHold();

    sprite.setVisible( false );
}

void Control_Fast_Solid_Selected( CSprite & sprite )
{
    Ctrl_Fast_Selected( sprite, 1.7 );

    FastSelectedHold();

    sprite.setVisible( false );
}

void Control_slider_btn_Selected( CSprite & sprite )
{
    Ctrl_Fast_Selected( sprite, 1.7 );
}
