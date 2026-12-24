#pragma once

// gfx::SceneObj: a render object that draws a scene of models into its own frame buffer. Eight
// classes derive from it (SceneObjForwardDefault, SceneObjForwardOpaque, SceneObjAfterPP, SceneObjAfterPP2D,
// SceneObjAfterReflection, SceneObjOrthoClipZ, SceneObjOffscreen, VirtualScene).

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gfx/element.h"
#include "gfx/frame_buffer.h"

#include "gfx/manager.h"
#include "gfx/camera.h"
#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util_mixin.h"
#include "types.h"

namespace gfx {

class Camera;
class LightGroup;
class DepthBuffer;
class MemoryPoolSet;
class ModelObj;
class Renderer;
class UpdateObj;


/**
 * A set of models that are updated together and drawn as one step of the frame, seen through one camera. Each
 * frame calc updates the models, prepareDraw collects their draw elements and drawMain picks, sorts and draws
 * them. A scene can also draw the models of another scene again (m_ModelScene): that is how the passes after
 * the first are made.
 */
class SceneObj : public RenderObj {
public:
    /**
     * Makes a scene without models (see _setup). Bit 0 of `flags` has its element managers draw on threads of
     * their own.
     */
    explicit SceneObj(Manager& manager, u32 flags = 0);
    ~SceneObj() override;
    bool destroy() override;
    void calc() override;
    void makeUpdateTask() override;
    void waitUpdateTask() override;
    void draw(CommandBuffer& buffer) override;
    void prepareDraw() override;
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    void drawPost(CommandBuffer& buffer) override;
    void exchangeParams(ParamArchive& archive) override;
    /** The size the scene is drawn at: the custom size, or the manager's screen size. */
    virtual f32 getWidth() const;
    virtual f32 getHeight() const;
    /**
     * Picks the draw elements of the scene from `manager` and returns their count (name from a lambda's
     * type).
     */
    virtual s32 _pickupCore(const element::Manager* manager);

    /** Takes `model` out of the scene and queues it for deletion. */
    void removeModel(ModelObj* model);
    /** Adds `model` to the models the scene updates and draws. */
    void addModel(ModelObj* model);
    /** Adds an object that the scene updates before its models and deletes with itself. */
    void addUpdateObj(UpdateObj* obj);

    /**
     * Updates the update objects, then the models and their world matrices, and gives the element managers
     * the camera's view. The work runs on the worker pool when the manager's update flags ask for it and
     * `serial` is clear.
     */
    void _update(bool serial);

