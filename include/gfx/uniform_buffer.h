#pragma once

// gfx::UniformBuffer (from the Finalizer's lambdas): a double-buffered nn::gfx buffer. Member
// names are invented.

#include <cstring>
#include <functional>
#include <memory>

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer_class.h"
#include "nn/gfx/gfx_Enum.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

namespace util {

/** A texture and the sampler it is read with (RTTI gfx::util::TextureSet). */
class TextureSet {
public:
    /**
     * Creates a `width` x `height` color buffer of `format` and its sampler, each description changed by its
     * setup function, and registers both with the manager.
     */
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                    const std::function<void(TextureInitArg&)>& textureSetup,
                    const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup);
    /** Creates the color buffer with the usual description, and a sampler changed by `samplerSetup`. */
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                    const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup);
    /** Creates the color buffer and its sampler with the usual descriptions. */
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory);

    /** Frees the sampler and the texture, if they were made. */
    void finalize() {
        if (m_Texture != nullptr) {
            m_Sampler.Finalize(&g_Manager->m_Device);
            m_Texture->finalize();
        }
    }

    /** Recreates the texture at a new size (the filters' screen size events; src/gfx/uniform_buffer.cpp). */
    void resize(s32 width, s32 height);
    /**
     * Makes the texture the only render target, and with `setsViewport` the viewport and scissor its size.
     */
    void setRenderTarget(CommandBuffer& buffer, bool setsViewport);

    /**
     * Binds the texture and its sampler as texture `slot` of the pixel stage (src/gfx/uniform_buffer.cpp).
     */
    void bind(CommandBuffer& buffer, s32 slot) const;

    std::unique_ptr<ColorBuffer> m_Texture;        // 0x00
    nn::gfx::Sampler m_Sampler;                    // 0x08
    nn::gfx::DescriptorSlot m_TextureSlot;         // 0x80
    nn::gfx::DescriptorSlot m_SamplerSlot;         // 0x88
    s32 m_Width = 0;                               // 0x90
    s32 m_Height = 0;                              // 0x94
};
static_assert(sizeof(TextureSet) == 0x98, "TextureSet layout");
static_assert(offsetof(TextureSet, m_Height) == 0x94, "TextureSet layout");

}  // namespace util

}  // namespace gfx
