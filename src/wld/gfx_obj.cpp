// wld::GfxObj, the world's graphics (see include/wld/gfx_obj.h).

#include "nn/util/util_MathEst.h"
#include "wld/gfx_obj.h"
#include "wld/gfx_obj_event.h"

#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "gfx/cast_box_shadow_obj.h"
#include "global/c_collision_scene.h"
#include "script/game.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "eft/manager.h"
#include "fade/fade.h"
#include "gfx/camera.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/decal_renderer.h"
#include "gfx/deferred_coating.h"
#include "gfx/depth_shadow_obj.h"
#include "gfx/effect_draw_obj.h"
#include "gfx/element.h"
#include "gfx/extra_materials.h"
#include "gfx/gi_volumes.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/pera_obj_shadow.h"
#include "gfx/planar_shadow_receiver.h"
#include "gfx/shadow_receiver.h"
#include "gfx/ssao_obj.h"
#include "gfx/tile_based_obj.h"
#include "gfx/script_targets.h"
#include "gfx/manager.h"
#include "gfx/memory_pool_set.h"
#include "gfx/post/dof.h"
#include "gfx/pre_hud.h"
#include "gfx/scene_obj.h"
#include "gfx/texture.h"
#include "gfx/transfer_obj.h"
#include "mem/manager.h"
#include "gfx/scene_obj_offscreen.h"
#include "gfx/aurora_film_renderer.h"
#include "gfx/capture_floor.h"
#include "gfx/chara_env_obj.h"
#include "gfx/color_metal_effect_renderer.h"
#include "gfx/darkness_filter.h"
#include "gfx/decal_renderer_on_occlusion.h"
#include "gfx/effect_distributor.h"
#include "gfx/env_obj.h"
#include "gfx/event_distortion_filter.h"
#include "gfx/event_filters.h"
#include "gfx/exponential_fog.h"
#include "gfx/filters/silhouette_resolver.h"
#include "gfx/final_obj.h"
#include "gfx/house_door_filter.h"
#include "gfx/ldr_correction_filter.h"
#include "gfx/masked_model_renderer.h"
#include "gfx/masked_offscreen_renderer.h"
#include "gfx/mesh_fog_renderer.h"
#include "gfx/model_fade_renderer.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/monitor_scene.h"
#include "gfx/off_screen_shadow_obj.h"
#include "gfx/omni_shadow.h"
#include "gfx/post/bloom.h"
#include "gfx/post/tonemap.h"
#include "gfx/reflection_obj.h"
#include "gfx/shading_combine_albedo_scene.h"
#include "gfx/tracing_paper_obj.h"
#include "gfx/two_pass_transparent.h"
#include "gfx/virtual_scene.h"
#include "gfx/house_door_filter.h"
#include "nn/gfx/gfx_Nvn.h"
#include "util/ptr_holder.h"

namespace wld {

/** The names of the render objects that initialize created, in order. */
static std::vector<std::string> s_RenderObjNames;

/** Records the name of a render object initialize is about to create (name invented). */
static void AddRenderObjName(const char* name) {
    s_RenderObjNames.emplace_back(name);
}

/** Binds what the coating shaders of the after-PP passes read. */
static inline void BindCoating(gfx::DeferredCoating* coating, gfx::CommandBuffer& cmd) {
    {
        s32 current = cmd.m_Current;
        nn::gfx::GpuAddress address = coating->m_Constants.gpuAddress();
        cmd.m_Buffers[current].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, address,
                                                 coating->m_Constants.m_Size);
    }
    gfx::ExtraMaterials* materials = coating->m_Manager->m_Renderer->m_ExtraMaterials.get();
    nn::gfx::GpuAddress address;
    materials->m_Buffer.getGpuAddress(&address);
    s32 current = cmd.m_Current;
    size_t size = materials->getSize();
    cmd.m_Buffers[current].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
    cmd.current().SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, coating->m_RainbowLut,
                                       coating->m_Sampler.m_Slot);
}

/** Clears the pointers; initialize creates the objects. */
GfxObj::GfxObj()
    : m_Camera3d(),
      m_Camera3dOrtho(),
      m_Scenes(),
      m_OffscreenSceneCamera(),
      m_OffscreenScene(),
      pad_168(),
      m_CombineAlbedoCamera(),
      m_CombineAlbedoScene(),
      m_Environment(),
      m_EftDeferred(),
      m_EftMaskDeferred(),
      m_EftForwardPreReflection(),
      m_EftForwardPreModel(),
      m_EftForwardDefault(),
      m_EftForwardDefault2nd(),
      m_EftMaskForward(),
      m_EftSilhouetteEffect(),
      m_EftAfterPP(),
      m_Eft2dPreHud(),
      m_Eft2dEarly(),
      m_Eft2d(),
      m_EftFakeShadow(),
      m_CastBoxShadow(),
      m_DynamicObjShadow(),
      m_UncreatedShadow(),
      m_OmniShadow(),
      pad_238(),
      m_StencilShadow(),
      m_DropShadow(),
      m_PeraObjShadow(),
      m_Ssao(),
      m_ShadowReceiver(),
      m_GIVolumes(),
      m_DeferredShading(),
      m_DeferredCoating(),
      m_ExponentialFog(),
      m_EventFog(),
      m_Grass(),
      m_DeferredDecal(),
      m_ShadowDecal(),
      m_OcclusionDecal(),
      m_OcclusionDecalPostLighting(),
      m_EventFilter(),
      m_OverWriteColor(),
      m_CaptureImage(),
      m_CaptureImageUI(),
      m_CaptureFloor(),
      m_HouseDoorFilter(),
      m_Dof(),
      m_EventDof(),
      m_PlayerSilhouette(),
      m_EventSilhouette(),
      m_EventSilhouette2(),
      m_SilhouetteResolver(),
      m_FinalObj(),
      m_ReflectionObj(),
      m_ModelFadeRenderer(),
      m_ModelTranslucentRenderer(),
      m_TwoPassTransparent(),
      m_MonitorScene(),
      m_VirtualScene(),
      m_ShadedAlbedoScene(),
      pad_358(),
      m_ColorMetalEffect(),
      m_EffectDistributor(),
      m_AfterReflection(),
      m_FldForwardOpaque(),
      m_BtlForwardOpaque(),
      m_FldForwardDefault(),
      m_BtlForwardDefault(),
      m_SceneEarlyForward(),
      m_FldLdr(),
      m_BtlLdr(),
      m_FldAfterPP(),
      m_BtlAfterPP(),
      m_Fld2DAfterPP(),
      m_AfterPPLate(),
      m_LdrCorrectionFilter(),
      pad_3e0(),
      m_DistortionFilter(),
      m_RadialBlurFilter(),
      m_FeedbackBlurFilter(),
      m_MonitorFilter(),
      m_UncreatedFilter(),
      pad_410(),
      m_TracingPaper(),
      m_AuroraFilm(),
      m_MeshFog(),
      m_MaskedModelRenderer(),
      m_MaskedOffscreenRenderer(),
      m_Bloom(),
      m_DarknessFilter(),
      m_GlowFilter(),
      m_PlanarShadowReceiver2d(),
      m_LightGroups(),
      m_SceneIndex(),
      m_RenderParamsIds{std::string(), std::string()} {
    std::memset(&m_WasEventFogShown, 0, 5);
    std::memset(&reserved_4c0, 0, 5);
    m_MapOption = false;
    m_UsesDynamicPeraMask = false;
    m_PushedEftCategory = false;
}

/** finalize has let go of the objects by then. */
GfxObj::~GfxObj() {}

/** Replaces the memory pool set of `category` with a new one and hands it to the category's scenes. */
void GfxObj::createMemoryPoolSet(Category category) {
    std::unique_ptr<gfx::MemoryPoolSet, std::function<void(gfx::MemoryPoolSet*)>>& set =
        m_MemoryPoolSets[category];
    if (set) {
        set.reset();
    }
    std::string name = "undefined";
    switch (category) {
    case CATEGORY_FLD:
        name = "fld";
        break;
    case CATEGORY_BTL:
        name = "btl";
        break;
    }
    gfx::Manager* manager = gfx::g_Manager;
    set.reset(new gfx::MemoryPoolSet(manager));
    set.get_deleter() = [](gfx::MemoryPoolSet* pools) { gfx::g_Manager->delayDelete(pools); };
    gfx::MemoryPoolSet* pools = set.get();
    pools->m_Name = name.c_str();
    pools->addPool(0x2000000);
    pools->m_Mode = gfx::MemoryPoolSet::MODE_GROWING;
    // Hand the set to the category's scenes.
    gfx::MemoryPoolSet* current = m_MemoryPoolSets[category].get();
    switch (category) {
    case CATEGORY_BTL:
        m_Scenes[1].m_SceneObj->m_MemoryPoolSet = current;
        m_Scenes[1].m_SceneObj2d->m_MemoryPoolSet = current;
        m_Scenes[1].m_Scene2dEarly->m_MemoryPoolSet = current;
        break;
    case CATEGORY_FLD:
        m_Scenes[0].m_SceneObj->m_MemoryPoolSet = current;
        m_Scenes[0].m_Scene2dAfter->m_MemoryPoolSet = current;
        m_Scenes[0].m_SceneObj2d->m_MemoryPoolSet = current;
        m_Scenes[0].m_Scene2dEarly->m_MemoryPoolSet = current;
        m_CombineAlbedoScene->m_MemoryPoolSet = current;
        break;
    }
}

/**
 * Registers the image views of `texture`, if it has none yet, so that a compute pass can write it.
 */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void EnableImageSlots(gfx::Texture* texture) {
    texture->m_HasImageSlots = true;
    if (texture->m_ImageSlots.empty() && texture->m_ViewCount != 0) {
        texture->m_ImageSlots.resize(texture->m_ViewCount);
        for (s32 i = 0; i < texture->m_ViewCount; i++) {
            texture->m_ImageSlots[i] = texture->m_Manager->registerImage(&texture->m_Views[i]);
        }
    }
}

/** Sets a std::function member from a function made from a lambda. */
// FAKE: always_inline, so that it is inlined at every use.
template <class F>
__attribute__((always_inline)) static inline void SetFunction(F& member, const typename std::common_type<F>::type& func) {
    member = func;
}

/** Sets a std::function member; the function is made before the member is reached. */
// FAKE: always_inline, so that it is inlined at every use.
template <class F>
__attribute__((always_inline)) static inline void SetFunctionFrom(const typename std::common_type<F>::type& func, F& member) {
    member = func;
}

/**
 * Records the name of render object `name`, makes it as a T from the renderer's manager and
 * `args`, and adds it to the renderer at `priority` (each object of initialize is made so).
 */
// FAKE: always_inline, so that it is inlined at every use.
template <class T, class... Args>
__attribute__((always_inline)) static inline T* AddRenderObj(const char* name, s32 priority, Args... args) {
    AddRenderObjName(name);
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    // FAKE: the global operator new written out in place of `new`, which makes the compiler read the members of
    // the GfxObj again after each object is made.
    T* obj = new (mem::g_Manager->Alloc(sizeof(T), 0x10, 0)) T(*renderer->m_Manager, args...);
    renderer->add(obj, name, priority);
    return obj;
}

// AddRenderObj for an object whose constructor arguments are read from members of this one.
#define ADD_RENDER_OBJ_WITH(T, name, priority, ...)                                                      \
    ({                                                                                                   \
        AddRenderObjName(name);                                                                          \
        gfx::Renderer* renderer_ = gfx::g_Manager->m_Renderer;                                           \
        T* obj_ = new (mem::g_Manager->Alloc(sizeof(T), 0x10, 0)) T(*renderer_->m_Manager, __VA_ARGS__); \
        renderer_->add(obj_, name, priority);                                                            \
        obj_;                                                                                            \
    })

/** Makes a camera from `arg` and hands it to the manager. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline gfx::Camera* CreateCamera(const gfx::Camera::InitArg& arg) {
    gfx::Manager* manager = gfx::g_Manager;
    gfx::Camera* camera = new gfx::Camera(manager, arg);
    manager->addCamera(camera);
    return camera;
}

/** Points `camera` from `eye` at the origin, +Y up. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void LookAt(gfx::Camera* camera, const math::Vec3& eye) {
    gfx::cam::View* view = camera->m_View;
    view->m_At = math::Vec3(0.0f, 0.0f, 0.0f);
    view->m_Up = math::Vec3(0.0f, 1.0f, 0.0f);
    view->m_Eye = eye;
    view->calcLookAt(false);
}

/** Turns the depth test of `scene`'s elements on or off, in all of its depth states. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void SetDepthTest(gfx::SceneObj* scene, bool enable) {
    gfx::element::Manager* elements = scene->m_ElementManager.get();
    elements->m_DepthTest = enable;
    for (s32 i = 0; i < gfx::element::Manager::VARIANT_COUNT; i++) {
        NVNdepthStencilState* state = elements->m_DepthStencilStates[i].GetNvnDepthStencilState();
        pfnc_nvnDepthStencilStateSetDepthTestEnable(state, enable);
    }
}

/**
 * Gives `obj` a command buffer of its own, named after it, with `commandSize` bytes of
 * commands and `controlSize` of control memory per block.
 */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void CreateCommandBuffer(gfx::RenderObj* obj, size_t commandSize, size_t controlSize) {
    gfx::CommandBuffer::InitArg arg;
    arg.m_Type = nn::gfx::CommandBufferType_Nested;
    arg.m_CommandSize = commandSize;
    arg.m_ControlSize = controlSize;
    arg.m_Name = obj->m_Name;
    gfx::Manager* manager = obj->m_Manager;
    gfx::CommandBuffer* buffer = new gfx::CommandBuffer(manager, arg);
    manager->addCommandBuffer(buffer);
    obj->m_CommandBuffer = buffer;
}

/** The depth buffer of the manager's frame buffer `frameBuffer`. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline gfx::DepthBuffer* GetDepthBuffer(std::shared_ptr<gfx::FrameBuffer> frameBuffer) {
    gfx::DepthBuffer* shared = frameBuffer->m_SharedDepth;
    gfx::DepthBuffer* depth = frameBuffer->m_Depth.get();
    return shared == nullptr ? depth : shared;
}

/** Sets the frame buffer `scene` draws into. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void SetFrameBuffer(gfx::SceneObj* scene,
                                                                 std::shared_ptr<gfx::FrameBuffer> frameBuffer) {
    scene->m_FrameBuffer = frameBuffer;
}

/** Says whether `scene` draws into the shared target and whether it draws alone. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void SetSharedTarget(gfx::SceneObj* scene, bool usesSharedTarget,
                                                                  bool drawsAlone) {
    scene->m_UsesSharedTarget = usesSharedTarget;
    scene->m_DrawsAlone = drawsAlone;
}

/**
 * Makes the 3D scene `name` of the field or a battle: it draws the G-buffer pass (9) of the
 * models collected for it with `camera`.
 */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline gfx::SceneObj* Create3dScene(const char* name, gfx::Camera* camera) {
    gfx::SceneObj* scene = AddRenderObj<gfx::SceneObj>(name, 0x20, 1u);
    scene->m_Camera = camera;
    SetFrameBuffer(scene, gfx::g_Manager->m_GBuffer);
    scene->m_CollectMask = gfx::element::COLLECT_DEFAULT;
    scene->m_Pass = gfx::COLLECT_TYPE_DEFAULT;
    CreateCommandBuffer(scene, 0x100000, 0xc000);
    return scene;
}

