#pragma once

// Helpers that build nn::gfx state objects: a default description, adjusted by a caller's function, then the
// state.

#include <stddef.h>
#include <functional>
#include <vector>

#include "gfx/finalizer.h"
#include "gfx/manager.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"

namespace gfx {
namespace util {

/** How a draw is mixed with what its colour targets hold (the names are invented). */
enum BlendMode : s32 {
    BLEND_MODE_OPAQUE = 0,    // no blending
    BLEND_MODE_ALPHA = 1,     // by the source's alpha; the alpha itself is replaced
    BLEND_MODE_ADD = 2,       // the source times its alpha is added; the alpha itself is replaced
    BLEND_MODE_MULTIPLY = 3,  // the target's colour times the source's; the alpha itself is replaced
    BLEND_MODE_BLACK = 4,     // the source factor is a constant black
    BLEND_MODE_SET_BITS = 5,  // every bit that the channel mask allows is set
    BLEND_MODE_ALPHA_TARGETS_0_2 = 6,       // by alpha into the targets 0 and 2; the others are not blended
    BLEND_MODE_ALPHA_TARGET_0 = 7,          // by alpha into the target 0; the others are not blended
    BLEND_MODE_MIN_ALPHA = 8,               // target 0: the colour is kept, the smaller alpha
    BLEND_MODE_MIN_ALPHA_MAX_COLOR = 9,     // as BLEND_MODE_MIN_ALPHA, and the larger colour in target 2
    BLEND_MODE_MIN = 10,                    // the smaller of both, in every channel
    BLEND_MODE_MAX_COLOR = 11,              // the larger colour
    BLEND_MODE_SUM = 12,                    // the sum, without the alpha as a factor
    BLEND_MODE_ALPHA_MULTIPLY = 13,         // the source times its alpha plus the target times the source
    BLEND_MODE_ALPHA_KEEP_ALPHA = 14,       // by alpha, only the colour is written
};

/**
 * Builds `state` (one target description per render target, allocated from the manager's heap) for the
 * BlendMode `mode`, then lets `setup` change each target.
 */
void InitializeBlendState(nn::gfx::BlendState* state, s32 mode, s32 targetCount, u8 channelMask,
                          bool independentBlend,
                          const std::function<void(nn::gfx::BlendTargetStateInfo&, int)>& setup = nullptr);

/** Builds `state` for the BlendMode `mode`, changed by `setup`, and hands it to `finalizer`. */
inline void InitializeBlendState(nn::gfx::BlendState* state, s32 mode, s32 targetCount, u8 channelMask,
                                 bool independentBlend, Finalizer* finalizer,
                                 const std::function<void(nn::gfx::BlendTargetStateInfo&, int)>& setup = nullptr) {
    InitializeBlendState(state, mode, targetCount, channelMask, independentBlend, setup);
    *finalizer += state;
}

/** A vertex layout: attributes in order, each after the last, and the vertex state built from them. */
class VertexLayout {
public:
    /** One value of a vertex. */
    struct Attribute {
        s32 m_Location;                    // 0x00: the shader's attribute slot
        nn::gfx::AttributeFormat m_Format;  // 0x04
    };

    /** Adds an attribute after the others. */
    void addAttribute(s32 location, nn::gfx::AttributeFormat format);
    /** Builds the vertex state from the attributes, one buffer of `stride` bytes. */
    void initialize(size_t stride);

    std::vector<Attribute> m_Attributes;  // 0x00
    nn::gfx::VertexState m_State;         // 0x18
};
static_assert(sizeof(VertexLayout) == 0x38, "VertexLayout layout");
static_assert(offsetof(VertexLayout, m_State) == 0x18, "VertexLayout layout");
static_assert(sizeof(VertexLayout::Attribute) == 0x8, "VertexLayout::Attribute layout");
static_assert(offsetof(VertexLayout::Attribute, m_Format) == 0x4, "VertexLayout::Attribute layout");

/** Finalizes a blend state and frees the memory of its target descriptions. */
void FinalizeBlendState(nn::gfx::BlendState* state);

/**
 * Builds `state` from a depth test (less, with writes) changed by `setup`; with a finalizer, also hands the
 * state to it. Returns the state (EffectDrawObj hands it to its finalizer itself).
 */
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

/**
 * Builds `state` from the default rasterizer description (without depth clip, with the scissor) changed by
 * `setup`; with a finalizer, also hands the state to it.
 */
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
