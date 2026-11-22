#pragma once

// Helpers that build nn::gfx state objects: a default description, adjusted by a caller's
// function (std::function<void(nn::gfx::DepthStencilStateInfo&)> in main's RTTI), then the state.
// Only inlined copies exist; the names are invented (NAME_PROVENANCE.md).

#include <functional>

#include "gfx/finalizer.h"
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

// The same, then hands the state to `finalizer`.
inline void InitializeBlendState(nn::gfx::BlendState* state, s32 mode, s32 targetCount, u8 channelMask,
                                 bool independentBlend, Finalizer* finalizer,
                                 const std::function<void(nn::gfx::BlendTargetStateInfo&, int)>& setup = nullptr) {
    InitializeBlendState(state, mode, targetCount, channelMask, independentBlend, setup);
    *finalizer += state;
}

// Finalizes a blend state and frees the memory of its target descriptions (src/gfx/util/state.cpp;
// ThinLTO inlines it everywhere).
void FinalizeBlendState(nn::gfx::BlendState* state);

// Builds `state` from a depth test (less, with writes) changed by `setup`; with a finalizer, also
// hands the state to it. Returns the state (EffectDrawObj hands it to its finalizer itself).
inline nn::gfx::DepthStencilState* InitializeDepthStencilState(nn::gfx::DepthStencilState* state,
                                        const std::function<void(nn::gfx::DepthStencilStateInfo&)>& setup,
                                        Finalizer* finalizer = nullptr) {
    nn::gfx::DepthStencilStateInfo info = {};
    info.SetDefault();
    info.SetDepthTestEnabled(true);
    info.SetDepthWriteEnabled(true);
    info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
    if (setup) {
        setup(info);
    }
    state->Initialize(&g_Manager->m_Device, info);
    if (finalizer != nullptr) {
        *finalizer += state;
    }
    return state;
}

// Builds `state` from the default rasterizer description changed by `setup`; with a finalizer,
// also hands the state to it.
inline void InitializeRasterizerState(nn::gfx::RasterizerState* state,
                                      const std::function<void(nn::gfx::RasterizerStateInfo&)>& setup,
                                      Finalizer* finalizer = nullptr) {
    nn::gfx::RasterizerStateInfo info = {};
    info.SetDefault();
    if (setup) {
        setup(info);
    }
    state->Initialize(&g_Manager->m_Device, info);
    if (finalizer != nullptr) {
        *finalizer += state;
    }
}

}  // namespace util
}  // namespace gfx