/**
 * Makes the 2D scene `name`: it draws the 2D pass (10) of the elements of `collectMask` with
 * `camera` into the shared scene targets.
 */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline gfx::SceneObj* Create2dScene(const char* name, s32 priority, gfx::Camera* camera, u32 collectMask,
                                                                          bool depthTest) {
    gfx::SceneObj* scene = AddRenderObj<gfx::SceneObj>(name, priority, 0u);
    scene->m_Camera = camera;
    scene->m_CollectMask = collectMask;
    scene->m_Pass = gfx::COLLECT_TYPE_UNSORTED;
    SetDepthTest(scene, depthTest);
    SetSharedTarget(scene, true, false);
    SetFrameBuffer(scene, gfx::g_Manager->m_SceneFrameBuffer);
    return scene;
}

/**
 * A camera description with the defaults: perspective, 16:9, from 1 to 10000, the 1920x1080
 * screen centred on the origin.
 */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline gfx::Camera::InitArg MakeCameraArg(f32 fovy) {
    gfx::Camera::InitArg arg;
    arg.m_Name = nullptr;
    arg.m_IsOrtho = false;
    arg.m_FovyRad = fovy;
    arg.m_Aspect = 16.0f / 9.0f;
    arg.m_Near = 1.0f;
    arg.m_Far = 10000.0f;
    arg.m_Left = -960.0f;
    arg.m_Right = 960.0f;
    arg.m_Bottom = -540.0f;
    arg.m_Top = 540.0f;
    arg.reserved_2c = 0.0f;
    arg.m_Scale = 1.0f;
    arg.m_Memory = nullptr;
    return arg;
}

/**
 * The orthographic camera of the 2D scenes: the screen (1920x1080 unless given) centred on the
 * origin, depths 0 to 300.
 */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline gfx::Camera::InitArg Make2dCameraArg(const char* name, f32 fovy, f32 left = -960.0f,
                                                                                  f32 right = 960.0f, f32 bottom = -540.0f, f32 top = 540.0f) {
    gfx::Camera::InitArg arg = MakeCameraArg(fovy);
    arg.m_Name = name;
    arg.m_Left = left;
    arg.m_Right = right;
    arg.m_Bottom = bottom;
    arg.m_Top = top;
    arg.m_Near = 0.0f;
    arg.m_Far = 300.0f;
    arg.m_IsOrtho = true;
    return arg;
}

/** The perspective camera of the 3D scenes: 45 degrees, from 1 to 10000. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline gfx::Camera::InitArg Make3dCameraArg(const char* name, f32 fovy) {
    gfx::Camera::InitArg arg;
    arg.m_Memory = nullptr;
    arg.m_Right = 960.0f;
    arg.m_Bottom = -540.0f;
    arg.m_Top = 540.0f;
    arg.reserved_2c = 0.0f;
    arg.m_Scale = 1.0f;
    arg.m_Name = name;
    arg.m_FovyRad = fovy;
    arg.m_Aspect = 16.0f / 9.0f;
    arg.m_Near = 1.0f;
    arg.m_Far = 10000.0f;
    arg.m_Left = -960.0f;
    arg.m_IsOrtho = false;
    return arg;
}

/** Sets the frame buffer `obj` draws into. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void SetFrameBuffer(gfx::EffectDrawObj* obj,
                                                                 std::shared_ptr<gfx::FrameBuffer> frameBuffer) {
    obj->m_FrameBuffer = frameBuffer;
}

/** Gives an effect pass the colour buffer `name` to read. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void SetColorCapture(gfx::EffectDrawObj* obj, const char* name) {
    obj->m_ColorCapture = obj->m_Manager->findColorBuffer(name);
}

/** Gives an effect pass the depth buffer `name` to read. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void SetDepthCapture(gfx::EffectDrawObj* obj, const char* name) {
    obj->m_DepthCapture = obj->m_Manager->findDepthBuffer(name);
}

/** Makes `obj` bind `depth` in place of its frame buffer's depth. */
__attribute__((always_inline)) static inline void SetReplacementDepth(gfx::EffectDrawObj* obj,
                                                                      gfx::DepthBuffer* depth) {
    obj->m_ReplacementDepth = depth;
}

/** Lights `scene` with the lights of `group`. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void SetLightGroup(gfx::SceneObj* scene, gfx::LightGroup* group) {
    scene->m_LightGroup = group;
}

/** Makes `decal` read the opacity that the decal pass `source` drew. */
__attribute__((always_inline)) static inline void SetOpacitySource(gfx::DecalRendererOnOcclusion* decal,
                                                                   gfx::DecalRendererOnOcclusion* source) {
    decal->m_OpacitySource = source;
}

/** The object that `silhouette` is linked to. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void SetLinkedObj(gfx::filters::Silhouette* silhouette, gfx::RenderObj* obj) {
    silhouette->m_LinkedObj = obj;
}

/** Hides `obj` as its "visible" parameter off would. */
__attribute__((always_inline)) static inline void HideByParams(gfx::RenderObj* obj) {
    obj->m_IsVisible = false;
    obj->setHiddenByParams(true);
}

/**
 * The bounds of the field's collision mesh (the map's collision tree), false while no map
 * collision is loaded: the box that the field's shadows are fitted to.
 */
static inline bool GetMapCollisionBox(nn::util::Vector3f& min, nn::util::Vector3f& max) {
    if (std::shared_ptr<collision::hit::CheckCTree>(g_CollisionScene->m_Scene->m_Tree) == nullptr) {
        return false;
    }
    const CMeshWiiU& mesh = g_CollisionScene->m_Scene->m_Tree->m_MeshData->m_Scene->m_Mesh;
    float32x4_t lo = mesh.m_Min._v;
    float32x4_t hi = mesh.m_Max._v;
    min._v = lo;
    max._v = hi;
    return true;
}

/** The event that tells the render objects the size of the screen. */
inline gfx::SceneDrawEvent ScreenSizeEvent(const gfx::Manager* manager) {
    gfx::SceneDrawEvent event;
    event.m_Width = static_cast<f32>(manager->m_Width);
    event.m_Height = static_cast<f32>(manager->m_Height);
    event.m_ParamCount = 2;
    return event;
}

/**
 * Creates the world's graphics: in this order, the shared colour buffers, the field's and the battle's
 * cameras and scenes (3D G-buffer, 2D early/main/after layers, the 3D-camera 2D layer), the monitor, virtual,
 * albedo and offscreen scenes, the after-post-processing and forward scenes, the environment and fogs, the
 * depths of field, bloom and tone map, the effect passes, the probes and deferred shading, the shadows,
 * silhouettes and captures, grass, SSAO, the decals, the after-reflection pass and its copies of the deferred
 * passes, the coating, the event filters, the transparent and special-material renderers and the screen
 * filters. The numbers are each object's priority in the renderer (its draw order).
 */
