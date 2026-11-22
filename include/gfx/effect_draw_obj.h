#pragma once

// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow (RTTI names): the render objects the effects
// (nn::vfx) are drawn by. The draws and EffectDrawObj's constructor are not decompiled yet; the
// members are mapped from the destructors, constructors and state functions and named after what
// they do (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"

namespace gfx {

class Camera;
class FrameBuffer;
class SceneObj;

// What an EffectDrawObj masks the effects with: the model shader type of the elements it draws
// into the stencil (0 for none). No values are named yet.
enum SpecialMaskFlag : s32;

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

    // Builds the mask states for the elements of shader type `flag` (0x7100257820).
    void setupMeshMask(SpecialMaskFlag flag);
    // Builds the depth-stencil states the effects are drawn with (0x71002567e8).
    void _createDepthStencilStates();

    Camera* m_Camera;  // 0x5b0: the view the effects are drawn from
    std::weak_ptr<FrameBuffer> m_FrameBuffer;  // 0x5b8: the one draw renders into
    u8 pad_5c8[0x5e0 - 0x5c8];
    // The first three of _createDepthStencilStates': depth less-equal with the stencil cleared,
    // then marked with 3 where the depth fails, then written with 6.
    nn::gfx::DepthStencilState m_DepthStencilStates[3];  // 0x5e0
    u8 pad_634[0x638 - 0x634];
    nn::gfx::BlendState m_BlendState;  // 0x638
    SceneObj* m_Scene;  // 0x660: whose elements setupMeshMask's states mask with
    SpecialMaskFlag m_MeshMaskFlag;  // 0x668
    // setupMeshMask's: the mask elements write 1, the effects test it, the mask is cleared.
    nn::gfx::DepthStencilState m_MeshMaskStates[3];  // 0x66c
    // The last of _createDepthStencilStates': depth greater-equal, stencil equal to 0x80.
    nn::gfx::DepthStencilState m_StencilEqualState;  // 0x6c0
    u32 m_DrawFlags;  // 0x6dc: the draw paths the object draws (given to the constructor)
    u8 pad_6e0;
    // Set while GfxObj's silhouette hook draws the effects: the render-state callbacks then bind
    // m_DepthStencilStates[1].
    bool m_DrawsFromHook;  // 0x6e1
    // No element was picked for the mesh mask in the last draw.
    bool m_IsMeshMaskEmpty;  // 0x6e2
    u8 pad_6e3;
};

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
    // The mask elements write 1; the second is set by the vfx draw-path callback the
    // constructor registers.
    nn::gfx::DepthStencilState m_DepthStencilStates[4];  // 0x5c0
    nn::gfx::BlendState m_BlendState;                    // 0x630
};

}  // namespace gfx
