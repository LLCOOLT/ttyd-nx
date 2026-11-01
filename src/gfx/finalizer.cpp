// gfx::Finalizer.

#include "gfx/finalizer.h"

#include "gfx/manager.h"
#include "mem/manager.h"

namespace gfx {

namespace {

// The heap a blend state's target memory comes from.
const s32 BLEND_STATE_HEAP = 3;

// Finalizes a blend state and frees the memory of its target descriptions.
inline void FinalizeBlendState(nn::gfx::BlendState* state) {
    void* memory = state->GetMemory();
    state->Finalize(&g_Manager->m_Device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(BLEND_STATE_HEAP)->Free(memory);
    }
}

}  // namespace

Finalizer::~Finalizer() {
    for (std::vector<std::function<void()> >::reverse_iterator it = m_Functions.rbegin(),
                                                                end = m_Functions.rend();
         it != end; ++it) {
        (*it)();
    }
    m_Functions.clear();
}

void Finalizer::operator+=(nn::gfx::BlendState* state) {
    m_Functions.emplace_back([state]() { FinalizeBlendState(state); });
}

void Finalizer::operator+=(nn::gfx::DepthStencilState* state) {
    m_Functions.emplace_back([state]() { state->Finalize(&g_Manager->m_Device); });
}

void Finalizer::operator+=(nn::gfx::Sampler* sampler) {
    m_Functions.emplace_back([sampler]() { sampler->Finalize(&g_Manager->m_Device); });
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