void GfxObj::initialize() {
    {
        std::string empty = "";
        m_RenderParamsIds[0] = empty;
        m_RenderParamsIds[1] = empty;
    }
    gfx::g_Manager->pushMemoryOffsets();
    s_RenderObjNames.clear();
    gfx::Manager* manager = gfx::g_Manager;

    // The screen-size colour buffers: the multisampled one, its two captures (copied in and out
    // by copyCapture) and the pre-HUD one, at the docked or handheld size.
    manager->createColorBuffer(
        "full_r10g10b10a2", 1600, 900, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
        [](gfx::ColorBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); },
        [](gfx::TextureInitArg& arg) { arg.m_MultisampleCount = 4; }, nullptr);
    if (gfx::ColorBuffer* full = gfx::g_Manager->findColorBuffer("full_r10g10b10a2")) {
        EnableImageSlots(full);
    }
    gfx::g_Manager->createColorBuffer(
        "capture_r10g10b10a2", 1600, 900, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
        [](gfx::ColorBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); }, nullptr,
        [this](gfx::ColorBuffer* buffer, s32 width, s32 height, gfx::CommandBuffer& cmd, s32 mode) {
            return copyCapture(buffer, width, height, cmd, mode);
        });
    gfx::g_Manager->createColorBuffer(
        "capture_r10g10b10a2-1", 1600, 900, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
        [](gfx::ColorBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); }, nullptr,
        [this](gfx::ColorBuffer* buffer, s32 width, s32 height, gfx::CommandBuffer& cmd, s32 mode) {
            return copyCapture(buffer, width, height, cmd, mode);
        });
    gfx::g_Manager->createColorBuffer(
        "pre_hud", 1920, 1080, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
        [](gfx::ColorBuffer* buffer, s32, s32) {
            if (gfx::g_Manager->m_IsDocked) {
                buffer->resize(1920, 1080);
            } else {
                buffer->resize(1280, 720);
            }
        },
        nullptr, nullptr);

    AddRenderObj<gfx::PreHUD>("PreHUD", 0xd3);

    // The field's perspective camera and its orthographic twin.
    const f32 fovy = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180 * 45.0f;
    gfx::Camera* camera3d = CreateCamera(Make3dCameraArg("camera3d", fovy));
    m_Camera3d = camera3d;
    gfx::Camera* camera3dOrtho =
        CreateCamera(Make2dCameraArg("camera3dOrtho", fovy, -40.533335f, 40.533335f, -24.0f, 24.0f));
    LookAt(camera3d, math::Vec3(0.0f, 0.0f, 10.0f));
    m_Camera3dOrtho = camera3dOrtho;
    m_Scenes[0].m_Camera3d = camera3d;

    // The field: its 3D scene, then the 2D layers (early, main, after) under one 2D camera that
    // looks from z 1000 with depths 0 to 2000, and a second one for the after layer.
    m_Scenes[0].m_SceneObj = Create3dScene("fldScene3d", camera3d);
    gfx::Camera* camera2d = CreateCamera(Make2dCameraArg("camera2d", fovy));
    LookAt(camera2d, math::Vec3(0.0f, 0.0f, 100.0f));
    camera2d->m_View->m_Eye = math::Vec3(0.0f, 0.0f, 1000.0f);
    camera2d->m_View->calcLookAt(false);
    camera2d->m_Projection->m_Near = 0.0f;
    camera2d->m_Projection->m_Far = 2000.0f;
    camera2d->m_Projection->setTypeToOrtho(false);
    m_Scenes[0].m_Camera2d = camera2d;
    gfx::SceneObj* fldScene2d = Create2dScene(
        "fldScene2d", 0xe8, camera2d,
        gfx::element::COLLECT_ALL & ~(gfx::element::COLLECT_AFTER_PP_2D | gfx::element::COLLECT_CAPTURE_UI), false);
    CreateCommandBuffer(fldScene2d, 0x100000, 0xc000);
    m_Scenes[0].m_SceneObj2d = fldScene2d;
    m_Scenes[0].m_Camera2dEarly = m_Scenes[0].m_Camera2d;
    gfx::SceneObj* fldScene2dEarly =
        Create2dScene("fldScene2dEarly", 0xd4, m_Scenes[0].m_Camera2dEarly, gfx::element::COLLECT_ALL, true);
    CreateCommandBuffer(fldScene2dEarly, 0x10000, 0x2000);
    m_Scenes[0].m_Scene2dEarly = fldScene2dEarly;
    gfx::Camera* camera2dAfter = CreateCamera(Make2dCameraArg("camera2dAfter", fovy));
    LookAt(camera2dAfter, math::Vec3(0.0f, 0.0f, 100.0f));
    m_Scenes[0].m_Camera2dAfter = camera2dAfter;
    gfx::SceneObj* fldScene2dAfter =
        Create2dScene("fldScene2dAfter", 0xe9, camera2dAfter, gfx::element::COLLECT_ALL, false);
    CreateCommandBuffer(fldScene2dAfter, 0x10000, 0x2000);
    m_Scenes[0].m_Scene2dAfter = fldScene2dAfter;

    // The battle: the same, with one 2D camera for the early and main layers.
    gfx::Camera* btlCamera3d = CreateCamera(Make3dCameraArg("btlCamera3d", fovy));
    m_Scenes[1].m_Camera3d = btlCamera3d;
    m_Scenes[1].m_SceneObj = Create3dScene("btlScene3d", btlCamera3d);
    gfx::Camera* btlCamera2d = CreateCamera(Make2dCameraArg("btlCamera2d", fovy));
    LookAt(btlCamera2d, math::Vec3(0.0f, 0.0f, 100.0f));
    m_Scenes[1].m_Camera2d = btlCamera2d;
    gfx::SceneObj* btlScene2d = Create2dScene("btlScene2d", 0xe8, btlCamera2d, gfx::element::COLLECT_ALL, false);
    CreateCommandBuffer(btlScene2d, 0x100000, 0xc000);
    m_Scenes[1].m_SceneObj2d = btlScene2d;
    m_Scenes[1].m_Camera2dEarly = m_Scenes[1].m_Camera2d;
    gfx::SceneObj* btlScene2dEarly =
        Create2dScene("btlScene2dEarly", 0xd4, m_Scenes[1].m_Camera2dEarly, gfx::element::COLLECT_ALL, true);
    CreateCommandBuffer(btlScene2dEarly, 0x10000, 0x2000);
    m_Scenes[1].m_Scene2dEarly = btlScene2dEarly;

    // The monitor's scene: the field's 2D layer seen through the monitor model (hidden).
    gfx::Camera* monitorCamera = m_Scenes[0].m_Camera2d;
    gfx::MonitorScene* monitorScene = AddRenderObj<gfx::MonitorScene>("monitorScene", 0x18);
    m_MonitorScene = monitorScene;
    monitorScene->m_Camera = monitorCamera;
    monitorScene->m_CollectMask = gfx::element::COLLECT_ALL;
    static_cast<gfx::SceneObj*>(m_MonitorScene)->m_Pass = gfx::COLLECT_TYPE_UNSORTED;
    SetDepthTest(static_cast<gfx::SceneObj*>(m_MonitorScene), false);
    SetSharedTarget(static_cast<gfx::SceneObj*>(m_MonitorScene), true, false);
    m_MonitorScene->m_IsVisible = false;
    m_MonitorScene->setHiddenByScript(true);

    // The virtual scene and the albedo combination, both with the field's 2D camera.
    gfx::Camera* fldCamera2d = m_Scenes[0].m_Camera2d;
    gfx::VirtualScene* virtualScene = AddRenderObj<gfx::VirtualScene>("virtualScene", 0x18);
    m_VirtualScene = virtualScene;
    virtualScene->m_Camera = fldCamera2d;
    virtualScene->m_CollectMask = gfx::element::COLLECT_ALL;
    m_VirtualScene->m_Pass = gfx::COLLECT_TYPE_VIRTUAL;
    SetDepthTest(m_VirtualScene, true);
    m_VirtualScene->m_IsVisible = false;
    m_VirtualScene->setHiddenByScript(false);

    gfx::Camera* albedoCamera = m_Scenes[0].m_Camera2d;
    m_CombineAlbedoCamera = albedoCamera;
    gfx::CombineAlbedoScene* combineAlbedo = AddRenderObj<gfx::CombineAlbedoScene>("combineAlbedoScene", 0x18);
    combineAlbedo->m_Camera = albedoCamera;
    combineAlbedo->m_Pass = gfx::COLLECT_TYPE_DEFAULT;
    combineAlbedo->m_CollectMask = gfx::element::COLLECT_ALL;
    SetDepthTest(combineAlbedo, true);
    combineAlbedo->m_IsVisible = false;
    combineAlbedo->setHiddenByScript(false);
    CreateCommandBuffer(combineAlbedo, 0x40000, 0x2000);
    m_CombineAlbedoScene = combineAlbedo;
    m_ShadedAlbedoScene = combineAlbedo;

    // The offscreen scene's cameras: an orthographic one from z 12800 (depths 0 to 13000) and a
    // perspective one of 40 degrees placed so that the 1080 lines of the screen fill its view.
    gfx::Camera* offscreenOrtho = CreateCamera(Make2dCameraArg("cameraOffScreenOrtho", fovy));
    LookAt(offscreenOrtho, math::Vec3(0.0f, 0.0f, 100.0f));
    gfx::Camera* offscreen = CreateCamera(Make2dCameraArg("cameraOffScreen", fovy));
    LookAt(offscreen, math::Vec3(0.0f, 0.0f, 100.0f));
    m_Scenes[1].m_OffscreenCamera = offscreen;
    m_Scenes[1].m_OffscreenOrthoCamera = offscreenOrtho;
    {
        gfx::cam::View* view = offscreenOrtho->m_View;
        view->m_At = nn::util::Vector3f::Zero();
        view->m_Up = nn::util::Vector3f::UnitY();
        view->m_Eye = math::Vec3(0.0f, 0.0f, 12800.0f);
        view->calcLookAt(false);
        offscreenOrtho->m_Projection->m_Near = 0.0f;
        offscreenOrtho->m_Projection->m_Far = 13000.0f;
        offscreenOrtho->m_Projection->setTypeToOrtho(false);
    }
    {
        f32 distance = 540.0f / nn::util::TanEst(nn::util::DegreeToRadian(20.0f));
        gfx::cam::View* view = offscreen->m_View;
        view->m_At = nn::util::Vector3f::Zero();
        view->m_Up = nn::util::Vector3f::UnitY();
        view->m_Eye = math::Vec3(0.0f, 0.0f, distance);
        view->calcLookAt(false);
        gfx::cam::Projection* proj = offscreen->m_Projection;
        f32 near = distance * 0.05f;
        f32 far = distance + 100.0f;
        proj->m_Near = near;
        proj->m_Far = far;
        proj->m_FovyDeg = 40.0f;
        proj->m_Aspect = 16.0f / 9.0f;
        proj->m_FovyRad = nn::util::DegreeToRadian(40.0f);
        proj->setTypeToPerspective(false);
    }
    m_OffscreenSceneCamera = offscreen;

    // The drop shadows drawn from the offscreen scene, and that scene: it draws the field's 3D
    // and 2D scenes' masked models with its own two cameras into the shared frame buffer.
    gfx::OffScreenShadowObj* dropShadow = AddRenderObj<gfx::OffScreenShadowObj>("dropShadowObj", 0xd1);
    m_DropShadow = dropShadow;
    gfx::SceneObjOffscreen* offscreenScene = AddRenderObj<gfx::SceneObjOffscreen>("offScreenScene", 0xd1);
    gfx::Camera* offscreenSceneCamera = m_OffscreenSceneCamera;
    offscreenScene->m_Cameras[1] = offscreenOrtho;
    offscreenScene->m_CollectMask = gfx::element::COLLECT_ALL;
    offscreenScene->m_Cameras[0] = offscreenSceneCamera;
    SetDepthTest(offscreenScene, true);
    SetSharedTarget(offscreenScene, true, true);
    SetFrameBuffer(offscreenScene, gfx::g_Manager->m_SharedFrameBuffer);
    offscreenScene->m_MaskScenes[0] = m_Scenes[0].m_SceneObj;
    offscreenScene->m_MaskScenes[1] = m_Scenes[0].m_SceneObj2d;
    m_OffscreenScene = offscreenScene;
    m_DropShadow->m_Scene = offscreenScene;

    // The field's late after-post-processing scene (models of COLLECT_AFTER_PP_LATE) and its 2D
    // after-post-processing scene, which masks the 2D layer by the field's 3D scene.
    gfx::SceneObjAfterPP* afterPPLate = AddRenderObj<gfx::SceneObjAfterPP>("AfterPPLate", 0xd2);
    m_AfterPPLate = afterPPLate;
    afterPPLate->m_ModelScene = m_Scenes[0].m_SceneObj;
    afterPPLate->m_Camera = m_Scenes[0].m_Camera3d;
    SetFrameBuffer(afterPPLate, gfx::g_Manager->m_SharedFrameBuffer);
    afterPPLate->m_DepthBuffer = GetDepthBuffer(gfx::g_Manager->m_SharedFrameBuffer);
    afterPPLate->m_CollectMask = gfx::element::COLLECT_AFTER_PP_LATE;
    CreateCommandBuffer(afterPPLate, 0x10000, 0x2000);

    gfx::SceneObjAfterPP2D* fld2DAfterPP = AddRenderObj<gfx::SceneObjAfterPP2D>("fld2DAfterPP", 0xd2);
    gfx::SceneObj* fldModelScene2d = m_Scenes[0].m_SceneObj2d;
    m_Fld2DAfterPP = fld2DAfterPP;
    fld2DAfterPP->m_CollectsModelScene = true;
    fld2DAfterPP->m_ModelScene = fldModelScene2d;
    fld2DAfterPP->m_Camera = m_Scenes[0].m_Camera2d;
    SetFrameBuffer(fld2DAfterPP, gfx::g_Manager->m_SharedFrameBuffer);
    fld2DAfterPP->m_DepthBuffer = GetDepthBuffer(gfx::g_Manager->m_FrameBuffer);
    fld2DAfterPP->m_CollectMask = gfx::element::COLLECT_AFTER_PP_2D;
    fld2DAfterPP->m_SourceScene = m_Scenes[0].m_SceneObj;
    CreateCommandBuffer(fld2DAfterPP, 0x10000, 0x2000);

    m_HouseDoorFilter = AddRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter", 0xd2);

    // The forward scenes: opaque and default (both of COLLECT_LAYER) of the field and the
    // battle, and the early forward scene of the field.
    gfx::SceneObjForwardOpaque* fldForwardOpaque = AddRenderObj<gfx::SceneObjForwardOpaque>("fldForwardOpaque", 0x80);
    m_FldForwardOpaque = fldForwardOpaque;
    fldForwardOpaque->m_ModelScene = m_Scenes[0].m_SceneObj;
    fldForwardOpaque->m_Camera = m_Scenes[0].m_Camera3d;
    SetFrameBuffer(fldForwardOpaque, gfx::g_Manager->m_FrameBuffer);
    fldForwardOpaque->m_CollectMask = gfx::element::COLLECT_LAYER;
    CreateCommandBuffer(fldForwardOpaque, 0x10000, 0x2000);
    gfx::SceneObjForwardOpaque* btlForwardOpaque = AddRenderObj<gfx::SceneObjForwardOpaque>("btlForwardOpaque", 0x80);
    m_BtlForwardOpaque = btlForwardOpaque;
    btlForwardOpaque->m_ModelScene = m_Scenes[1].m_SceneObj;
    btlForwardOpaque->m_Camera = m_Scenes[1].m_Camera3d;
    SetFrameBuffer(btlForwardOpaque, gfx::g_Manager->m_FrameBuffer);
    btlForwardOpaque->m_CollectMask = gfx::element::COLLECT_LAYER;
    CreateCommandBuffer(btlForwardOpaque, 0x10000, 0x2000);

    gfx::SceneObjForwardDefault* sceneEarlyForward = AddRenderObj<gfx::SceneObjForwardDefault>("sceneEarlyForward", 0x80);
    m_SceneEarlyForward = sceneEarlyForward;
    sceneEarlyForward->m_ModelScene = m_Scenes[0].m_SceneObj;
    sceneEarlyForward->m_Camera = m_Scenes[0].m_Camera3d;
    SetFrameBuffer(sceneEarlyForward, gfx::g_Manager->m_FrameBuffer);
    m_SceneEarlyForward->m_CollectMask = gfx::element::COLLECT_LAYER;
    m_SceneEarlyForward->m_DrawsScene = false;
    m_SceneEarlyForward->m_PicksEarlyPass = true;
    gfx::SceneObjForwardDefault* fldForwardDefault = AddRenderObj<gfx::SceneObjForwardDefault>("fldForwardDefault", 0x88);
    m_FldForwardDefault = fldForwardDefault;
    fldForwardDefault->m_ModelScene = m_Scenes[0].m_SceneObj;
    fldForwardDefault->m_Camera = m_Scenes[0].m_Camera3d;
    SetFrameBuffer(fldForwardDefault, gfx::g_Manager->m_FrameBuffer);
    m_FldForwardDefault->m_CollectMask = gfx::element::COLLECT_LAYER;
    gfx::SceneObjForwardDefault* btlForwardDefault = AddRenderObj<gfx::SceneObjForwardDefault>("btlForwardDefault", 0x88);
    m_BtlForwardDefault = btlForwardDefault;
    btlForwardDefault->m_ModelScene = m_Scenes[1].m_SceneObj;
    btlForwardDefault->m_Camera = m_Scenes[1].m_Camera3d;
    SetFrameBuffer(btlForwardDefault, gfx::g_Manager->m_FrameBuffer);
    m_BtlForwardDefault->m_CollectMask = gfx::element::COLLECT_LAYER;

    // The after-post-processing scenes: the Ldr ones (COLLECT_LDR, with the depth of the
    // manager's frame buffer) and the AfterPP ones (COLLECT_AFTER_PP) of the field and the battle.
    gfx::SceneObjAfterPP* fldLdr = AddRenderObj<gfx::SceneObjAfterPP>("fldLdr", 0xcf);
    m_FldLdr = fldLdr;
    fldLdr->m_ModelScene = m_Scenes[0].m_SceneObj;
    fldLdr->m_Camera = m_Scenes[0].m_Camera3d;
    SetFrameBuffer(fldLdr, gfx::g_Manager->m_SharedFrameBuffer);
    fldLdr->m_DepthBuffer = GetDepthBuffer(gfx::g_Manager->m_FrameBuffer);
    fldLdr->m_CollectMask = gfx::element::COLLECT_LDR;
    CreateCommandBuffer(fldLdr, 0x10000, 0x2000);
    gfx::SceneObjAfterPP* btlLdr = AddRenderObj<gfx::SceneObjAfterPP>("btlLdr", 0xcf);
    m_BtlLdr = btlLdr;
    btlLdr->m_ModelScene = m_Scenes[1].m_SceneObj;
    btlLdr->m_Camera = m_Scenes[1].m_Camera3d;
    SetFrameBuffer(btlLdr, gfx::g_Manager->m_SharedFrameBuffer);
    btlLdr->m_DepthBuffer = GetDepthBuffer(gfx::g_Manager->m_FrameBuffer);
    btlLdr->m_CollectMask = gfx::element::COLLECT_LDR;
    CreateCommandBuffer(btlLdr, 0x10000, 0x2000);
    gfx::SceneObjAfterPP* fldAfterPP = AddRenderObj<gfx::SceneObjAfterPP>("fldAfterPP", 0xcf);
    m_FldAfterPP = fldAfterPP;
    fldAfterPP->m_ModelScene = m_Scenes[0].m_SceneObj;
    fldAfterPP->m_Camera = m_Scenes[0].m_Camera3d;
    SetFrameBuffer(fldAfterPP, gfx::g_Manager->m_SharedFrameBuffer);
    fldAfterPP->m_CollectMask = gfx::element::COLLECT_AFTER_PP;
    CreateCommandBuffer(fldAfterPP, 0x10000, 0x2000);
    gfx::SceneObjAfterPP* btlAfterPP = AddRenderObj<gfx::SceneObjAfterPP>("btlAfterPP", 0xcf);
    m_BtlAfterPP = btlAfterPP;
    btlAfterPP->m_ModelScene = m_Scenes[1].m_SceneObj;
    btlAfterPP->m_Camera = m_Scenes[1].m_Camera3d;
    SetFrameBuffer(btlAfterPP, gfx::g_Manager->m_SharedFrameBuffer);
    btlAfterPP->m_CollectMask = gfx::element::COLLECT_AFTER_PP;
    CreateCommandBuffer(btlAfterPP, 0x10000, 0x2000);

    // The 2D layers drawn with the 3D cameras (COLLECT_PERSPECTIVE_2D, no depth test) of the field and
    // the battle, and the battle's 2D layer after the 3D scene (COLLECT_AFTER_2D).
    gfx::SceneObj* fldPerspective2d = AddRenderObj<gfx::SceneObj>("fldPerspective2d", 0xe0, 0u);
    fldPerspective2d->m_ModelScene = m_Scenes[0].m_SceneObj;
    fldPerspective2d->m_Camera = m_Scenes[0].m_Camera3d;
    fldPerspective2d->m_CollectMask = gfx::element::COLLECT_PERSPECTIVE_2D;
    SetDepthTest(fldPerspective2d, false);
    SetSharedTarget(fldPerspective2d, true, false);
    SetFrameBuffer(fldPerspective2d, gfx::g_Manager->m_SceneFrameBuffer);
    m_Scenes[0].m_SubScene = fldPerspective2d;
    gfx::SceneObj* btlPerspective2d = AddRenderObj<gfx::SceneObj>("btlPerspective2d", 0xe0, 0u);
    btlPerspective2d->m_ModelScene = m_Scenes[1].m_SceneObj;
    btlPerspective2d->m_Camera = m_Scenes[1].m_Camera3d;
    btlPerspective2d->m_CollectMask = gfx::element::COLLECT_PERSPECTIVE_2D;
    SetDepthTest(btlPerspective2d, false);
    SetSharedTarget(btlPerspective2d, true, false);
    SetFrameBuffer(btlPerspective2d, gfx::g_Manager->m_SceneFrameBuffer);
    m_Scenes[1].m_SubScene = btlPerspective2d;

    gfx::Camera* btl3dAfter2dCamera = CreateCamera(Make2dCameraArg("btl3dAfter2d", fovy));
    LookAt(btl3dAfter2dCamera, math::Vec3(0.0f, 0.0f, 100.0f));
    m_Scenes[1].m_Camera2dAfter = btl3dAfter2dCamera;
    gfx::SceneObj* btl3dAfter2d = AddRenderObj<gfx::SceneObj>("btl3dAfter2d", 0xee, 0u);
    gfx::SceneObj* btlScene3d = m_Scenes[1].m_SceneObj;
    btl3dAfter2d->m_Camera = btl3dAfter2dCamera;
    btl3dAfter2d->m_CollectMask = gfx::element::COLLECT_AFTER_2D;
    btl3dAfter2d->m_Pass = gfx::COLLECT_TYPE_UNSORTED;
    btl3dAfter2d->m_ModelScene = btlScene3d;
    SetDepthTest(btl3dAfter2d, true);
    SetSharedTarget(btl3dAfter2d, true, false);
    SetFrameBuffer(btl3dAfter2d, gfx::g_Manager->m_SceneFrameBuffer);
    m_Scenes[1].m_Scene2dAfter = btl3dAfter2d;

    // The environment (sky light and probes), the characters' environment and the fogs: the
    // map's (hidden until the parameters show it) and the event fog (hidden until a script
    // shows it), both writing into one parameter object.
    m_Environment = AddRenderObj<gfx::EnvObj>("Environment", 0);
    AddRenderObj<gfx::CharaEnvObj>("CharaEnv", 0);
    gfx::ExponentialFog* fog = AddRenderObj<gfx::ExponentialFog>("ExponentialFog", 0x7f);
    m_ExponentialFog = fog;
    HideByParams(fog);
    gfx::EventFog* eventFog = AddRenderObj<gfx::EventFog>("EventFog", 0x7f);
    m_EventFog = eventFog;
    eventFog->setHiddenByScript(true);
    gfx::ExponentialFogParamsObj* fogParams =
        AddRenderObj<gfx::ExponentialFogParamsObj>("ExponentialFogParamsObj", 0x7f);
    m_ExponentialFog->m_ParamsObj = fogParams;
    m_EventFog->m_ParamsObj = fogParams;

    // The blur targets the two depths of field share.
    gfx::Manager* dofManager = gfx::g_Manager;
    std::shared_ptr<gfx::post::DofBuffer> dofBuffer = std::make_shared<gfx::post::DofBuffer>(dofManager);
    gfx::post::Dof* dof = AddRenderObj<gfx::post::Dof>("DOF", 0x98);
    m_Dof = dof;
    HideByParams(dof);
    dof->m_Buffer = dofBuffer;
    gfx::post::EventDof* eventDof = AddRenderObj<gfx::post::EventDof>("EventDOF", 0x98);
    m_EventDof = eventDof;
    eventDof->setHiddenByScript(true);
    eventDof->m_Buffer = dofBuffer;

    // The event depth of field again, for the translucent models when it leaves them sharp.
    gfx::TransferObj* eventDofForward = AddRenderObj<gfx::TransferObj>("EventDOF_ForwardDefault", 0x87);
    eventDofForward->setDraw([eventDof = m_EventDof](gfx::CommandBuffer& cmd) {
        if (eventDof->m_IgnoresTranslucent) {
            eventDof->Dof::draw(cmd);
        }
    });

    m_Bloom = AddRenderObj<gfx::post::Bloom>("Bloom", 0x9f);
    AddRenderObj<gfx::post::Tonemap>("Tonemap", 0xa0);
    m_MeshFog = AddRenderObj<gfx::MeshFogRenderer>("MeshFogRenderer", 0x80);

    // The render state callbacks of the effect system's draw paths.
    eft::g_Manager->m_System->SetDrawPathRenderStateSetCallback(
        static_cast<nn::vfx::DrawPathCallbackId>(0),
        gfx::EffectDrawObj::DRAW_PATH_DEFERRED_4 | gfx::EffectDrawObj::DRAW_PATH_DEFERRED |
            gfx::EffectDrawObj::DRAW_PATH_MASK_DEFERRED | gfx::EffectDrawObj::DRAW_PATH_FORWARD_PRE_REFLECTION,
        gfx::EffectDrawObj::SetDepthStencilStateCallback);
    eft::g_Manager->m_System->SetDrawPathRenderStateSetCallback(
        static_cast<nn::vfx::DrawPathCallbackId>(1),
        gfx::EffectDrawObj::DRAW_PATH_FORWARD | gfx::EffectDrawObj::DRAW_PATH_FORWARD_PRE_MODEL |
            gfx::EffectDrawObj::DRAW_PATH_FORWARD_2ND,
        gfx::EffectDrawObj::SetBlendStateCallback);
    eft::g_Manager->m_System->SetDrawPathRenderStateSetCallback(
        static_cast<nn::vfx::DrawPathCallbackId>(2),
        gfx::EffectDrawObj::DRAW_PATH_SILHOUETTE | gfx::EffectDrawObj::DRAW_PATH_MASK_FORWARD,
        gfx::EffectDrawObj::SetRenderStateCallback);

    // The effect passes: into the G-buffer, the manager's frame buffer (with copies of the
    // screen), after post-processing and into the 2D layers.
    gfx::EffectDrawObj* eftDeferred =
        AddRenderObj<gfx::EffectDrawObj>("eftDeferred", 0x2f,
                                         gfx::EffectDrawObj::DRAW_PATH_DEFERRED_4 |
                                             gfx::EffectDrawObj::DRAW_PATH_DEFERRED);
    m_EftDeferred = eftDeferred;
    SetFrameBuffer(eftDeferred, gfx::g_Manager->m_GBuffer);
    gfx::EffectDrawObj* eftMaskDeferred =
        AddRenderObj<gfx::EffectDrawObj>("eftMaskDeferred", 0x2f, gfx::EffectDrawObj::DRAW_PATH_MASK_DEFERRED);
    m_EftMaskDeferred = eftMaskDeferred;
    SetFrameBuffer(eftMaskDeferred, gfx::g_Manager->m_GBuffer);
    m_EftMaskDeferred->setupMeshMask(gfx::RENDER_CATEGORY_EFFECT_MASK);
    m_EftFakeShadow = AddRenderObj<gfx::EffectDrawObjFakeShadow>("eftFakeShadow", 0x2f);
    gfx::EffectDrawObj* eftSilhouetteEffect =
        AddRenderObj<gfx::EffectDrawObj>("eftSilhouetteEffect", 0x80, gfx::EffectDrawObj::DRAW_PATH_SILHOUETTE);
    m_EftSilhouetteEffect = eftSilhouetteEffect;
    SetFrameBuffer(eftSilhouetteEffect, gfx::g_Manager->m_FrameBuffer);
    SetColorCapture(m_EftSilhouetteEffect, "full_r11g11b10");
    SetDepthCapture(m_EftSilhouetteEffect, "full_d24s8");
    gfx::EffectDrawObj* eftForwardPreReflection =
        AddRenderObj<gfx::EffectDrawObj>("eftForwardPreReflection", 0x5f,
                                         gfx::EffectDrawObj::DRAW_PATH_FORWARD_PRE_REFLECTION);
    m_EftForwardPreReflection = eftForwardPreReflection;
    SetFrameBuffer(eftForwardPreReflection, gfx::g_Manager->m_FrameBuffer);
    SetColorCapture(m_EftForwardPreReflection, "full_r11g11b10");
    gfx::EffectDrawObj* eftMaskForward =
        AddRenderObj<gfx::EffectDrawObj>("eftMaskForward", 0x80, gfx::EffectDrawObj::DRAW_PATH_MASK_FORWARD);
    m_EftMaskForward = eftMaskForward;
    SetFrameBuffer(eftMaskForward, gfx::g_Manager->m_FrameBuffer);
    m_EftMaskForward->setupMeshMask(gfx::RENDER_CATEGORY_EFFECT_MASK);
    gfx::EffectDrawObj* eftForwardPreModel =
        AddRenderObj<gfx::EffectDrawObj>("eftForwardPreModel", 0x80,
                                         gfx::EffectDrawObj::DRAW_PATH_FORWARD_PRE_MODEL);
    m_EftForwardPreModel = eftForwardPreModel;
    SetFrameBuffer(eftForwardPreModel, gfx::g_Manager->m_FrameBuffer);
    SetColorCapture(m_EftForwardPreModel, "full_r11g11b10");
    SetDepthCapture(m_EftForwardPreModel, "full_d24s8");
    gfx::EffectDrawObj* eftForwardDefault =
        AddRenderObj<gfx::EffectDrawObj>("eftForwardDefault", 0x8f,
                                         gfx::EffectDrawObj::DRAW_PATH_FORWARD_1 |
                                             gfx::EffectDrawObj::DRAW_PATH_FORWARD |
                                             gfx::EffectDrawObj::DRAW_PATH_FORWARD_400);
    m_EftForwardDefault = eftForwardDefault;
    SetFrameBuffer(eftForwardDefault, gfx::g_Manager->m_FrameBuffer);
    SetColorCapture(m_EftForwardDefault, "full_r11g11b10");
    SetDepthCapture(m_EftForwardDefault, "full_d24s8");
    gfx::EffectDrawObj* eftForwardDefault2nd =
        AddRenderObj<gfx::EffectDrawObj>("eftForwardDefault2nd", 0x8f,
                                         gfx::EffectDrawObj::DRAW_PATH_FORWARD_2ND);
    m_EftForwardDefault2nd = eftForwardDefault2nd;
    SetFrameBuffer(eftForwardDefault2nd, gfx::g_Manager->m_FrameBuffer);
    SetColorCapture(m_EftForwardDefault2nd, "full_r11g11b10");
    SetDepthCapture(m_EftForwardDefault2nd, "full_d24s8");
    gfx::EffectDrawObj* eftAfterPP =
        AddRenderObj<gfx::EffectDrawObj>("eftAfterPP", 0xcf, gfx::EffectDrawObj::DRAW_PATH_AFTER_PP);
    m_EftAfterPP = eftAfterPP;
    SetFrameBuffer(eftAfterPP, gfx::g_Manager->m_SharedFrameBuffer);
    SetReplacementDepth(m_EftAfterPP, GetDepthBuffer(gfx::g_Manager->m_FrameBuffer));
    gfx::EffectDrawObj* eft2dPreHud =
        AddRenderObj<gfx::EffectDrawObj>("eft2dPreHud", 0xcf, gfx::EffectDrawObj::DRAW_PATH_2D_PRE_HUD);
    m_Eft2dPreHud = eft2dPreHud;
    SetFrameBuffer(eft2dPreHud, gfx::g_Manager->m_SharedFrameBuffer);
    SetColorCapture(m_Eft2dPreHud, "full_r10g10b10a2");
    gfx::EffectDrawObj* eft2dEarly =
        AddRenderObj<gfx::EffectDrawObj>("eft2dEarly", 0xdf, gfx::EffectDrawObj::DRAW_PATH_2D_EARLY);
    m_Eft2dEarly = eft2dEarly;
    SetFrameBuffer(eft2dEarly, gfx::g_Manager->m_SceneFrameBuffer);
    gfx::EffectDrawObj* eft2d =
        AddRenderObj<gfx::EffectDrawObj>("eft2d", 0xe8, gfx::EffectDrawObj::DRAW_PATH_2D);
    m_Eft2d = eft2d;
    SetFrameBuffer(eft2d, gfx::g_Manager->m_SceneFrameBuffer);

    // The light probes and their shadow.
    m_GIVolumes = AddRenderObj<gfx::GIVolumes>("GIVolumes", 0x40);
    gfx::TransferObj* applyProbeShadow = AddRenderObj<gfx::TransferObj>("ApplyProbeShadow", 0);
    gfx::GIVolumes* giVolumes = m_GIVolumes;
    applyProbeShadow->setDraw([giVolumes](gfx::CommandBuffer& cmd) { giVolumes->applyProbeShadow(cmd); });

    // The deferred passes.
    m_ShadowReceiver = AddRenderObj<gfx::ShadowReceiver>("ShadowReceiver", 0x4f);
    m_ModelTranslucentRenderer = AddRenderObj<gfx::ModelTranslucentRenderer>("ModelTranslucentRenderer", 0x50);
    m_DeferredShading = AddRenderObj<gfx::TileBasedObj>("DeferredShading", 0x50);
    gfx::ShadingCombineAlbedoScene* albedoShading =
        AddRenderObj<gfx::ShadingCombineAlbedoScene>("CombineAlbedo_Shading", 0x50);
    albedoShading->m_Scene = m_ShadedAlbedoScene;
    CreateCommandBuffer(albedoShading, 0x40000, 0x2000);
    gfx::ReflectionObj* reflection = AddRenderObj<gfx::ReflectionObj>("ReflectionObj", 0x5f);
    m_ReflectionObj = reflection;
    HideByParams(reflection);
    gfx::filters::Fxaa* fxaa = AddRenderObj<gfx::filters::Fxaa>("FXAA", 0xd8);
    fxaa->m_HideFlags &= ~(gfx::RenderObj::HIDE_BY_PARAMS | gfx::RenderObj::HIDE_BY_LAYER);

    // The shadows: the dynamic objects' depth shadow (its casters gathered in the box below),
    // the omni-directional, stencil and paper objects' shadows.
    m_DynamicObjShadow = AddRenderObj<gfx::DepthShadowObj>("DynamicObjShadow", 0x30, 7);
    SetFunctionFrom([](nn::util::Vector3f& min, nn::util::Vector3f& max) {
        return GetMapCollisionBox(min, max);
    },
                    m_DynamicObjShadow->m_GetCastBox);
    m_OmniShadow = AddRenderObj<gfx::OmniShadow>("OmniShadow", 0x30);
    m_StencilShadow = AddRenderObj<gfx::StencilShadowObj>("StencilShadow", 0x68);
    gfx::PeraObjShadow* peraShadow = AddRenderObj<gfx::PeraObjShadow>("PeraObjShadow", 0x4f);
    m_PeraObjShadow = peraShadow;
    HideByParams(peraShadow);

    // The silhouettes: the resolver that draws them, the player's (drawn above the player, with
    // the deferred effects first) and the two events' (the second hidden).
    gfx::filters::SilhouetteResolver* resolver =
        AddRenderObj<gfx::filters::SilhouetteResolver>("SilhouetteResolver", 0xc1);
    m_SilhouetteResolver = resolver;
    resolver->setHiddenByScript(true);
    m_PlayerSilhouette = AddRenderObj<gfx::filters::Silhouette>(
        "PlayerSilhouette", 0xc0, gfx::COLLECT_TYPE_SILHOUETTE, gfx::RENDER_CATEGORY_PLAYER_SILHOUETTE,
        gfx::RENDER_CATEGORY_DEFAULT, 0x40, true);
    // Draws the deferred effects before the player's silhouette, from the effect object's camera.
    SetFunctionFrom([this](gfx::CommandBuffer& cmd) {
        if (m_EftDeferred->isHidden()) {
            return;
        }
        m_EftDeferred->m_DrawsFromHook = true;
        eft::g_Manager->setCamera(m_EftDeferred->m_Camera->m_ViewMtx, m_EftDeferred->m_Camera->m_ProjMtx,
                                  m_EftDeferred->m_Camera->m_View, m_EftDeferred->m_Camera->m_Projection->m_Near,
                                  m_EftDeferred->m_Camera->m_Projection->m_Far);
        eft::Manager* manager = eft::g_Manager;
        if (manager->m_HasStreamOut) {
            manager->m_System->DispatchStreamOutEmitters(&cmd.current(), nullptr, 0xffffffff);
            manager->m_HasStreamOut = false;
        }
        eft::g_Manager->draw(&cmd.current(), 0x40, false, m_EftDeferred);
        m_EftDeferred->m_DrawsFromHook = false;
    },
                    m_PlayerSilhouette->m_PreDraw);
    m_PlayerSilhouette->addMaskId(0xe);
    // The player's position on the screen, two units above the player, clamped to the screen.
    SetFunction(m_PlayerSilhouette->m_GetScreenPos, [this](s32& x, s32& y) {
        nn::util::Vector3fType screen;
        alignas(16) u8 worldBuf[sizeof(math::Vec3)];
        GfxObj* self = this;
        s32* py = &y;
        s32* px = &x;
        nn::util::Vector3fType* pscreen = &screen;
        math::Vec3* pworld = reinterpret_cast<math::Vec3*>(worldBuf);
        // FAKE: the empty asm has no effect; it hides the pointers from the compiler, which keeps the order
        // of the code.
        FAKE_VALUE5_VOLATILE(self, py, px, pscreen, pworld);
        gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
        FAKE_BARRIER();
        new (worldBuf) math::Vec3(renderer->m_PlayerPosition + math::Vec3(0.0f, 2.0f, 0.0f));
        math::Vec3 pos(1920.0f, 1080.0f, 1.0f);
        if (self->getCamera3d()->calcScreenPos(static_cast<math::Vec3*>(pscreen), *pworld)) {
            pos = math::Vec3(960.0f * vgetq_lane_f32(screen._v, 0) + 960.0f,
                             540.0f - 540.0f * vgetq_lane_f32(screen._v, 1), 0.0f);
        }
        f32 sx = vgetq_lane_f32(pos._v, 0) / 1920.0f;
        f32 sy = vgetq_lane_f32(pos._v, 1) / -1080.0f;
        *px = sx * gfx::g_Manager->m_Width;
        *py = (sy + 1.0) * gfx::g_Manager->m_Height;
        s32 cx = std::max(*px, 0);
        s32 width = gfx::g_Manager->m_Width;
        *px = cx < width ? cx : width - 1;
        s32 cy = std::max(*py, 0);
        s32 height = gfx::g_Manager->m_Height;
        *py = cy < height ? cy : height - 1;
    });
    SetLinkedObj(m_PlayerSilhouette, m_SilhouetteResolver);
    gfx::filters::Silhouette* eventSilhouette = AddRenderObj<gfx::filters::Silhouette>(
        "EventSilhouette", 0xc0, gfx::COLLECT_TYPE_EVENT_SILHOUETTE, gfx::RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE,
        gfx::RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET, 0, false);
    m_EventSilhouette = eventSilhouette;
    eventSilhouette->m_LinkedObj = m_SilhouetteResolver;
    gfx::filters::Silhouette* eventSilhouette2 = AddRenderObj<gfx::filters::Silhouette>(
        "EventSilhouette2", 0xc0, gfx::COLLECT_TYPE_EVENT_SILHOUETTE, gfx::RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE2,
        gfx::RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET2, 0, false);
    m_EventSilhouette2 = eventSilhouette2;
    eventSilhouette2->m_IsVisible = false;
    eventSilhouette2->setHiddenByScript(true);
    eventSilhouette2->m_LinkedObj = m_SilhouetteResolver;
    gfx::g_Manager->m_Renderer->m_EventSilhouette2 = eventSilhouette2;

    // The screen captures: of the 2D layer (blended in as screen-space object mode 11), of the
    // screen and of the floor.
    m_CaptureImageUI = ADD_RENDER_OBJ_WITH(gfx::CaptureImageUI, "CaptureImageUI", 0xd0,
                                           gfx::ScreenSpaceObj::InitArg(gfx::util::BLEND_MODE_MAX_COLOR));
    m_CaptureImage = AddRenderObj<gfx::CaptureImage>("CaptureImage", 0xd0);
    m_CaptureFloor = AddRenderObj<gfx::CaptureFloor>("CaptureFloor", 0xd0);

    // The grass, drawn deferred and again in the forward pass.
    m_Grass = AddRenderObj<gfx::GrassDrawObj>("Grass", 0x22);
    ADD_RENDER_OBJ_WITH(gfx::GrassDrawObjOnForward, "GrassForward", 0x60, m_Grass);

    m_Ssao = AddRenderObj<gfx::SsaoObj>("SSAO", 0x40);
    m_MaskedOffscreenRenderer = AddRenderObj<gfx::MaskedOffscreenRenderer>("MaskedOffscreenRenderer", 0x20);

    // The decals: drawn into the G-buffer (for the shadow receivers, then after the grass), on
    // the shadows and on the occlusion.
    m_DeferredDecal = AddRenderObj<gfx::DecalRenderer>("DeferredDecal", 0x20);
    gfx::TransferObj* decalForReceiver = AddRenderObj<gfx::TransferObj>("DeferredDecalForReceiver", 0x20);
    decalForReceiver->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_DEFAULT, true, false, nullptr);
    });
    gfx::TransferObj* decalAfterGrass = AddRenderObj<gfx::TransferObj>("DeferredDecalAfterGrass", 0x22);
    decalAfterGrass->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawPassIfShown(cmd, gfx::DecalRenderer::DRAW_PASS_AFTER_GRASS);
    });
    m_ShadowDecal = ADD_RENDER_OBJ_WITH(gfx::DecalRendererOnShadow, "ShadowDecal", 0x4f,
                                        ::util::PtrHolder<gfx::DecalRenderer>{m_DeferredDecal});
    gfx::DecalRendererOnOcclusion* occlusionDecal =
        ADD_RENDER_OBJ_WITH(gfx::DecalRendererOnOcclusion, "OcclusionDecal", 0x4f,
                            ::util::PtrHolder<gfx::DecalRenderer>{m_DeferredDecal},
                            static_cast<gfx::DecalRendererOnOcclusion::BlendMode>(1));
    m_OcclusionDecal = occlusionDecal;
    HideByParams(occlusionDecal);
    occlusionDecal->m_FrameBuffer = std::shared_ptr<gfx::FrameBuffer>(gfx::g_Manager->m_GBuffer);

    // The colour overwrite paints the field's 3D scene's elements.
    gfx::OverWriteColor* overWriteColor = AddRenderObj<gfx::OverWriteColor>("OverWriteColor", 0x20);
    m_OverWriteColor = overWriteColor;
    overWriteColor->m_Camera = m_Scenes[0].m_Camera3d;
    overWriteColor->m_Scene = m_Scenes[0].m_SceneObj;

    // The after-reflection pass: the field's models drawn again (COLLECT_AFTER_REFLECTION) into the
    // G-buffer, with its own copies of the deferred passes, each drawn only while the renderer
    // has an after-reflection pass.
    gfx::TransferObj* arApplyProbeShadow = AddRenderObj<gfx::TransferObj>("AR_ApplyProbeShadow", 0x5f);
    arApplyProbeShadow->setDraw([giVolumes = m_GIVolumes](gfx::CommandBuffer& cmd) { giVolumes->applyProbeShadow(cmd); });

    gfx::SceneObj* afterReflection = AddRenderObj<gfx::SceneObjAfterReflection>("AfterReflection", 0x5f);
    m_AfterReflection = afterReflection;
    afterReflection->m_ModelScene = m_Scenes[0].m_SceneObj;
    afterReflection->m_Camera = m_Scenes[0].m_Camera3d;
    SetFrameBuffer(afterReflection, gfx::g_Manager->m_GBuffer);
    m_AfterReflection->m_CollectMask = gfx::element::COLLECT_AFTER_REFLECTION;
    CreateCommandBuffer(m_AfterReflection, 0x80000, 0x2000);

    gfx::TransferObj* arDeferredDecal = AddRenderObj<gfx::TransferObj>("AR_DeferredDecal", 0x5f);
    arDeferredDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_DEFAULT, false, true, nullptr);
    });

    gfx::TransferObj* arOverWriteColor = AddRenderObj<gfx::TransferObj>("AR_OverWriteColor", 0x5f);
    arOverWriteColor->setDraw([overWriteColor = m_OverWriteColor](gfx::CommandBuffer& cmd) {
        if (overWriteColor->m_Manager->m_Renderer->m_HasAfterReflection) {
            overWriteColor->_drawCore(cmd, true);
        }
    });

    gfx::TransferObj* arSsao = AddRenderObj<gfx::TransferObj>("AR_SSAO", 0x5f);
    arSsao->setDraw([ssao = m_Ssao](gfx::CommandBuffer& cmd) {
        if (ssao->m_Manager->m_Renderer->m_HasAfterReflection) {
            ssao->drawEx(cmd, true);
        }
    });

    gfx::TransferObj* arShadowReceiver = AddRenderObj<gfx::TransferObj>("AR_ShadowReceiver", 0x5f);
    arShadowReceiver->setDraw([shadowReceiver = m_ShadowReceiver](gfx::CommandBuffer& cmd) {
        if (shadowReceiver->m_Manager->m_Renderer->m_HasAfterReflection) {
            shadowReceiver->drawEx(cmd, -1, true);
        }
    });

    gfx::TransferObj* arShadowDecal = AddRenderObj<gfx::TransferObj>("AR_ShadowDecal", 0x5f);
    arShadowDecal->setDraw([shadowDecal = m_ShadowDecal](gfx::CommandBuffer& cmd) {
        if (shadowDecal->m_Manager->m_Renderer->m_HasAfterReflection) {
            shadowDecal->drawShadow(cmd, true);
        }
    });

    // The paper objects' shadow is drawn as tasks: the transfer object has a command buffer.
    gfx::TransferObj* arPeraObjShadow = AddRenderObj<gfx::TransferObj>("AR_PeraObjShadow", 0x5f);
    gfx::PeraObjShadow* peraObjShadow = m_PeraObjShadow;
    arPeraObjShadow->setDraw([peraObjShadow](gfx::CommandBuffer& cmd) {
        gfx::PeraObjShadow* shadow = peraObjShadow;
        if (shadow->m_Manager->m_Renderer->m_HasAfterReflection) {
            shadow->_drawCore(cmd, -1, true);
            shadow->drawPost(cmd);
        }
    });
    arPeraObjShadow->setDrawMain([peraObjShadow](gfx::CommandBuffer& cmd, int taskIndex) {
        if (peraObjShadow->m_Manager->m_Renderer->m_HasAfterReflection) {
            peraObjShadow->_drawCore(cmd, taskIndex, true);
        }
        return true;
    });
    arPeraObjShadow->setDrawPost([peraObjShadow](gfx::CommandBuffer& cmd) { peraObjShadow->drawPost(cmd); });
    CreateCommandBuffer(arPeraObjShadow, 0x40000, 0x2000);

    gfx::TransferObj* arDeferredShading = AddRenderObj<gfx::TransferObj>("AR_DeferredShading", 0x5f);
    arDeferredShading->setDraw([deferredShading = m_DeferredShading](gfx::CommandBuffer& cmd) {
        if (deferredShading->m_Manager->m_Renderer->m_HasAfterReflection) {
            deferredShading->drawEx(cmd, true);
        }
    });

    gfx::TransferObj* arPostLightingDecal = AddRenderObj<gfx::TransferObj>("AR_PostLightingDecal", 0x5f);
    arPostLightingDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_LIGHTING, false, true, nullptr);
    });

    gfx::TransferObj* postReflectionDecal = AddRenderObj<gfx::TransferObj>("PostReflectionDecal", 0x5f);
    postReflectionDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_REFLECTION, false, false, nullptr);
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_REFLECTION, true, false, nullptr);
    });

    m_DeferredCoating = AddRenderObj<gfx::DeferredCoating>("DeferredCoating", 0x5f);

    gfx::TransferObj* kururinDecal = AddRenderObj<gfx::TransferObj>("KururinDecal", 0x5f);
    kururinDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawPassIfShown(cmd, gfx::DecalRenderer::DRAW_PASS_KURURIN);
    });

    // The occlusion decals after the lighting, with the opacity of the first ones.
    gfx::DecalRendererOnOcclusion* occlusionPostLighting =
        ADD_RENDER_OBJ_WITH(gfx::DecalRendererOnOcclusion, "OcclusionDecalPostLighting", 0x5f,
                            ::util::PtrHolder<gfx::DecalRenderer>{m_DeferredDecal},
                            static_cast<gfx::DecalRendererOnOcclusion::BlendMode>(2));
    m_OcclusionDecalPostLighting = occlusionPostLighting;
    HideByParams(occlusionPostLighting);
    occlusionPostLighting->m_FrameBuffer = std::shared_ptr<gfx::FrameBuffer>(gfx::g_Manager->m_FrameBuffer);
    SetOpacitySource(m_OcclusionDecalPostLighting, m_OcclusionDecal);

    gfx::TransferObj* forwardDecal = AddRenderObj<gfx::TransferObj>("ForwardDecal", 0x88);
    forwardDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_FORWARD, false, false, nullptr);
    });

    gfx::TransferObj* postLightingDecal = AddRenderObj<gfx::TransferObj>("PostLightingDecal", 0x51);
    postLightingDecal->setDraw([deferredDecal = m_DeferredDecal](gfx::CommandBuffer& cmd) {
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_LIGHTING, false, false, nullptr);
        deferredDecal->drawEx(cmd, gfx::DecalRenderer::DRAW_PASS_POST_LIGHTING, true, false, nullptr);
    });

    // The event filter and the three other points it is drawn at, by its EventFilter::PassMode.
    gfx::EventFilter* eventFilter = AddRenderObj<gfx::EventFilter>("EventFilter", 0x8e);
    m_EventFilter = eventFilter;

    gfx::TransferObj* filterForOpaque = AddRenderObj<gfx::TransferObj>("EventFilterForOpaque", 0x80);
    filterForOpaque->setDraw([eventFilter](gfx::CommandBuffer& cmd) {
        switch (eventFilter->m_PassMode) {
        case gfx::EventFilter::PASS_DEFAULT:
        case gfx::EventFilter::PASS_AFTER_POST:
        case gfx::EventFilter::PASS_OVER_EFFECTS:
            break;
        default:
            eventFilter->m_DrawStage = gfx::EventFilter::DRAW_STAGE_OVER_OPAQUE;
            eventFilter->drawCore(cmd);
            break;
        }
    });

    gfx::TransferObj* filterAfterPP = AddRenderObj<gfx::TransferObj>("EventFilterAfterPP", 0xd1);
    filterAfterPP->setDraw([eventFilter](gfx::CommandBuffer& cmd) {
        if (eventFilter->m_PassMode == gfx::EventFilter::PASS_AFTER_POST) {
            eventFilter->m_DrawStage = gfx::EventFilter::DRAW_STAGE_ALL;
            eventFilter->drawCore(cmd);
        }
    });

    gfx::TransferObj* filterForEft = AddRenderObj<gfx::TransferObj>("EventFilterForEftForwardDefault", 0x8f);
    filterForEft->setDraw([eventFilter](gfx::CommandBuffer& cmd) {
        if (eventFilter->m_PassMode == gfx::EventFilter::PASS_OVER_EFFECTS) {
            eventFilter->m_DrawStage = gfx::EventFilter::DRAW_STAGE_ALL;
            eventFilter->drawCore(cmd);
        }
    });

    gfx::GlowFilter* glow = AddRenderObj<gfx::GlowFilter>("GlowFilter", 0xd2);
    m_GlowFilter = glow;
    HideByParams(glow);
    gfx::DarknessFilter* darkness = AddRenderObj<gfx::DarknessFilter>("DarknessFilter", 0x8f);
    gfx::SceneObj* darknessScene = m_Scenes[0].m_SceneObj;
    m_DarknessFilter = darkness;
    darkness->m_Scene = darknessScene;
    // The filter keeps the field's 3D camera in the slot after its scene (not traced further).
    gfx::Camera* darknessCamera = m_Scenes[0].m_Camera3d;
    darkness->setHiddenByParams(true);
    darkness->m_Camera = darknessCamera;

    // More casters of the dynamic objects' shadow: the effects of draw path 1 and the grass,
    // drawn with and without its far part.
    SetFunction(m_DynamicObjShadow->m_ExtraCasters[0][1], gfx::DrawEffectsOfPath1);
    SetFunction(m_DynamicObjShadow->m_ExtraCasters[0][2], [this](gfx::CommandBuffer& cmd) {
        if (m_Grass->isHidden()) {
            return false;
        }
        return m_Grass->drawShadowCaster(cmd, false);
    });
    SetFunction(m_DynamicObjShadow->m_ExtraCasters[1][2], [this](gfx::CommandBuffer& cmd) {
        if (m_Grass->isHidden()) {
            return false;
        }
        return m_Grass->drawShadowCaster(cmd, true);
    });

    // The transparent and special-material renderers.
    m_TwoPassTransparent = AddRenderObj<gfx::TwoPassTransparent>("TwoPassTransparent", 0x81);
    gfx::TracingPaperObj* tracingPaper = AddRenderObj<gfx::TracingPaperObj>("TracingPaper", 0x88);
    m_TracingPaper = tracingPaper;
    // Nothing reads this camera.
    tracingPaper->reserved_650 = m_Scenes[0].m_Camera3d;
    tracingPaper->m_Scene = m_Scenes[0].m_SceneObj;
    gfx::AuroraFilmRenderer* auroraFilm = AddRenderObj<gfx::AuroraFilmRenderer>("AuroraFilmRenderer", 0x88);
    m_AuroraFilm = auroraFilm;
    auroraFilm->m_Camera = m_Scenes[0].m_Camera3d;
    auroraFilm->m_Scene = m_Scenes[0].m_SceneObj;
    m_MaskedModelRenderer = AddRenderObj<gfx::MaskedModelRenderer>("MaskedModelRenderer", 0x2e);
    // The translucent models are drawn into the fading models' target.
    gfx::ModelFadeRenderer* modelFade = AddRenderObj<gfx::ModelFadeRenderer>("ModelFadeRenderer", 0x88);
    gfx::ModelTranslucentRenderer* translucent = m_ModelTranslucentRenderer;
    m_ModelFadeRenderer = modelFade;
    translucent->m_ColorTarget = reinterpret_cast<gfx::ColorBuffer**>(&modelFade->m_Target.m_Texture);
    m_ColorMetalEffect = AddRenderObj<gfx::ColorMetalEffectRenderer>("ColorMetalEffect", 0x88);
    m_EffectDistributor = AddRenderObj<gfx::EffectDistributor>("EffectDistributor", 0x7f);

    // The after-PP passes bind the deferred coating's constants, the extra materials and the
    // rainbow lookup texture before they draw.
    //
    gfx::DeferredCoating* deferredCoating = m_DeferredCoating;
    SetFunction(m_FldAfterPP->m_DrawHook, [deferredCoating](gfx::CommandBuffer& cmd) {
        BindCoating(deferredCoating, cmd);
    });
    SetFunction(m_BtlAfterPP->m_DrawHook, [deferredCoating](gfx::CommandBuffer& cmd) {
        BindCoating(deferredCoating, cmd);
    });

    // The screen filters.
    m_LdrCorrectionFilter = AddRenderObj<gfx::LdrCorrectionFilter>("LdrCorrectionFilter", 0xec);
    gfx::EventDistortionFilter* distortion = AddRenderObj<gfx::EventDistortionFilter>("EventDistortionFilter", 0xb0);
    m_DistortionFilter = distortion;
    HideByParams(distortion);
    gfx::EventRadialBlurFilter* radialBlur = AddRenderObj<gfx::EventRadialBlurFilter>("EventRadialBlurFilter", 0xb0);
    m_RadialBlurFilter = radialBlur;
    HideByParams(radialBlur);
    gfx::EventFeedbackBlurFilter* feedbackBlur =
        AddRenderObj<gfx::EventFeedbackBlurFilter>("EventFeedbackBlurFilter", 0xb0);
    m_FeedbackBlurFilter = feedbackBlur;
    HideByParams(feedbackBlur);
    gfx::EventMonitorFilter* monitor = AddRenderObj<gfx::EventMonitorFilter>("EventMonitorFilter", 0xe9);
    m_MonitorFilter = monitor;
    HideByParams(monitor);

    // The planar shadows of the field's 2D layer, drawn by its element manager's hook before the
    // planar shadow receivers that sort first.
    gfx::PlanarShadowReceiver* planarShadow =
        AddRenderObj<gfx::PlanarShadowReceiver>("PlanarShadowReceiver_2d", 0xef);
    m_PlanarShadowReceiver2d = planarShadow;
    planarShadow->m_Scene = m_Scenes[0].m_SceneObj2d;
    planarShadow->m_FrameBuffer = std::shared_ptr<gfx::FrameBuffer>(gfx::g_Manager->m_SceneFrameBuffer).get();
    SetFunction(m_Scenes[0].m_SceneObj2d->m_ElementManager->m_DrawHook,
                [this](gfx::CommandBuffer& cmd, const gfx::element::Element* element, gfx::SubRenderPass pass) {
                    if (pass != gfx::SUB_RENDER_PASS_DEPTH &&
                        element->m_RenderCategory == gfx::RENDER_CATEGORY_PLANAR_SHADOW_RECEIVER &&
                        element->m_SortOrder == 0) {
                        m_PlanarShadowReceiver2d->drawEx(cmd);
                    }
                });
    dofBuffer.reset();

    m_FinalObj = gfx::g_Manager->m_Renderer->find<gfx::FinalObj>("Final");
    m_MapOption = false;

    // The light groups of the two scenes.
    m_LightGroups[0] = gfx::g_Manager->m_Renderer->createLightGroup("field");
    m_LightGroups[1] = gfx::g_Manager->m_Renderer->createLightGroup("battle");
    SetLightGroup(m_Scenes[0].m_SceneObj, m_LightGroups[0].get());
    SetLightGroup(m_Scenes[1].m_SceneObj, m_LightGroups[1].get());

    // Where the light probes of the maps are looked for.
    std::shared_ptr<gfx::LightProbeManager>(gfx::g_Manager->m_LightProbes)->addSearchPath("contents:/map/field");
    std::shared_ptr<gfx::LightProbeManager>(gfx::g_Manager->m_LightProbes)->addSearchPath("contents:/map/battle");

    // Start in the field scene.
    m_SceneIndex = 0;
    _refreshScene();

    // Tell the render objects the screen size and size the general buffers to it.
    gfx::g_Manager->m_Renderer->m_ExtraMaterials->m_Count = 0;
    gfx::SceneDrawEvent event = static_cast<const gfx::SceneDrawEvent&>(ScreenSizeEvent(gfx::g_Manager));
    gfx::g_Manager->m_Renderer->sendEvent(gfx::Renderer::EVENT_RESIZE, &event);
    gfx::g_Manager->resizeGeneralColorBuffers(gfx::g_Manager->m_Width, gfx::g_Manager->m_Height, false);
    gfx::g_Manager->resizeGeneralDepthBuffers(gfx::g_Manager->m_Width, gfx::g_Manager->m_Height);
    for (s32 i = 0; i < 3; i++) {
        gfx::g_Manager->m_Memories[i]->m_IsSetUp = true;
    }
}

