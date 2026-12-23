#pragma once

// gfx::SceneObj (RTTI name): a render object that draws a scene of models into its own frame
// buffer. Eight classes derive from it (SceneObjForwardDefault, SceneObjForwardOpaque,
// SceneObjAfterPP, SceneObjAfterPP2D, SceneObjAfterReflection, SceneObjOrthoClipZ,
// SceneObjOffscreen, VirtualScene). Only the members that decompiled code reads are mapped;
// their names are invented except where noted (NAME_PROVENANCE.md).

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


class SceneObj : public RenderObj {
public:
    // Inlined into the subclasses' constructors (CombineAlbedoScene's, 0x7100a80928) and into
    // wld::GfxObj::initialize. Bit 0 of `flags` makes the element managers parallel.
    explicit SceneObj(Manager& manager, u32 flags = 0);
    ~SceneObj() override;                          // 0x7100337a3c
    bool destroy() override;                       // 0x710032f8a8
    void calc() override;                          // 0x710032fbbc
    void makeUpdateTask() override;                // 0x7100330460
    void waitUpdateTask() override;                // 0x7100330670
    void draw(CommandBuffer& buffer) override;     // 0x7100330700
    void prepareDraw() override;                   // 0x7100330740
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x71003307ec
    void drawPost(CommandBuffer& buffer) override;  // 0x7100330f58
    void exchangeParams(ParamArchive& archive) override;  // 0x71003313e8
    // The size the scene is drawn at: the custom size, or the manager's screen size (slot 15,
    // 0x7100331344, and slot 16, 0x7100331394).
    virtual f32 getWidth() const;
    virtual f32 getHeight() const;
    // Picks the draw elements of the scene from `manager` and returns their count (slot 17,
    // 0x7100330f5c; name from a lambda).
    virtual s32 _pickupCore(const element::Manager* manager);

    // Takes `model` out of the scene and queues it for deletion (0x710032fa54).
    void removeModel(ModelObj* model);
    // Adds `model` to the scene's models (0x71003310f4) and `obj` to its update objects
    // (0x710033121c).
    void addModel(ModelObj* model);
    void addUpdateObj(UpdateObj* obj);

    // Updates the update objects and the models, in parallel on the worker pool when the
    // manager's flags ask for it and `serial` is clear, then sets up the element managers' view
    // (0x710032fe20; calc's tail).
    void _update(bool serial);

    // Hands the camera's view to the renderer for the scene's pass.
    void setRendererView() {
        Renderer* renderer = m_Renderer;
        size_t pass = m_Pass;
        renderer->m_Views[pass] = m_Camera->m_RenderView;
    }
    // The scene whose element manager holds what this scene draws: the model scene, unless the
    // models are collected into this scene's own manager.
    // The scene draws its depth before its colours: the renderer allows it for the screen in
    // use, and the scene has a second element manager, its own frame buffer and its own models.
    bool drawsDepthFirst() const {
        bool docked = m_Manager->m_IsDocked;
        u64 flags = m_Renderer->m_DepthPrepassFlags;
        if (docked) {
            if ((flags & 1) == 0) {
                return false;
            }
        } else if ((flags & 2) == 0) {
            return false;
        }
        return m_SubElementManager != nullptr && !m_UsesSharedTarget && m_ModelScene == nullptr;
    }
    // The depth view the scene draws with in `frameBuffer`.
    nn::gfx::DepthStencilView* getDepthTarget(const FrameBuffer* frameBuffer) const {
        if (m_DepthBuffer != nullptr) {
            return m_DepthBuffer->m_Targets.get();
        }
        return FrameBuffer::SelectDepthTarget(frameBuffer->m_Depth.get(), frameBuffer->m_SharedDepth);
    }
    // Makes the scene's own frame buffer the render targets, if it still exists.
    void setRenderTargets(CommandBuffer& buffer) {
        if (std::shared_ptr<FrameBuffer> frameBuffer = m_FrameBuffer.lock()) {
            if (m_DepthBuffer == nullptr) {
                frameBuffer->setRenderTargets(buffer);
            } else {
                SetRenderTargets(buffer, frameBuffer.get(), m_DepthBuffer->m_Targets.get());
            }
        }
    }
    // Makes the depth buffer of the scene's own frame buffer the only render target.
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
    // Makes the colour buffers of `frameBuffer` and `depth` the render targets.
    static void SetRenderTargets(CommandBuffer& buffer, const FrameBuffer* frameBuffer,
                                 nn::gfx::DepthStencilView* depth) {
        const nn::gfx::ColorTargetView* const* targets = frameBuffer->m_ColorTargets;
        s32 count = frameBuffer->m_ColorCount;
        buffer.current().SetRenderTargets(count, targets, depth);
    }
    SceneObj* getElementScene() { return m_ModelScene != nullptr && !m_CollectsModelScene ? m_ModelScene : this; }

    // Reserves the model lists and creates the element list and both element managers
    // (0x710032f32c; the constructor's tail). Bit 0 of `flags` is the managers' InitArg::m_Flag.
    void _setup(u32 flags);

