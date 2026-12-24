#pragma once

// gfx::Finalizer: collects the graphics objects an owner created and finalizes them, last first, when it is
// destroyed.

#include <functional>
#include <vector>

#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"

namespace gfx {

class FrameBuffer;
class UniformBuffer;

namespace util {
class Sampler;
class TextureSet;
}  // namespace util

/** Keeps functions that finalize graphics objects and calls them, last first, when it is destroyed. */
class Finalizer {
public:
    ~Finalizer();

    /** Runs the functions, last first, and forgets them. */
    void finalize();

    void operator+=(nn::gfx::BlendState* state);
    void operator+=(nn::gfx::DepthStencilState* state);
    void operator+=(nn::gfx::Sampler* sampler);
    void operator+=(nn::gfx::RasterizerState* state);
    void operator+=(util::Sampler* sampler);
    void operator+=(nn::gfx::util::ViewportScissorStateHolder<1>* holder);
    void operator+=(UniformBuffer* buffer);
    void operator+=(FrameBuffer* frameBuffer);
    void operator+=(util::TextureSet* textureSet);

    std::vector<std::function<void()> > m_Functions;
};

}  // namespace gfx
