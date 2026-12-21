//
//  FILE:  object.cpp
//  DESC:  object class
//

// Physical component dependency
#include <common/object.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <common/defs.h>
#include <script/scriptparam.h>

// AngelScript lib dependencies
#include <angelscript.h>

// Standard lib dependencies
#include <array>

//
//  DESC: Constructor / Destructor
//
CObject::CObject() :
    m_parameters(VISIBLE),
    m_scale(1,1,1),
    m_pNode(nullptr),
    m_pScriptRef(nullptr)
{
}

CObject::~CObject()
{
    // Script handles kept past this point read null
    if( m_pScriptRef != nullptr )
    {
        m_pScriptRef->detach();
        m_pScriptRef = nullptr;
    }
}

//
//  DESC: Load the visibility and transform data from node
//
void CObject::loadTransFromXML( const XMLNode & xmlNode )
{
    bool loadedFlag;

    // Visible unless the node says otherwise
    if( xmlNode.isAttributeSet( "visible" ) )
        setVisible( NParseHelper::loadBool( xmlNode, "visible", true, xmlNode.getName() ) );

    CPoint<float> pos = NParseHelper::loadPosition( xmlNode, loadedFlag );
    if( loadedFlag )
        CObject::setPos( pos );

    CPoint<float> rot = NParseHelper::loadRotation( xmlNode, loadedFlag );
    if( loadedFlag )
        setRot( rot );

    CPoint<float> scale = NParseHelper::loadScale( xmlNode, loadedFlag );
    if( loadedFlag )
        setScale( scale );
}

//
//  DESC: Get the object's position
//
const CPoint<float> & CObject::getPos() const
{
    return m_pos;
}

//
//  DESC: Set the object's position
//
void CObject::setPos( const CPoint<float> & position )
{
    m_parameters.Add( TRANSLATE | TRANSFORM );

    m_pos = position;
}

void CObject::setPos( float x, float y, float z )
{
    m_parameters.Add( TRANSLATE | TRANSFORM );

    m_pos.set( x, y, z );
}

//
//  DESC: Inc the object's float position
//
void CObject::incPos( const CPoint<float> & position )
{
    m_parameters.Add( TRANSLATE | TRANSFORM );

    m_pos += position;
}

void CObject::incPos( float x, float y, float z )
{
    m_parameters.Add( TRANSLATE | TRANSFORM );

    m_pos.inc( x, y, z );
}

//
//  DESC: Invert the object's position
//
void CObject::invertPos()
{
    m_pos.invert();
}

//
//  DESC: Set the object's rotation
//  NOTE: Rotation is stored as radians
//
void CObject::setRot( const CPoint<float> & rotation, bool convertToRadians )
{
    m_parameters.Add( ROTATE | TRANSFORM );

    if( convertToRadians )
        m_rot = rotation * defs_DEG_TO_RAD;
    else
        m_rot = rotation;
}

void CObject::setRot( float x, float y, float z, bool convertToRadians )
{
    m_parameters.Add( ROTATE | TRANSFORM );
    
    if( convertToRadians )
        m_rot.set( x * defs_DEG_TO_RAD, y * defs_DEG_TO_RAD, z * defs_DEG_TO_RAD );
    else
        m_rot.set( x, y, z );
}

//
//  DESC: Inc the pre-translation matrix
//  NOTE: Rotation is stored as radians
//
void CObject::incRot( const CPoint<float> & rotation, bool convertToRadians )
{
    m_parameters.Add( ROTATE | TRANSFORM );

    if( convertToRadians )
        m_rot += rotation * defs_DEG_TO_RAD;
    else
        m_rot += rotation;

    m_rot.cap(360.0f * defs_DEG_TO_RAD);
}

void CObject::incRot( float x, float y, float z, bool convertToRadians )
{
    m_parameters.Add( ROTATE | TRANSFORM );
    
    if( convertToRadians )
        m_rot.inc( x * defs_DEG_TO_RAD, y * defs_DEG_TO_RAD, z * defs_DEG_TO_RAD );
    else
        m_rot.inc( x, y, z );
}

