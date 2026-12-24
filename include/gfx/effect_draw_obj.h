#pragma once

// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow: the render objects the effects (nn::vfx) are
// drawn by.

#include <stddef.h>
#include <memory>

#include "gfx/render_category.h"
#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/vfx/vfx_System.h"

namespace gfx {

class Camera;
class FrameBuffer;
class SceneObj;

/** Draws the effects (nn::vfx emitters) of its draw paths. */
class EffectDrawObj : public RenderObj, private UtilMixin {
public:
    /**
     * The draw paths of the effects, one bit each (1 << path). They are named after the render objects
     * wld::GfxObj makes to draw them. Unknown: what tells the paths numbered after their value from the one
     * they are drawn with.
     */
    enum DrawPathFlag : u32 {
        DRAW_PATH_FORWARD_1 = 0x1,                 // "eftForwardDefault" too
        DRAW_PATH_DEFERRED_4 = 0x4,                // "eftDeferred" too
        DRAW_PATH_FORWARD = 0x8,                   // "eftForwardDefault"
        DRAW_PATH_AFTER_PP = 0x10,                 // "eftAfterPP": after the post-processing
        DRAW_PATH_2D = 0x20,                       // "eft2d"
        DRAW_PATH_DEFERRED = 0x40,                 // "eftDeferred"
        DRAW_PATH_MASK_DEFERRED = 0x80,            // "eftMaskDeferred"
        DRAW_PATH_FORWARD_PRE_MODEL = 0x100,       // "eftForwardPreModel"
        DRAW_PATH_FORWARD_400 = 0x400,             // "eftForwardDefault" too
        DRAW_PATH_SILHOUETTE = 0x800,              // "eftSilhouetteEffect"
        DRAW_PATH_FORWARD_2ND = 0x1000,            // "eftForwardDefault2nd"
        DRAW_PATH_2D_EARLY = 0x2000,               // "eft2dEarly"
        DRAW_PATH_2D_PRE_HUD = 0x4000,             // "eft2dPreHud"
        DRAW_PATH_FORWARD_PRE_REFLECTION = 0x8000,  // "eftForwardPreReflection"
        DRAW_PATH_MASK_FORWARD = 0x10000,          // "eftMaskForward"
        // The paths an object asks the renderer to prepare for (EVENT_BIND_TILE_LIGHTS) before it draws.
        DRAW_PATHS_IN_SCENE = DRAW_PATH_FORWARD | DRAW_PATH_FORWARD_PRE_MODEL | DRAW_PATH_SILHOUETTE |
                              DRAW_PATH_FORWARD_2ND,
        // The paths whose emitters are sorted by depth.
        DRAW_PATHS_SORTED = DRAW_PATH_FORWARD_1 | DRAW_PATHS_IN_SCENE | DRAW_PATH_MASK_FORWARD,
    };

    /** An object drawing the effects of the draw paths in `drawFlags`. */
    EffectDrawObj(Manager& manager, u32 drawFlags);
    ~EffectDrawObj() override;
    /** Hands the object to the manager's delayed deletion. */
    bool destroy() override;
    void calc() override;  // (empty)
    void draw(CommandBuffer& buffer) override;
    void drawHidden(CommandBuffer& buffer) override;
    /** Does nothing; true for EVENT_RESIZE. */
    bool onEvent(s32 event, const void* arg) override;

    /** Builds the mask states for the elements of render category `flag`. */
    void setupMeshMask(SpecialMaskFlag flag);
    /** Builds the depth-stencil states the effects are drawn with. */
    void _createDepthStencilStates();

    /**
     * Sets the depth-stencil state for nn::vfx. wld::GfxObj registers these three functions for the objects'
     * draw paths, with the object as their user data.
     */
    static void SetDepthStencilStateCallback(nn::vfx::RenderStateSetArg& arg);
    static void SetRenderStateCallback(nn::vfx::RenderStateSetArg& arg);
    static void SetBlendStateCallback(nn::vfx::RenderStateSetArg& arg);

    /** The depth-stencil state the effects are drawn with now. */
    const nn::gfx::DepthStencilState* getDrawDepthStencilState() const {
        if (m_DrawsFromHook) {
            return &m_DepthFailState;
        }
        if (m_DrawFlags != DRAW_PATH_SILHOUETTE) {
            if (m_DrawFlags == DRAW_PATH_FORWARD_PRE_REFLECTION) {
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
    // Whether the object draws through the manager's sort buffer (set when it draws one of
    // DRAW_PATHS_SORTED).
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

/** Draws the effects that serve as shadows. */
class EffectDrawObjFakeShadow : public RenderObj, private UtilMixin {
public:
    explicit EffectDrawObjFakeShadow(Manager& manager);
    ~EffectDrawObjFakeShadow() override;
    /** Hands the object to the manager's delayed deletion. */
    bool destroy() override;
    void calc() override;  // (empty)
    void draw(CommandBuffer& buffer) override;
    void drawHidden(CommandBuffer& buffer) override;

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

/** Draws the effects of draw path 1 into `buffer` (wld::GfxObj keeps it as a draw function). */
bool DrawEffectsOfPath1(CommandBuffer& buffer);

}  // namespace gfx
