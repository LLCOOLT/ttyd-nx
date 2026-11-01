#pragma once

// gfx::UniformBuffer (RTTI name, from the Finalizer's lambdas): a double-buffered nn::gfx buffer.
// Member names are invented (NAME_PROVENANCE.md).

#include "gfx/manager.h"
#include "gfx/texture.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class UniformBuffer {
public:
    static const s32 BUFFER_COUNT = 2;

    // Finalizes the buffers that were initialized.
    void finalize() {
        nn::gfx::Device* device = &g_Manager->m_Device;
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            if (m_Buffers[i].IsInitialized()) {
                m_Buffers[i].Finalize(device);
            }
        }
    }

    u8 pad_00[0x10];
    nn::gfx::Buffer m_Buffers[BUFFER_COUNT];  // 0x10
};

namespace util {

// A sampler (RTTI gfx::util::Sampler); the nn::gfx sampler comes first.
class Sampler {
public:
    nn::gfx::Sampler m_Sampler;  // 0x00
};

// A texture and the sampler it is read with (RTTI gfx::util::TextureSet).
class TextureSet {
public:
    void finalize() {
        if (m_Texture != nullptr) {
            m_Sampler.Finalize(&g_Manager->m_Device);
            m_Texture->finalize();
        }
    }

    ColorBuffer* m_Texture;      // 0x00
    nn::gfx::Sampler m_Sampler;  // 0x08
};

}  // namespace util

}  // namespace gfx