//
//  DESC: Get the object's rotation in radians
//  NOTE: Rotation is stored as radians
//
const CPoint<float> & CObject::getRot() const
{
    return m_rot;
}

//
//  DESC: Set the object's scale
//
void CObject::setScale( const CPoint<float> & scale )
{
    m_parameters.Add( SCALE | TRANSFORM );

    m_scale = scale;
}

void CObject::setScale( float x, float y, float z )
{
    m_parameters.Add( SCALE | TRANSFORM );

    m_scale.set( x, y, z );
}

//
//  DESC: Inc the object's scale
//
void CObject::incScale( const CPoint<float> & scale )
{
    m_parameters.Add( SCALE | TRANSFORM );

    m_scale += scale;
}

void CObject::incScale( float x, float y, float z )
{
    m_parameters.Add( SCALE | TRANSFORM );

    m_scale.inc( x, y, z );
}

//
//  DESC: Get the object's scale
//
const CPoint<float> & CObject::getScale() const
{
    return m_scale;
}

//
//  DESC: Get the object's center position
//
const CPoint<float> & CObject::getCenterPos() const
{
    return m_centerPos;
}

//
//  DESC: Set the object's center position
//
void CObject::setCenterPos( const CPoint<float> & position )
{
    m_parameters.Add( CENTER_POINT | TRANSFORM );

    m_centerPos = position;
}

void CObject::setCenterPos( float x, float y, float z )
{
    m_parameters.Add( CENTER_POINT | TRANSFORM );

    m_centerPos.set( x, y, z );
}

//
//  DESC: Set the object's crop offset
//
void CObject::setCropOffset( const CSize<int16_t> & offset )
{
    if( !m_centerPos.isEmpty() || !offset.isEmpty() )
    {
        m_parameters.Add( CROP_OFFSET | TRANSFORM );

        m_cropOffset = offset;
    }
}

//
//  DESC: Set the object visible
//
void CObject::setVisible( bool value )
{
    if( value )
        m_parameters.Add( VISIBLE );
    else
        m_parameters.Remove( VISIBLE );
}

//
//  DESC: Is the object visible
//
bool CObject::isVisible() const
{
    return m_parameters.IsSet( VISIBLE );
}

//
//  DESC: Set/Get the node that owns this object as its payload
//
void CObject::setNode( CNode * pNode )
{
    m_pNode = pNode;
}

CNode * CObject::getNode() const
{
    return m_pNode;
}

//
//  DESC: Get the counted script handle proxy, made on the first request
//  RET: CScriptRef<CObject> * - the object's proxy
//
CScriptRef<CObject> * CObject::getScriptRef()
{
    if( m_pScriptRef == nullptr )
        m_pScriptRef = new CScriptRef<CObject>( this );

    return m_pScriptRef;
}

//
//  DESC: Get the object a script receives as its first argument
//  RET: void * - the counted proxy
//
void * CObject::getScriptArg()
{
    return getScriptRef();
}

//
//  DESC: Load the scripts of a node's <scriptList>
//
void CObject::loadScriptFromXML(
    const XMLNode & xmlNode,
    const std::string & defaultGroup,
    const std::string & context,
    std::span<const std::string_view> fixedKeys )
{
    m_scriptTable.loadFromXML( xmlNode, defaultGroup, context, fixedKeys );
}

//
//  DESC: Get the script table
//
const CScriptTable & CObject::getScriptTable() const
{
    return m_scriptTable;
}

//
//  DESC: Prepare the scripts flagged prepareOnInit
//
void CObject::prepareOnInit()
{
    for( size_t i = 0; i < m_scriptTable.size(); ++i )
    {
        if( m_scriptTable.get( i ).prepareOnInit )
            prepare( i );
    }
}