    Renderer* m_Renderer;  // 0x598: the manager's
    Camera* m_Camera = nullptr;  // 0x5a0
    // The frame buffer the scene draws into, unless it draws into the shared targets.
    std::weak_ptr<FrameBuffer> m_FrameBuffer;  // 0x5a8
    // The depth buffer the scene draws with in place of its own (provisional name).
    DepthBuffer* m_DepthBuffer = nullptr;  // 0x5b8
    // Another scene whose models this scene draws, or null for its own.
    SceneObj* m_ModelScene = nullptr;     // 0x5c0
    // The model scene's models are collected into this scene's element manager; otherwise its
    // elements are drawn as that scene collected them.
    bool m_CollectsModelScene = false;  // 0x5c8
    std::vector<ModelObj*> m_Models;  // 0x5d0: the models the scene draws
    std::vector<UpdateObj*> m_UpdateObjs;  // 0x5e8: deleted with the scene
    std::unique_ptr<element::List> m_Elements;  // 0x600: what _pickupCore picked
    // Empty in every scene traced (provisional name).
    std::string m_Label;  // 0x608
    // The point and spot lights of the scene (eft::Emitter makes and destroys its lights in it).
    LightGroup* m_LightGroup = nullptr;  // 0x620
    // The draw elements of the scene (prepareDraw passes them to _pickupCore); other render
    // objects pick from them too.
    std::unique_ptr<element::Manager> m_ElementManager;  // 0x628
    // A second element manager given the same view (provisional name).
    std::unique_ptr<element::Manager> m_SubElementManager;  // 0x630
    // The collect types (element::Element::m_CollectType bits) the scene picks.
    u32 m_CollectMask = 1;  // 0x638
    // The pass the scene draws: its renderer view and what its models collect.
    size_t m_Pass = 9;  // 0x640
    // The scene draws into the manager's shared buffers rather than its own frame buffer; such a
    // scene (and one drawing another scene's models) has no parameters of its own unless
    // m_HasOwnParams is set (provisional names).
    bool m_UsesSharedTarget = false;  // 0x648
    // Among the shared targets, the scene draws into Manager::m_SharedFrameBuffer and the whole
    // screen rather than into m_SceneFrameBuffer (provisional name).
    bool m_DrawsAlone = false;  // 0x649
    s32 m_DrawOption = 0;  // 0x64c: zero in every scene traced (provisional name)
    // The states drawMain leaves as they are (element::Manager::applyStates).
    s32 m_StateMask = 0;  // 0x650
    // The distances where the models switch to their level-of-detail models 1-3 ("start_lod1"...).
    std::vector<f32> m_LodStarts;  // 0x658
    // The step of drawMain: 1 while the depth is drawn first, 2 after it, else 0.
    s32 m_DrawStep = 0;  // 0x670
    // The GPU memory of the scene's render objects (wld::GfxObj::createMemoryPoolSet).
    MemoryPoolSet* m_MemoryPoolSet = nullptr;  // 0x678
    bool m_HasCustomSize = false;  // 0x680
    s32 m_CustomWidth = 0;     // 0x684
    s32 m_CustomHeight = 0;    // 0x688
    bool m_HasOwnParams = false;      // 0x68c
    bool m_UsesAnisoSetting = false;  // 0x68d: "useAnisoSetting"
    // The anisotropic filtering level of each texture kind (ANISO_KIND_NAMES; the seventh is not
    // exchanged) at the low, middle and high settings ("anisotropic_low_<kind>" ...): 1, 2 and 4 by
    // default (provisional name).
    static const s32 ANISO_ROWS = 3;
    static const s32 ANISO_KINDS = 7;
    static const s32 ANISO_EXCHANGED_KINDS = 6;
    s32 m_AnisoLevels[ANISO_ROWS][ANISO_KINDS];  // 0x690
    u8 m_PassBits = 0x3f;  // 0x6e4: six bits set in every scene traced (provisional name)
};
static_assert(sizeof(SceneObj) == 0x6f0, "SceneObj layout");
static_assert(offsetof(SceneObj, m_Renderer) == 0x598, "SceneObj layout");
static_assert(offsetof(SceneObj, m_Label) == 0x608, "SceneObj layout");
static_assert(offsetof(SceneObj, m_DrawStep) == 0x670, "SceneObj layout");
static_assert(offsetof(SceneObj, m_PassBits) == 0x6e4, "SceneObj layout");

class SceneObjForwardOpaque : public SceneObj {
public:
    // Inlined into wld::GfxObj::initialize.
    explicit SceneObjForwardOpaque(Manager& manager) : SceneObj(manager) {}
    ~SceneObjForwardOpaque() override;  // 0x7100337c08 (deleting; the complete one is SceneObj's)
    s32 _pickupCore(const element::Manager* manager) override;  // 0x710033195c
};

class SceneObjOrthoClipZ : public SceneObj {
public:
    explicit SceneObjOrthoClipZ(Manager& manager);  // 0x710033397c
    ~SceneObjOrthoClipZ() override;  // 0x7100337c4c
    // SceneObj's update, viewed orthographically (0x7100333b60).
    void calc() override;
    // Collects the models without handing a view to the renderer (0x7100333b8c).
    void prepareDraw() override;
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x7100333ca8
    s32 _pickupCore(const element::Manager* manager) override;     // 0x7100333bec

