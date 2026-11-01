#pragma once

// Helpers that build nn::gfx state objects: a default description, adjusted by a caller's
// function (std::function<void(nn::gfx::DepthStencilStateInfo&)> in main's RTTI), then the state.
// Only inlined copies exist; the names are invented (NAME_PROVENANCE.md).

#include <functional>

#include "gfx/manager.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"

namespace gfx {
namespace util {

// Builds `state` (one target description per render target, allocated from the manager's heap)
// for blend mode `mode`, then lets `setup` change each target (0x71002510a0).
void InitializeBlendState(nn::gfx::BlendState* state, s32 mode, s32 targetCount, u8 channelMask,
                          bool independentBlend,
                          const std::function<void(nn::gfx::BlendTargetStateInfo&, int)>& setup = nullptr);

// Finalizes a blend state and frees the memory of its target descriptions.
inline void FinalizeBlendState(nn::gfx::BlendState* state) {
    void* memory = state->GetMemory();
    state->Finalize(&g_Manager->m_Device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(memory);
    }
}

// Builds `state` from a depth test (less, with writes) changed by `setup`.
inline void InitializeDepthStencilState(nn::gfx::DepthStencilState* state,
                                        const std::function<void(nn::gfx::DepthStencilStateInfo&)>& setup) {
    nn::gfx::DepthStencilStateInfo info = {};
    info.SetDefault();
    info.SetDepthTestEnabled(true);
    info.SetDepthWriteEnabled(true);
    info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
    if (setup) {
        setup(info);
    }
    state->Initialize(&g_Manager->m_Device, info);
}

}  // namespace util
}  // namespace gfx
