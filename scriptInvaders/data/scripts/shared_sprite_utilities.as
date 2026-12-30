
/************************************************************************
*    FILE NAME:       shared_sprite_utilities.as
*
*    DESCRIPTION:     General purpose shared utility scripts
*                     The keyword "shared" allows for only one copy to
*                     loaded and used among all modules
************************************************************************/

namespace NSpriteUtils
{
    /************************************************************************
    *    DESC:  Color to the final color in time (coroutine form of the
    *           JavaScript ColorTo/FadeTo script object)
    ************************************************************************/
    shared void ColorTo( float time, CColor &in final, CSprite & sprite )
    {
        CColor current = sprite.getColor();
        CColor inc = (final - current) / time;

        while( true )
        {
            time -= HighResTimer.getElapsedTime();

            if( time < 0 )
            {
                sprite.setColor( final );
                break;
            }

            current += inc * HighResTimer.getElapsedTime();
            sprite.setColor( current );
            Suspend();
        }
    }


    /************************************************************************
    *    DESC:  Alpha to the final alpha (coroutine form of the JavaScript
    *           fade timer)
    ************************************************************************/
    shared void AlphaTo( float time, float final, CSprite & sprite )
    {
        // Convert from RGB value to normalized value
        if( final > 1.5 )
            final *= 0.00390625f;

        float current = sprite.getAlpha();
        float inc = (final - current) / time;

        while( true )
        {
            time -= HighResTimer.getElapsedTime();

            if( time < 0 )
            {
                sprite.setAlpha( final );
                break;
            }

            current += inc * HighResTimer.getElapsedTime();
            sprite.setAlpha( current );
            Suspend();
        }
    }
}