/**
 * The copy function of the capture buffers: mode 0 copies `buffer` into "full_r10g10b10a2" (true), 2 the
 * other way (false), 1 resizes `buffer` (true).
 */
bool GfxObj::copyCapture(gfx::ColorBuffer* buffer, s32 width, s32 height, gfx::CommandBuffer& cmd, s32 mode) {
    gfx::ColorBuffer* full = gfx::g_Manager->findColorBuffer("full_r10g10b10a2");
    if (full == nullptr) {
        return false;
    }
    switch (mode) {
    case 0: {
        nn::gfx::Texture* dst = full->m_Texture.get();
        nn::gfx::Texture* src = buffer->m_Texture.get();
        nn::gfx::TextureCopyRegion srcRegion;
        srcRegion.SetDefault();
        srcRegion.SetWidth(buffer->m_Info->GetWidth());
        srcRegion.SetHeight(buffer->m_Info->GetHeight());
        nn::gfx::TextureCopyRegion dstRegion;
        dstRegion.SetDefault();
        dstRegion.SetWidth(full->m_Info->GetWidth());
        dstRegion.SetHeight(full->m_Info->GetHeight());
        cmd.current().BlitImage(dst, dstRegion, src, srcRegion, 0);
        return true;
    }
    case 1:
        buffer->resize(width, height);
        return true;
    case 2: {
        nn::gfx::Texture* dst = buffer->m_Texture.get();
        nn::gfx::Texture* src = full->m_Texture.get();
        nn::gfx::TextureCopyRegion srcRegion;
        srcRegion.SetDefault();
        srcRegion.SetWidth(full->m_Info->GetWidth());
        srcRegion.SetHeight(full->m_Info->GetHeight());
        nn::gfx::TextureCopyRegion dstRegion;
        dstRegion.SetDefault();
        dstRegion.SetWidth(buffer->m_Info->GetWidth());
        dstRegion.SetHeight(buffer->m_Info->GetHeight());
        cmd.current().BlitImage(dst, dstRegion, src, srcRegion, 0);
        return false;
    }
    }
    return false;
}