//
//  DESC: Prepare a script by index. It receives this object.
//
bool CObject::prepare( size_t index )
{
    bool result = false;

    if( index < m_scriptTable.size() )
    {
        const CScriptTable::SScript & rScript = m_scriptTable.get( index );
        if( rScript.pFunc != nullptr )
        {
            const CScriptParam param( getScriptArg() );
            m_scriptComponent.prepare( rScript.pFunc, std::span( &param, 1 ) );

            // Run it once now; a script that doesn't suspend finishes here
            if( rScript.forceUpdate )
                m_scriptComponent.update( true );

            result = true;
        }
    }

    return result;
}

//
//  DESC: Prepare a script by index for an event. It receives this object,
//        the event type, and the event code.
//
bool CObject::prepare( size_t index, uint type, int code )
{
    bool result = false;

    if( index < m_scriptTable.size() )
    {
        const CScriptTable::SScript & rScript = m_scriptTable.get( index );
        if( rScript.pFunc != nullptr )
        {
            const CScriptParam paramAry[] = { CScriptParam( getScriptArg() ), CScriptParam( type ), CScriptParam( code ) };
            m_scriptComponent.prepare( rScript.pFunc, std::span( paramAry ) );

            // Run it once now; a script that doesn't suspend finishes here
            if( rScript.forceUpdate )
                m_scriptComponent.update( true );

            result = true;
        }
    }

    return result;
}

//
//  DESC: Prepare a script by index with extra script parameters. The
//        script still receives this object as its first argument.
//
bool CObject::prepare( size_t index, std::span<const CScriptParam> params )
{
    bool result = false;

    if( index < m_scriptTable.size() )
    {
        const CScriptTable::SScript & rScript = m_scriptTable.get( index );
        if( rScript.pFunc != nullptr )
        {
            constexpr size_t MAX_PARAMS = 16;
            if( params.size() > (MAX_PARAMS - 1) )
            {
                throw NExcept::CCriticalException( "Script Parameter Error!",
                    NGenFunc::FormatString( "Too many script parameters (%zu, at most %zu) (%s).\n\n%s\nLine: %d",
                        params.size(), MAX_PARAMS - 1, rScript.pFunc->GetName(), __FUNCTION__, __LINE__ ) );
            }

            std::array<CScriptParam, MAX_PARAMS> paramAry;
            paramAry[0] = CScriptParam( getScriptArg() );
            for( size_t i = 0; i < params.size(); ++i )
                paramAry[i + 1] = params[i];

            m_scriptComponent.prepare( rScript.pFunc, std::span<const CScriptParam>( paramAry.data(), params.size() + 1 ) );

            // Run it once now; a script that doesn't suspend finishes here
            if( rScript.forceUpdate )
                m_scriptComponent.update( true );

            result = true;
        }
    }

    return result;
}

//
//  DESC: Prepare a script by key
//
bool CObject::prepare( std::string_view key )
{
    const int index = m_scriptTable.find( key );

    return (index >= 0) && prepare( (size_t)index );
}

//
//  DESC: Prepare a script by key with extra script parameters
//
bool CObject::prepare( std::string_view key, std::span<const CScriptParam> params )
{
    const int index = m_scriptTable.find( key );

    return (index >= 0) && prepare( (size_t)index, params );
}

//
//  DESC: Stop a script if it's running and recycle it
//
bool CObject::stopAndRecycle( std::string_view key )
{
    bool result = false;

    const int index = m_scriptTable.find( key );
    if( (index >= 0) && (m_scriptTable.get( index ).pFunc != nullptr) )
    {
        m_scriptComponent.stopAndRecycle( m_scriptTable.get( index ).pFunc->GetName() );
        result = true;
    }

    return result;
}

//
//  DESC: Stop a script if it's running, recycle it, and restart it
//
bool CObject::stopAndRestart( std::string_view key )
{
    return stopAndRecycle( key ) && prepare( key );
}

//
//  DESC: Stop all the scripts and recycle them
//
void CObject::resetAndRecycle()
{
    m_scriptComponent.resetAndRecycle();
}

