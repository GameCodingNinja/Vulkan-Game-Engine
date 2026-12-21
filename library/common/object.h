//
//  FILE:  object.h
//  DESC:  object class
//

#pragma once

// Game lib dependencies
#include <common/size.h>
#include <common/point.h>
#include <common/bitmask.h>
#include <common/matrix.h>
#include <script/scripttable.h>
#include <script/scriptcomponent.h>
#include <script/scriptref.h>

// Standard lib dependencies
#include <cstdint>
#include <string>
#include <string_view>
#include <span>

// Forward declaration(s)
struct XMLNode;
class CNode;

class CObject
{
public:

    enum
    {
        // No parameters
        NONE                = 0x00,

        // Transform parameters
        TRANSLATE           = 0x01,
        ROTATE              = 0x02,
        SCALE               = 0x04,
        CENTER_POINT        = 0x08,
        CROP_OFFSET         = 0x10,

        // Translate parameters
        TRANSFORM           = 0x20,
        WAS_TRANSFORMED     = 0x40,

        // Visible bit
        VISIBLE             = 0x100,
    };
    
    CObject();
    virtual ~CObject();

    CObject(const CObject&) = delete;
    CObject& operator=(const CObject&) = delete;

    // Load the visibility and transform data from node
    void loadTransFromXML( const XMLNode & xmlNode );

    // Set/Get the object's position
    virtual void setPos( const CPoint<float> & position );
    virtual void setPos( float x = 0, float y = 0, float z = 0 );
    const CPoint<float> & getPos() const;

    // Increment the object's position
    virtual void incPos( const CPoint<float> & position );
    virtual void incPos( float x = 0, float y = 0, float z = 0 );

    // Invert the object's position
    void invertPos();

    // Set/Get the object's rotation
    // NOTE: Rotation is stored as radians
    void setRot( const CPoint<float> & rotation, bool convertToRadians = true );
    void setRot( float x = 0, float y = 0, float z = 0, bool convertToRadians = true );
    const CPoint<float> & getRot() const;

    // Increment the object's rotation
    // NOTE: Rotation is stored as radians
    void incRot( const CPoint<float> & rotation, bool convertToRadians = true );
    void incRot( float x = 0, float y = 0, float z = 0, bool convertToRadians = true );

    // Set the object's scale
    void setScale( const CPoint<float> & scale );
    void setScale( float x = 1, float y = 1, float z = 1 );

    // Increment the object's scale
    void incScale( const CPoint<float> & scale );
    void incScale( float x = 1, float y = 1, float z = 1 );

    // Get the object's scale
    const CPoint<float> & getScale() const;
    
    // Set/Get the object's center position
    void setCenterPos( const CPoint<float> & position );
    void setCenterPos( float x = 0, float y = 0, float z = 0 );
    const CPoint<float> & getCenterPos() const;
    
    // Set the object's crop offset
    void setCropOffset( const CSize<int16_t> & offset );

    // Set the object's visibility
    void setVisible( bool value = true );

    // Is the object visible
    bool isVisible() const;

    // Set/Get the node that owns this object as its payload. Null when the
    // object isn't in a node. CNode::setPayload() sets it.
    void setNode( CNode * pNode );
    CNode * getNode() const;

    // Get the counted script handle proxy, made on the first request
    CScriptRef<CObject> * getScriptRef();

public: // script related members

    // Load the scripts of a node's <scriptList>. Fixed keys take the index of
    // their position, for prepare( index ). A script without a group attribute
    // uses defaultGroup. Context names the object in load errors.
    void loadScriptFromXML(
        const XMLNode & xmlNode,
        const std::string & defaultGroup,
        const std::string & context,
        std::span<const std::string_view> fixedKeys = {} );

    // Get the script table
    const CScriptTable & getScriptTable() const;

    // Prepare the scripts flagged prepareOnInit
    void prepareOnInit();

    // Prepare a script by index or key. A script receives this object as its
    // first argument; the event form also passes the type and code. The extra
    // parameter forms pass the object followed by those script parameters.
    // Returns false when there's no script.
    bool prepare( size_t index );
    bool prepare( size_t index, uint type, int code );
    bool prepare( size_t index, std::span<const CScriptParam> params );
    bool prepare( std::string_view key );
    bool prepare( std::string_view key, std::span<const CScriptParam> params );

    // Stop a script if it's running and recycle it, or also restart it
    bool stopAndRecycle( std::string_view key );
    bool stopAndRestart( std::string_view key );

    // Stop all the scripts and recycle them
    void resetAndRecycle();

    // Run the active scripts
    void update();

protected: // script related members

    // The object a script receives as its first argument: the counted
    // proxy. A type whose script handles aren't counted passes itself.
    virtual void * getScriptArg();

public: // transform related members
    
    // Copy the transform to the passed in object
    void copyTransform( const CObject * pObject );
    
    // Get the parameters
    CBitmask & getParameters();

    // Transform - One call for those objects that don't have parents
    virtual void transform();
    virtual void transform( const CObject & object );

    // Get the object's matrix
    const CMatrix & getMatrix() const;

    // Transform a point by the object's matrix
    CPoint<float> transformPoint( const CPoint<float> & point ) const;
    
    // Get the object's rotation matrix
    virtual const CMatrix & getRotMatrix() const;
    virtual CMatrix & getRotMatrix();

    // Was this object transformed?
    bool wasTranformed() const;

    // Force the transform
    void forceTransform();
    
    // Get the object's translated position
    const CPoint<float> & getTransPos() const;
    
    // Use a point to set a column - used for 3d physics
    virtual void setRotMatrixColumn( const int col, const float x, const float y, const float z ){};

protected: // transform related members

    // Transform the object in local space
    void transformLocal( CMatrix & matrix );
    
    // Apply the scale
    virtual void applyScale( CMatrix & matrix );

    // Apply the rotation
    virtual void applyRotation( CMatrix & matrix );

protected:
    
    // Bitmask settings to record if the object needs to be transformed
    CBitmask m_parameters;

    // Local position
    CPoint<float> m_pos;

    // Local Rotation stored in radians
    CPoint<float> m_rot;

    // Local scale
    CPoint<float> m_scale;
    
    // The center point. Point of rotation
    // This is used for defining a different center point
    CPoint<float> m_centerPos;
    
    // Offset due to a sprite sheet crop.
    CSize<int16_t> m_cropOffset;

    // Translated position
    CPoint<float> m_transPos;

    // The node that owns this object as its payload, or null. Not owned.
    CNode * m_pNode;

    // The scripts and their running contexts
    CScriptTable m_scriptTable;
    CScriptComponent m_scriptComponent;

    // Script handle proxy, null until a script asks for the object.
    // Detached in destructor.
    CScriptRef<CObject> * m_pScriptRef;

protected: // transform related members

    // local matrix
    CMatrix m_matrix;
};