/** Switches to the render parameters `id`. */
void GfxObj::changeRenderParams(const char* id, bool inheritProbe) {
    gfx::g_Manager->m_Renderer->loadRenderParams(id, true, inheritProbe);
    m_RenderParamsIds[m_SceneIndex] = id;
}

/** Uses the render parameters `id` until the renderer's endOtherRenderParams. */
void GfxObj::beginOtherRenderParams(const char* id, bool inheritProbe) {
    gfx::g_Manager->m_Renderer->saveRenderParams();
    gfx::g_Manager->m_Renderer->loadRenderParams(id, true, inheritProbe);
}

/** Runs `func` on `obj`, if there is one. */
template <class T>
static void Apply(T* obj, const std::function<void(T&)>& func) {
    if (obj != nullptr) {
        func(*obj);
    }
}

/** Runs `func` on the event fog, if there is one. */
void GfxObj::applyEventFog(const std::function<void(gfx::EventFog&)>& func) {
    Apply(m_EventFog, func);
}

/** Runs `func` on the event depth of field, if there is one. */
void GfxObj::applyEventDof(const std::function<void(gfx::post::EventDof&)>& func) {
    Apply(m_EventDof, func);
}

/** Runs `func` on the bloom, if there is one. */
void GfxObj::applyBloom(const std::function<void(gfx::post::Bloom&)>& func) {
    Apply(m_Bloom, func);
}

