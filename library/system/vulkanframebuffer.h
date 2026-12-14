
//
//  FILE:  vulkanframebuffer.h
//  DESC:  The CPU pixel buffer the software renderer draws into. Flip()
//         presents it through Vulkan.
//

#ifndef __vulkanframebuffer_h__
#define __vulkanframebuffer_h__

// Physical component dependency
#include <system/iframebuffer.h>

// Standard lib dependencies
#include <vector>

class CVulkanFrameBuffer : public IFrameBuffer
{
public:

    // Constructor
    CVulkanFrameBuffer( int width, int height );

    // Get the raw pixel buffer (XRGB 32-bit)
    uint32_t * getPixels() override;

    // Get framebuffer dimensions
    int getWidth() const override;
    int getHeight() const override;

    // Clear the pixel buffer to zero (black)
    void Clear() override;

    // Resize the framebuffer to new dimensions
    void Resize( int width, int height ) override;

    // Copy the pixels to the swapchain and present them
    void Flip() override;

private:

    std::vector<uint32_t> m_pixelVec;
    int m_width;
    int m_height;
};

#endif
