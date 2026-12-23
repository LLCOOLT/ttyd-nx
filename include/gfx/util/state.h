#pragma once

// Helpers that build nn::gfx state objects: a default description, adjusted by a caller's
// function (std::function<void(nn::gfx::DepthStencilStateInfo&)> in main's RTTI), then the state.
// Only inlined copies exist; the names are invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <functional>
#include <vector>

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

// A vertex layout: attributes in order, each after the last, and the vertex state built from them
// (the name is invented).
class VertexLayout {
public:
    struct Attribute {
        s32 m_Location;                    // 0x00: the shader's attribute slot
        nn::gfx::AttributeFormat m_Format;  // 0x04
    };

    // Adds an attribute after the others (0x7100251714).
    void addAttribute(s32 location, nn::gfx::AttributeFormat format);
    // Builds the vertex state from the attributes, one buffer of `stride` bytes (0x710025185c).
    void initialize(size_t stride);

    std::vector<Attribute> m_Attributes;  // 0x00
    nn::gfx::VertexState m_State;         // 0x18
};
static_assert(sizeof(VertexLayout) == 0x38, "VertexLayout layout");
static_assert(offsetof(VertexLayout, m_State) == 0x18, "VertexLayout layout");
static_assert(sizeof(VertexLayout::Attribute) == 0x8, "VertexLayout::Attribute layout");
static_assert(offsetof(VertexLayout::Attribute, m_Format) == 0x4, "VertexLayout::Attribute layout");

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

// Builds `state` from the default rasterizer description (without depth clip, with the scissor) changed by
// `setup`; with a finalizer, also hands the state to it.
inline void InitializeRasterizerState(nn::gfx::RasterizerState* state,
                                      const std::function<void(nn::gfx::RasterizerStateInfo&)>& setup,
                                      Finalizer* finalizer = nullptr) {
    nn::gfx::RasterizerStateInfo info = {};
    info.SetDefault();
    info.SetCullMode(nn::gfx::CullMode_Back);
    info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
    info.SetFillMode(nn::gfx::FillMode_Solid);
    info.SetDepthClipEnabled(false);
    info.SetScissorEnabled(true);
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
