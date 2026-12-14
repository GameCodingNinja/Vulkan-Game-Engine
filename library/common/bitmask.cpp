
//
//  FILE:  bitmask.cpp
//  DESC:  Class to handle a bit mask
//

// Physical component dependency
#include <common/bitmask.h>

//
//  DESC: Constructer
//
CBitmask::CBitmask()
    : bitmask(0)
{
}

CBitmask::CBitmask( const uint args )
    : bitmask(args)
{
}


//
//  DESC: Add the passed in parameters to the bitmask
//  PARAM: const uint args - parameters to Add
//
void CBitmask::Add( const uint args )
{
    bitmask |= args;

}


//
//  DESC: Remove the passed in parameters from the bitmask
//  PARAM: const uint args - parameters to remove
//
void CBitmask::Remove( const uint args )
{
    bitmask &= args ^ -1;

}


//
//  DESC: Remove all parameters except for the ones passed in
//  PARAM: const uint args - parameters to not remove
//
void CBitmask::RemoveAllExcept( const uint args )
{
    bitmask &= args;

}


//
//  DESC: Set the bitmask to zero
//
void CBitmask::Clear()
{
    bitmask = 0;

}


//
//  DESC: Check if one of the passed in parameters is set
//  PARAM: const uint args - parameters to check
//
bool CBitmask::IsSet( const uint args ) const
{
    return (bitmask & args) != 0;

}


//
//  DESC: Check if all of the passed in parameters are set
//  PARAM: const uint args - parameters to check
//
bool CBitmask::AreAllSet( const uint args ) const
{
    return (bitmask & args) == args;

}


//
//  DESC: Get a copy of the bitmask including the past in parameters
//  PARAM: const uint args - parameters to set
//
const uint CBitmask::GetIncluding( const uint args ) const
{
    return bitmask | args;

}


//
//  DESC: Get a copy of the bitmask excluding the past in parameters
//  PARAM: const uint args - parameters to remove
//
const uint CBitmask::GetExcluding( const uint args ) const
{
    return bitmask & (args ^ -1);

}


//
//  DESC: Overloaded assignment operator
//  PARAM: const uint value - value to set to
//
void CBitmask::operator = ( const uint value )
{
    bitmask = value;

}

