//
//  FILE:  camera.cpp
//  DESC:  Class that holds the camera position and rotation
//

// Physical component dependency
#include <common/camera.h>

// Game lib dependencies
#include <utilities/settings.h>
#include <utilities/xmlParser.h>
#include <vulkan/vulkanrender.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>
#include <cstdlib>
#include <cmath>

//
//  DESC: Constructor
//
CCamera::CCamera() :
    m_projType(NDefs::EPT_PERSPECTIVE),
    m_angle(CSettings::Instance().getViewAngle()),
    m_minZDist(CSettings::Instance().getMinZdist()),
    m_maxZDist(CSettings::Instance().getMaxZdist()),
    m_projWidth(CSettings::Instance().getDeviceSize().w),
    m_projHeight(CSettings::Instance().getDeviceSize().h),
    m_cullType(CULL_NULL)
{
    init();
}

CCamera::CCamera( const XMLNode & xmlNode ) :
    m_projType(NDefs::EPT_PERSPECTIVE),
    m_angle(CSettings::Instance().getViewAngle()),
    m_minZDist(CSettings::Instance().getMinZdist()),
    m_maxZDist(CSettings::Instance().getMaxZdist()),
    m_projWidth(CSettings::Instance().getDeviceSize().w),
    m_projHeight(CSettings::Instance().getDeviceSize().h),
    m_cullType(CULL_NULL)
{
    loadFromXML( xmlNode );
    init();
}

CCamera::CCamera( float minZDist, float maxZDist ) :
    m_projType(NDefs::EPT_ORTHOGRAPHIC),
    m_angle(0),
    m_minZDist(minZDist),
    m_maxZDist(maxZDist),
    m_projWidth(CSettings::Instance().getDeviceSize().w),
    m_projHeight(CSettings::Instance().getDeviceSize().h),
    m_cullType(CULL_NULL)
{
    init();
}

CCamera::CCamera( float angle, float minZDist, float maxZDist ) :
    m_projType(NDefs::EPT_PERSPECTIVE),
    m_angle(angle),
    m_minZDist(minZDist),
    m_maxZDist(maxZDist),
    m_projWidth(CSettings::Instance().getDeviceSize().w),
    m_projHeight(CSettings::Instance().getDeviceSize().h),
    m_cullType(CULL_NULL)
{
    init();
}

//
//  DESC: destructor
//
CCamera::~CCamera()
{
}

//
//  DESC: Load the camera data from an XML node
//
void CCamera::loadFromXML( const XMLNode & xmlNode )
{
    if( xmlNode.isAttributeSet("minZDist") )
        m_minZDist = std::atof(xmlNode.getAttribute("minZDist"));

    if( xmlNode.isAttributeSet("maxZDist") )
        m_maxZDist = std::atof(xmlNode.getAttribute("maxZDist"));

    if( xmlNode.isAttributeSet("view_angle") )
        m_angle = std::atof(xmlNode.getAttribute("view_angle")) * defs_DEG_TO_RAD;

    if( xmlNode.isAttributeSet("projWidth") )
        m_projWidth = std::atof(xmlNode.getAttribute("projWidth"));

    if( xmlNode.isAttributeSet("projHeight") )
        m_projHeight = std::atof(xmlNode.getAttribute("projHeight"));

    if( xmlNode.isAttributeSet("projectType") )
    {
        if( std::strcmp( xmlNode.getAttribute("projectType"), "orthographic" ) == 0 )
            m_projType = NDefs::EPT_ORTHOGRAPHIC;

        else if( std::strcmp( xmlNode.getAttribute("projectType"), "perspective" ) == 0 )
            m_projType = NDefs::EPT_PERSPECTIVE;
    }

    if( xmlNode.isAttributeSet("cull") )
    {
        const std::string cullStr = xmlNode.getAttribute("cull");
        if( cullStr == "cull_full" )
            m_cullType = CULL_FULL;
        else if( cullStr == "cull_x_only" )
            m_cullType = CULL_X_ONLY;
        else if( cullStr == "cull_y_only" )
            m_cullType = CULL_Y_ONLY;
        else
            throw NExcept::CCriticalException("Camera Load Error!",
                NGenFunc::FormatString("Unknown cull type (%s). Use cull_full, cull_x_only, or cull_y_only.\n\n%s\nLine: %d",
                    cullStr, __FUNCTION__, __LINE__));
    }

    // Load the transform data
    loadTransFromXML( xmlNode );

    if( m_parameters.IsSet( TRANSFORM ) )
        invertPos();
}

