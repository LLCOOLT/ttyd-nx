#pragma once

// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow (RTTI names): the render objects the effects
// (nn::vfx) are drawn by. The draws and EffectDrawObj's constructor are not decompiled yet; the
// members are mapped from the destructors, constructors and state functions and named after what
// they do (NAME_PROVENANCE.md).

#include <stddef.h>
#include <memory>

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/vfx/vfx_System.h"

namespace gfx {

class Camera;
class FrameBuffer;
class SceneObj;

// What an EffectDrawObj masks the effects with: the model shader type of the elements it draws
// into the stencil (0 for none). No values are named yet.
enum SpecialMaskFlag : s32;

class EffectDrawObj : public RenderObj, private UtilMixin {
public:
    // An object drawing the effects of the draw paths in `drawFlags` (0x7100256214).
    EffectDrawObj(Manager& manager, u32 drawFlags);
    ~EffectDrawObj() override;  // 0x7100256aa8
    // Hands the object to the manager's delayed deletion (0x7100256c24).
    bool destroy() override;
    void calc() override;                          // 0x7100256cec (empty)
    void draw(CommandBuffer& buffer) override;     // 0x7100256cf0
    void drawHidden(CommandBuffer& buffer) override;  // 0x71002577d0
    // Handles event 0 only (0x7100257a44).
    bool onEvent(s32 event, const void* arg) override;

    // Builds the mask states for the elements of shader type `flag` (0x7100257820).
    void setupMeshMask(SpecialMaskFlag flag);
    // Builds the depth-stencil states the effects are drawn with (0x71002567e8).
    void _createDepthStencilStates();

    // The vfx render-state callbacks wld::GfxObj registers for the objects' draw paths, given
    // the object as user data: the depth-stencil state, both, and the blend state alone
    // (0x7100256000, 0x7100256060, 0x7100256150).
    static void SetDepthStencilStateCallback(nn::vfx::RenderStateSetArg& arg);
    static void SetRenderStateCallback(nn::vfx::RenderStateSetArg& arg);
    static void SetBlendStateCallback(nn::vfx::RenderStateSetArg& arg);

    // The depth-stencil state the effects are drawn with now.
    const nn::gfx::DepthStencilState* getDrawDepthStencilState() const {
        if (m_DrawsFromHook) {
            return &m_DepthFailState;
        }
        if (m_DrawFlags != 0x800) {
            if (m_DrawFlags == 0x8000) {
                return &m_DrawState;
            }
            if (m_MeshMaskFlag == 0 || m_IsMeshMaskEmpty) {
                return &m_DrawState;
            }
            return &m_MaskedDrawState;
        }
        return &m_StencilEqualState;
    }

    Camera* m_Camera;  // 0x5b0: the view the effects are drawn from
    std::weak_ptr<FrameBuffer> m_FrameBuffer;  // 0x5b8: the one draw renders into
    // A depth target the frame buffer is drawn with in its place, while this object draws.
    void* m_ReplacementDepth;  // 0x5c8
    // The scene colour and depth, copied for emitters with custom shaders or actions.
    void* m_ColorCapture;  // 0x5d0
    void* m_DepthCapture;  // 0x5d8
    // The first three of _createDepthStencilStates': depth less-equal with the stencil cleared,
    // then marked with 3 where the depth fails, then written with 6.
    nn::gfx::DepthStencilState m_DrawState;         // 0x5e0
    nn::gfx::DepthStencilState m_DepthFailState;    // 0x5fc
    nn::gfx::DepthStencilState m_StencilMarkState;  // 0x618
    u8 pad_634[0x638 - 0x634];
    nn::gfx::BlendState m_BlendState;  // 0x638
    SceneObj* m_Scene;  // 0x660: whose elements setupMeshMask's states mask with
    SpecialMaskFlag m_MeshMaskFlag;  // 0x668
    // setupMeshMask's: the mask elements write 1, the effects test it, the mask is cleared.
    nn::gfx::DepthStencilState m_MaskWriteState;   // 0x66c
    nn::gfx::DepthStencilState m_MaskedDrawState;  // 0x688
    nn::gfx::DepthStencilState m_MaskClearState;   // 0x6a4
    // The last of _createDepthStencilStates': depth greater-equal, stencil equal to 0x80.
    nn::gfx::DepthStencilState m_StencilEqualState;  // 0x6c0
    u32 m_DrawFlags;  // 0x6dc: the draw paths the object draws (given to the constructor)
    // Whether the object draws through the manager's sort buffer (draw paths 0x1, 0x8, 0x100, 0x800,
    // 0x1000 or 0x10000 set it).
    bool m_SortsEmitters;  // 0x6e0
    // Set while GfxObj's silhouette hook draws the effects: the render-state callbacks then bind
    // m_DepthFailState.
    bool m_DrawsFromHook;  // 0x6e1
    // No element was picked for the mesh mask in the last draw.
    bool m_IsMeshMaskEmpty;  // 0x6e2
    u8 pad_6e3;
};
static_assert(sizeof(EffectDrawObj) == 0x6f0, "EffectDrawObj layout");
static_assert(offsetof(EffectDrawObj, m_Camera) == 0x5b0, "EffectDrawObj layout");
static_assert(offsetof(EffectDrawObj, m_Scene) == 0x660, "EffectDrawObj layout");
static_assert(offsetof(EffectDrawObj, m_IsMeshMaskEmpty) == 0x6e2, "EffectDrawObj layout");

class EffectDrawObjFakeShadow : public RenderObj, private UtilMixin {
public:
    explicit EffectDrawObjFakeShadow(Manager& manager);  // 0x7100257a50
    ~EffectDrawObjFakeShadow() override;  // 0x7100257e40
    // Hands the object to the manager's delayed deletion (0x7100258090).
    bool destroy() override;
    void calc() override;                          // 0x7100258158 (empty)
    void draw(CommandBuffer& buffer) override;     // 0x710025815c
    void drawHidden(CommandBuffer& buffer) override;  // 0x7100258790

    Camera* m_Camera = nullptr;   // 0x5b0: the view the effects are drawn from
    SceneObj* m_Scene = nullptr;  // 0x5b8: whose elements draw picks for the shadow's mask
    // The surfaces that receive the shadows write 1 into the stencil, the shadow effects are drawn
    // where it is 1 (the vfx draw-path callback the constructor registers sets the first of the two
    // equal states), and the last clears it.
    nn::gfx::DepthStencilState m_StencilWriteState;       // 0x5c0
    nn::gfx::DepthStencilState m_EffectsState;            // 0x5dc
    nn::gfx::DepthStencilState m_EffectsDepthWriteState;  // 0x5f8
    nn::gfx::DepthStencilState m_StencilClearState;       // 0x614
    nn::gfx::BlendState m_BlendState;                    // 0x630
};
static_assert(sizeof(EffectDrawObjFakeShadow) == 0x660, "EffectDrawObjFakeShadow layout");
static_assert(offsetof(EffectDrawObjFakeShadow, m_Camera) == 0x5b0, "EffectDrawObjFakeShadow layout");
static_assert(offsetof(EffectDrawObjFakeShadow, m_BlendState) == 0x630, "EffectDrawObjFakeShadow layout");

// Draws the effects of draw path 1 into `buffer` (0x71002587e0; wld::GfxObj keeps it as a draw
// function).
bool DrawEffectsOfPath1(CommandBuffer& buffer);

}  // namespace gfx
