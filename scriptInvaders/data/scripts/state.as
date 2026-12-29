
//
//  FILE:  state.as
//  DESC:  Scripts for the game states
//

//
//  DESC: Fade the screen, dispatching the start and complete state events
//        with the fade type, as the JavaScript game's ScreenFade does
//
void ScreenFade( float current, float final, float time, int fadeType )
{
    CVisual visual;

    CColor currentColor( current, current, current, 1 );
    visual.setAdditiveColor( currentColor );

    const bool fadeIn = (final > current);
    if( fadeIn )
        DispatchEvent( NStateDefs::ESE_FADE_IN_START, fadeType );
    else
        DispatchEvent( NStateDefs::ESE_FADE_OUT_START, fadeType );

    CColor finalColor( final, final, final, 1 );
    NVisualUtils::ColorTo( time, finalColor, visual );

    if( fadeIn )
        DispatchEvent( NStateDefs::ESE_FADE_IN_COMPLETE, fadeType );
    else
        DispatchEvent( NStateDefs::ESE_FADE_OUT_COMPLETE, fadeType );
}


//
//  DESC: Hold on black, then fade the startup screen in
//
void State_StartUpFadeIn()
{
    // PORT: The JavaScript startup fade runs as soon as the loop starts;
    //       the port keeps the 250 ms black hold (OQ8) before the 500 ms fade.
    Hold( 250 );

    ScreenFade( 0, 1, 500, NStateDefs::ESE_FADE_GAME_STATE_CHANGE );
}


//
//  DESC: Fade the screen in from black
//
void State_FadeIn()
{
    ScreenFade( 0, 1, 500, NStateDefs::ESE_FADE_GAME_STATE_CHANGE );
}


//
//  DESC: Fade the screen out to black
//
void State_FadeOut()
{
    ScreenFade( 1, 0, 500, NStateDefs::ESE_FADE_GAME_STATE_CHANGE );
}
