
//
//  FILE:  state.as
//  DESC:  Scripts for the game states
//

//
//  DESC: Hold on black, then fade the startup screen in
//
void State_StartUpFadeIn()
{
    CVisual visual;

    CColor current(0,0,0,1);
    visual.setAdditiveColor( current );

    Hold( 250 );

    CColor final(1,1,1,1);
    NVisualUtils::ColorTo( 500, final, visual );

    DispatchEvent( NStateDefs::ESE_FADE_IN_COMPLETE );
}


//
//  DESC: Fade the screen in from black
//
void State_FadeIn()
{
    CVisual visual;

    CColor current(0,0,0,1);
    visual.setAdditiveColor( current );

    CColor final(1,1,1,1);
    NVisualUtils::ColorTo( 500, final, visual );

    DispatchEvent( NStateDefs::ESE_FADE_IN_COMPLETE );
}


//
//  DESC: Fade the screen out to black
//
void State_FadeOut()
{
    CVisual visual;

    CColor current(0,0,0,1);
    NVisualUtils::ColorTo( 500, current, visual );

    DispatchEvent( NStateDefs::ESE_FADE_OUT_COMPLETE );
}