//
//  DESC: Init the camera
//
void CCamera::init( NDefs::EProjectionType projType, float angle, float minZDist, float maxZDist )
{
    m_projType = projType;
    m_angle = angle;
    m_minZDist = minZDist;
    m_maxZDist = maxZDist;
    
    init();
}

void CCamera::init()
{
    // Create the projection matrix
    createProjectionMatrix();
    
    // Do the initial transform
    CObject::transform();
    
    // Calculate the final matrix
    calcFinalMatrix();
}

//
//  DESC: Create the projection matrix
//
void CCamera::createProjectionMatrix()
{
    if( m_projType == NDefs::EPT_PERSPECTIVE )
    {
        float aspectRatio = CSettings::Instance().getSize().w /
                            CSettings::Instance().getSize().h;

        m_projectionMatrix.perspectiveFovRH(
            m_angle,
            aspectRatio,
            m_minZDist,
            m_maxZDist );
    }
    else
    {
        m_projectionMatrix.orthographicRH(
            m_projWidth,
            m_projHeight,
            m_minZDist,
            m_maxZDist );
    }
}

//
//  DESC: Get the projected matrix
//
const CMatrix & CCamera::getProjectionMatrix() const
{
    return m_projectionMatrix;
}

//
//  DESC: Set the position but invert for camera perspective
//
void CCamera::setPos( const CPoint<float> & position )
{
    CObject::setPos( -position );
}

void CCamera::setPos( float x, float y, float z )
{
    CObject::setPos( -x, -y, -z );
}

//
//  DESC: Increment the position but invert for camera perspective
//
void CCamera::incPos( const CPoint<float> & position )
{
    CObject::incPos( -position );
}

void CCamera::incPos( float x, float y, float z )
{
    CObject::incPos( -x, -y, -z );
}

//
//  DESC: Transform
//
void CCamera::transform()
{
    const bool wasTransformed( m_parameters.IsSet( TRANSFORM ) );
    
    CObject::transform();
    
    if( wasTransformed )
        calcFinalMatrix();
}

//
//  DESC: Calculate the final matrix
//
void CCamera::calcFinalMatrix()
{
    m_finalMatrix.initilizeMatrix();
    m_finalMatrix.mergeMatrix( m_matrix );
    m_finalMatrix.mergeMatrix( m_projectionMatrix );
}

//
//  DESC: Get the final matrix
//
const CMatrix & CCamera::getFinalMatrix() const
{
    return m_finalMatrix;
}

//
//  DESC: Get the orthographic projection size
//
CSize<float> CCamera::getProjSize() const
{
    return CSize<float>( m_projWidth, m_projHeight );
}

//
//  DESC: Set the orthographic projection height and rebuild the matrix
//  PARAM: float height - the projection height
//
void CCamera::setProjHeight( float height )
{
    if( height > 0.f )
    {
        m_projHeight = height;
        createProjectionMatrix();
        calcFinalMatrix();
    }
}

//
//  DESC: Convert a window position in pixels to orthographic coordinates.
//        Uses the aspect-locked 2D display rect, so it accounts for the
//        letterbox offset and resizes. +Y is up.
//
CPoint<float> CCamera::toOrthoCoord( const CPoint<float> & position ) const
{
    CPoint<float> pos;

    const CSize<float> & halfDisplay = CVulkanRender::Instance().getHalfDisplay();
    const CSize<float> & displayOffset = CVulkanRender::Instance().getDisplayOffset();

    pos.x = ((position.x - displayOffset.w - halfDisplay.w) / halfDisplay.w) * (m_projWidth / 2.f) / m_scale.x;
    pos.y = ((halfDisplay.h + displayOffset.h - position.y) / halfDisplay.h) * (m_projHeight / 2.f) / m_scale.y;

    return pos;
}

//
//  DESC: Convert orthographic coordinates to a window position in pixels.
//        The inverse of toOrthoCoord().
//
CPoint<float> CCamera::toScreenCoord( const CPoint<float> & position ) const
{
    CPoint<float> pos;

    const CSize<float> & halfDisplay = CVulkanRender::Instance().getHalfDisplay();
    const CSize<float> & displayOffset = CVulkanRender::Instance().getDisplayOffset();

    pos.x = ((position.x * m_scale.x) / (m_projWidth / 2.f)) * halfDisplay.w + halfDisplay.w + displayOffset.w;
    pos.y = -((position.y * m_scale.y) / (m_projHeight / 2.f)) * halfDisplay.h + halfDisplay.h + displayOffset.h;

    return pos;
}

//
//  DESC: Apply the rotation
//
void CCamera::applyRotation( CMatrix & matrix )
{
    m_rotMatrix.initilizeMatrix();
    m_rotMatrix.rotate( m_rot );

    // Since the rotation has already been done, multiply it into the matrix
    matrix.multiply3x3( m_rotMatrix );
}