    /** Hands the camera's view to the renderer for the scene's pass. */
    void setRendererView() {
        Renderer* renderer = m_Renderer;
        size_t pass = m_Pass;
        renderer->m_Views[pass] = m_Camera->m_RenderView;
    }
    /**
     * Whether the scene draws its depth before its colours: the optimization settings ask for it, and the
     * scene has a second element manager, its own frame buffer and its own models.
     */
    bool drawsDepthFirst() const {
        bool docked = m_Manager->m_IsDocked;
        u64 flags = m_Renderer->m_OptimizationFlags;
        if (docked) {
            if ((flags & Renderer::OPTIMIZATION_DEPTH_FIRST_DOCKED) == 0) {
                return false;
            }
        } else if ((flags & Renderer::OPTIMIZATION_DEPTH_FIRST_HANDHELD) == 0) {
            return false;
        }
        return m_SubElementManager != nullptr && !m_UsesSharedTarget && m_ModelScene == nullptr;
    }
    /** The depth view the scene draws with in `frameBuffer`. */
    nn::gfx::DepthStencilView* getDepthTarget(const FrameBuffer* frameBuffer) const {
        if (m_DepthBuffer != nullptr) {
            return m_DepthBuffer->m_Targets.get();
        }
        return FrameBuffer::SelectDepthTarget(frameBuffer->m_Depth.get(), frameBuffer->m_SharedDepth);
    }
    /** Makes the scene's own frame buffer the render targets, if it still exists. */
    void setRenderTargets(CommandBuffer& buffer) {
        if (std::shared_ptr<FrameBuffer> frameBuffer = m_FrameBuffer.lock()) {
            if (m_DepthBuffer == nullptr) {
                frameBuffer->setRenderTargets(buffer);
            } else {
                SetRenderTargets(buffer, frameBuffer.get(), m_DepthBuffer->m_Targets.get());
            }
        }
    }
    /** Makes the depth buffer of the scene's own frame buffer the only render target. */
    void setDepthTarget(CommandBuffer& buffer) {
        if (std::shared_ptr<FrameBuffer> frameBuffer = m_FrameBuffer.lock()) {
            if (m_DepthBuffer == nullptr) {
                frameBuffer->setDepthTarget(buffer);
                return;
            }
            nn::gfx::DepthStencilView* depth = m_DepthBuffer->m_Targets.get();
            if (depth != nullptr) {
                nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr, depth->ToData()->pNvnTexture,
                                                 depth->ToData()->pNvnTextureView);
            }
        }
    }
    /** Makes the colour buffers of `frameBuffer` and `depth` the render targets. */
    static void SetRenderTargets(CommandBuffer& buffer, const FrameBuffer* frameBuffer,
                                 nn::gfx::DepthStencilView* depth) {
        const nn::gfx::ColorTargetView* const* targets = frameBuffer->m_ColorTargets;
        s32 count = frameBuffer->m_ColorCount;
        buffer.current().SetRenderTargets(count, targets, depth);
    }
    /**
     * The scene whose element manager holds what this scene draws: the model scene, unless the models are
     * collected into this scene's own manager.
     */
    SceneObj* getElementScene() { return m_ModelScene != nullptr && !m_CollectsModelScene ? m_ModelScene : this; }

    /**
     * Makes the empty scene: reserves the model lists and creates the element list and both element managers.
     * With bit 0 of `flags` the element managers draw on threads of their own.
     */
    void _setup(u32 flags);

