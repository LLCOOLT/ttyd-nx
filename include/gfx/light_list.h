#pragma once

// gfx::LightList: the lights the scenes' pixel shaders read from a storage buffer.

#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

// Kept by the renderer (Renderer::m_LightList). Only what SceneObj::drawMain binds is mapped; the
// name is invented.
class LightList {
public:
    // The bytes of the buffer in use: the header, then the lights.
    static const size_t HEADER_SIZE = 0xf00;
    static const size_t LIGHT_SIZE = 0x80;
    size_t getSize() const { return m_Count * LIGHT_SIZE + HEADER_SIZE; }

    u8 pad_00[0x10];
    UniformBuffer m_Buffer;  // 0x10
    u8 pad_b0[0x110b0 - 0xb0];
    s32 m_Count;  // 0x110b0: of the lights
};

}  // namespace gfx
