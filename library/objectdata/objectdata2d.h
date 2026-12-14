//
//  FILE:  objectdata2d.h
//  DESC:  Class that holds a 2D object data for
//

#ifndef __object_data_2d_h__
#define __object_data_2d_h__

// Standard lib dependencies
#include <string>
#include <utility>

// Game lib dependencies
#include <common/point.h>
#include <objectdata/iobjectdata.h>
#include <objectdata/objectvisualdata2d.h>
#include <objectdata/objectphysicsdata2d.h>
#include <objectdata/objectcollisiondata2d.h>
#include <utilities/xmlParser.h>
//#include <2d/objectscriptdata2d.h>

// Forward Declarations
struct XMLNode;

class CObjectData2D : public iObjectData
{
public:

    // Constructor/Destructor
    CObjectData2D();
    CObjectData2D( const CObjectData2D & obj );
    ~CObjectData2D();

    // Load the object data from the passed in node
    void loadFromXML( const XMLNode & xmlNode, const std::string & group, const std::string & name );

    // Create the objects from data
    void createFromData( const std::string & group );

    // Access functions for the visual data
    const CObjectVisualData2D & getVisualData() const;

    // Is this 2D data?
    bool Is2D() const override
    { return true; }

    // Access functions for the physics data
    const CObjectPhysicsData2D & getPhysicsData() const;

    // Access functions for the collision data
    const CObjectCollisionData2D & getCollisionData() const;

    // Access functions for the data name
    const std::string & GetName() const override;

    // Access functions for the data group
    const std::string & GetGroup() const override;

    // Access functions for the size
    const CSize<int> & getSize() const;
    
    // Access functions for the scale
    const CPoint<float> & GetScale() const;

    // Access functions for the radius
    float GetRadius() const;

    // Access functions for the radius squared
    float GetRadiusSquared() const;

    // Is the generation type font
    bool IsGenTypeFont() const;

private:

    // Name the object in load errors
    std::string getContext() const;

private:

    // Visual data of the object
    CObjectVisualData2D m_visualData;

    // Physics data of the object
    CObjectPhysicsData2D m_physicsData;

    // Collision data of the object
    CObjectCollisionData2D m_collisionData;

    // The name of the object data
    std::string m_name;

    // The group the object data is in
    std::string m_group;

    // The initial size of the object
    CSize<int> m_size;

    // The initial scale of the object
    CPoint<float> m_scale;

    // Square rooted and un-square rooted radius
    float m_radius;
    float m_radiusSquared;
};

#endif
