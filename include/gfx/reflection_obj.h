#pragma once

// gfx::ReflectionObj (RTTI: gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618): the screen-space
// and planar reflections ("reflection" shaders "ssr_main", "ssr_raytrace", "ssr_blend", ...) and
// the reflection coating of shapes. Function names come from main's lambda names; the member
// names are invented (NAME_PROVENANCE.md). Only the members that decompiled code uses are mapped.

#include "gfx/screen_space_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class ColorBuffer;
class SceneObj;

class ReflectionObj : public ScreenSpaceObj, private UtilMixin {
public:
    static const s32 STENCIL_STATE_COUNT = 20;

    explicit ReflectionObj(Manager& manager);  // 0x71009bc2cc
    ~ReflectionObj() override;                 // 0x71009bf274

    void draw(CommandBuffer& buffer) override;  // 0x71009c2c74

    // Draws the reflection coating of the shapes that have it into `color` (0x71009c5e3c); false
    // when there is nothing to draw.
    bool _drawReflectionCoating(CommandBuffer& buffer, ColorBuffer* color, ColorBuffer* depth);
    // The reflections of the shapes that reflect for real (0x71009c63dc).
    bool _drawRealReflection(CommandBuffer& buffer);
    // The depth of the shapes drawn into the plane reflection (inlined into draw).
    void _drawPlaneReflectionDepth(CommandBuffer& buffer);
    // Picks the shapes reflected in the forward pass, sorted by depth (inlined into draw).
    s32 _pickupForForward() const;
    // True when a forward-drawn face reflects (inlined into draw).
    bool _isExistForwardReflectionFace() const;

    SceneObj* m_Scene;  // 0x630: the scene whose elements are reflected
    u8 pad_638[0x768 - 0x638];
    util::TextureSet m_Textures[4];  // 0x768
    u8 pad_9c8[0xa00 - 0x9c8];
    nn::gfx::BlendState m_Blends[4];  // 0xa00
    // The depth-stencil states of the passes (0xaa0); the constructor's lambdas $_13-$_32 and
    // $_36 describe them.
    nn::gfx::DepthStencilState m_StencilStates[STENCIL_STATE_COUNT];
    nn::gfx::BlendState m_MaskBlend;                 // 0xcd0
    nn::gfx::DepthStencilState m_MaskStencil;        // 0xcf8: writes stencil 1 (mask 7)
    u8 pad_d14[0xd18 - 0xd14];
    nn::gfx::BlendState m_DepthBlend;                // 0xd18
    nn::gfx::DepthStencilState m_DepthStates[3];     // 0xd40: depth tests (less or equal)
    u8 pad_d94[0xd98 - 0xd94];
    nn::gfx::BlendState m_EqualBlend;                // 0xd98
    nn::gfx::DepthStencilState m_EqualDepth;         // 0xdc0: depth test equal, no writes
    u8 pad_ddc[0xdf8 - 0xddc];
    UniformBuffer m_UniformBuffers[3];  // 0xdf8
    util::Sampler m_PointSampler;       // 0xfd8
    util::Sampler m_LinearSampler;      // 0x1058: linear with linear mips
    util::Sampler m_BilinearSampler;    // 0x10d8: linear without mip blending
    u8 pad_1158[0x117c - 0x1158];
    bool m_PicksOverlay;       // 0x117c: draw also picks the elements collected as 0x100
    u8 pad_117d[0x130e - 0x117d];
    bool m_UsesForwardMask;    // 0x130e: with m_IsForwardEnabled, draw also picks special mask bit 0
    u8 pad_130f;
    bool m_IsEnabled;          // 0x1310: draw does nothing without it
    bool m_IsForwardEnabled;   // 0x1311
};

}  // namespace gfx
