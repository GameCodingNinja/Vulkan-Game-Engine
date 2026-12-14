
//
//  FILE:  vulkanframebuffer.cpp
//  DESC:  The CPU pixel buffer the software renderer draws 3D into until
//         the Vulkan renderer draws 3D. Nothing shows it.
//

// Physical component dependency
#include <system/vulkanframebuffer.h>

// Standard lib dependencies
#include <algorithm>

//
//  DESC: Constructor
//
CVulkanFrameBuffer::CVulkanFrameBuffer( int width, int height ) :
    m_pixelVec( static_cast<size_t>(width) * height, 0 ),
    m_width(width),
    m_height(height)
{
}

//
//  DESC: Get the raw pixel buffer (XRGB 32-bit)
//
uint32_t * CVulkanFrameBuffer::getPixels()
{
    return m_pixelVec.data();
}

//
//  DESC: Get framebuffer dimensions
//
int CVulkanFrameBuffer::getWidth() const
{
    return m_width;
}

int CVulkanFrameBuffer::getHeight() const
{
    return m_height;
}

//
//  DESC: Clear the pixel buffer to zero (black)
//
void CVulkanFrameBuffer::Clear()
{
    std::fill( m_pixelVec.begin(), m_pixelVec.end(), 0 );
}

//
//  DESC: Resize the framebuffer to new dimensions
//
void CVulkanFrameBuffer::Resize( int width, int height )
{
    m_width = width;
    m_height = height;
    m_pixelVec.assign( static_cast<size_t>(width) * height, 0 );
}

//
//  DESC: Does nothing: CVulkanRender draws and presents the frame
//
void CVulkanFrameBuffer::Flip()
{
}