    std::unique_ptr<element::List> m_ClipElements;  // 0x6e8 (provisional name)
    // drawMain picks the elements between the two depths into m_ClipElements (provisional names).
    bool m_ClipsDepth = true;    // 0x6f0
    f32 m_ClipDepthMax = 1.0f;   // 0x6f4: the elements picked are nearer
    f32 m_ClipDepthMin = 0.0f;   // 0x6f8: and not nearer than this
};
static_assert(sizeof(SceneObjOrthoClipZ) == 0x700, "SceneObjOrthoClipZ layout");
static_assert(offsetof(SceneObjOrthoClipZ, m_ClipElements) == 0x6e8, "SceneObjOrthoClipZ layout");
static_assert(offsetof(SceneObjOrthoClipZ, m_ClipDepthMin) == 0x6f8, "SceneObjOrthoClipZ layout");

class SceneObjAfterPP : public SceneObj {
public:
    explicit SceneObjAfterPP(Manager& manager);  // 0x7100332264
    ~SceneObjAfterPP() override;  // 0x710033253c
    void calc() override;          // 0x71003326bc
    void draw(CommandBuffer& buffer) override;  // 0x7100332f28
    void prepareDraw() override;                // 0x7100332f68
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x7100333014
    void drawPost(CommandBuffer& buffer) override;                 // 0x710033311c

    u8 pad_6e5[0x6f0 - 0x6e5];
    // Set by SceneObjAfterPP2D::_setup (its lambda has this signature; provisional name).
    std::function<void(CommandBuffer&)> m_DrawHook;  // 0x6f0
    // The constants and their buffer are set up; calc fills them only then (provisional name).
    bool m_IsReady = false;  // 0x720
    // What calc accumulates and writes into m_Uniform (provisional name).
    static const s32 CONSTANT_COUNT = 4;
    nn::util::Vector3fType m_Constants[CONSTANT_COUNT];  // 0x730
    UniformBuffer m_Uniform;  // 0x770: bound to constant buffer slot 10 by drawMain
    // drawMain draws into the manager's cleared "full_d24s8" depth buffer (provisional name).
    bool m_UsesSharedDepth = false;  // 0x810
};
static_assert(sizeof(SceneObjAfterPP) == 0x820, "SceneObjAfterPP layout");
static_assert(offsetof(SceneObjAfterPP, m_DrawHook) == 0x6f0, "SceneObjAfterPP layout");
static_assert(offsetof(SceneObjAfterPP, m_UsesSharedDepth) == 0x810, "SceneObjAfterPP layout");

class SceneObjAfterPP2D : public SceneObjAfterPP, private UtilMixin {
public:
    // Inlined into wld::GfxObj::initialize ("fld2DAfterPP").
    explicit SceneObjAfterPP2D(Manager& manager) : SceneObjAfterPP(manager), m_SourceScene(nullptr) { _setup(); }
    ~SceneObjAfterPP2D() override;  // 0x7100333320
    void calc() override;            // 0x7100333600
    void draw(CommandBuffer& buffer) override;  // 0x7100333604
    void prepareDraw() override;                // 0x7100333644
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x71003336f0
    void drawPost(CommandBuffer& buffer) override;                 // 0x7100333978
    s32 _pickupCore(const element::Manager* manager) override;     // 0x71003334f0

    // Builds the stencil states and the draw hook (0x7100333120).
    void _setup();

    nn::gfx::DepthStencilState m_MaskClear;  // 0x830 (provisional names)
    nn::gfx::DepthStencilState m_MaskWrite;  // 0x84c
    // The scene whose elements of shader type 0x25 are drawn into the stencil before this scene
    // (provisional name).
    SceneObj* m_SourceScene;  // 0x868
    // Freed by the destructor; its use is not traced (provisional name and element type).
    std::vector<u32> m_Work;  // 0x870
};
static_assert(sizeof(SceneObjAfterPP2D) == 0x890, "SceneObjAfterPP2D layout");
static_assert(offsetof(SceneObjAfterPP2D, m_MaskClear) == 0x830, "SceneObjAfterPP2D layout");
static_assert(offsetof(SceneObjAfterPP2D, m_Work) == 0x870, "SceneObjAfterPP2D layout");

// The scene drawn only while the renderer draws the reflection pass's follow-up.
class SceneObjAfterReflection : public SceneObj {
public:
    // Inlined into wld::GfxObj::initialize ("AfterReflection").
    explicit SceneObjAfterReflection(Manager& manager) : SceneObj(manager) {}
    ~SceneObjAfterReflection() override;  // 0x7100337d8c (deleting; the complete one is SceneObj's)
    void draw(CommandBuffer& buffer) override;  // 0x710033786c
    void prepareDraw() override;                // 0x71003378c8
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x71003379ac
    void drawPost(CommandBuffer& buffer) override;                 // 0x71003379e0
    // The count picked by the last prepareDraw (0x71003379e4).
    s32 _pickupCore(const element::Manager* manager) override;
};

}  // namespace gfx
