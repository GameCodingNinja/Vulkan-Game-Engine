
//
//  FILE:  texture.h
//  DESC:  Class for holding texture data.
//         Non-owning wrapper around stb image memory, and the slot
//         of its GPU copy in CVulkanRender's texture array.
//         Pixel memory is freed by CTextureMgr::deleteTextureGroup().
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

    // Pointer to texture data (non-owning, freed by CTextureMgr)
    uchar * m_pData = nullptr;

    // Slot in CVulkanRender's texture array. 0 is the white texture.
    uint32_t m_index = 0;

    const CSize<int> & getSize() const { return m_size; }
};

#endif