/** Runs `func` on the distortion filter, if there is one. */
void GfxObj::applyDistortionFilter(const std::function<void(gfx::EventDistortionFilter&)>& func) {
    Apply(m_DistortionFilter, func);
}

/** Runs `func` on the radial blur filter, if there is one. */
void GfxObj::applyRadialBlurFilter(const std::function<void(gfx::EventRadialBlurFilter&)>& func) {
    Apply(m_RadialBlurFilter, func);
}

/** Runs `func` on the monitor filter, if there is one. */
void GfxObj::applyMonitorFilter(const std::function<void(gfx::EventMonitorFilter&)>& func) {
    Apply(m_MonitorFilter, func);
}

/** Runs `func` on the glow filter, if there is one. */
void GfxObj::applyGlowFilter(const std::function<void(gfx::GlowFilter&)>& func) {
    Apply(m_GlowFilter, func);
}

/**
 * The argument of the renderer's EVENT_RESET_SCRIPT_SETTINGS, laid out as a gfx::SceneDrawEvent; nothing
 * reads it.
 */
struct ResetEventArg {
    u8 pad_00[0x2c] = {};
    u64 reserved_30 = 0;  // 0x30
    std::string m_Name;  // 0x38
};

/**
 * Stores `val` at `off` in `obj`: into a member that nothing reads, or into an object that the game never
 * makes.
 */
static inline void SetPtr(void* obj, size_t off, void* val) {
    *reinterpret_cast<void**>(static_cast<u8*>(obj) + off) = val;
}

/** Gives a render object the scene it draws. */
template <class T>
static inline void SetScene(T* obj, gfx::SceneObj* scene) {
    obj->m_Scene = scene;
}

/** Gives a render object the camera it is drawn from. */
template <class T>
static inline void SetCamera(T* obj, gfx::Camera* camera) {
    obj->m_Camera = camera;
}

/** Sets `member` of `obj` to `value`. */
template <class T, class M>
static inline void SetMember(T* obj, M T::* member, M value) {
    obj->*member = value;
}

/** Sets the scene whose models a scene object draws. */
static inline void SetModelScene(gfx::SceneObj* obj, gfx::SceneObj* scene) {
    obj->m_ModelScene = scene;
}

/**
 * Shows the render objects of the scene in use, hides the other's, and hands the passes the scene and its
 * cameras.
 */
