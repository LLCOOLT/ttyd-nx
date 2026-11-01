#pragma once

// gfx::Finalizer: collects the graphics objects an owner created and finalizes them, last first,
// when it is destroyed (RTTI names its lambdas, `gfx::Finalizer::operator+=(gfx::FrameBuffer*)::$_7`).

#include <functional>
#include <vector>

#include "gfx/frame_buffer.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"

namespace gfx {

class Finalizer {
public:
    ~Finalizer();  // 0x7100a7b450

    void operator+=(nn::gfx::BlendState* state);         // 0x7100a7b5b8
    void operator+=(nn::gfx::DepthStencilState* state);  // 0x7100a7b7b4
    void operator+=(nn::gfx::Sampler* sampler);          // 0x7100a7b9b0
    void operator+=(nn::gfx::RasterizerState* state);    // 0x7100a7bbac
    void operator+=(util::Sampler* sampler);             // 0x7100a7bda8
    void operator+=(nn::gfx::util::ViewportScissorStateHolder<1>* holder);  // 0x7100a7bfa4
    void operator+=(UniformBuffer* buffer);              // 0x7100a7c1a0
    void operator+=(FrameBuffer* frameBuffer);           // 0x7100a7c39c
    void operator+=(util::TextureSet* textureSet);       // 0x7100a7c598

    std::vector<std::function<void()> > m_Functions;
};

}  // namespace gfx