    Renderer* m_Renderer;  // 0x598: the manager's
    Camera* m_Camera = nullptr;  // 0x5a0
    // The frame buffer the scene draws into, unless it draws into the shared targets.
    std::weak_ptr<FrameBuffer> m_FrameBuffer;  // 0x5a8
    // The depth buffer the scene draws with in place of its own.
    DepthBuffer* m_DepthBuffer = nullptr;  // 0x5b8
    // Another scene whose models this scene draws, or null for its own.
    SceneObj* m_ModelScene = nullptr;     // 0x5c0
    // The model scene's models are collected into this scene's element manager; otherwise its
    // elements are drawn as that scene collected them.
    bool m_CollectsModelScene = false;  // 0x5c8
    std::vector<ModelObj*> m_Models;  // 0x5d0: the models the scene draws
    std::vector<UpdateObj*> m_UpdateObjs;  // 0x5e8: deleted with the scene
    std::unique_ptr<element::List> m_Elements;  // 0x600: what _pickupCore picked
    std::string reserved_608;  // 0x608: always empty
    // The point and spot lights of the scene (eft::Emitter makes and destroys its lights in it).
    LightGroup* m_LightGroup = nullptr;  // 0x620
    // The draw elements of the scene (prepareDraw passes them to _pickupCore); other render
    // objects pick from them too.
    std::unique_ptr<element::Manager> m_ElementManager;  // 0x628
    // A second element manager given the same view.
    std::unique_ptr<element::Manager> m_SubElementManager;  // 0x630
    // The kinds of elements the scene picks: element::COLLECT_* bits.
    u32 m_CollectMask = element::COLLECT_DEFAULT;  // 0x638
    // What the models collect elements for, a CollectType; also the index of the scene's view in the renderer.
    size_t m_Pass = 9;  // 0x640: COLLECT_TYPE_DEFAULT
    // The scene draws into the manager's shared buffers rather than its own frame buffer; such a scene (and
    // one drawing another scene's models) has no parameters of its own unless m_HasOwnParams is set.
    bool m_UsesSharedTarget = false;  // 0x648
    // Among the shared targets, the scene draws into Manager::m_SharedFrameBuffer and the whole screen rather
    // than into m_SceneFrameBuffer.
    bool m_DrawsAlone = false;  // 0x649
    s32 reserved_64c = 0;  // 0x64c
    // The states drawMain leaves as they are (element::KEEP_*).
    s32 m_StateMask = 0;  // 0x650
    // The distances where the models switch to their level-of-detail models 1-3 ("start_lod1"...).
    std::vector<f32> m_LodStarts;  // 0x658
    // The part of drawMain in progress: SUB_RENDER_PASS_DEPTH while the depth is drawn first,
    // SUB_RENDER_PASS_COLOR after it, else SUB_RENDER_PASS_ALL.
    s32 m_DrawStep = SUB_RENDER_PASS_ALL;  // 0x670
    // The GPU memory of the scene's render objects (wld::GfxObj::createMemoryPoolSet).
    MemoryPoolSet* m_MemoryPoolSet = nullptr;  // 0x678
    bool m_HasCustomSize = false;  // 0x680
    s32 m_CustomWidth = 0;     // 0x684
    s32 m_CustomHeight = 0;    // 0x688
    bool m_HasOwnParams = false;      // 0x68c
    bool m_UsesAnisoSetting = false;  // 0x68d: "useAnisoSetting"
    // The anisotropic filtering level of each texture kind (the seventh is not exchanged)
    // at the low, middle and high settings ("anisotropic_low_<kind>" ...): 1, 2 and 4 by default.
    static const s32 ANISO_ROWS = 3;
    static const s32 ANISO_KINDS = 7;
    static const s32 ANISO_EXCHANGED_KINDS = 6;
    s32 m_AnisoLevels[ANISO_ROWS][ANISO_KINDS];  // 0x690
    u8 reserved_6e4 = 0x3f;  // 0x6e4
};
static_assert(sizeof(SceneObj) == 0x6f0, "SceneObj layout");
static_assert(offsetof(SceneObj, m_Renderer) == 0x598, "SceneObj layout");
static_assert(offsetof(SceneObj, reserved_608) == 0x608, "SceneObj layout");
static_assert(offsetof(SceneObj, m_DrawStep) == 0x670, "SceneObj layout");
static_assert(offsetof(SceneObj, reserved_6e4) == 0x6e4, "SceneObj layout");

/** A forward pass over the lit scene that draws only its opaque elements ("fldForwardOpaque"). */
class SceneObjForwardOpaque : public SceneObj {
public:
    explicit SceneObjForwardOpaque(Manager& manager) : SceneObj(manager) {}
    ~SceneObjForwardOpaque() override;
    s32 _pickupCore(const element::Manager* manager) override;
};

/**
 * The 2D scene of an orthographic camera: its elements are ordered by z alone and only those between two depths
 * are drawn. The planar shadow receivers can be drawn into the depth first, to hide what lies behind them.
 */
class SceneObjOrthoClipZ : public SceneObj {
public:
    explicit SceneObjOrthoClipZ(Manager& manager);
    ~SceneObjOrthoClipZ() override;
    /** Updates the scene as SceneObj does, then has the elements sorted by their z alone. */
    void calc() override;
    /** Collects the draw elements of the models without handing the camera's view to the renderer. */
    void prepareDraw() override;
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    s32 _pickupCore(const element::Manager* manager) override;

    std::unique_ptr<element::List> m_ClipElements;  // 0x6e8
    // drawMain draws the planar shadow receivers (m_ClipElements) into the depth first.
    bool m_ClipsDepth = true;    // 0x6f0
    f32 m_ClipDepthMax = 1.0f;   // 0x6f4: the elements picked are nearer
    f32 m_ClipDepthMin = 0.0f;   // 0x6f8: and not nearer than this
};
static_assert(sizeof(SceneObjOrthoClipZ) == 0x700, "SceneObjOrthoClipZ layout");
static_assert(offsetof(SceneObjOrthoClipZ, m_ClipElements) == 0x6e8, "SceneObjOrthoClipZ layout");
static_assert(offsetof(SceneObjOrthoClipZ, m_ClipDepthMin) == 0x6f8, "SceneObjOrthoClipZ layout");

