// gfx::Finalizer: collects the graphics objects an owner has created and finalizes them, last first, when it
// is destroyed.

#include "gfx/finalizer.h"

#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/state.h"
#include "mem/manager.h"

namespace gfx {

/**
 * The device of the graphics manager. FAKE: a function in another file (src/gfx/manager.cpp), so that it is
 * only inlined at the link.
 */
// FAKE: a function of src/gfx/manager.cpp, for the sampler's lambda below.
nn::gfx::Device* GetManagerDevice();

Finalizer::~Finalizer() {
    finalize();
}

/** Runs the functions, last first, and forgets them. */
void Finalizer::finalize() {
    for (std::vector<std::function<void()> >::reverse_iterator it = m_Functions.rbegin(),
                                                                end = m_Functions.rend();
         it != end; ++it) {
        (*it)();
    }
    m_Functions.clear();
}

void Finalizer::operator+=(nn::gfx::BlendState* state) {
    m_Functions.emplace_back([state]() { util::FinalizeBlendState(state); });
}

void Finalizer::operator+=(nn::gfx::DepthStencilState* state) {
    m_Functions.emplace_back([state]() { state->Finalize(&g_Manager->m_Device); });
}

void Finalizer::operator+=(nn::gfx::Sampler* sampler) {
    // FAKE: the device comes from GetManagerDevice and is read first.
    m_Functions.emplace_back([sampler]() {
        nn::gfx::Device* device = GetManagerDevice();
        sampler->Finalize(device);
    });
}

void Finalizer::operator+=(nn::gfx::RasterizerState* state) {
    m_Functions.emplace_back([state]() { state->Finalize(&g_Manager->m_Device); });
}

void Finalizer::operator+=(util::Sampler* sampler) {
    m_Functions.emplace_back([sampler]() { sampler->m_Sampler.Finalize(&g_Manager->m_Device); });
}

void Finalizer::operator+=(nn::gfx::util::ViewportScissorStateHolder<1>* holder) {
    m_Functions.emplace_back([holder]() {
        nn::gfx::Device* device = &g_Manager->m_Device;
        holder->Get().Finalize(device);
    });
}

void Finalizer::operator+=(UniformBuffer* buffer) {
    m_Functions.emplace_back([buffer]() { buffer->finalize(); });
}

void Finalizer::operator+=(FrameBuffer* frameBuffer) {
    m_Functions.emplace_back([frameBuffer]() { frameBuffer->finalize(); });
}

void Finalizer::operator+=(util::TextureSet* textureSet) {
    m_Functions.emplace_back([textureSet]() { textureSet->finalize(); });
}

}  // namespace gfx
