
//
//  FILE:  objectdata2d.cpp
//  DESC:  Class that holds a 2D object data for
//

// Physical component dependency
#include <objectdata/objectdata2d.h>

// Standard lib dependencies
#include <math.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/genfunc.h>

//
//  DESC: Constructer
//
CObjectData2D::CObjectData2D()
    : m_scale(1,1,1),
      m_radius(0),
      m_radiusSquared(0)
{
}


//
//  DESC: Copy Constructer
//
CObjectData2D::CObjectData2D( const CObjectData2D & obj )
{
    *this = obj;

}


//
//  DESC: destructer
//
CObjectData2D::~CObjectData2D()
{
    // NOTE: Nothing should ever be deleted here
}


//
//  DESC: Load the object data from the passed in node
//
void CObjectData2D::loadFromXML( const XMLNode & xmlNode, const std::string & group, const std::string & name )
{
    m_name = name;
    m_group = group;

    // Load the scale
    m_scale = NParseHelper::loadScale( xmlNode );

    // Load the size
    m_size = NParseHelper::loadSize( xmlNode );

    // Load the visual data
    m_visualData.loadFromXML( xmlNode );

    // Load the physics data. The body overrides the default's and the
    // fixtures update the default's in order.
    m_physicsData.loadFromXML( xmlNode, getContext() );

    // Load the collision data. An object's <collision> replaces the default's.
    m_collisionData.loadFromXML( xmlNode, getContext() );

}


//
//  DESC: Create the objects from data
//
void CObjectData2D::createFromData( const std::string & group )
{
    // Create the visuales
    m_visualData.createFromData( group, m_size );

    // Calculate the radii
    m_radiusSquared = pow((float)m_size.w / 2, 2) + pow((float)m_size.h / 2, 2);
    m_radius = sqrt( m_radiusSquared );

    // Put the collision shapes in model space
    m_collisionData.createFromData( m_size, getContext() );

    // Check the physics fixtures and put their verts in model space
    m_physicsData.createFromData( m_size, getContext() );

}


//
//  DESC: Name the object in load errors
//
std::string CObjectData2D::getContext() const
{
    return NGenFunc::FormatString( "Object (%s, %s)", m_group, m_name.empty() ? std::string("(default)") : m_name );

}


//
//  DESC: Access functions for the visual data
//
const CObjectVisualData2D & CObjectData2D::getVisualData() const 
{
    return m_visualData;

}


//
//  DESC: Access functions for the physics data
//
const CObjectPhysicsData2D & CObjectData2D::getPhysicsData() const 
{
    return m_physicsData;

}


//
//  DESC: Access functions for the collision data
//
const CObjectCollisionData2D & CObjectData2D::getCollisionData() const
{
    return m_collisionData;

}


//
//  DESC: Access functions for the data name
//
const std::string & CObjectData2D::GetName() const 
{
    return m_name;

}


//
//  DESC: Access functions for the data group
//
const std::string & CObjectData2D::GetGroup() const 
{
    return m_group;

}


//
//  DESC: Access functions for the size
//
const CSize<int> & CObjectData2D::getSize() const 
{
    return m_size;

}


//
//  DESC: Access functions for the scale
//
const CPoint<float> & CObjectData2D::GetScale() const 
{
    return m_scale;

}


//
//  DESC: Access functions for the radius
//
float CObjectData2D::GetRadius() const 
{
    return m_radius;

}


//
//  DESC: Access functions for the radius squared
//
float CObjectData2D::GetRadiusSquared() const 
{
    return m_radiusSquared;

}


//
//  DESC: Is the generation type font
//
bool CObjectData2D::IsGenTypeFont() const 
{
    return m_visualData.getGenerationType() == NDefs::EGT_FONT;

}
