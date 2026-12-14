
//
//  FILE:  iobjectdata.h
//  DESC:  iObjectData Interface
//

#ifndef __iobject_data_h__
#define __iobject_data_h__

// Standard lib dependencies
#include <string>

class iObjectData
{
public:

    // Constructor
    iObjectData(){}

    // Destructor
    virtual ~iObjectData(){}

    // Is this 2D data?
    virtual bool Is2D() const
    { return false; }

    // Is this 3D data?
    virtual bool Is3D() const
    { return false; }

    // Get the name of the data
    virtual const std::string & GetName() const = 0;

    // Get the group the data is in
    virtual const std::string & GetGroup() const = 0;
};

#endif