void GfxObj::_refreshScene() {
    Scene& fld = m_Scenes[0];
    Scene& btl = m_Scenes[1];
    fld.m_SceneObj->setHiddenByScript(m_SceneIndex != 0);
    m_FldForwardOpaque->setHiddenByScript(m_SceneIndex != 0);
    m_FldForwardDefault->setHiddenByScript(m_SceneIndex != 0);
    m_FldAfterPP->setHiddenByScript(m_SceneIndex != 0);
    m_FldLdr->setHiddenByScript(m_SceneIndex != 0);
    m_Fld2DAfterPP->setHiddenByScript(m_SceneIndex != 0);
    fld.m_SubScene->setHiddenByScript(m_SceneIndex != 0);
    fld.m_Scene2dAfter->setHiddenByScript(m_SceneIndex != 0);
    fld.m_SceneObj2d->setHiddenByScript(false);
    fld.m_Scene2dEarly->setHiddenByScript(m_SceneIndex != 0);
    btl.m_SceneObj->setHiddenByScript(!(m_SceneIndex != 0));
    m_BtlForwardOpaque->setHiddenByScript(!(m_SceneIndex != 0));
    m_BtlForwardDefault->setHiddenByScript(!(m_SceneIndex != 0));
    m_BtlAfterPP->setHiddenByScript(!(m_SceneIndex != 0));
    m_BtlLdr->setHiddenByScript(!(m_SceneIndex != 0));
    btl.m_SubScene->setHiddenByScript(!(m_SceneIndex != 0));
    btl.m_SceneObj2d->setHiddenByScript(!(m_SceneIndex != 0));
    btl.m_Scene2dEarly->setHiddenByScript(!(m_SceneIndex != 0));
    btl.m_Scene2dAfter->setHiddenByScript(!(m_SceneIndex != 0));
    m_MonitorScene->setHiddenByScript(m_SceneIndex != 0);

    // FAKE: the original reads m_SceneIndex and the two scene objects again for each object it sets.
    // CUR_SCENE_L and CUR_SCENE_R do the same by reaching them through integer addresses (0x480, 0x20 and
    // 0xc0); SCENE_AT adds a zero that the compiler recognizes late, which keeps it from sharing the values
    // between objects.
#define SCENE_AT(tok) (this + __builtin_constant_p(reinterpret_cast<uintptr_t>(this) + (tok)))
#define CUR_SCENE_L(tok)                                                                                          \
    (!*reinterpret_cast<bool*>(reinterpret_cast<uintptr_t>(this) + 0x480) ? SCENE_AT(tok)->m_Scenes[0].m_SceneObj \
                                                                          : SCENE_AT(tok)->m_Scenes[1].m_SceneObj)
#define CUR_SCENE_R                                                                     \
    (!*reinterpret_cast<bool*>(reinterpret_cast<uintptr_t>(this) + 0x480)               \
         ? *reinterpret_cast<gfx::SceneObj**>(reinterpret_cast<uintptr_t>(this) + 0x20) \
         : *reinterpret_cast<gfx::SceneObj**>(reinterpret_cast<uintptr_t>(this) + 0xc0))
#define CUR_SCENE (m_SceneIndex != 0 ? btl.m_SceneObj : fld.m_SceneObj)

    // The scene is read after the object it is given to.
    SetModelScene(m_AfterReflection, CUR_SCENE);
    SetModelScene(m_AfterPPLate, CUR_SCENE);
    SetModelScene(m_SceneEarlyForward, CUR_SCENE);
    SetScene(m_Grass, CUR_SCENE);
    SetScene(m_DeferredDecal, CUR_SCENE);
    if (m_CastBoxShadow != nullptr) {
        SetPtr(m_CastBoxShadow, 0x5b8, CUR_SCENE_L(1));
    }
    SetMember(m_DynamicObjShadow, &gfx::DepthShadowObj::m_CasterScene, CUR_SCENE_L(2));
    if (gfx::RenderObj* shadow = m_UncreatedShadow) {
        SetPtr(shadow, 0x598, CUR_SCENE_L(2));
    }
    if (m_OmniShadow != nullptr) {
        SetScene(m_OmniShadow, CUR_SCENE_L(3));
    }
    if (m_PeraObjShadow != nullptr) {
        SetMember(m_PeraObjShadow, &gfx::PeraObjShadow::m_CasterScene, CUR_SCENE_L(4));
    }
    SetScene(m_StencilShadow, CUR_SCENE_R);
    SetPtr(m_GIVolumes, 0x598, CUR_SCENE_R);
    SetPtr(m_Ssao, 0x630, CUR_SCENE_R);
    SetScene(m_DeferredCoating, CUR_SCENE_R);
    SetScene(m_EventFilter, CUR_SCENE_R);
    SetScene(m_GlowFilter, CUR_SCENE_R);
    SetMember(m_GlowFilter, &gfx::GlowFilter::m_CharaScene, fld.m_SceneObj2d);
    SetScene(m_PlayerSilhouette, CUR_SCENE_R);
    SetScene(m_EventSilhouette, CUR_SCENE_R);
    SetScene(m_EventSilhouette2, CUR_SCENE_R);
    SetScene(m_CaptureImage, CUR_SCENE_R);
    SetScene(m_CaptureImageUI, fld.m_SceneObj2d);
    SetScene(m_HouseDoorFilter, CUR_SCENE_R);
    SetScene(m_MeshFog, CUR_SCENE_R);
    SetScene(m_MaskedModelRenderer, CUR_SCENE_R);
    SetScene(m_MaskedOffscreenRenderer, CUR_SCENE_R);
    SetScene(m_ModelFadeRenderer, CUR_SCENE_R);
    SetScene(m_ModelTranslucentRenderer, CUR_SCENE_R);
    SetScene(m_TwoPassTransparent, CUR_SCENE_R);
    SetMember(static_cast<gfx::MonitorScene*>(m_MonitorScene), &gfx::MonitorScene::m_SourceScene,
              fld.m_SceneObj2d);
    SetMember(m_VirtualScene, &gfx::VirtualScene::m_SourceScene, CUR_SCENE_R);
    SetMember(m_VirtualScene, &gfx::VirtualScene::m_SourceOrthoScene, fld.m_SceneObj2d);
    SetScene(m_ShadedAlbedoScene, CUR_SCENE_R);
    SetScene(m_EftMaskDeferred, CUR_SCENE_R);
    SetScene(m_EftMaskForward, CUR_SCENE_R);
    SetScene(m_EftFakeShadow, CUR_SCENE_R);
    SetScene(m_ColorMetalEffect, CUR_SCENE_R);
    SetScene(m_MonitorFilter, CUR_SCENE_R);
    SetScene(m_ReflectionObj, CUR_SCENE_R);
    SetScene(m_TracingPaper, CUR_SCENE_R);
    SetScene(m_OverWriteColor, CUR_SCENE_R);
    SetScene(m_Bloom, CUR_SCENE_R);
    SetScene(m_ShadowReceiver, CUR_SCENE_R);
    // The receiver is read before the scene.
    gfx::PlanarShadowReceiver* receiver2d = m_PlanarShadowReceiver2d;
    receiver2d->m_Scene = fld.m_SceneObj2d;
#undef CUR_SCENE
#undef CUR_SCENE_L
#undef CUR_SCENE_R
#undef SCENE_AT

    gfx::Camera* cam3d = m_SceneIndex != 0 ? btl.m_Camera3d : fld.m_Camera3d;

    m_AfterReflection->m_Camera = cam3d;
    m_AfterPPLate->m_Camera = cam3d;
    m_SceneEarlyForward->m_Camera = cam3d;
    SetCamera(m_Grass, cam3d);
    m_EftDeferred->m_Camera = cam3d;
    m_EftMaskDeferred->m_Camera = cam3d;
    SetCamera(m_EftFakeShadow, cam3d);
    m_EftForwardPreReflection->m_Camera = cam3d;
    m_EftForwardPreModel->m_Camera = cam3d;
    m_EftSilhouetteEffect->m_Camera = cam3d;
    m_EftForwardDefault->m_Camera = cam3d;
    m_EftForwardDefault2nd->m_Camera = cam3d;
    m_EftMaskForward->m_Camera = cam3d;
    m_EftAfterPP->m_Camera = cam3d;
    if (m_CastBoxShadow != nullptr) {
        SetCamera(m_CastBoxShadow, cam3d);
    }
    SetCamera(m_DynamicObjShadow, cam3d);
    if (gfx::RenderObj* shadow = m_UncreatedShadow) {
        SetPtr(shadow, 0x5a0, cam3d);
    }
    if (m_OmniShadow != nullptr) {
        SetCamera(m_OmniShadow, cam3d);
    }
    if (m_PeraObjShadow != nullptr) {
        SetMember<gfx::PeraObjShadow, gfx::cam::Viewproj*>(m_PeraObjShadow, &gfx::PeraObjShadow::m_Camera, cam3d);
    }
    SetCamera(m_StencilShadow, cam3d);
    SetPtr(m_GIVolumes, 0x5a0, cam3d);
    SetCamera(m_Ssao, cam3d);
    SetCamera(m_ShadowReceiver, cam3d);
    SetCamera(m_DeferredShading, cam3d);
    SetCamera(m_DeferredCoating, cam3d);
    SetCamera(m_ExponentialFog, cam3d);
    SetCamera(m_EventFog, cam3d);
    SetCamera(m_DeferredDecal, cam3d);
    SetPtr(m_ShadowDecal, 0x5b8, cam3d);
    SetCamera(m_OcclusionDecal, cam3d);
    SetCamera(m_OcclusionDecalPostLighting, cam3d);
    SetCamera(m_EventFilter, cam3d);
    SetCamera(m_GlowFilter, cam3d);
    SetMember(m_GlowFilter, &gfx::GlowFilter::m_CharaCamera, fld.m_Camera2d);
    SetCamera(m_CaptureImage, cam3d);
    SetCamera(m_CaptureImageUI, fld.m_Camera2d);
    SetCamera(m_HouseDoorFilter, cam3d);
    SetMember(static_cast<gfx::post::Dof*>(m_Dof), &gfx::post::Dof::m_Camera, cam3d);
    SetCamera(m_EventDof, cam3d);
    SetCamera(m_PlayerSilhouette, cam3d);
    SetCamera(m_EventSilhouette, cam3d);
    SetCamera(m_EventSilhouette2, cam3d);
    SetCamera(m_MeshFog, cam3d);
    SetCamera(m_MaskedModelRenderer, cam3d);
    SetCamera(m_MaskedOffscreenRenderer, cam3d);
    SetPtr(m_ModelFadeRenderer, 0x758, cam3d);
    SetCamera(m_ModelTranslucentRenderer, cam3d);
    SetCamera(m_TwoPassTransparent, cam3d);
    SetCamera(m_ColorMetalEffect, cam3d);
    SetMember<gfx::EventDistortionFilter, gfx::cam::Viewproj*>(
        m_DistortionFilter, &gfx::EventDistortionFilter::m_Viewproj, cam3d);
    SetPtr(m_RadialBlurFilter, 0x618, cam3d);
    SetPtr(m_FeedbackBlurFilter, 0x618, cam3d);
    SetPtr(m_MonitorFilter, 0x620, cam3d);
    SetCamera(m_ReflectionObj, cam3d);
    if (gfx::RenderObj* filter = m_UncreatedFilter) {
        SetPtr(filter, 0x620, cam3d);
    }
    SetCamera(m_Bloom, cam3d);
    SetPtr(m_TracingPaper, 0x650, cam3d);
    SetCamera(m_OverWriteColor, cam3d);
    // FAKE: the 2D camera of the scene in use is read at an offset from &m_Camera3d: 0x60 for the field's,
    // 0x100 for the battle's, less the 0x10 of Cam2dView. FAKE_VALUE has no effect; it keeps the two offsets
    // from being added up.
    struct Cam2dView {
        u8 pad[0x10];
        gfx::Camera* m_Camera2d;
    };
    gfx::EffectDrawObj* eft2dPreHud = m_Eft2dPreHud;
    uintptr_t preHudOff = m_SceneIndex != 0 ? 0x100 : 0x60;
    Cam2dView* preHudView = reinterpret_cast<Cam2dView*>(reinterpret_cast<u8*>(&m_Camera3d) + preHudOff);
    FAKE_VALUE(preHudView);
    eft2dPreHud->m_Camera = preHudView->m_Camera2d;
    gfx::EffectDrawObj* eft2dEarly = m_Eft2dEarly;
    uintptr_t earlyOff = m_SceneIndex != 0 ? 0x100 : 0x60;
    Cam2dView* earlyView = reinterpret_cast<Cam2dView*>(reinterpret_cast<u8*>(&m_Camera3d) + earlyOff);
    FAKE_VALUE(earlyView);
    eft2dEarly->m_Camera = earlyView->m_Camera2d;
    gfx::EffectDrawObj* eft2d = m_Eft2d;
    uintptr_t eft2dOff = m_SceneIndex != 0 ? 0x100 : 0x60;
    Cam2dView* eft2dView = reinterpret_cast<Cam2dView*>(reinterpret_cast<u8*>(&m_Camera3d) + eft2dOff);
    FAKE_VALUE(eft2dView);
    eft2d->m_Camera = eft2dView->m_Camera2d;

    // Timer 3 is the battle's; timer 4 is the field's that stops while the menu is open.
    sys::time::Timer* timers = sys::time::g_TimeManager->m_Timers;
    const bool battle = m_SceneIndex != 0;
    sys::time::Timer* fldTimer = &timers[sys::time::TIMER_FIELD];
    sys::time::Timer* fldClock = &timers[4];
    sys::time::Timer* btlTimer = &timers[3];
    sys::time::Timer* timer = !battle ? fldTimer : btlTimer;
    sys::time::Timer* animClock = !battle ? fldClock : btlTimer;
    gfx::g_Manager->m_GobjManager->m_AnimClock = animClock;
    m_ModelFadeRenderer->m_Speed = reinterpret_cast<const gfx::ModelFadeRenderer::Speed*>(timer);
    m_ColorMetalEffect->m_FrameRate = reinterpret_cast<gfx::FrameRateSource*>(timer);
    m_Environment->m_Timer = timer;
    gfx::LightGroup* lightGroup0 = m_LightGroups[0].get();
    lightGroup0->m_IsEnabled = !(m_SceneIndex != 0);
    gfx::LightGroup* lightGroup1 = m_LightGroups[1].get();
    lightGroup1->m_IsEnabled = m_SceneIndex != 0;
    // Checked here as well as inside, so the index is read after the check.
    if (m_CastBoxShadow != nullptr) {
        _refreshShadowVolume(m_SceneIndex != 0 ? CATEGORY_BTL : CATEGORY_FLD);
    }
}

