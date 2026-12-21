
/************************************************************************
*    FILE NAME:       shared_utilities.as
*
*    DESCRIPTION:     General purpose shared utility scripts
*                     The keyword "shared" allows for only one copy to
*                     loaded and used among all modules
************************************************************************/

/************************************************************************
*    DESC:  Hold the script execution in time
************************************************************************/
shared void Hold( float time )
{
    do
    {
        time -= HighResTimer.getElapsedTime();

        Suspend();
    }
    while( time > 0 );
}

//
//  DESC: Wrap a delta to the shortest distance within a wrap span
//
shared float WrapDelta( float delta, float span )
{
    if( delta > span / 2.0f )
        delta -= span;
    else if( delta < -span / 2.0f )
        delta += span;

    return delta;
}

//
//  DESC: Random float in [minValue, maxValue)
//
shared float RandomArbitrary( float minValue, float maxValue )
{
    return RandFloat( minValue, maxValue );
}

//
//  DESC: Clamp a value between minValue and maxValue
//
shared float ClampValue( float value, float minValue, float maxValue )
{
    if( value < minValue )
        value = minValue;
    else if( value > maxValue )
        value = maxValue;

    return value;
}

//
//  DESC: Shuffle an int array in place (Fisher-Yates). With noRepeat, the
//        new first element isn't the old last one.
//
shared void ShuffleIntArray( array<int> @values, bool noRepeat = false )
{
    const uint len = values.length();
    if( len < 2 )
        return;

    const int oldLast = values[len - 1];

    for( uint i = len - 1; i > 0; --i )
    {
        const uint j = uint( RandInt( 0, int(i) ) );
        const int temp = values[i];
        values[i] = values[j];
        values[j] = temp;
    }

    if( noRepeat && (values[0] == oldLast) )
    {
        const uint j = 1 + uint( RandInt( 0, int(len - 2) ) );
        values[0] = values[j];
        values[j] = oldLast;
    }
}

//
//  DESC: Pausable game timer with a settable interval, like the JavaScript
//        engine's Timer. expired() advances it by the frame time.
//
shared class CGameTimer
{
    double mInterval = 0;
    double mElapsed = 0;
    bool mPaused = false;
    bool mDisabled = false;
    bool mDisableValue = false;

    //
    //  DESC: Construct a timer, optionally already expired
    //
    CGameTimer( double interval = 0, bool startExpired = false )
    {
        mInterval = interval;
        if( startExpired )
            setExpired();
    }

    //
    //  DESC: Pause the timer (it stops counting until resume())
    //
    void pause()
    {
        if( !mPaused && !mDisabled )
            mPaused = true;
    }

    //
    //  DESC: Resume a paused timer
    //
    void resume()
    {
        if( mPaused && !mDisabled )
            mPaused = false;
    }

    //
    //  DESC: Restart the timer, optionally with a new interval. Re-enables it.
    //
    void reset( double interval = -1 )
    {
        if( interval >= 0 )
            mInterval = interval;

        mElapsed = 0;
        mDisabled = false;
        mPaused = false;
    }

    //
    //  DESC: Make the timer expired now
    //
    void setExpired()
    {
        mElapsed = mInterval;
    }

    //
    //  DESC: Set the interval and restart
    //
    void set( double interval )
    {
        mInterval = interval;
        reset();
    }

    //
    //  DESC: Has the timer expired? Advances unless paused/disabled.
    //  RET: true when elapsed passes the interval
    //
    bool expired( bool resetOnExpire = false, bool disableOnExpire = false )
    {
        if( mDisabled )
            return mDisableValue;

        bool result = false;

        if( !mPaused )
        {
            mElapsed += HighResTimer.getElapsedTime();

            if( mElapsed > mInterval )
            {
                result = true;

                if( resetOnExpire )
                    reset();

                if( disableOnExpire )
                    mDisabled = true;
            }
        }

        return result;
    }

    //
    //  DESC: Get the elapsed time, capped at the interval
    //
    double getElapsedTime()
    {
        if( !mPaused )
            mElapsed += HighResTimer.getElapsedTime();

        return (mElapsed > mInterval) ? mInterval : mElapsed;
    }

    //
    //  DESC: Disable or enable the timer
    //
    void disable( bool disabled = true )
    {
        mDisabled = disabled;
    }

    bool isDisabled() const { return mDisabled; }
    bool isPaused() const { return mPaused; }

    //
    //  DESC: Value returned by expired() while disabled
    //
    void setDisableValue( bool value )
    {
        mDisableValue = value;
    }

    void setInterval( double interval ) { mInterval = interval; }
    double getInterval() const { return mInterval; }
}

//
//  DESC: Build the script state-map key for a node from its runtime id
//
shared string MakeNodeStateKey( CNode @node )
{
    if( node is null )
        return "0";

    return formatInt( int(node.getUniqueId()) );
}
