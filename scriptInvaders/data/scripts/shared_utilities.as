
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
//  DESC: Random int in [minValue, maxValue] (JS genFunc.randomInt)
//
shared int randomInt( int minValue, int maxValue )
{
    if( maxValue <= minValue )
        return minValue;

    return minValue + int( RandomArbitrary( 0, float( maxValue - minValue + 1 ) ) );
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
        const uint j = uint( randomInt( 0, int(i) ) );
        const int temp = values[i];
        values[i] = values[j];
        values[j] = temp;
    }

    if( noRepeat && (values[0] == oldLast) )
    {
        const uint j = 1 + uint( randomInt( 0, int(len - 2) ) );
        values[0] = values[j];
        values[j] = oldLast;
    }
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