/** Gives the dynamic object shadow its cast box for `category` and marks its cascades for an update. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) void GfxObj::_refreshShadowVolume(Category category) {
    gfx::CastBoxShadowObj* shadow = m_CastBoxShadow;
    if (shadow == nullptr) {
        return;
    }
    // Every cascade gathers its casters again in the new box.
    for (gfx::CastBoxShadowObj::Cascade& cascade : shadow->m_Cascades) {
        cascade.m_IsValid = false;
    }
    if (category == CATEGORY_FLD) {
        m_CastBoxShadow->setGetCastBox([](nn::util::Vector3f& min, nn::util::Vector3f& max) {
            return GetMapCollisionBox(min, max);
        });
    } else {
        m_CastBoxShadow->setGetCastBox([](nn::util::Vector3f& min, nn::util::Vector3f& max) {
            nn::util::VectorSet(&min, -75.0f, -5.0f, -75.0f);
            nn::util::VectorSet(&max, 75.0f, 25.0f, 75.0f);
            return true;
        });
    }
}

/** The body of endFilter, which finalize inlines. */
// FAKE: always_inline, so that it is inlined at every use.
static __attribute__((always_inline)) inline void EndFilterBody(GfxObj* self) {
    if (self->m_PushedEftCategory) {
        eft::g_Manager->popCategory();
        self->m_PushedEftCategory = false;
    }
    fade::Manager* fadeManager = fade::g_Manager;
    // The event filters fade on channel 4.
    if (fadeManager->m_Fades[4]) {
        if (fadeManager->m_Fades[4]->getSub() != nullptr) {
            sys::proc::g_Manager->kill(fadeManager->m_Fades[4]->getSub(), 0, 0);
        }
        sys::proc::g_Manager->release(fadeManager->m_Fades[4]);
        fadeManager->m_Fades[4] = nullptr;
    }
    self->m_EventFilter->setHiddenByScript(true);
    gfx::SceneObj* scene = self->m_SceneIndex ? self->m_Scenes[1].m_SceneObj : self->m_Scenes[0].m_SceneObj;
    scene->waitUpdateTask();
    for (gfx::ModelObj* model : scene->m_Models) {
        static_cast<gfx::models::DefaultObj*>(model)->m_MaskFromGfxFilter = false;
    }
    self->m_Dof->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
}

/** Ends the event filter and its fade, and shows the depth of field again. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void GfxObj::endFilter() {
    EndFilterBody(this);
}

/** Switches the graphics to the battle scene, keeping what the filters showed. */
void GfxObj::beginBattle() {
    if (m_SceneIndex != 0) {
        return;
    }
    if (gfx::filters::Silhouette* silhouette = m_PlayerSilhouette) {
        silhouette->m_SavedThresholdBegin = silhouette->m_ThresholdBegin;
        bool visible = (silhouette->m_HideFlags & gfx::RenderObj::HIDE_BY_SCRIPT) == 0;
        f32 thresholdEnd = silhouette->m_ThresholdEnd;
        silhouette->m_SavedFixMode = silhouette->m_FixMode;
        silhouette->m_SavedIsVisible = visible;
        silhouette->m_SavedThresholdEnd = thresholdEnd;
    }
    gfx::g_Manager->m_Renderer->saveRenderParams();
    if (m_EventFog != nullptr) {
        m_WasEventFogShown = (m_EventFog->m_HideFlags & gfx::RenderObj::HIDE_BY_SCRIPT) == 0;
    }
    if (m_EventDof != nullptr) {
        m_WasEventDofShown = (m_EventDof->m_HideFlags & gfx::RenderObj::HIDE_BY_SCRIPT) == 0;
    }
    if (m_DistortionFilter != nullptr) {
        m_WasDistortionShown = (m_DistortionFilter->m_HideFlags & gfx::RenderObj::HIDE_BY_SCRIPT) == 0;
    }
    gfx::DepthShadowObj* shadow = m_DynamicObjShadow;
    if (shadow != nullptr && !shadow->m_HasSavedParams) {
        shadow->m_SavedParams = shadow->m_AppliedParams;
        shadow->m_HasSavedParams = true;
    }
    m_SceneIndex = 1;
    _refreshScene();
}

/** Switches back to the field scene and restores the filters. */
void GfxObj::endBattle() {
    if (m_SceneIndex == 0) {
        return;
    }
    m_SceneIndex = 0;
    gfx::g_Manager->m_Renderer->endOtherRenderParams();
    setupMapGfx(CATEGORY_FLD, m_RenderParamsIds[0].c_str(), nullptr, nullptr);
    {
        ResetEventArg arg;
        gfx::g_Manager->m_Renderer->sendEvent(gfx::Renderer::EVENT_RESET_SCRIPT_SETTINGS, &arg);
    }
    if (m_EventFog != nullptr) {
        m_EventFog->setHiddenByScript(!m_WasEventFogShown);
    }
    if (m_EventDof != nullptr) {
        m_EventDof->setHiddenByScript(!m_WasEventDofShown);
    }
    if (m_DistortionFilter != nullptr) {
        m_DistortionFilter->setHiddenByScript(!m_WasDistortionShown);
    }
    if (gfx::DepthShadowObj* shadow = m_DynamicObjShadow) {
        if (shadow->m_HasSavedParams) {
            shadow->m_AppliedParams = shadow->m_SavedParams;
            shadow->m_HasSavedParams = false;
        }
    }
    if (gfx::filters::Silhouette* silhouette = m_PlayerSilhouette) {
        silhouette->m_ThresholdBegin = silhouette->m_SavedThresholdBegin;
        silhouette->m_FixMode = silhouette->m_SavedFixMode;
        silhouette->setHiddenByScript(!silhouette->m_SavedIsVisible);
        silhouette->m_ThresholdEnd = silhouette->m_SavedThresholdEnd;
    }
    _refreshScene();
}

/** Names the scene of `category` after `label` and loads its character, item and effect parameters. */
void GfxObj::setupMapGfx(Category category, const char* label, const char* params, const char* preferred) {
    if (category == CATEGORY_FLD) {
        auto* scene = m_Scenes[0].m_SceneObj;
        const std::string name(label);
        scene->reserved_608 = name;
    } else if (category == CATEGORY_BTL) {
        auto* scene = m_Scenes[1].m_SceneObj;
        const std::string name(label);
        scene->reserved_608 = name;
    }
    const char* id = params != nullptr ? params : label;
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    std::size_t idLength = std::strlen(id);
    if (preferred == nullptr || !renderer->changeCharaParams(preferred, std::strlen(preferred), true, true)) {
        renderer->changeCharaParams(id, idLength, true, false);
    }
    renderer = gfx::g_Manager->m_Renderer;
    if (preferred == nullptr ||
        !renderer->changeItemParams(preferred, std::strlen(preferred), true, false, true)) {
        renderer->changeItemParams(id, std::strlen(id), true, false, false);
    }
    gfx::EffectParamsSet* effect = gfx::g_Manager->m_Renderer->m_EffectParams.get();
    if (preferred == nullptr || !effect->change(preferred, std::strlen(preferred), true, true)) {
        effect->change(id, std::strlen(id), true, false);
    }
    gfx::SceneObjOffscreen* offscreen =
        m_OffscreenScene != nullptr ? dynamic_cast<gfx::SceneObjOffscreen*>(m_OffscreenScene) : nullptr;
    offscreen->loadCaptureParams(std::string(id));
    gfx::g_Manager->m_GobjManager->m_IsAnimePaused = false;
}

/** Pushes a level of the light probes `id` ahead of the render parameters that use them. */
void GfxObj::preLoadRenderParams(const char* id) {
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    std::string name = id;
    if (!name.empty()) {
        std::shared_ptr<gfx::LightProbeManager> probes = renderer->m_Manager->m_LightProbes;
        probes->push(name.c_str());
    }
}

/**
 * Loads the render parameters called `id` (or "fld_default") and sets up the scenes, shadows and filters
 * after them. Returns whether the file was there.
 */
u32 GfxObj::loadSettings(s32 scene, const char* id, const void* data, bool keep) {
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    bool loaded = renderer->reloadRenderParams(std::string(id), true, keep);
    if (!loaded) {
        std::string fallback("fld_default");
        gfx::g_Manager->m_Renderer->reloadRenderParams(fallback, false, keep);
    }
    m_RenderParamsIds[scene].assign(id);
    {
        ResetEventArg arg;
        gfx::g_Manager->m_Renderer->sendEvent(gfx::Renderer::EVENT_RESET_SCRIPT_SETTINGS, &arg);
    }
    // The cast-box shadow takes the scene's box: the map collision's in the field, the fixed
    // battle box otherwise.
    _refreshShadowVolume(static_cast<Category>(scene));
    // A battle stage: the dynamic shadow takes the battle cascade preset and the battle box,
    // and the coating's environment is the battle's specular cube.
    gfx::DepthShadowObj* shadow = m_DynamicObjShadow;
    if (shadow != nullptr && scene == CATEGORY_BTL) {
        shadow->m_UsesExtNewMethod = true;
        m_DynamicObjShadow->changePreset("BattleMap(New)");
        shadow = m_DynamicObjShadow;
        if (!shadow->m_Params.m_UsesFixedSceneAabb) {
            shadow->m_Params.m_UsesFixedSceneAabb = true;
            shadow = m_DynamicObjShadow;
            shadow->m_Params.m_FixedSceneAabbPreset = 1;
            shadow->m_FixedShadowVolume = gfx::DepthShadowObj::s_FixedSceneAabbs[1].m_Aabb;
        }
    }
    if (scene == CATEGORY_BTL) {
        if (gfx::DeferredCoating* coating = gfx::g_Manager->m_Renderer->find<gfx::DeferredCoating>("DeferredCoating")) {
            coating->m_EnvTexture = std::string_view("Env0_Specular-CC");
        }
    }
    (void)data;
    return loaded;
}

/**
 * Resets part `what` of the field's scene: 0 clears the lights, 1 hides the monitor scene. Does nothing for
 * another `category`.
 */
void GfxObj::resetScene(Category category, s32 what) {
    if (category != CATEGORY_FLD) {
        return;
    }
    if (what == 1) {
        m_MonitorScene->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    } else if (what == 0) {
        for (s32 i = 0; i < SCENE_COUNT; i++) {
            m_LightGroups[i]->clear();
        }
        gfx::g_Manager->m_Renderer->m_ExtraMaterials->m_Count = 0;
    }
}

}  // namespace wld

namespace gfx {
// FAKE: helpers for GfxObj::finalize in src/gfx/grid_light_probe.cpp, so that they stay calls.
void ClearProbeSearchPaths(GridLightProbe* probes);
void UnloadProbes(GridLightProbe* probes);
}  // namespace gfx

namespace wld {

/** Removes the lights, the probes, the cameras, the render objects and the colour buffers. */
void GfxObj::finalize() {
    gfx::g_Manager->m_IsFinalizing = true;
    EndFilterBody(this);
    gfx::Manager* manager = gfx::g_Manager;
    manager->m_Renderer->m_ExtraMaterials->m_Count = 0;
    manager->m_Renderer->destroyLightGroup(m_LightGroups[0]);
    m_LightGroups[0].reset();
    gfx::g_Manager->m_Renderer->destroyLightGroup(m_LightGroups[1]);
    m_LightGroups[1].reset();
    m_Scenes[0].m_SceneObj->m_LightGroup = nullptr;
    m_Scenes[1].m_SceneObj->m_LightGroup = nullptr;
    {
        std::shared_ptr<gfx::LightProbeManager> probes = gfx::g_Manager->m_LightProbes;
        // FAKE: a helper in another file, which stays a call.
        gfx::ClearProbeSearchPaths(probes.get());
    }
    if (std::shared_ptr<gfx::LightProbeManager>(gfx::g_Manager->m_LightProbes)->m_Header != nullptr) {
        std::shared_ptr<gfx::LightProbeManager> probes = gfx::g_Manager->m_LightProbes;
        gfx::UnloadProbes(probes.get());
    }
    m_Scenes[1].m_OffscreenCamera->m_Manager->removeCamera(m_Scenes[1].m_OffscreenCamera);
    m_Scenes[1].m_OffscreenOrthoCamera->m_Manager->removeCamera(m_Scenes[1].m_OffscreenOrthoCamera);
    m_Scenes[1].m_Camera2dAfter->m_Manager->removeCamera(m_Scenes[1].m_Camera2dAfter);
    m_Scenes[1].m_Camera2d->m_Manager->removeCamera(m_Scenes[1].m_Camera2d);
    m_Scenes[1].m_Camera3d->m_Manager->removeCamera(m_Scenes[1].m_Camera3d);
    m_Scenes[0].m_Camera2dAfter->m_Manager->removeCamera(m_Scenes[0].m_Camera2dAfter);
    m_Scenes[0].m_Camera2d->m_Manager->removeCamera(m_Scenes[0].m_Camera2d);
    m_Camera3d->m_Manager->removeCamera(m_Camera3d);
    m_Camera3dOrtho->m_Manager->removeCamera(m_Camera3dOrtho);
    gfx::g_Manager->m_Renderer->m_EventSilhouette2 = nullptr;
    for (std::vector<std::string>::const_reverse_iterator it = s_RenderObjNames.rbegin();
         it != s_RenderObjNames.rend(); ++it) {
        gfx::g_Manager->m_Renderer->remove(it->c_str());
    }
    gfx::g_Manager->destroyColorBuffer("full_r10g10b10a2");
    gfx::g_Manager->destroyColorBuffer("capture_r10g10b10a2");
    gfx::g_Manager->destroyColorBuffer("capture_r10g10b10a2-1");
    gfx::g_Manager->destroyColorBuffer("pre_hud");
    gfx::g_Manager->m_IsFinalizing = false;
    gfx::g_Manager->m_BufferMemory->m_IsSetUp = false;
    gfx::g_Manager->m_CachedMemory->m_IsSetUp = false;
    gfx::g_Manager->m_InvisibleMemory->m_IsSetUp = false;
    gfx::g_Manager->popMemoryOffsets();
}

/** Freezes the screen into a blur: the early 2D scenes are hidden while it shows. */
void GfxObj::requestStopBlur(s32 blurLevel, s32 frame, bool enableFade, f32 alphaTo) {
    if (blurLevel != 0 && frame != 0) {
        m_Scenes[0].m_Scene2dEarly->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        m_Scenes[1].m_Scene2dEarly->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
        // The event's argument, laid out as a gfx::SceneDrawEvent.
        struct LocalArg {
            LocalArg() {}
            f32 m_Rate;
            f32 m_BlurLevel;
            f32 m_Frame;
            f32 m_Fade;
            f32 m_AlphaTo;
            u32 m_Pad14;
            u64 m_Pad18[2] = {};
            s32 m_Type;
            u8 m_Pad2c[4];
            u64 m_Pad30 = 0;
            std::string m_Name;
        };
        LocalArg arg;
        arg.m_Rate = 1.0f;
        arg.m_BlurLevel = static_cast<f32>(static_cast<u32>(blurLevel));
        arg.m_Frame = static_cast<f32>(static_cast<u32>(frame));
        arg.m_Pad14 = 0;
        arg.m_Fade = enableFade ? 1.0f : 0.0f;
        arg.m_AlphaTo = alphaTo;
        arg.m_Type = 6;
        renderer->sendEvent(gfx::Renderer::EVENT_BLUR, &arg);
    }
}

/** Ends the blur of requestStopBlur and shows the early 2D scene of the scene in use again. */
void GfxObj::releaseStopBlur() {
    {
        gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
        gfx_obj_event::StopBlurEventArg arg;
        arg.m_Type = 1;
        renderer->sendEvent(gfx::Renderer::EVENT_BLUR, &arg);
    }
    // Only the early 2D scene of the scene in use shows again.
    m_Scenes[0].m_Scene2dEarly->setHiddenByScript(m_SceneIndex);
    m_Scenes[1].m_Scene2dEarly->setHiddenByScript(m_SceneIndex ^ 1);
}

}  // namespace wld
