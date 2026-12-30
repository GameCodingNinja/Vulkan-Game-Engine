
//
//  FILE:  shared_visual_utilities.as
//  DESC:  General purpose shared utility scripts
//         The keyword "shared" allows for only one copy to
//         loaded and used among all modules
//

namespace NVisualUtils
{
    //
    //  DESC: Color to the final color in time (coroutine form of the
    //        JavaScript ColorTo/FadeTo script object)
    //
    shared void ColorTo( float time, CColor &in final, CVisual &in visual )
    {
        CColor current = visual.getAdditiveColor();
        CColor inc = (final - current) / time;

        while( true )
        {
            time -= HighResTimer.getElapsedTime();

            if( time < 0 )
            {
                visual.setAdditiveColor( final );
                break;
            }

            current += inc * HighResTimer.getElapsedTime();
            visual.setAdditiveColor( current );
            Suspend();
        }
    }
}