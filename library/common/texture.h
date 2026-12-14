
//
//  FILE:  texture.h
//  DESC:  Class for holding texture data.
//         The size, the slot of its GPU copy in CVulkanRender's
//         texture array, and the stb pixels only while they upload.
//         CTextureMgr::load() frees the pixels after the upload.
//

#ifndef __texture_h__
#define __texture_h__

// Game lib dependencies
#include <common/size.h>
#include <common/defs.h>

// Standard lib dependencies
#include <cstdint>

class CTexture
{
public:

    // Texture size
    CSize<int> m_size;

    // BGRA pixels, only while createTexture() uploads them (non-owning)
    uchar * m_pData = nullptr;

    // Slot in CVulkanRender's texture array. 0 is the white texture.
    uint32_t m_index = 0;

    const CSize<int> & getSize() const { return m_size; }
};

#endif
