//
//  FILE:  utilityscripts.as
//  DESC:  Shared utility scripts ported from the JavaScript game's
//         utilityscripts.js: FadeTo, ColorTo, and ScreenFade.
//

//
//  DESC: Fade a value to the final value in time. A timer, not a
//        coroutine, so starting it doesn't allocate.
//
class FadeTo
{
    float value = 0;
    float final = 0;
    float time = 0;
    float inc = 0;

    //
    //  DESC: Init the timer for use
    //
    void init( float start, float finalValue, float fadeTime )
    {
        value = start;
        final = finalValue;
        time = fadeTime;
        inc = (final - start) / time;
    }

    //
    //  DESC: Step the value
    //  RET: bool - true when the time is up (the value is then final)
    //
    bool execute()
    {
        time -= HighResTimer.getElapsedTime();

        if( time < 0 )
        {
            value = final;
            return true;
        }

        value += inc * HighResTimer.getElapsedTime();

        return false;
    }
}

//
//  DESC: Color to the final color in time. A timer, not a coroutine, so
//        starting it doesn't allocate.
//
class ColorTo
{
    CColor value;
    CColor inc;
    CColor final;
    float time = 0;

    //
    //  DESC: Init the timer for use
    //
    void init( CColor start, CColor finalColor, float fadeTime )
    {
        time = fadeTime;
        value = start;
        final = finalColor;
        inc = (finalColor - start) / time;
    }

    //
    //  DESC: Step the color
    //  RET: bool - true when the time is up (the color is then final)
    //
    bool execute()
    {
        time -= HighResTimer.getElapsedTime();

        if( time < 0 )
        {
            value = final;
            return true;
        }

        value += inc * HighResTimer.getElapsedTime();

        return false;
    }
}

//
//  DESC: Fade the screen through the additive color and dispatch the
//        fade start/complete events with the fade type as the event code.
//  PARAM: float current - starting additive value
//         float finalValue - ending additive value
//         float time - fade duration in milliseconds
//         int fadeType - event code, such as ESE_FADE_GAME_STATE_CHANGE
//
void ScreenFade( float current, float finalValue, float time, int fadeType )
{
    FadeTo fadeTo;
    fadeTo.init( current, finalValue, time );

    bool started = false;

    while( true )
    {
        if( !started )
        {
            started = true;

            if( fadeTo.inc > 0 )
                DispatchEvent( NStateDefs::ESE_FADE_IN_START, fadeType );
            else
                DispatchEvent( NStateDefs::ESE_FADE_OUT_START, fadeType );
        }

        const bool result = fadeTo.execute();

        CVisual visual;
        visual.setAdditiveColor( CColor( fadeTo.value, fadeTo.value, fadeTo.value, 1.0f ) );

        if( result )
        {
            if( fadeTo.inc > 0 )
                DispatchEvent( NStateDefs::ESE_FADE_IN_COMPLETE, fadeType );
            else
                DispatchEvent( NStateDefs::ESE_FADE_OUT_COMPLETE, fadeType );

            break;
        }

        Suspend();
    }
}