//
//  DESC: Run the active scripts
//
void CObject::update()
{
    m_scriptComponent.update();
}

//
//  DESC: Copy the transform to the passed in object
//
void CObject::copyTransform( const CObject * pObject )
{
    if( pObject->m_parameters.IsSet( TRANSLATE ) )
        setPos( pObject->m_pos );

    if( pObject->m_parameters.IsSet( ROTATE ) )
        setRot( pObject->m_rot, false );

    if( pObject->m_parameters.IsSet( SCALE ) )
        setScale( pObject->m_scale );
}

//
//  DESC: Get the parameters
//
CBitmask & CObject::getParameters()
{
    return m_parameters;
}

//
//  DESC: Transform the object in local space
//
void CObject::transformLocal( CMatrix & matrix )
{
    // Reset the matrices
    matrix.initilizeMatrix();

    // Apply the crop offset
    if( m_parameters.IsSet( CROP_OFFSET ) )
        matrix.translate( m_cropOffset );

    // Apply the scale
    if( m_parameters.IsSet( SCALE ) )
        applyScale( matrix );

    // Apply the rotation
    if( m_parameters.IsSet( ROTATE ) )
        applyRotation( matrix );

    // Apply the translation
    if( m_parameters.IsSet( TRANSLATE ) )
        matrix.translate( m_pos );

    // Clear the check parameter
    m_parameters.Remove( TRANSFORM );

    // Indicate that translation was done
    m_parameters.Add( WAS_TRANSFORMED );
}

//
//  DESC: Transform
//
void CObject::transform()
{
    m_parameters.Remove( WAS_TRANSFORMED );
    
    if( m_parameters.IsSet( TRANSFORM ) )
    {
        transformLocal( m_matrix );
    
        m_transPos = m_pos;
    }
}

void CObject::transform( const CObject & object )
{
    m_parameters.Remove( WAS_TRANSFORMED );
    
    if( m_parameters.IsSet( TRANSFORM ) || object.wasTranformed() )
    {
        CMatrix localMatrix;
    
        transformLocal( localMatrix );
    
        m_matrix = localMatrix * object.getMatrix();

        m_matrix.transform( m_transPos, CPoint<float>() );
    }
}

//
//  DESC: Apply the scale
//
void CObject::applyScale( CMatrix & matrix )
{
    matrix.setScale( m_scale );
}

//
//  DESC: Apply the rotation
//
void CObject::applyRotation( CMatrix & matrix )
{
    // Add in the center point prior to rotation
    if( m_parameters.IsSet( CENTER_POINT ) )
        matrix.translate( m_centerPos );

    matrix.rotate( m_rot );

    // Subtract the center point after rotation to put back in original position
    if( m_parameters.IsSet( CENTER_POINT ) )
        matrix.translate( -m_centerPos );
}

//
//  DESC: Get the object's matrix
//
const CMatrix & CObject::getMatrix() const
{
    return m_matrix;
}

//
//  DESC: Transform a point by the object's matrix
//
CPoint<float> CObject::transformPoint( const CPoint<float> & point ) const
{
    CPoint<float> result;

    m_matrix.transform( result, point );

    return result;
}

//
//  DESC: Get the object's rotation matrix
//  NOTE: For 2d, it's the same matrix
//
const CMatrix & CObject::getRotMatrix() const
{
    return m_matrix;
}

CMatrix & CObject::getRotMatrix()
{
    return m_matrix;
}

//
//  DESC: Was this object transformed?
//
bool CObject::wasTranformed() const
{
    return m_parameters.IsSet( WAS_TRANSFORMED );
}

//
//  DESC: Force a transform from this point all the way up the line
//
void CObject::forceTransform()
{
    m_parameters.Add( TRANSFORM );
}

//
//  DESC: Get the object's translated position
//
const CPoint<float> & CObject::getTransPos() const
{
    return m_transPos;
}