/**
 * A scene drawn after the post effects, so that they leave its models alone ("fldAfterPP", "fldLdr"). It lights
 * the player's silhouette itself, with the lights of the map that reach him.
 */
class SceneObjAfterPP : public SceneObj {
public:
    explicit SceneObjAfterPP(Manager& manager);
    ~SceneObjAfterPP() override;
    void calc() override;
    void draw(CommandBuffer& buffer) override;
    void prepareDraw() override;
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    void drawPost(CommandBuffer& buffer) override;

    u8 pad_6e5[0x6f0 - 0x6e5];
    /** Set by SceneObjAfterPP2D::_setup (its lambda has this signature). */
    std::function<void(CommandBuffer&)> m_DrawHook;  // 0x6f0
    // The constants and their buffer are set up; calc fills them only then.
    bool m_IsReady = false;  // 0x720
    // The light on the player from four directions, which calc sums up and writes into m_Uniform.
    static const s32 CONSTANT_COUNT = 4;
    nn::util::Vector3fType m_Constants[CONSTANT_COUNT];  // 0x730
    UniformBuffer m_Uniform;  // 0x770: bound to constant buffer slot 10 by drawMain
    // drawMain draws into the manager's cleared "full_d24s8" depth buffer.
    bool m_UsesSharedDepth = false;  // 0x810
};
static_assert(sizeof(SceneObjAfterPP) == 0x820, "SceneObjAfterPP layout");
static_assert(offsetof(SceneObjAfterPP, m_DrawHook) == 0x6f0, "SceneObjAfterPP layout");
static_assert(offsetof(SceneObjAfterPP, m_UsesSharedDepth) == 0x810, "SceneObjAfterPP layout");

/**
 * The 2D scene drawn after the post effects ("fld2DAfterPP"), left out where the 3D scene has elements that
 * belong in front of the interface (RENDER_CATEGORY_AFTER_UI).
 */
class SceneObjAfterPP2D : public SceneObjAfterPP, private UtilMixin {
public:
    explicit SceneObjAfterPP2D(Manager& manager) : SceneObjAfterPP(manager), m_SourceScene(nullptr) { _setup(); }
    ~SceneObjAfterPP2D() override;
    void calc() override;
    void draw(CommandBuffer& buffer) override;
    void prepareDraw() override;
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    void drawPost(CommandBuffer& buffer) override;
    s32 _pickupCore(const element::Manager* manager) override;

    /** Builds the stencil states and the draw hook. */
    void _setup();

    // Draws only outside the stencil mask, and clears it where it is met.
    nn::gfx::DepthStencilState m_MaskClear;  // 0x830
    // Sets the mask's bit where an element is visible.
    nn::gfx::DepthStencilState m_MaskWrite;  // 0x84c
    // The scene whose elements of RENDER_CATEGORY_AFTER_UI are drawn into the stencil before this scene.
    SceneObj* m_SourceScene;  // 0x868
    std::vector<u32> reserved_870;  // 0x870: always empty
};
static_assert(sizeof(SceneObjAfterPP2D) == 0x890, "SceneObjAfterPP2D layout");
static_assert(offsetof(SceneObjAfterPP2D, m_MaskClear) == 0x830, "SceneObjAfterPP2D layout");
static_assert(offsetof(SceneObjAfterPP2D, reserved_870) == 0x870, "SceneObjAfterPP2D layout");

/**
 * The scene of the shapes drawn after the reflections (their elements are element::COLLECT_AFTER_REFLECTION).
 */
class SceneObjAfterReflection : public SceneObj {
public:
    explicit SceneObjAfterReflection(Manager& manager) : SceneObj(manager) {}
    ~SceneObjAfterReflection() override;
    void draw(CommandBuffer& buffer) override;
    void prepareDraw() override;
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    void drawPost(CommandBuffer& buffer) override;
    /** Keeps the elements prepareDraw has picked and returns their count. */
    s32 _pickupCore(const element::Manager* manager) override;
};

}  // namespace gfx
