#pragma once

// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow (RTTI names): the render objects the effects
// (nn::vfx) are drawn by. Only the destructors, the delayed deletion and the trivial overrides
// are decompiled so far; the members are mapped from the destructors and named after the
// functions that create them (EffectDrawObj::setupMeshMask, _createDepthStencilStates in the
// lambda names; NAME_PROVENANCE.md).

#include <memory>

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"

namespace gfx {

class FrameBuffer;

class EffectDrawObj : public RenderObj, private UtilMixin {
public:
    ~EffectDrawObj() override;  // 0x7100256aa8
    // Hands the object to the manager's delayed deletion (0x7100256c24).
    bool destroy() override;
    void calc() override;                          // 0x7100256cec (empty)
    void draw(CommandBuffer& buffer) override;     // 0x7100256cf0
    void drawHidden(CommandBuffer& buffer) override;  // 0x71002577d0
    // Handles event 0 only (0x7100257a44).
    bool onEvent(s32 event, const void* arg) override;

    u8 pad_5b0[0x5b8 - 0x5b0];
    std::weak_ptr<FrameBuffer> m_FrameBuffer;  // 0x5b8: the one draw renders into
    u8 pad_5c8[0x5e0 - 0x5c8];
    nn::gfx::DepthStencilState m_MeshMaskStates[3];  // 0x5e0: setupMeshMask's
    u8 pad_634[0x638 - 0x634];
    nn::gfx::BlendState m_BlendState;  // 0x638
    u8 pad_660[0x66c - 0x660];
    nn::gfx::DepthStencilState m_DepthStencilStates[4];  // 0x66c: _createDepthStencilStates'
    u8 pad_6dc[0x6e0 - 0x6dc];
};

class EffectDrawObjFakeShadow : public RenderObj, private UtilMixin {
public:
    ~EffectDrawObjFakeShadow() override;  // 0x7100257e40
    // Hands the object to the manager's delayed deletion (0x7100258090).
    bool destroy() override;
    void calc() override;                          // 0x7100258158 (empty)
    void draw(CommandBuffer& buffer) override;     // 0x710025815c
    void drawHidden(CommandBuffer& buffer) override;  // 0x7100258790

    u8 pad_5b0[0x5c0 - 0x5b0];
    nn::gfx::DepthStencilState m_DepthStencilStates[4];  // 0x5c0
    nn::gfx::BlendState m_BlendState;                    // 0x630
};

}  // namespace gfx
