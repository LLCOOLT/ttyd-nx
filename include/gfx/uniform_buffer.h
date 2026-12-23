#pragma once

// gfx::UniformBuffer (RTTI name, from the Finalizer's lambdas): a double-buffered nn::gfx buffer.
// Member names are invented (NAME_PROVENANCE.md).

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

// A texture and the sampler it is read with (RTTI gfx::util::TextureSet).
class TextureSet {
public:
    // Creates a `width` x `height` color buffer of `format` and its sampler, each description
    // changed by its setup function, and registers both with the manager (0x7100251a88).
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                    const std::function<void(TextureInitArg&)>& textureSetup,
                    const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup);
    // The same without a texture setup, and without either (src/gfx/uniform_buffer.cpp; only inlined
    // copies exist in main). The empty setups made here are known in this file not to be written by
    // the full initialize, so their destructors fold away before ThinLTO imports these into the
    // callers; an empty setup the caller passes keeps its destructor (main: GlowFilter, ReflectionObj).
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                    const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup);
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory);

    void finalize() {
        if (m_Texture != nullptr) {
            m_Sampler.Finalize(&g_Manager->m_Device);
            m_Texture->finalize();
        }
    }

    // Recreates the texture at a new size (the filters' screen size events; src/gfx/uniform_buffer.cpp,
    // only inlined copies exist in main).
    void resize(s32 width, s32 height);
    // Makes the texture the only render target, and with `setsViewport` the viewport and scissor
    // its size (0x7100251c8c; name invented).
    void setRenderTarget(CommandBuffer& buffer, bool setsViewport);

    // Binds the texture and its sampler as texture `slot` of the pixel stage (src/gfx/uniform_buffer.cpp;
    // only inlined copies exist in main; name invented).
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