//
//  DESC: Get the rotation matrix
//
const CMatrix & CCamera::getRotMatrix() const
{
    return m_rotMatrix;
}

//
//  DESC: Get the cull type
//
CCamera::ECullType CCamera::getCullType() const
{
    return m_cullType;
}

//
//  DESC: Get the projection type
//
NDefs::EProjectionType CCamera::getProjectionType() const
{
    return m_projType;
}

//
//  DESC: Check if the radius is in the view frustum
//
bool CCamera::inView( const CPoint<float> & transPos, float radius ) const
{
    const CSize<float> & deviceSizeHalf = CSettings::Instance().getDeviceSizeHalf();

    if( m_projType == NDefs::EPT_ORTHOGRAPHIC )
    {
        // Check the right and left sides of the screen
        if( std::abs(-getTransPos().x - (m_scale.x * transPos.x)) > (deviceSizeHalf.w + (m_scale.x * radius)) )
            return false;

        // Check the top and bottom sides of the screen
        if( std::abs(-getTransPos().y - (m_scale.y * transPos.y)) > (deviceSizeHalf.h + (m_scale.y * radius)) )
            return false;
    }
    else
    {
        float aspectW = CSettings::Instance().getSize().w / CSettings::Instance().getSize().h;
        float aspectH = 1.0f;

        // Check the right and left sides of the screen
        if( std::abs(-getTransPos().x - (m_scale.x * transPos.x)) > ((std::abs(transPos.z) * aspectW) + (m_scale.x * radius)) )
            return false;

        // Check the top and bottom sides of the screen
        if( std::abs(-getTransPos().y - (m_scale.y * transPos.y)) > ((std::abs(transPos.z) * aspectH) + (m_scale.y * radius)) )
            return false;
    }

    return true;
}

//
//  DESC: Check if the radius is in the view frustum of the Y
//
bool CCamera::inViewY( const CPoint<float> & transPos, float radius ) const
{
    const CSize<float> & deviceSizeHalf = CSettings::Instance().getDeviceSizeHalf();

    if( m_projType == NDefs::EPT_ORTHOGRAPHIC )
    {
        if( std::abs(-getTransPos().y - (m_scale.y * transPos.y)) > (deviceSizeHalf.h + (m_scale.y * radius)) )
            return false;
    }
    else
    {
        if( std::abs(-getTransPos().y - (m_scale.y * transPos.y)) > ((std::abs(transPos.z)) + (m_scale.y * radius)) )
            return false;
    }

    return true;
}

//
//  DESC: Check if the radius is in the view frustum of the X
//
bool CCamera::inViewX( const CPoint<float> & transPos, float radius ) const
{
    const CSize<float> & deviceSizeHalf = CSettings::Instance().getDeviceSizeHalf();

    if( m_projType == NDefs::EPT_ORTHOGRAPHIC )
    {
        if( std::abs(-getTransPos().x - (m_scale.x * transPos.x)) > (deviceSizeHalf.w + (m_scale.x * radius)) )
            return false;
    }
    else
    {
        float aspectW = CSettings::Instance().getSize().w / CSettings::Instance().getSize().h;

        if( std::abs(-getTransPos().x - (m_scale.x * transPos.x)) > ((std::abs(transPos.z) * aspectW) + (m_scale.x * radius)) )
            return false;
    }

    return true;
}

//
//  DESC: Check the position and its copies one wrap span to either side
//
bool CCamera::inViewWrapped( const CPoint<float> & transPos, float radius, float wrapSpan ) const
{
    bool result = inView( transPos, radius );

    if( !result )
    {
        CPoint<float> wrapPos = transPos;
        wrapPos.x += wrapSpan;
        result = inView( wrapPos, radius );
    }

    if( !result )
    {
        CPoint<float> wrapPos = transPos;
        wrapPos.x -= wrapSpan;
        result = inView( wrapPos, radius );
    }

    return result;
}

//
//  DESC: Save the loaded transform and visibility
//
void CCamera::captureInitialState()
{
    m_initialPos = m_pos;
    m_initialRot = m_rot;
    m_initialScale = m_scale;
    m_initialVisible = isVisible();
    m_initialCaptured = true;
}

//
//  DESC: Restore the loaded transform and visibility
//
void CCamera::reset()
{
    if( m_initialCaptured )
    {
        CObject::setPos( m_initialPos );
        setRot( m_initialRot, false );
        setScale( m_initialScale );
        setVisible( m_initialVisible );
        transform();
    }
}
