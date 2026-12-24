// gfx::models::DefaultObj, the model object most of the game shows: how a model is built from its resource,
// how its bones, lights and materials are updated, which draw elements it gives each pass (collect), and how
// a shape is drawn. The file also has the parts of nn::g3d's resource classes that it is the first to use.

#include "gfx/models/default_obj.h"
#include "fake.h"

extern void (*pfnc_nvnCommandBufferBindVertexBuffer)(NVNcommandBuffer* commandBuffer, int index,
                                                     NVNbufferAddress buffer, size_t size);
/** Binds a vertex buffer (the graphics library's function pointer). */
inline void nvnCommandBufferBindVertexBuffer(NVNcommandBuffer* commandBuffer, int index, NVNbufferAddress buffer,
                                             size_t size) {
    pfnc_nvnCommandBufferBindVertexBuffer(commandBuffer, index, buffer, size);
}
extern void (*pfnc_nvnCommandBufferBeginQuery)(NVNcommandBuffer* commandBuffer, int target);
/** Starts a sample count (the graphics library's function pointer). */
inline void nvnCommandBufferBeginQuery(NVNcommandBuffer* commandBuffer, int target) {
    pfnc_nvnCommandBufferBeginQuery(commandBuffer, target);
}
extern void (*pfnc_nvnCommandBufferEndQuery)(NVNcommandBuffer* commandBuffer, int target, NVNbufferAddress buffer);
/** Ends a sample count and writes it to `buffer` (the graphics library's function pointer). */
inline void nvnCommandBufferEndQuery(NVNcommandBuffer* commandBuffer, int target, NVNbufferAddress buffer) {
    pfnc_nvnCommandBufferEndQuery(commandBuffer, target, buffer);
}

#include "gfx/models/debug_element.h"
#include "gfx/depth_write_translucent_component.h"
#include "gfx/camera.h"
#include "gfx/change_ibl_component.h"
#include "gfx/decal_component.h"
#include "gfx/env_obj.h"
#include "gfx/element.h"
#include "gfx/lct/locator.h"
#include "gfx/lod_change_component.h"
#include "gfx/model_component.h"
#include "gfx/manager.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "gfx/util/texture.h"
#include "mem/manager.h"
#include "gfx/aniso_coating_component.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/aurora_coating_component.h"
#include "gfx/aurora_film_component.h"
#include "gfx/aurora_sheet_component.h"
#include "gfx/decal_shield_component.h"
#include "gfx/env2d_component.h"
#include "gfx/gerstner_wave_component.h"
#include "gfx/gobj_influencer_component.h"
#include "gfx/las_star_plane_component.h"
#include "gfx/mesh_fog_component.h"
#include "gfx/reflection_coating_component.h"
#include "gfx/reflection_obj.h"
#include "gfx/ssr_face_component.h"
#include "gfx/tracing_paper_component.h"
#include "gfx/two_pass_transparent_component.h"
#include "gfx/ui_gray_scale_component.h"
#include "gfx/use_combine_albedo_component.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/darkness_event_component.h"
#include "gfx/hologram_component.h"
#include "gfx/virtual_render_component.h"
#include "gfx/script_targets.h"
#include "gfx/tessellation_component.h"
#include "gfx/models/pera_chara.h"
#include "gfx/vat_component.h"
#include "math/random.h"
#include "fs/crc32.h"
#include "fs/gfx_file.h"
#include "gfx/memory_pool_set.h"
#include "gfx/models/sampler_entry.h"
#include "nn/util/util_StringUtil.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

#include "nn/util/util_MathTypes.h"

// Lookups by name in the graphics library's model resources.
namespace nn {
namespace g3d {

/** Reads a member of a resource. */
// FAKE: a relaxed atomic load, an ordinary load to the processor: it keeps the read after the test that
// precedes it.
template <class T>
inline T LoadMember(const T& field) {
    return __atomic_load_n(&field, __ATOMIC_RELAXED);
}

/** The shading model called `name` in the archive, null when there is none. */
ResShadingModel* ResShaderArchive::FindShadingModel(const char* name) {
    if (m_pShadingModelDic == nullptr) {
        return nullptr;
    }
    int index = m_pShadingModelDic->FindIndex(name);
    if (index == -1) {
        return nullptr;
    }
    return &LoadMember(m_pShadingModelArray)[index];
}

/** The index of the material's shader parameter called `name`, -1 when it has none. */
int MaterialObj::FindShaderParamIndex(const char* name) const {
    const ResDic* dic = GetResource()->GetShaderParamDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

}  // namespace g3d
}  // namespace nn

namespace gfx {

/** The archive called `name`, or null. */
nn::g3d::ResShaderArchive* ShaderLibrary::find(const char* name) {
    auto it = m_Archives.find(std::string(name));
    return it != m_Archives.end() ? it->second : nullptr;
}

/** The type a plain handle reports: gfx::HandlePtr, the root of the graphics handles. */
const RuntimeTypeInfo* HandlePtr::getRuntimeTypeInfo() const {
    return getRuntimeTypeInfoStatic();
}

/** An empty handle. */
PointLight::PointLight() {}

/** A second handle on the light of `other`. */
PointLight::PointLight(const PointLight& other) : LightBase(other) {}

/** Lets go of the light; the light group keeps it. */
PointLight::~PointLight() {}

/** An empty handle. */
SpotLight::SpotLight() {}

/** A second handle on the light of `other`. */
SpotLight::SpotLight(const SpotLight& other) : LightBase(other) {}

/** Lets go of the light; the light group keeps it. */
SpotLight::~SpotLight() {}

/** A new point light in the scene's light group, or an empty handle when the scene has none. */
static inline PointLight CreatePointLight(SceneObj* scene) {
    if (scene->m_LightGroup == nullptr) {
        return PointLight();
    }
    return scene->m_LightGroup->createPointLight();
}

/** A new spot light in the scene's light group, or an empty handle when the scene has none. */
static inline SpotLight CreateSpotLight(SceneObj* scene) {
    if (scene->m_LightGroup == nullptr) {
        return SpotLight();
    }
    return scene->m_LightGroup->createSpotLight();
}

/** The locators of `model`: none yet. */
inline lct::Manager::Manager(ModelObj* model)
    : m_Model(model),
      m_Skeleton(static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton()),
      m_Callback(this) {}

/** Takes the scene's "Environment" render object. */
inline void ChangeIblComponent::attach(models::DefaultObj* model) {
    m_Environment = model->m_Manager->m_Renderer->find<EnvObj>("Environment");
}

/** Makes the shared settings for `model`. */
inline void ModelTranslucentComponent::attach(models::DefaultObj* model) {
    if (m_Model != nullptr) {
        return;
    }
    m_Ctrl = std::make_shared<ModelTranslucentCtrl>();
    m_Ctrl->initialize(model);
    m_Model = model;
}

/** The model's DepthWriteTranslucentComponent, made and given the model when it has none. */
template <>
inline DepthWriteTranslucentComponent* ModelObj::getComponent<DepthWriteTranslucentComponent>() {
    DepthWriteTranslucentComponent* component = FindComponent<DepthWriteTranslucentComponent>(this);
    if (component == nullptr) {
        component = new DepthWriteTranslucentComponent();
        m_Components.emplace(DepthWriteTranslucentComponent::KIND, component);
        component->m_Model = static_cast<models::DefaultObj*>(this);
    }
    return component;
}

namespace models {

/** Releases the model's textures, then ModelObj::destroy. */
bool DefaultObj::destroy() {
    for (BatchObj* obj : m_BatchObjs) {
        m_Manager->m_GobjManager->removeBatchObj(obj);
    }
    m_BatchObjs.clear();
    return ModelObj::destroy();
}

/**
 * Updates the model for the frame: its animations (unless they already ran), then its lights, bounds and
 * level of detail.
 */
void DefaultObj::calc() {
    m_CollectCount = 0;
    if (!m_SkipsAnim) {
        calcAnim();
    }
    m_SkipsAnim = false;
    calcAttachments();
    m_IsWorldCalculated = false;
}

/** Updates everything that follows from the model's place in the world. */
void DefaultObj::calcWorld() {
    calcModelWorld();
    updateQueryResults();
    m_IsWorldCalculated = true;
}

/**
 * Hands the model's bones, materials and shapes to the GPU for this frame, together with the constants of the
 * shapes that have changed.
 */
void DefaultObj::calcModelWorld() {
    m_CalcBufferIndex = 1 - m_CalcBufferIndex;
    m_G3dModel.CalculateSkeleton(m_CalcBufferIndex);
    m_G3dModel.CalculateMaterial(m_CalcBufferIndex);
    m_G3dModel.CalculateShape(m_CalcBufferIndex);
    if (m_Scene != nullptr) {
        m_G3dModel.CalculateView(0, m_Scene->m_Camera->m_ViewMtx, m_CalcBufferIndex);
    }
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        s32 materialIndex = m_G3dModel.GetShape(i)->GetResource()->GetMaterialIndex();
        ShapeDraw* draw = m_ShapeDraws[i].get();
        s32 slot = m_Materials[materialIndex]->m_SettingSlot;
        if (draw->m_Params->m_MaterialSlot != slot) {
            draw->m_Params->m_MaterialSlot = slot;
            draw->m_ParamsWriteCount = 2;
        }
        m_ShapeDraws[i]->m_ParamBuffer.m_Current ^= 1;
        draw = m_ShapeDraws[i].get();
        if (draw->m_ParamsWriteCount >= 1) {
            UniformBuffer& uniform = draw->m_ParamBuffer;
            std::memcpy(uniform.m_Buffers[uniform.m_Current].m_Buffer.Map(), draw->m_Params.get(), uniform.m_Size);
            uniform.unmap();
            draw->m_ParamsWriteCount = draw->m_ParamsWriteCount > 0 ? draw->m_ParamsWriteCount - 1 : 0;
        }
    }
}

/**
 * Works out how much of the silhouette's source model is visible, from the samples the GPU counted, and gives
 * the share (0 to 1) to the renderer.
 */
void DefaultObj::updateQueryResults() {
    if (!m_SilhouetteVisibilitySource || m_Scene == nullptr) {
        return;
    }
    u64 hidden = 0;
    u64 visible = 0;
    s32 shapeCount = m_G3dModel.GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        if (!m_ShapeDraws[i]->m_CountsSamples) {
            continue;
        }
        m_ShapeDraws[i]->m_VisibleSamples.m_Current ^= 1;
        m_ShapeDraws[i]->m_HiddenSamples.m_Current ^= 1;
        if (!m_G3dModel.IsMatVisible(m_G3dModel.GetShape(i)->GetResource()->GetMaterialIndex()) ||
            !m_G3dModel.IsBoneVisible(m_G3dModel.GetShape(i)->GetResource()->GetBoneIndex())) {
            continue;
        }
        u64 visibleCount = *static_cast<u64*>(
            m_ShapeDraws[i]->m_VisibleSamples.m_Buffers[m_ShapeDraws[i]->m_VisibleSamples.m_Current].m_Buffer.Map());
        visible = std::max(visibleCount, visible);
        m_ShapeDraws[i]->m_VisibleSamples.m_Buffers[m_ShapeDraws[i]->m_VisibleSamples.m_Current].m_Buffer.Unmap();
        u64 hiddenCount = *static_cast<u64*>(
            m_ShapeDraws[i]->m_HiddenSamples.m_Buffers[m_ShapeDraws[i]->m_HiddenSamples.m_Current].m_Buffer.Map());
        hidden = std::max(hiddenCount, hidden);
        m_ShapeDraws[i]->m_HiddenSamples.m_Buffers[m_ShapeDraws[i]->m_HiddenSamples.m_Current].m_Buffer.Unmap();
    }
    u64 total = hidden + visible;
    f32 ratio = 0.0f;
    if (total != 0) {
        f32 totalF = static_cast<f32>(total);
        ratio = std::min(static_cast<f32>(visible) / totalF, 1.0f);
    }
    m_Renderer->m_SilhouetteVisibility = ratio;
}

/** Draws nothing itself: the model's shapes are drawn as elements (collect). */
void DefaultObj::draw(CommandBuffer& buffer) {}

/**
 * Whether a scene draws elements of this render category itself (scene_obj.cpp has the same set); the
 * others are left to the render objects that pick them.
 */
static inline bool IsDrawnWithScene(s32 category) {
    switch (category) {
    case RENDER_CATEGORY_DEFAULT:
    case RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER:
    case RENDER_CATEGORY_PERA_PARTICLE_NEAR_EQUAL:
    case RENDER_CATEGORY_MONITOR:
    case RENDER_CATEGORY_ANISO_COATING:
    case RENDER_CATEGORY_SPARKLY_COATING:
    case RENDER_CATEGORY_HIGHLIGHT_COATING:
    case RENDER_CATEGORY_UNUSED_20:
    case RENDER_CATEGORY_UNUSED_21:
    case RENDER_CATEGORY_UNUSED_27:
    case RENDER_CATEGORY_INSIDE_SHADOW:
    case RENDER_CATEGORY_UNUSED_36:
    case RENDER_CATEGORY_AFTER_UI:
    case RENDER_CATEGORY_AURORA_COATING:
    case RENDER_CATEGORY_UNUSED_42:
        return true;
    default:
        return false;
    }
}

/** Whether a shape of draw pass `drawPass` (Shape::DrawPass) casts the sun's shadow. */
static inline bool IsShadowPassShape(u32 drawPass) {
    return drawPass == Shape::DRAW_PASS_SCENE_AND_SUN_SPOT || drawPass == Shape::DRAW_PASS_SUN_POINT_SHADOW ||
           drawPass == Shape::DRAW_PASS_SCENE_AND_SHADOWS || drawPass == Shape::DRAW_PASS_SHADOWS;
}
/** Whether a shape of draw pass `drawPass` is only there for its shadow: the scenes do not draw it. */
static inline bool IsLeftOutOfMainPass(u32 drawPass) {
    return (drawPass >= Shape::DRAW_PASS_STENCIL_ELLIPSE && drawPass <= Shape::DRAW_PASS_SUN_POINT_SHADOW) ||
           drawPass == Shape::DRAW_PASS_SHADOWS || drawPass == Shape::DRAW_PASS_SHADOW_10 ||
           drawPass == Shape::DRAW_PASS_SHADOW_11;
}
/** Whether a shape of draw pass `drawPass` casts shadows from spot lights. */
static inline bool IsSpotShadowShape(u32 drawPass) {
    return drawPass == Shape::DRAW_PASS_SCENE_AND_SUN_SPOT || drawPass == Shape::DRAW_PASS_SCENE_AND_SHADOWS ||
           drawPass == Shape::DRAW_PASS_SHADOWS;
}

/** Whether `type` is the off-screen shadow's or the planar shadow's pass. */
static inline bool IsFlatShadowPass(CollectType type) {
    return type == COLLECT_TYPE_OFFSCREEN_SHADOW || type == COLLECT_TYPE_PLANAR_SHADOW;
}

/** Whether `type` is one of the two passes for the shapes of DRAW_PASS_SHADOW_10 and DRAW_PASS_SHADOW_11. */
static inline bool IsShadowDrawPass(CollectType type) {
    return type == COLLECT_TYPE_SHADOW_DRAW_PASS_10 || type == COLLECT_TYPE_SHADOW_DRAW_PASS_11;
}

/** Whether the shape is a decal. */
static inline bool IsDecalShape(const Shape* shape) {
    return shape->m_RenderCategory == RENDER_CATEGORY_DECAL;
}
/** Whether the shape is drawn as fog. */
static inline bool IsMeshFogShape(const Shape* shape) {
    return shape->m_RenderCategory == RENDER_CATEGORY_MESH_FOG;
}

/**
 * Fills in an element of shape `shapeObj` drawn with `material`: its name, blend type, cull mode and the
 * point it is sorted by.
 */
static inline void SetShapeElement(element::ElementArg& arg, const std::unique_ptr<ModelMaterial>& material,
                                   const nn::g3d::ShapeObj* shapeObj, const math::Vec3* position, s32 collectType,
                                   s32 blendType, s32 category) {
    arg.m_CollectType = collectType;
    arg.m_BlendType = blendType;
    arg.m_CullMode = material->m_CullMode;
    arg.m_Name = shapeObj->GetResource()->GetName();
    arg.m_Position = position;
    arg.m_RenderCategory = category;
}

/**
 * Fills in what is left of the element of a planar shadow (or its receiver) and adds it, sorted by
 * `sortIndex`.
 */
// FAKE: a function of its own, so that the strings the index is read from are freed only after the element is
// added.
static inline void AddNumberedElement(element::Manager& manager, element::DrawFunc&& draw, element::ElementArg& arg,
                                      const nn::g3d::ShapeObj* shapeObj, s32 category, const math::Vec3* position,
                                      Shape* shape, s32 sortIndex) {
    arg.m_SortOrder = sortIndex;
    arg.m_Name = shapeObj->GetResource()->GetName();
    arg.m_RenderCategory = category;
    arg.m_Position = position;
    arg.m_Owner.m_Object = shape;
    arg.m_Owner.m_Type = &typeid(Shape);
    manager.add(std::move(draw), arg);
}

/** A copy of an ElementArg. */
// FAKE: copied field by field, which leaves the padding unset.
union CopiedElementArg {
    explicit CopiedElementArg(const element::ElementArg& other) {
        m_Arg.m_Name = other.m_Name;
        m_Arg.m_CollectType = other.m_CollectType;
        m_Arg.m_BlendType = other.m_BlendType;
        m_Arg.m_CullMode = other.m_CullMode;
        m_Arg.m_RenderFlags = other.m_RenderFlags;
        m_Arg.m_DepthMode = other.m_DepthMode;
        m_Arg.m_RenderCategory = other.m_RenderCategory;
        m_Arg.m_Flags = other.m_Flags;
        m_Arg.m_Position = other.m_Position;
        m_Arg.m_Depth = other.m_Depth;
        m_Arg.m_IsSorted = other.m_IsSorted;
        m_Arg.m_SortOrder = other.m_SortOrder;
        m_Arg.m_Priority = other.m_Priority;
        m_Arg.m_Owner = other.m_Owner;
    }
    ~CopiedElementArg() {}
    element::ElementArg m_Arg;
};

/**
 * Adds the model's shapes to `manager` for the pass `type`, except those that are hidden, outside the view or
 * not part of the pass. Returns true.
 */
bool DefaultObj::collect(element::Manager& manager, CollectType type) const {
    // The frustum test: on with the manager's switch, unless the model skips it, in the passes
    // that take every model (shadow draw passes 10 and 11, the spot shadow, the unsorted scenes,
    // the off-screen and planar shadows) or for a model shown as a layer.
    bool culls = false;
    if ((m_Manager->m_UpdateFlags & UPDATE_CULLS_MODELS) != 0 && !m_SkipFrustumCulling && !IsShadowDrawPass(type) &&
        type != COLLECT_TYPE_SPOT_SHADOW && type != COLLECT_TYPE_UNSORTED) {
        bool isLayer = m_DisplayType == DISPLAY_TYPE_LAYER;
        culls = !IsFlatShadowPass(type) && !isLayer;
    }
    Renderer* renderer = m_Renderer;
    bool eventSilhouetteShown = renderer->m_EventSilhouette2 != nullptr && !renderer->m_EventSilhouette2->isHidden();
    bool gfxFilterMaskOnly = renderer->m_GfxFilterMaskOnly;
    if (!isHidden() && culls && m_HasWorldSphere && !renderer->isVisible(type, m_WorldSphere)) {
        return true;
    }
    bool isPhoto = false;
    if (type == COLLECT_TYPE_PHOTO) {
        if (m_DisplayType != DISPLAY_TYPE_PHOTO) {
            return true;
        }
        isPhoto = true;
    }
    CombineAlbedoComponent* combine = FindComponent<CombineAlbedoComponent>(this);
    AfterReflectionComponent* afterReflection = FindComponent<AfterReflectionComponent>(this);
    bool afterReflectionEnabled =
        afterReflection != nullptr && afterReflection->isEnabled() && m_Renderer->m_EnablesAfterReflection;

    // The translucency component of the last shape drawn translucent: it draws the model's
    // translucent pass.
    ModelTranslucentComponent* translucentPass = nullptr;
    s32 shapeCount = m_G3dModel.GetShapeCount();
    for (s32 shapeIndex = 0; shapeIndex < shapeCount; shapeIndex++) {
        const nn::g3d::ShapeObj* shapeObj = m_G3dModel.GetShape(shapeIndex);
        s32 materialIndex = shapeObj->GetResource()->GetMaterialIndex();
        if (!m_G3dModel.IsMatVisible(materialIndex) || !m_G3dModel.IsBoneVisible(shapeObj->GetResource())) {
            continue;
        }
        Shape* shape = m_Shapes[shapeIndex];
        const std::unique_ptr<ModelMaterial>& material =
            static_cast<const std::vector<std::unique_ptr<ModelMaterial>>&>(m_Materials)[materialIndex];
        u32 nodeCategory = shape->m_Category;
        if (gfxFilterMaskOnly && type == COLLECT_TYPE_DEFAULT && !m_MaskFromGfxFilter &&
            nodeCategory != NODE_CATEGORY_GFX_FILTER_MASK) {
            continue;
        }
        // A bone scaled to nothing hides the shape.
        const nn::util::MatrixRowMajor4x3fType& boneMtx =
            m_G3dModel.GetSkeleton()->GetWorldMtxArray()[shapeObj->GetResource()->GetBoneIndex()];
        float32x4_t axes = vaddq_f32(boneMtx._m.val[2], vaddq_f32(boneMtx._m.val[0], boneMtx._m.val[1]));
        if (std::fabs(axes[0]) < FLT_EPSILON && std::fabs(axes[1]) < FLT_EPSILON && std::fabs(axes[2]) < FLT_EPSILON) {
            continue;
        }
        if (!shape->m_Visible) {
            continue;
        }
        if (type <= COLLECT_TYPE_SHADOW_CASCADE_2 || type == COLLECT_TYPE_SHADOW_DRAW_PASS_10 ||
            type == COLLECT_TYPE_SHADOW_DRAW_PASS_11) {
            // The shadows of a model that casts them, unless its paper shadow casts instead or it
            // is shown as a layer.
            if (!m_CastShadow) {
                continue;
            }
            if (g_Manager->m_Renderer->m_HasPeraShadow && castsPeraShadow()) {
                continue;
            }
            if (m_DisplayType == DISPLAY_TYPE_LAYER) {
                continue;
            }
        } else if ((type == COLLECT_TYPE_DEFAULT || type == COLLECT_TYPE_UNSORTED) &&
                   !(m_FadeType == FADE_IN || m_FadeType == FADE_OUT || m_FadeType == FADE_ORIGINAL_OPACITY) &&
                   m_DisplayType == DISPLAY_TYPE_NEAR_HIDE) {
            // A model hidden near the camera shows in the scenes only while it fades.
            continue;
        }

        // The shape's draw pass picks the passes that draw it.
        u32 drawPass = shape->m_DrawPass;
        // FAKE: read here, before the shadow test, so that the compiler keeps the later test of the type.
        bool isScenePass = type == COLLECT_TYPE_DEFAULT || type == COLLECT_TYPE_UNSORTED;
        bool isMainPass = false;
        if (isPhoto) {
            if (IsLeftOutOfMainPass(drawPass)) {
                continue;
            }
        } else {
            if (type <= COLLECT_TYPE_SHADOW_CASCADE_2 && !IsShadowPassShape(drawPass)) {
                continue;
            }
            if (isScenePass) {
                isMainPass = true;
                if (IsLeftOutOfMainPass(drawPass)) {
                    continue;
                }
            }
        }
        if (type <= COLLECT_TYPE_SHADOW_CASCADE_2 && drawPass - Shape::DRAW_PASS_STENCIL_ELLIPSE < 4) {
            continue;
        }
        // The static shadows: in a model that keeps them, a "StaticShadow" shape drawn with the
        // model goes to the static-shadow passes, and to the cascades only when it also casts
        // dynamically.
        bool castsDynamicShadow = false;
        bool isStaticShadow = false;
        if (m_IsScenery) {
            isStaticShadow = shape->m_StaticShadow && IsDrawnWithScene(shape->m_RenderCategory);
            castsDynamicShadow = shape->m_CastsDynamicShadow && IsDrawnWithScene(shape->m_RenderCategory);
        }
        if ((type == COLLECT_TYPE_STATIC_SHADOW_0 || type == COLLECT_TYPE_STATIC_SHADOW_1) && !isStaticShadow) {
            continue;
        }
        if (type <= COLLECT_TYPE_SHADOW_CASCADE_2 && isStaticShadow && !castsDynamicShadow) {
            continue;
        }
        // FAKE: the order of the cases decides which tests the compiler repeats.
        switch (type) {
        case COLLECT_TYPE_POINT_SHADOW:
            if (!(drawPass >= Shape::DRAW_PASS_POINT_SHADOW && drawPass <= Shape::DRAW_PASS_SHADOWS) ||
                !m_CastOmniShadow) {
                continue;
            }
            break;
        case COLLECT_TYPE_SPOT_SHADOW:
            if (!IsSpotShadowShape(drawPass) || !m_CastOmniShadow) {
                continue;
            }
            break;
        case COLLECT_TYPE_SHADOW_DRAW_PASS_10:
            if (drawPass != Shape::DRAW_PASS_SHADOW_10 || !m_CastShadow) {
                continue;
            }
            break;
        case COLLECT_TYPE_SHADOW_DRAW_PASS_11:
            if (drawPass != Shape::DRAW_PASS_SHADOW_11 || !m_CastShadow) {
                continue;
            }
            break;
        case COLLECT_TYPE_SHADOW_CASTERS:
            if (!IsShadowPassShape(drawPass)) {
                continue;
            }
            break;
        case COLLECT_TYPE_INSIDE_SHADOW:
            if (shape->m_RenderCategory != RENDER_CATEGORY_INSIDE_SHADOW) {
                continue;
            }
            break;
        default:
            break;
        }
        // Draw passes 10 and 11 draw only in their own shadow passes.
        bool isPeraShadow = false;
        if (!IsShadowDrawPass(type)) {
            if (drawPass == Shape::DRAW_PASS_SHADOW_10 || drawPass == Shape::DRAW_PASS_SHADOW_11) {
                continue;
            }
            if (type == COLLECT_TYPE_PERA_SHADOW) {
                if (!castsPeraShadow() || !m_CastShadow) {
                    continue;
                }
                isPeraShadow = true;
            } else if (type == COLLECT_TYPE_REFLECTION) {
                // The reflection: the shapes of a model that keeps static shadows, and the
                // others of a model collected for it.
                if (IsLeftOutOfMainPass(drawPass) || shape->m_RenderCategory == RENDER_CATEGORY_PLANAR_REFLECTION) {
                    if (!m_IsScenery) {
                        continue;
                    }
                } else if (!m_CollectEnabled && !m_IsScenery) {
                    continue;
                }
            }
        }
        // The planar shadows draw only in their own pass.
        if (shape->m_RenderCategory == RENDER_CATEGORY_PLANAR_SHADOW && type != COLLECT_TYPE_PLANAR_SHADOW) {
            continue;
        }

        // The point the elements are sorted by (the model's position by default), and the bounds
        // the view tests.
        bool cullsShape = (shape->m_SpecialMask & Shape::SPECIAL_MASK_REFLECTION_FACE_TARGET) == 0 && culls;
        // FAKE: the translation is copied as a struct.
        math::Vec3 position = reinterpret_cast<const math::Vec3&>(m_Translate->m_Vec);
        if (m_BoundingType == BOUNDING_TYPE_FIXED) {
            nn::g3d::Aabb box;
            box.min = m_FixedBounds.min;
            box.max = m_FixedBounds.max;
            float32x4_t min = box.min._v;
            float32x4_t max = box.max._v;
            float32x4_t offset = vaddq_f32(shape->m_BoundsOffset._v, m_Translate->m_Vec);
            box.min._v = vaddq_f32(min, offset);
            box.max._v = vaddq_f32(max, offset);
            float32x4_t size = vsubq_f32(box.max._v, box.min._v);
            nn::g3d::Sphere sphere;
            position._v = vaddq_f32(box.min._v, vmulq_n_f32(size, 0.5f));
            sphere.center._v = position._v;
            sphere.radius = std::max(std::max(size[0], size[1]), size[2]) * 0.5f;
            if (cullsShape && !m_Renderer->isVisible(type, box, sphere)) {
                continue;
            }
        } else if (m_BoundingType == BOUNDING_TYPE_ANIM && m_AnimSet->hasCollectBox(shapeIndex)) {
            // The box of the animation's bounding table, placed at the model.
            nn::g3d::Aabb box;
            // FAKE: the box is passed as its two corners, so that the function writes into it directly.
            m_AnimSet->getCollectBox(reinterpret_cast<math::Vec3*>(&box), shapeIndex);
            float32x4_t offset = vaddq_f32(shape->m_BoundsOffset._v, m_Translate->m_Vec);
            box.min._v = vaddq_f32(box.min._v, offset);
            box.max._v = vaddq_f32(offset, box.max._v);
            float32x4_t size = vsubq_f32(box.max._v, box.min._v);
            nn::g3d::Sphere sphere;
            position._v = vaddq_f32(box.min._v, vmulq_n_f32(size, 0.5f));
            sphere.center._v = position._v;
            sphere.radius = std::max(std::max(size[0], size[1]), size[2]) * 0.5f;
            if (cullsShape && !m_Renderer->isVisible(type, box, sphere)) {
                continue;
            }
        } else if (shapeObj->IsRigidBody()) {
            // A rigid shape: its submesh boxes and its bounding sphere.
            nn::g3d::Aabb local = GetShapeAabb(m_G3dModel.GetShape(0), shapeIndex);
            nn::g3d::Aabb box;
            box.min._v = vaddq_f32(local.min._v, shape->m_BoundsOffset._v);
            box.max._v = vaddq_f32(local.max._v, shape->m_BoundsOffset._v);
            position._v = vaddq_f32(box.min._v, vmulq_n_f32(vsubq_f32(box.max._v, box.min._v), 0.5f));
            const nn::g3d::Sphere* bounding = shapeObj->GetBounding();
            nn::g3d::Sphere sphere;
            if (bounding != nullptr) {
                sphere.center._v = vaddq_f32(shape->m_BoundsOffset._v, bounding->center._v);
                sphere.radius = bounding->radius;
                position._v = sphere.center._v;
                if (cullsShape && !m_Renderer->isVisible(type, box, sphere)) {
                    continue;
                }
            }
        } else {
            // A skinned shape: its bounding sphere only.
            const nn::g3d::Sphere* bounding = shapeObj->GetBounding();
            nn::g3d::Sphere sphere;
            if (bounding != nullptr) {
                sphere.center._v = vaddq_f32(shape->m_BoundsOffset._v, bounding->center._v);
                sphere.radius = bounding->radius;
                position._v = sphere.center._v;
                if (cullsShape && !m_Renderer->isVisible(type, sphere)) {
                    continue;
                }
            }
        }
        // A "PivotSort" shape is sorted by its pivot bone.
        if (m_Shapes[shapeIndex]->m_HasPivotSort && m_ShapeLocatorsEnabled) {
            position._v = nn::util::neon::VectorClearW(
                m_Locators->m_Skeleton->GetWorldMtxArray()[m_Shapes[shapeIndex]->m_PivotSortBone]._m.val[3]);
        }
        // With the manager's submesh culling on, the submesh runs the view sees are walked, but nothing uses
        // the result.
        if ((m_Manager->m_UpdateFlags & UPDATE_CULLS_SUBMESHES) != 0 &&
            shapeObj->GetResource()->GetMesh(0)->GetSubMeshCount() > 1) {
            nn::g3d::SubMeshRange range;
            const cam::RenderView& first = m_Renderer->m_Views[type];
            bool more = m_G3dModel.GetShape(shapeIndex)->MakeSubMeshRange(&range, first, 0);
            while (more) {
                const cam::RenderView& view = m_Renderer->m_Views[type];
                more = m_G3dModel.GetShape(shapeIndex)->MakeSubMeshRange(&range, view, 0);
            }
        }
        // An off-screen model draws only the shapes it shows for the pass; its render type 1 puts
        // them out of the other passes.
        OffscreenComponent* offscreen = FindComponent<OffscreenComponent>(this);
        s32 offscreenCategory = RENDER_CATEGORY_DEFAULT;
        if (offscreen != nullptr) {
            if (!offscreen->isShapeVisible(shapeIndex, static_cast<ModelShaderType>(type))) {
                continue;
            }
            offscreenCategory = offscreen->m_RenderType == OffscreenComponent::RENDER_TYPE_CAPTURE
                                    ? RENDER_CATEGORY_OTHERS_NO_DRAW
                                    : RENDER_CATEGORY_DEFAULT;
        }
        // FAKE: never shown. The unused element keeps the original's numbering of the lambdas and its order
        // of clearing them.
        if (IsDebugElementShown()) {
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            element::ElementArg arg;
            manager.add(std::move(draw), arg);
        }
        s32 drawType = m_Materials[m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex()]->getDrawType();

        if (isMainPass || type == COLLECT_TYPE_REFLECTION || type == COLLECT_TYPE_VIRTUAL ||
            type == COLLECT_TYPE_PLANAR_SHADOW) {
            // The scene layer: the model's render pass when it is shown as a layer, else the
            // material's render path (a RenderPath is an element::COLLECT_* bit); the after-reflection shapes get their own.
            s32 blendType = drawType;
            s32 collectType = material->m_RenderPath;
            if (m_DisplayType == DISPLAY_TYPE_LAYER) {
                collectType = m_RenderPass;
                if (collectType == RENDER_PASS_LAYER) {
                    blendType = element::BLEND_TYPE_TRANSLUCENT;
                }
            }
            if (afterReflectionEnabled && collectType == element::COLLECT_DEFAULT) {
                collectType = afterReflection->isShapeDrawn(shapeIndex) ? element::COLLECT_AFTER_REFLECTION
                                                                        : element::COLLECT_DEFAULT;
            }
            s32 stencilShadowFlags =
                (hasVisibleStencilShadow() || !m_ReceiveStencilShadow) ? element::RENDER_FLAG_STENCIL_SHADOW : 0;
            bool castsOmniShadow = m_CastOmniShadow && !m_Shapes[shapeIndex]->m_OmniShadowSetting;
            s32 category = shape->m_RenderCategory;
            u32 specialMask = shape->m_SpecialMask;
            u32 reflectionFlags = m_ReflectionFlags;
            if (nodeCategory == NODE_CATEGORY_AFTER_UI) {
                category = nodeCategory;
            }
            if (material->isLayeredTracingPaper()) {
                category = RENDER_CATEGORY_TRACING_PAPER;
            }
            if (material->isBubbleBlower()) {
                category = RENDER_CATEGORY_BUBBLE_BLOWER;
            }
            s32 renderFlags;
            if (category == RENDER_CATEGORY_PAPER_WATER_SURFACE) {
                renderFlags = 0;
            } else if (category == RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER) {
                renderFlags = element::RENDER_FLAGS_LAST;
            } else if (category == RENDER_CATEGORY_AFTER_UI) {
                renderFlags = element::RENDER_FLAGS_LAST;
            } else if (m_IsScenery) {
                renderFlags = element::RENDER_FLAG_SCENERY;
            } else {
                renderFlags =
                    castsOmniShadow ? stencilShadowFlags | element::RENDER_FLAG_OMNI_SHADOW : stencilShadowFlags;
            }
            if (isPeraChara()) {
                renderFlags |= element::RENDER_FLAG_CHARA;
            }
            if (collectType == element::COLLECT_AFTER_REFLECTION) {
                renderFlags |= element::RENDER_FLAG_AFTER_REFLECTION;
            }

            // The combined albedo: drawn when the material has a combine shader and the core
            // draws.
            if (combine != nullptr) {
                std::shared_ptr<Shader> combineShader =
                    m_Materials[shapeObj->GetResource()->GetMaterialIndex()]->m_Shaders[MODEL_SHADER_COMBINE];
                if (IsDrawnWithScene(category) && !IsDecalShape(shape) &&
                    (collectType == element::COLLECT_AFTER_REFLECTION || collectType == element::COLLECT_DEFAULT) &&
                    combineShader != nullptr && !combine->m_Model->isHidden() && combine->m_Core->isDrawn()) {
                    element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer,
                                                                      ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_COMBINE_ALBEDO, blendType,
                                    category);
                    arg.m_RenderFlags = renderFlags;
                    arg.m_Owner.m_Object = combine;
                    arg.m_Owner.m_Type = &typeid(CombineAlbedoComponent);
                    manager.add(std::move(draw), arg);
                }
                // A core that does not follow the model draws the shape only combined.
                if (!combine->m_Core->m_FollowModel) {
                    continue;
                }
            }

            if (m_FadeType == FADE_IN || m_FadeType == FADE_OUT || m_FadeType == FADE_ORIGINAL_OPACITY) {
                // A fading model: one fade element per shape, the decals and mesh fog excepted.
                if (!IsDecalShape(shape) && !IsMeshFogShape(shape)) {
                    {
                        element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer,
                                                                          ModelShaderType shaderType) {
                            const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                        };
                        element::ElementArg arg;
                        arg.m_CollectType = collectType;
                        arg.m_BlendType = blendType;
                        arg.m_RenderFlags = renderFlags;
                        arg.m_CullMode = material->m_CullMode;
                        arg.m_Name = shapeObj->GetResource()->GetName();
                        arg.m_Position = &position;
                        arg.m_RenderCategory = RENDER_CATEGORY_FADE;
                        manager.add(std::move(draw), arg);
                    }
                    continue;
                }
            }
            if (!IsDecalShape(shape)) {
                // A translucent model: the component's element and a mask element.
                ModelTranslucentComponent* translucent = FindComponent<ModelTranslucentComponent>(this);
                if (translucent != nullptr && translucent->isTranslucent()) {
                    {
                        element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer,
                                                                          ModelShaderType shaderType) {
                            const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                        };
                        element::ElementArg arg;
                        SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                        RENDER_CATEGORY_MODEL_TRANSLUCENT);
                        arg.m_Owner.m_Object = translucent;
                        arg.m_Owner.m_Type = &typeid(ModelTranslucentComponent);
                        manager.add(std::move(draw), arg);
                    }
                    translucentPass = translucent;
                    if (m_MaskFromGfxFilter) {
                        // FAKE: the empty barriers have no effect; they only settle where the compiler
                        // keeps the loop's addresses.
                        FAKE_BARRIER();
                        FAKE_BARRIER();
                        FAKE_BARRIER();
                        FAKE_BARRIER();
                        if (!IsDecalShape(shape)) {
                            {
                                element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer,
                                                                            ModelShaderType shaderType) {
                                    const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType,
                                                                               COLLECT_TYPE_GFX_FILTER_MASK, shapeIndex);
                                };
                                element::ElementArg arg;
                                SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT,
                                                blendType,
                                                RENDER_CATEGORY_OTHERS_NO_DRAW);
                                manager.add(std::move(draw), arg);
                            }
                        }
                    }
                    continue;
                }
            }
            // The depth-write translucency: one more element, after the scene's order.
            u32 flags = reflectionFlags | specialMask;
            DepthWriteTranslucentComponent* depthWrite = FindComponent<DepthWriteTranslucentComponent>(this);
            if (depthWrite != nullptr && (flags & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) != 0) {
                element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                    const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, COLLECT_TYPE_DEPTH_WRITE_TRANSLUCENT,
                                                               shapeIndex);
                };
                element::ElementArg arg;
                SetShapeElement(arg, material, shapeObj, &position, collectType, blendType, category);
                arg.m_RenderFlags = renderFlags;
                arg.m_Flags = flags | Shape::SPECIAL_MASK_DEPTH_WRITE_PASS;
                arg.m_IsSorted = shape->m_UsesSceneShader;
                arg.m_Owner.m_Object = shape;
                arg.m_Owner.m_Type = &typeid(Shape);
                arg.m_SortOrder = m_TranslucencyRenderOrder;
                manager.add(std::move(draw), arg);
            }
            // A hologram draws the shape in place of the model, with its mask.
            HologramComponent* hologram = FindComponent<HologramComponent>(this);
            if (hologram != nullptr && hologram->m_UsesFadePass) {
                {
                    element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer,
                                                                      ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                    RENDER_CATEGORY_FADE);
                    manager.add(std::move(draw), arg);
                }
                if (m_MaskFromGfxFilter && !IsDecalShape(shape)) {
                    {
                        element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                            const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, COLLECT_TYPE_GFX_FILTER_MASK,
                                                                       shapeIndex);
                        };
                        element::ElementArg arg;
                        SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                        RENDER_CATEGORY_OTHERS_NO_DRAW);
                        manager.add(std::move(draw), arg);
                    }
                }
                continue;
            }
            // The colour overwrite, of the whole model or of its albedo-and-emission nodes.
            OverWriteColorComponent* overWrite = FindComponent<OverWriteColorComponent>(this);
            if (overWrite != nullptr) {
                const DefaultObj* model = overWrite->m_Model;
                const Shape* target = model->m_Shapes[shapeIndex];
                s32 targetCategory = target->m_RenderCategory;
                bool drawn = overWrite->m_Enable && targetCategory != RENDER_CATEGORY_DECAL;
                if (overWrite->m_EnableToTargetNode) {
                    bool isTarget = target->m_Category == NODE_CATEGORY_ALBEDO_AND_EMISSION;
                    drawn = drawn && isTarget;
                }
                if (drawn) {
                    element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer,
                                                                      ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, collectType, blendType,
                                    RENDER_CATEGORY_OVER_WRITE_COLOR);
                    arg.m_Owner.m_Object = &overWrite->m_BlendType;
                    arg.m_Owner.m_Type = &typeid(OverWriteColorComponent::BlendType);
                    manager.add(std::move(draw), arg);
                }
            }
            if (category == RENDER_CATEGORY_EVENT_FILTER_MASK) {
                {
                    element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer,
                                                                      ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, collectType, blendType,
                                    RENDER_CATEGORY_EVENT_FILTER_MASK);
                    manager.add(std::move(draw), arg);
                }
                continue;
            }
            if (category == RENDER_CATEGORY_DECAL_RECEIVER || category == RENDER_CATEGORY_DECAL_RECEIVER_ON_FORWARD) {
                // A decal receiver gets an element of its own and then draws as the model.
                {
                    element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer,
                                                                      ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                    category);
                    manager.add(std::move(draw), arg);
                }
                category = RENDER_CATEGORY_DEFAULT;
            }
            if (m_DisplayType == DISPLAY_TYPE_LOD_FADE) {
                // The level-of-detail change: the shape's other level, dithered.
                LodChangeComponent* lodChange = FindComponent<LodChangeComponent>(this);
                if (lodChange != nullptr && lodChange->isChanging(shapeIndex)) {
                    {
                        element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                            const_cast<DefaultObj*>(this)->drawElement(
                                buffer, MODEL_SHADER_LOD_DITHER, COLLECT_TYPE_LOD_CHANGE,
                                shapeIndex);
                        };
                        element::ElementArg arg;
                        SetShapeElement(arg, material, shapeObj, &position, collectType, blendType, category);
                        manager.add(std::move(draw), arg);
                    }
                }
            }
            // A model of the virtual scenes: one element, left out of the unsorted scenes unless
            // it stays in the other scenes too.
            VirtualRenderComponent* virtualRender = FindComponent<VirtualRenderComponent>(this);
            if (virtualRender != nullptr) {
                // FAKE: __builtin_annotation has no effect; it keeps the inverted flag as a value of its own.
                bool isVirtualOnly = __builtin_annotation(!virtualRender->isInOtherScenes(), "fake");
                if (isVirtualOnly && type == COLLECT_TYPE_UNSORTED) {
                    continue;
                }
                s32 virtualCategory = isVirtualOnly ? RENDER_CATEGORY_OTHERS_NO_DRAW : RENDER_CATEGORY_DEFAULT;
                element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                    const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                };
                element::ElementArg arg;
                arg.m_CollectType = collectType;
                arg.m_BlendType = blendType;
                arg.m_CullMode = material->m_CullMode;
                arg.m_Name = shapeObj->GetResource()->GetName();
                arg.m_Owner.m_Object = virtualRender;
                arg.m_RenderFlags = renderFlags;
                arg.m_RenderCategory = virtualCategory;
                arg.m_Position = &position;
                arg.m_Owner.m_Type = &typeid(VirtualRenderComponent);
                manager.add(std::move(draw), arg);
                continue;
            }
            // An off-screen model: one element for each shape it shows.
            OffscreenComponent* offscreenModel = FindComponent<OffscreenComponent>(this);
            if (offscreenModel != nullptr) {
                if (offscreenModel->isShapeVisible(shapeIndex, static_cast<ModelShaderType>(type))) {
                    s32 modelCategory =
                        offscreenModel->m_RenderType == OffscreenComponent::RENDER_TYPE_CAPTURE
                            ? RENDER_CATEGORY_OTHERS_NO_DRAW
                            : RENDER_CATEGORY_DEFAULT;
                    element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer,
                                                                      ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                    };
                    element::ElementArg arg;
                    arg.m_CollectType = collectType;
                    arg.m_BlendType = blendType;
                    arg.m_CullMode = material->m_CullMode;
                    arg.m_Name = shapeObj->GetResource()->GetName();
                    arg.m_Owner.m_Object = offscreenModel;
                    arg.m_RenderFlags = renderFlags;
                    arg.m_RenderCategory = modelCategory;
                    arg.m_Position = &position;
                    arg.m_Owner.m_Type = &typeid(OffscreenComponent);
                    manager.add(std::move(draw), arg);
                }
                continue;
            }
            // The darkness event's mask: an element without a name or position, owned by the
            // shape's mask type.
            DarknessEventComponent* darkness = FindComponent<DarknessEventComponent>(this);
            if (darkness != nullptr) {
                element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                    const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                };
                element::ElementArg arg;
                arg.m_CollectType = element::COLLECT_COMBINE_ALBEDO;
                arg.m_Owner.m_Object = darkness->getMaskType(shapeIndex);
                arg.m_Owner.m_Type = &typeid(DarknessEventComponent::MaskType);
                manager.add(std::move(draw), arg);
            }

            // The depth test and write mode of the model's element: the shape's, else the menu's.
            s32 depthMode = shape->m_DepthRWType != 0 ? shape->m_DepthRWType : m_MenuDrawMode;
            // The silhouettes: the second event-silhouette pair only while its object is shown.
            s32 elementCategory = category;
            if (!eventSilhouetteShown && (category == RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE2 ||
                                          category == RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET2)) {
                elementCategory = RENDER_CATEGORY_DEFAULT;
            }
            if (eventSilhouetteShown && elementCategory == RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE2) {
                {
                    element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, COLLECT_TYPE_EVENT_SILHOUETTE,
                                                                   shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                    RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE2);
                    manager.add(std::move(draw), arg);
                }
                elementCategory = RENDER_CATEGORY_DEFAULT;
                renderFlags = 0;
            } else if (eventSilhouetteShown && elementCategory == RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET2) {
                {
                    element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, COLLECT_TYPE_EVENT_SILHOUETTE,
                                                                   shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                    RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET2);
                    manager.add(std::move(draw), arg);
                }
                elementCategory = RENDER_CATEGORY_DEFAULT;
                renderFlags = stencilShadowFlags;
            } else if (m_PlayerSilhouette == SILHOUETTE_PLAYER && elementCategory != RENDER_CATEGORY_DECAL) {
                // The player's silhouette (its samples are counted).
                {
                    element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, COLLECT_TYPE_SILHOUETTE,
                                                                   shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                    RENDER_CATEGORY_PLAYER_SILHOUETTE);
                    manager.add(std::move(draw), arg);
                }
                // The passes below store the silhouette in place of the flags; here it is taken out.
                if (renderFlags == SILHOUETTE_PLAYER) {
                    renderFlags = 0;
                }
            } else if (m_PlayerSilhouette == SILHOUETTE_EVENT ||
                       elementCategory == RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE) {
                {
                    element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, COLLECT_TYPE_EVENT_SILHOUETTE,
                                                                   shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                    RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE);
                    manager.add(std::move(draw), arg);
                }
                elementCategory = RENDER_CATEGORY_DEFAULT;
                // As with SILHOUETTE_PLAYER.
                if (renderFlags == SILHOUETTE_EVENT) {
                    renderFlags = 0;
                }
            } else if (elementCategory == RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET) {
                {
                    element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                        const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, COLLECT_TYPE_EVENT_SILHOUETTE,
                                                                   shapeIndex);
                    };
                    element::ElementArg arg;
                    SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, blendType,
                                    RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET);
                    manager.add(std::move(draw), arg);
                }
                elementCategory = RENDER_CATEGORY_DEFAULT;
                renderFlags = 0;
            } else if (elementCategory == RENDER_CATEGORY_PLANAR_SHADOW ||
                       elementCategory == RENDER_CATEGORY_PLANAR_SHADOW_RECEIVER) {
                // A planar shadow or its receiver: one element whose sort index is the number
                // after the last '_' of the shape's name, before its "__" suffix.
                std::string name(shapeObj->GetResource()->GetName());
                name = name.substr(0, name.rfind("__"));
                size_t start = name.rfind("_") + 1;
                size_t length = name.size();
                element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                    const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                };
                element::ElementArg arg;
                arg.m_CollectType = collectType;
                arg.m_DepthMode = depthMode;
                arg.m_BlendType = blendType;
                arg.m_CullMode = material->m_CullMode;
                AddNumberedElement(manager, std::move(draw), arg, shapeObj, elementCategory, &position, shape,
                                   std::stoi(std::string(name.substr(start, length).c_str())));
                continue;
            }
            if (m_DisplayType == DISPLAY_TYPE_COLOR_METAL && material->m_Shaders[MODEL_SHADER_COLOR_METAL] != nullptr) {
                elementCategory = RENDER_CATEGORY_COLOR_METAL;
            }
            // The model's own element. A translucent shape whose depth write is forced on counts as writing
            // its depth.
            s32 elementBlendType = blendType;
            if (blendType == element::BLEND_TYPE_TRANSLUCENT) {
                elementBlendType = (depthMode & ~2) == 1 ? element::BLEND_TYPE_TRANSLUCENT_DEPTH_WRITE
                                                         : element::BLEND_TYPE_TRANSLUCENT;
            }
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            element::ElementArg arg;
            SetShapeElement(arg, material, shapeObj, &position, collectType, elementBlendType, elementCategory);
            arg.m_Flags = flags;
            arg.m_IsSorted = shape->m_UsesSceneShader;
            arg.m_Owner.m_Object = shape;
            arg.m_Owner.m_Type = &typeid(Shape);
            arg.m_SortOrder = m_TranslucencyRenderOrder;
            arg.m_RenderFlags = renderFlags;
            arg.m_DepthMode = depthMode;
            arg.m_Priority = shape->m_SubPriority;
            manager.add(std::move(draw), arg);
            drawType = elementBlendType;
        } else {
            // The other passes (the shadows and the like): one element; a paper shadow's is
            // named after the model.
            element::ElementArg base;
            CopiedElementArg copy(base);
            element::ElementArg& arg = copy.m_Arg;
            u32 flags = shape->m_SpecialMask | m_ReflectionFlags;
            // DepthShadowObj reads the low byte as a signed layer: a SILHOUETTE_* makes it negative.
            s32 renderFlags = m_IsScenery ? element::RENDER_FLAG_SCENERY : m_PlayerSilhouette;
            SetShapeElement(arg, material, shapeObj, &position, element::COLLECT_DEFAULT, drawType,
                            offscreenCategory);
            arg.m_Owner.m_Object = shape;
            arg.m_Owner.m_Type = &typeid(Shape);
            arg.m_Flags = flags;
            arg.m_RenderFlags = renderFlags;
            arg.m_Priority = shape->m_SubPriority;
            if (isPeraShadow) {
                arg.m_Name = m_Name;
            }
            manager.add(
                [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                    const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
                },
                arg);
        }
        // The mask of a model masked from the filters (or of a mask node), the decals and the
        // reflection maps excepted.
        if (!IsDecalShape(shape) &&
            shape->m_RenderCategory != RENDER_CATEGORY_REFLECTION_MAP &&
            (nodeCategory == NODE_CATEGORY_GFX_FILTER_MASK || m_MaskFromGfxFilter)) {
            {
                element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                    const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, COLLECT_TYPE_GFX_FILTER_MASK,
                                                               shapeIndex);
                };
                element::ElementArg arg;
                SetShapeElement(arg, material, shapeObj, &position, material->m_RenderPath, drawType,
                                RENDER_CATEGORY_OTHERS_NO_DRAW);
                manager.add(std::move(draw), arg);
            }
        }
        if (isMainPass) {
            m_CollectCount++;
        }
    }
    // The model's translucent pass, sorted at the model's position.
    if (translucentPass != nullptr) {
        // FAKE: the translation is copied as a struct.
        math::Vec3 position = reinterpret_cast<const math::Vec3&>(m_Translate->m_Vec);
        s32 collectType = m_DisplayType == DISPLAY_TYPE_LAYER ? m_RenderPass : element::COLLECT_LAYER;
        element::DrawFunc draw = [translucentPass](CommandBuffer& buffer, ModelShaderType shaderType) {
            translucentPass->drawTranslucent(buffer);
        };
        element::ElementArg arg;
        arg.m_CollectType = collectType;
        arg.m_BlendType = element::BLEND_TYPE_TRANSLUCENT;
        arg.m_CullMode = ModelMaterial::CULL_NONE;
        arg.m_Owner.m_Object = translucentPass;
        arg.m_Owner.m_Type = &typeid(ModelTranslucentComponent);
        arg.m_Name = "modelTranslucent";
        arg.m_Position = &position;
        arg.m_SortOrder = m_TranslucencyRenderOrder;
        manager.add(std::move(draw), arg);
    }
    return true;
}

/** Whether the bone that holds the shape is visible. */
bool DefaultObj::isShapeVisible(s32 shapeIndex) const {
    // BUG: the test is never true (`&&` instead of `||`), so a wrong index is not caught.
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        return false;
    }
    return m_G3dModel.IsBoneVisible(m_G3dModel.GetShape(shapeIndex)->GetResource());
}

/** The world matrix of the bone that holds the shape. */
nn::util::MatrixRowMajor4x3fType DefaultObj::getShapeMatrix(s32 shapeIndex) const {
    // BUG: as in isShapeVisible, a wrong index is not caught.
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        const nn::util::MatrixRowMajor4x3fType* identity = &nn::util::MatrixRowMajor4x3f::ConstantIdentity;
        // FAKE: FAKE_VALUE has no effect on the pointer; it keeps the order in which the rows are read.
        FAKE_VALUE(identity);
        return *identity;
    }
    s32 boneIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetBoneIndex();
    return m_G3dModel.GetSkeleton()->GetWorldMtxArray()[boneIndex];
}

/** The name of the bone that holds the shape. */
const char* DefaultObj::getShapeBoneName(s32 shapeIndex) const {
    // BUG: as in isShapeVisible, a wrong index is not caught.
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        return nullptr;
    }
    const nn::g3d::ResDic* dic = m_G3dModel.GetSkeleton()->GetResource()->GetBoneDic();
    if (dic == nullptr) {
        return nullptr;
    }
    return dic->GetKeyString(m_G3dModel.GetShape(shapeIndex)->GetResource()->GetBoneIndex());
}

/** Whether the model is scenery: a map or a battle stage. */
bool DefaultObj::isScenery() const {
    return m_IsScenery;
}

/** The number of triangles of the model's shapes at their highest level of detail. */
u32 DefaultObj::getTriangleCount() const {
    return m_TriangleCount;
}

/** How many shapes the model has. */
s32 DefaultObj::getShapeCount() const {
    return m_G3dModel.GetShapeCount();
}

/** The resource file of the model. */
void* DefaultObj::getResFile() const {
    return m_ResFile;
}

/** The model's nn::g3d::ModelObj. */
void* DefaultObj::getG3dModel() {
    return &m_G3dModel;
}

/** Calls `func` with the name and settings of each light. */
void DefaultObj::forEachLight(const std::function<void(const std::string&, LightInfo&)>& func) {
    for (ModelLight& light : m_Lights) {
        // The point light's settings while it lives, else the spot light's.
        if (light.m_PointLight.m_Data.lock()) {
            func(light.m_Name, *light.m_PointLight.m_Light);
        } else {
            func(light.m_Name, *light.m_SpotLight.m_Light);
        }
    }
}

/** The material called `name`, or null. */
nn::g3d::MaterialObj* DefaultObj::findMaterial(const char* name) {
    s32 index = m_G3dModel.GetResource()->FindMaterialIndex(name);
    if (index < 0) {
        return nullptr;
    }
    return m_G3dModel.GetMaterial(index);
}

/** Sets how strongly the material called `name` glows (0 to 10). */
void DefaultObj::setEmission(const char* name, f32 emission) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("emission");
    if (index < 0) {
        return;
    }
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(emission, 0.0f), 10.0f), 0.0f, 0.0f)};
    nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
}

/** Sets how strongly all materials glow (0 to 10). */
void DefaultObj::setEmissionAllMaterial(f32 emission) {
    s32 count = m_G3dModel.GetMaterialCount();
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(emission, 0.0f), 10.0f), 0.0f, 0.0f)};
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        s32 index = material->FindShaderParamIndex("emission");
        if (index >= 0) {
            nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
        }
    }
}

/** Sets the opacity (0 to 1) of the material `name`. */
void DefaultObj::setOpacity(const char* name, f32 opacity) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("opacity");
    if (index < 0) {
        return;
    }
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(opacity, 0.0f), 1.0f), 0.0f, 0.0f)};
    nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
}

/**
 * Sets how far the material `name` has faded from its baked texture to the second one. It is the
 * shader parameter "param_0f", which setParam0f and setFakeHighlightAnisoSpin set too.
 */
void DefaultObj::setBakeFade(const char* name, f32 bake_fade) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = bake_fade;
}

/** Sets the free shader parameter "param_0f" of the material `name`. */
void DefaultObj::setParam0f(const char* name, f32 param) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = param;
}

/**
 * Sets how far the brushed-metal highlight of the material `name` has turned (shader parameter "param_0f").
 */
void DefaultObj::setFakeHighlightAnisoSpin(const char* name, f32 rate) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = rate;
}

/** The locator on bone `boneIndex`, made if there is none yet; its holders count goes up. */
lct::Locator* DefaultObj::addLocator(s32 boneIndex) {
    return m_Locators->add(boneIndex);
}

/**
 * Fades the model with depth writes kept, so that its own far side does not show through. An opacity of 1 or
 * more puts the materials' normal draw types back.
 */
void DefaultObj::setDepthWriteTranslucentOpacity(f32 opacity) {
    nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(getG3dModel());
    if (opacity < 1.0f) {
        // The opaque shapes of the forward path are drawn by the component, with depth writes.
        s32 shapeCount = model->GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            s32 materialIndex = model->GetShape(i)->GetResource()->GetMaterialIndex();
            ModelMaterial* material = m_Materials[materialIndex];
            if (material->m_RenderPath == ModelMaterial::RENDER_PATH_FORWARD &&
                (material->m_DrawType == ModelMaterial::DRAW_TYPE_OPAQUE ||
                 (material->m_DrawType == ModelMaterial::DRAW_TYPE_DEFAULT &&
                  !ModelMaterial::IsTranslucentDrawType(material->m_DefaultDrawType)))) {
                m_Shapes[i]->m_SpecialMask |= Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT;
            }
        }
        s32 materialCount = m_G3dModel.GetMaterialCount();
        for (s32 i = 0; i < materialCount; i++) {
            ModelMaterial* material = m_Materials[i];
            if (material->m_RenderPath == ModelMaterial::RENDER_PATH_FORWARD ||
                (m_DisplayType == DISPLAY_TYPE_LAYER && m_RenderPass == RENDER_PASS_LAYER)) {
                material->m_DrawType = ModelMaterial::DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT;
            }
        }
        getComponent<DepthWriteTranslucentComponent>();
    } else {
        s32 shapeCount = model->GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            Shape* shape = m_Shapes[i];
            if (shape->m_SpecialMask & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) {
                shape->m_SpecialMask &= ~Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT;
            }
        }
        s32 materialCount = model->GetMaterialCount();
        for (s32 i = 0; i < materialCount; i++) {
            ModelMaterial* material = m_Materials[i];
            if (material->m_DrawType == ModelMaterial::DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT) {
                material->m_DrawType = ModelMaterial::DRAW_TYPE_DEFAULT;
            }
        }
    }
    s32 materialCount = model->GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        setOpacity(model->GetMaterial(i)->GetResource()->GetName(), opacity);
    }
}

/**
 * The bounding box of shape `index` of `shapes`: the submesh boxes merged for a rigid shape, the box around
 * the bounding sphere otherwise.
 */
nn::g3d::Aabb GetShapeAabb(const nn::g3d::ShapeObj* shapes, s32 index) {
    const nn::g3d::ShapeObj& shape = shapes[index];
    nn::g3d::Aabb box;
    if (shape.IsRigidBody()) {
        // The submesh boxes of the first mesh, merged.
        const nn::g3d::Aabb* boxes = shape.GetSubMeshBoundingArray();
        box.min = boxes[0].min;
        box.max = boxes[0].max;
        for (s32 i = 1; i < shape.GetResource()->GetSubMeshCount(); i++) {
            box.Merge(box, boxes[i]);
        }
    } else {
        // The box around the bounding sphere.
        const nn::g3d::Sphere* sphere = shape.GetBounding();
        box.min._v[0] = sphere->center._v[0] - sphere->radius;
        box.min._v[1] = sphere->center._v[1] - sphere->radius;
        box.min._v[2] = sphere->center._v[2] - sphere->radius;
        box.max._v[0] = sphere->center._v[0] + sphere->radius;
        box.max._v[1] = sphere->center._v[1] + sphere->radius;
        box.max._v[2] = sphere->center._v[2] + sphere->radius;
    }
    return box;
}

/** Whether the material's shader archive is "layerd_tracing_paper". */
bool ModelMaterial::isLayeredTracingPaper() const {
    return std::string_view(m_ShaderAssign->GetShaderArchiveName()) == "layerd_tracing_paper";
}

/** Whether the material's shading model is "bubble_blower". */
bool ModelMaterial::isBubbleBlower() const {
    return std::string_view(m_ShaderAssign->GetShadingModelName()) == "bubble_blower";
}

/**
 * Sets the material up from its resource: its samplers, the draw settings its render infos ask for, its row
 * of the extra material table, and its render path.
 */
// FAKE: each string kind of "blend" clears m_WritesDepth by itself, and some members are set twice, as in the
// original.
ModelMaterial::ModelMaterial(const CreateArg& arg)
    : m_Res(arg.m_Res),
      m_ShaderAssign(arg.m_ShaderAssign),
      m_Shaders(arg.m_Shaders),
      m_ModelName(arg.m_ModelName) {
    for (s32 i = 0; i < 16; i++) {
        m_SamplerSlots[i] = -1;
    }

    // Each sampler of the resource gets a descriptor slot of the manager's sampler pool.
    for (s32 i = 0; i < m_Res->GetSamplerCount(); i++) {
        m_Res->GetSamplerSlotArray()[i] = g_Manager->registerSampler(&m_Res->GetSamplerArray()[i]);
    }
    // Each sampler of the shading model takes the resource sampler the shader assign names for it;
    // then the resource's parameters get their offsets in the shading model's material block.
    if (arg.m_DefaultShadingModel != nullptr) {
        for (s32 i = 0; i < arg.m_DefaultShadingModel->GetSamplerCount(); i++) {
            const nn::g3d::ResDic* ids = arg.m_DefaultShadingModel->GetSamplerDic();
            const char* name = m_ShaderAssign->FindSamplerAssign(ids != nullptr ? ids->GetKeyString(i) : nullptr);
            if (name == nullptr) {
                m_SamplerSlots[i] = -1;
                continue;
            }
            s32 index = m_Res->FindSamplerIndex(name);
            if (index != -1) {
                m_SamplerSlots[i] = index;
            }
        }
        nn::g3d::ShaderUtility::BindShaderParam(const_cast<nn::g3d::ResMaterial*>(m_Res),
                                                arg.m_DefaultShadingModel);
    }
    const nn::g3d::ResMaterial* res = m_Res;
    m_Extra.m_Key = arg.m_Res;
    m_PostProcessType = POST_PROCESS_DEFAULT;
    m_CameraType = CAMERA_TYPE_NONE;

    // "blend": the draw type. Every string kind but "opaque" and "blend" drops the depth writes.
    const nn::g3d::ResRenderInfo* info = res->FindRenderInfo("blend");
    if (info != nullptr) {
        if (info->GetArrayLength() == 0) {
            m_DefaultDrawType = BLEND_OPAQUE;
        } else if (info->GetType() == nn::g3d::ResRenderInfo::Type_Int) {
            m_DefaultDrawType = info->GetInt()[0];
        } else if (info->GetType() == nn::g3d::ResRenderInfo::Type_String) {
            const char* blend = info->GetString(0);
            if (std::strcmp(blend, "opaque") == 0) {
                m_DefaultDrawType = BLEND_OPAQUE;
            } else if (std::strcmp(blend, "blend") == 0) {
                m_DefaultDrawType = BLEND_TRANSLUCENT;
            } else {
                if (std::strcmp(blend, "trans") == 0) {
                    m_DefaultDrawType = BLEND_TRANSLUCENT;
                    m_WritesDepth = false;
                } else if (std::strcmp(blend, "mul") == 0) {
                    m_DefaultDrawType = BLEND_MUL;
                    m_WritesDepth = false;
                } else if (std::strcmp(blend, "addmul") == 0) {
                    m_DefaultDrawType = BLEND_ADD_MUL;
                    m_WritesDepth = false;
                } else if (std::strcmp(blend, "g_trans") == 0) {
                    m_DefaultDrawType = BLEND_G_TRANS;
                    m_WritesDepth = false;
                } else {
                    m_DefaultDrawType = BLEND_OTHER;
                    m_WritesDepth = false;
                }
            }
        }
    }
    // "culling": the faces culled; an int counts down from back (0) to none (2).
    info = res->FindRenderInfo("culling");
    if (info != nullptr) {
        if (info->GetArrayLength() == 0) {
            m_CullMode = CULL_BACK;
        } else if (info->GetType() == nn::g3d::ResRenderInfo::Type_Int) {
            switch (info->GetInt()[0]) {
            case 0:
                m_CullMode = CULL_BACK;
                break;
            case 1:
                m_CullMode = CULL_FRONT;
                break;
            case 2:
                m_CullMode = CULL_NONE;
                break;
            }
        } else if (info->GetType() == nn::g3d::ResRenderInfo::Type_String) {
            char cull = info->GetString(0)[0];
            m_CullMode = cull == 'b' ? CULL_BACK : (cull == 'f' ? CULL_FRONT : CULL_NONE);
        }
    }
    if (res->FindRenderInfo("no_post_process") != nullptr) {
        m_PostProcessType = POST_PROCESS_TYPE_B;
    }
    info = res->FindRenderInfo("camera_type");
    if (info != nullptr) {
        m_CameraType = info->GetInt()[0] == 0 ? CAMERA_TYPE_DEFAULT : CAMERA_TYPE_OWN;
    }

    // The extra-material row. use_extra 1 reads the colour-correction type; 2 gives the material
    // a row of its own with the light transmission and the other ext_* values; 3 adds the back
    // side's transmission (a second row) and the auto-translucent slot.
    m_Extra.m_IsChara = false;
    m_Extra.m_HasBackSide = false;
    m_Extra.m_IgnoresSilhouette = false;
    m_Extra.m_ColcorNo = 0;
    m_Extra.m_TransHdr = 0.0f;
    m_Extra.m_TransAmb = 0.0f;
    m_Extra.m_TransFsPow = 1.0f;
    m_Extra.m_Alpha = 1.0f;
    m_Extra.m_Scale = 1.0f;
    m_Extra.m_TransHdrBack = 0.0f;
    m_Extra.m_TransAmbBack = 0.0f;
    m_Extra.m_TransFsPowBack = 1.0f;
    m_Extra.m_HasAutoTranslucentSlot = false;
    m_Extra.m_AutoTranslucentSlot = 0;
    m_Extra.m_HasColor = false;
    m_Extra.m_Color = {{1.0f, 1.0f, 1.0f, 0.0f}};
    m_Extra.m_ToGray = 0.0f;
    m_Extra.m_Emission = {{1.0f, 1.0f, 1.0f, 0.0f}};
    m_Extra.m_SpecularMaskByAlbedo = 0.0f;
    m_Extra.m_BloomMask = 0.0f;
    m_Extra.m_HasNoBloom = false;
    m_Extra.m_Specular = 1.0f;
    m_Extra.m_Direction = -1.0f;
    m_Extra.m_FishSilhouetteColorType = 0;
    m_Extra.m_UsesMask = false;
    m_Extra.m_ReceiveCloudShadowType = 0;
    m_Extra.m_Intensity = 1.0f;
    m_Extra.m_HalfLambert = 0.0f;
    m_Extra.m_Exposure = 0.0f;
    m_Extra.m_NoLighting = false;
    m_Extra.m_Softness = 0.0f;
    m_Extra.m_Slot = -1;
    m_Extra.m_HasEmission = false;
    m_Extra.m_Texture.clear();
    m_Extra.m_MaskTexture.clear();
    m_Extra.m_Name = m_ModelName + "-" + m_Res->GetName();
    res = m_Res;
    s32 extra = 0;
    info = res->FindRenderInfo("use_extra");
    if (info != nullptr) {
        extra = info->GetInt()[0];
        m_Extra.m_IsChara = extra > 1;
        m_Extra.m_HasBackSide = extra == 3;
    }
    info = res->FindRenderInfo("ext_useIgnoreSilh");
    if (info != nullptr) {
        m_Extra.m_IgnoresSilhouette = info->GetInt()[0] > 0;
    }
    if (extra != 0) {
        info = res->FindRenderInfo("ext_colcorNo");
        if (info != nullptr) {
            m_Extra.m_ColcorNo = info->GetInt()[0];
        }
        if (extra >= 2) {
            info = res->FindRenderInfo("ext_transHDR");
            if (info != nullptr) {
                m_Extra.m_TransHdr = info->GetFloat()[0];
            }
            info = res->FindRenderInfo("ext_transAmb");
            if (info != nullptr) {
                m_Extra.m_TransAmb = info->GetFloat()[0];
            }
            info = res->FindRenderInfo("ext_transFSPow");
            if (info != nullptr) {
                m_Extra.m_TransFsPow = info->GetFloat()[0];
                m_Extra.m_Alpha = info->GetFloat()[0];
            }
            info = res->FindRenderInfo("ext_bloomMask");
            if (info != nullptr) {
                m_Extra.m_BloomMask = info->GetFloat()[0];
            }
            info = res->FindRenderInfo("ext_fishSilhouetteColorType");
            if (info != nullptr) {
                m_Extra.m_FishSilhouetteColorType = info->GetInt()[0];
            }
            info = res->FindRenderInfo("ext_receiveCloudShadowType");
            if (info != nullptr) {
                m_Extra.m_ReceiveCloudShadowType = info->GetInt()[0];
            }
            info = res->FindRenderInfo("ext_specularMaskByAlbedo");
            if (info != nullptr) {
                m_Extra.m_SpecularMaskByAlbedo = info->GetFloat()[0];
            }
            info = res->FindRenderInfo("ext_halfLambert");
            if (info != nullptr) {
                m_Extra.m_HalfLambert = info->GetFloat()[0];
            }
            if (extra == 3) {
                info = res->FindRenderInfo("ext_transHDR_back");
                if (info != nullptr) {
                    m_Extra.m_TransHdrBack = info->GetFloat()[0];
                }
                info = res->FindRenderInfo("ext_transAmb_back");
                if (info != nullptr) {
                    m_Extra.m_TransAmbBack = info->GetFloat()[0];
                }
                info = res->FindRenderInfo("ext_transFSPow_back");
                if (info != nullptr) {
                    m_Extra.m_TransFsPowBack = info->GetFloat()[0];
                }
                // A value n >= 1 puts the row at the character slot n - 1.
                info = res->FindRenderInfo("ext_auto_translucent");
                if (info != nullptr) {
                    m_Extra.m_HasAutoTranslucentSlot = false;
                    m_Extra.m_AutoTranslucentSlot = 0;
                    if (info->GetInt()[0] >= 1) {
                        m_Extra.m_HasAutoTranslucentSlot = true;
                        m_Extra.m_AutoTranslucentSlot = info->GetInt()[0] - 1;
                    }
                }
            }
        }
    }
    // "apply_bloom" 0: the type's row without bloom (the bloom mask full).
    info = res->FindRenderInfo("apply_bloom");
    if (info != nullptr) {
        m_Extra.m_HasNoBloom = info->GetInt()[0] == 0;
    }
    if (m_Extra.m_HasNoBloom) {
        m_Extra.m_BloomMask = 1.0f;
    }
    // "SpecularIBL" names the IBL texture of a row of the material's own; "starstone" takes the
    // fixed row 16.
    const nn::g3d::ResUserData* data = res->FindUserData("SpecularIBL");
    if (data != nullptr) {
        m_Extra.m_Texture = data->GetString()[0]->chars;
        m_Extra.m_IsChara = true;
    }
    if (m_Res->FindUserData("starstone") != nullptr) {
        m_Extra.m_IsChara = false;
        m_Extra.m_Slot = 16;
    }
    m_SettingSlot = g_Manager->m_Renderer->m_ExtraMaterials->add(m_Extra);

    // The shader options: alpha_test, the post-process type pair and metal_mask (the row's
    // variation); the row is then registered again with the variation.
    const char* option = m_ShaderAssign->FindShaderOption("alpha_test");
    if (option != nullptr) {
        m_UsesAltProgram = *option == '1';
    }
    const char* typeA = m_ShaderAssign->FindShaderOption("type_a");
    const char* typeB = m_ShaderAssign->FindShaderOption("type_b");
    if (typeA != nullptr && typeB != nullptr) {
        if (*typeA == '1' && *typeB == '0') {
            m_PostProcessType = POST_PROCESS_TYPE_A;
        } else if (*typeA == '0' && *typeB == '1') {
            m_PostProcessType = POST_PROCESS_TYPE_B;
        } else {
            m_PostProcessType = POST_PROCESS_DEFAULT;
        }
    }
    m_Extra.m_IsVariation = false;
    option = m_ShaderAssign->FindShaderOption("metal_mask");
    if (option != nullptr) {
        m_Extra.m_IsVariation = *option == '1';
    }
    m_SettingSlot = g_Manager->m_Renderer->m_ExtraMaterials->add(m_Extra);

    // The render path, by the shader archive (and the shading model for chara and ext).
    const char* archive = m_ShaderAssign->GetShaderArchiveName();
    if (std::strcmp(archive, "base") == 0 || std::strcmp(archive, "base_ex") == 0) {
        m_RenderPath = RENDER_PATH_DEFERRED;
    } else if (std::strcmp(archive, "forward") == 0 || std::strcmp(archive, "pm2_forward") == 0) {
        m_RenderPath = RENDER_PATH_FORWARD;
    } else if (m_CameraType == CAMERA_TYPE_OWN) {
        m_RenderPath = RENDER_PATH_CAMERA;
    } else if (m_DefaultDrawType == BLEND_TRANSLUCENT || m_DefaultDrawType == BLEND_OTHER) {
        m_RenderPath = RENDER_PATH_FORWARD;
    } else if (std::strcmp(archive, "ui") == 0) {
        m_RenderPath = RENDER_PATH_FORWARD;
    } else if (std::strcmp(archive, "aurora_sheet") == 0) {
        m_RenderPath = RENDER_PATH_DEFERRED;
    } else if (std::strcmp(archive, "tracing_paper") == 0 || std::strcmp(archive, "vat") == 0) {
        m_RenderPath = RENDER_PATH_FORWARD;
    } else if (std::strcmp(archive, "chara") == 0) {
        if (std::strcmp(m_ShaderAssign->GetShadingModelName(), "kag") == 0) {
            m_RenderPath = RENDER_PATH_FORWARD;
        }
    } else if (std::strcmp(archive, "ext") == 0 &&
               std::strcmp(m_ShaderAssign->GetShadingModelName(), "ex_emission_trans") == 0) {
        m_RenderPath = RENDER_PATH_FORWARD;
    } else {
        m_RenderPath = RENDER_PATH_DEFERRED;
    }
}

/**
 * Writes the constants of the shapes that have changed to their buffers (a step of calcModelWorld;
 * gfx::grass::GrassModel calls it alone).
 */
void DefaultObj::writeShapeParams() {
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        s32 materialIndex = m_G3dModel.GetShape(i)->GetResource()->GetMaterialIndex();
        ShapeDraw* draw = m_ShapeDraws[i].get();
        s32 slot = m_Materials[materialIndex]->m_SettingSlot;
        if (draw->m_Params->m_MaterialSlot != slot) {
            draw->m_Params->m_MaterialSlot = slot;
            draw->m_ParamsWriteCount = 2;
        }
        m_ShapeDraws[i]->m_ParamBuffer.m_Current ^= 1;
        draw = m_ShapeDraws[i].get();
        if (draw->m_ParamsWriteCount >= 1) {
            UniformBuffer& uniform = draw->m_ParamBuffer;
            std::memcpy(uniform.m_Buffers[uniform.m_Current].m_Buffer.Map(), draw->m_Params.get(), uniform.m_Size);
            uniform.unmap();
            draw->m_ParamsWriteCount = draw->m_ParamsWriteCount > 0 ? draw->m_ParamsWriteCount - 1 : 0;
        }
    }
}

/** Whether the locator replaces its bone's world transform or translation. */
static inline bool OverridesBone(const lct::Locator& locator) {
    return locator.m_IsEnabled &&
           (locator.m_SetsWorldMatrix || locator.m_SetsTranslation || locator.m_AddsTranslation);
}

/**
 * Moves the bones that have locators, works out the model's world matrices and then moves the locators that
 * follow a bone.
 */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) void CalcLocatorsInline(DefaultObj* self) {
    lct::Manager* locators = self->m_Locators;
    if (!locators->m_Locators.empty()) {
        bool overrides = false;
        for (lct::Locator& locator : locators->m_Locators) {
            locator.applyToBone();
            if (OverridesBone(locator)) {
                overrides = true;
            }
        }
        if (overrides) {
            const_cast<nn::g3d::SkeletonObj*>(locators->m_Skeleton)->SetCalculateWorldCallback(&locators->m_Callback);
            nn::g3d::SkeletonObj* skeleton = const_cast<nn::g3d::SkeletonObj*>(locators->m_Skeleton);
            skeleton->SetCallbackBoneIndex(skeleton->GetBoneCount() == 0 ? 0xffff : 0);
        }
    }
    if (self->m_Srt->update()) {
        self->m_LocatorChanged = true;
    }
    self->m_G3dModel.CalculateWorld(self->m_Srt->m_WorldMatrix);
    locators = self->m_Locators;
    nn::g3d::SkeletonObj* skeleton = const_cast<nn::g3d::SkeletonObj*>(locators->m_Skeleton);
    if (skeleton->GetCalculateWorldCallback() == &locators->m_Callback) {
        skeleton->SetCalculateWorldCallback(nullptr);
    }
    for (lct::Locator& locator : locators->m_Locators) {
        locator.updateFromBone();
    }
}

/**
 * Moves the bones that have locators, works out the model's matrices and moves the locators that follow a
 * bone.
 */
void DefaultObj::calcLocators() {
    CalcLocatorsInline(this);
}

/** Draws all visible shapes at once, `count` instances of each. */
void DefaultObj::drawShapes(CommandBuffer& buffer, s32 count) {
    s32 shapeCount = m_G3dModel.GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ResShape* res = m_G3dModel.GetShape(i)->GetResource();
        u32 materialIndex = res->GetMaterialIndex();
        u32 boneIndex = res->GetBoneIndex();
        if (!m_G3dModel.IsMatVisible(materialIndex) || !m_G3dModel.IsBoneVisible(boneIndex)) {
            continue;
        }
        CollectType type = COLLECT_TYPE_DEFAULT;
        setupShape(buffer, type, i);
        bindMaterial(buffer, type, i);
        bindTextures(buffer, type, i);
        // The shape's vertex state and buffers, then its first mesh, `count` instances.
        nn::g3d::ShapeObj* shapeObj = m_G3dModel.GetShape(i);
        Shape* shape = m_Shapes[i];
        nn::gfx::CommandBuffer& commands = buffer.current();
        commands.SetVertexState(&shape->m_VertexState);
        s32 vertexCount = shape->m_VertexBufferCount;
        NVNcommandBuffer* nvn = commands.GetNvnCommandBuffer();
        for (s32 j = 0; j < vertexCount; j++) {
            nvnCommandBufferBindVertexBuffer(nvn, j, shape->m_VertexBufferAddresses[j], shape->m_VertexBufferSizes[j]);
        }
        const nn::g3d::ResMesh* mesh = shapeObj->GetResource()->GetMesh(0);
        mesh->Draw(&buffer.current(), 0, mesh->GetSubMeshCount(), count);
    }
}

/** Binds the constants of the shape's material. */
void DefaultObj::bindMaterial(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {
    nn::g3d::MaterialObj* material =
        m_G3dModel.GetMaterial(m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex());
    m_Renderer->bindMaterialBlock(buffer, *material, m_CalcBufferIndex);
}

/** Whether a stencil shadow is cast and one of them is on a visible bone. */
bool DefaultObj::hasVisibleStencilShadow() const {
    if (!m_CastStencilShadow) {
        return false;
    }
    for (const StencilShadow& shadow : m_StencilShadows) {
        if (m_G3dModel.IsBoneVisible(shadow.m_BoneIndex)) {
            return true;
        }
    }
    return false;
}

/** Whether the model has a PeraShadowComponent that casts. */
bool DefaultObj::castsPeraShadow() const {
    PeraShadowComponent* component = FindComponent<PeraShadowComponent>(this);
    return component != nullptr && component->m_CastShadow;
}

/** Places the model with a whole matrix instead of its translation, rotation and scale. */
void DefaultObj::setMatrix(const nn::util::MatrixRowMajor4x3fType& mtx) {
    SrtOrderMtx43* matrix = m_Matrix;
    matrix->m_Mtx = mtx;
    *matrix->m_OwnerDirty = true;
    // The translation is set without marking the transform dirty a second time.
    bool dirty = m_Srt->m_IsDirty;
    m_Srt->m_IsDirty = false;
    nn::util::Vector3fType translate;
    nn::util::MatrixGetAxisW(&translate, mtx);
    m_Translate->set(translate);
    if (!m_LocatorChanged && m_Srt->m_IsDirty) {
        m_LocatorChanged = true;
    }
    m_Srt->m_IsDirty |= dirty;
}

/** Places the model as setMatrix does, for wld::base::Model::calc. */
// FAKE: a second copy without noinline (see the header).
void DefaultObj::setMatrixLate(const nn::util::MatrixRowMajor4x3fType& mtx) {
    SrtOrderMtx43* matrix = m_Matrix;
    matrix->m_Mtx = mtx;
    *matrix->m_OwnerDirty = true;
    // The translation is set without marking the transform dirty a second time.
    bool dirty = m_Srt->m_IsDirty;
    m_Srt->m_IsDirty = false;
    nn::util::Vector3fType translate;
    nn::util::MatrixGetAxisW(&translate, mtx);
    m_Translate->set(translate);
    if (!m_LocatorChanged && m_Srt->m_IsDirty) {
        m_LocatorChanged = true;
    }
    m_Srt->m_IsDirty |= dirty;
}

/**
 * Has the model cast a paper shadow (PeraShadowComponent, made if needed): with `castsAlways` as
 * CASTER_MAIN, else as CASTER_NPC, which casts only in the limit break mode.
 */
void DefaultObj::enablePeraShadow(bool castsAlways) {
    PeraShadowComponent* component = getComponent<PeraShadowComponent>();
    component->m_CastShadow = true;
    component->m_Kind = !castsAlways;
}

/** Calls the fade's m_OnFadeOutStart, if it has one. */
static void NotifyFadeOutStart(ModelFadeComponent* fade) {
    if (fade->m_OnFadeOutStart) {
        fade->m_OnFadeOutStart(fade->m_Model);
    }
}

/** Starts fade `type` (FADE_IN or FADE_OUT) on the model's ModelFadeComponent. */
void DefaultObj::startFade(s32 type) {
    if (m_FadeType == FADE_LOCKED) {
        return;
    }
    ModelFadeComponent* fade = FindComponent<ModelFadeComponent>(this);
    if (fade == nullptr) {
        return;
    }
    s32 prev = m_FadeType;
    m_PrevFadeType = prev;
    m_FadeType = type;
    if (type == FADE_IN) {
        fade->m_Length = 0.12f;
        if (prev == FADE_NONE) {
            fade->m_Time = 0.0f;
        }
    } else if (type == FADE_OUT) {
        fade->m_Length = 0.12f;
        if (prev == FADE_NONE) {
            // Fading out from shown: the shadow goes off at the start.
            NotifyFadeOutStart(fade);
            fade->m_Time = fade->m_Length;
            fade->m_Model->m_DisplayType = DISPLAY_TYPE_NEAR_HIDE;
        }
    }
}

/** Sets texture file `slot` (0 or 1) and binds its textures to the materials' samplers of the same name. */
void DefaultObj::setTextureFile(s32 slot, nn::gfx::ResTextureFile* file) {
    m_TextureFiles[slot] = file;
    if (file == nullptr) {
        return;
    }
    // Binds each texture of the file to the samplers of the materials that use one of its name.
    s32 materialCount = m_G3dModel.GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        s32 textureCount = material->GetResource()->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            const char* name = material->GetResource()->GetTextureName(j);
            s32 index = m_TextureFiles[slot]->GetTextureDic()->FindIndex(name);
            if (index != -1) {
                nn::gfx::ResTexture* texture = m_TextureFiles[slot]->GetResTexture(index);
                nn::g3d::TextureRef ref;
                ref.descriptorSlot = texture->GetUserDescriptorSlot();
                ref.pTextureView = texture->GetTextureView();
                material->SetTexture(j, ref);
            }
        }
    }
}

/**
 * The sphere around a shape as its centre and, in the fourth value, its radius. It comes from the fixed
 * bounds, the animation's collect box or the shape itself.
 */
float32x4_t DefaultObj::getShapeBoundingSphere(s32 shapeIndex) const {
    // BUG: the test is always true (`||` instead of `&&`), so a wrong index is not caught.
    if (shapeIndex >= 0 || shapeIndex < m_G3dModel.GetShapeCount()) {
        auto makeSphere = [&](float32x4_t boxMin, float32x4_t boxMax) -> float32x4_t {
            // The sphere around the box, moved by the model's translation.
            float32x4_t size = boxMax - boxMin;
            float32x4_t translate = m_Translate->m_Vec;
            float32x4_t result = translate + (boxMin + size * 0.5f);
            f32 radius = std::max(std::max(size[0], size[1]), size[2]) * 0.5f;
            return nn::util::neon::VectorSet(result[0], result[1], result[2], radius);
        };
        if (m_BoundingType == BOUNDING_TYPE_FIXED) {
            return makeSphere(m_FixedBounds.min._v, m_FixedBounds.max._v);
        } else if (m_BoundingType == BOUNDING_TYPE_ANIM) {
            // The box of the shape in the collect boxes of the animation playing.
            const ModelAnim* anim = m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && anim->m_CollectBoxIndex >= 0 &&
                static_cast<u32>(anim->m_CollectBoxIndex) < m_AnimSet->m_Table->m_CollectBoxes.size()) {
                const std::vector<AnimCollectBox>& boxes =
                    m_AnimSet->m_Table->m_CollectBoxes[anim->m_CollectBoxIndex].m_Boxes;
                if (boxes.size() > static_cast<size_t>(shapeIndex) && boxes[shapeIndex].m_IsValid) {
                    const AnimCollectBox& collect = boxes[shapeIndex];
                    math::Vec3 minV;
                    math::Vec3 maxV;
                    minV.Set(collect.m_Min[0], collect.m_Min[1], collect.m_Min[2]);
                    maxV.Set(collect.m_Max[0], collect.m_Max[1], collect.m_Max[2]);
                    return makeSphere(minV._v, maxV._v);
                }
            }
        }
        const nn::g3d::Sphere* sphere = m_G3dModel.GetShape(shapeIndex)->GetBounding();
        if (sphere != nullptr) {
            float32x4_t c = sphere->center._v;
            return nn::util::neon::VectorSet(c[0], c[1], c[2], sphere->radius);
        }
    }
    return float32x4_t{0.0f, 0.0f, 0.0f, 1.0f};
}

/** Gives shape `shapeIndex` image-based lighting textures of its own, each left as it is when null. */
void DefaultObj::setChangeIbl(s32 shapeIndex, const char* specular, const char* diffuse, const char* metalSpecular) {
    getComponent<ChangeIblComponent>()->addShape(shapeIndex, specular, diffuse, metalSpecular);
}

/**
 * The model shader that shape `shapeIndex` is drawn with when it is collected for `collect` and drawn with
 * `type`: MODEL_SHADER_BASE gives the model's default shader, MODEL_SHADER_AUTO one chosen by the pass and by
 * how the model is shown, any other is taken as it is.
 */
ModelShaderType DefaultObj::resolveShaderType(ModelShaderType type, CollectType collect, s32 shapeIndex) {
    // FAKE: the branch weight only decides the order of the code.
    if (__builtin_expect_with_probability(type == MODEL_SHADER_BASE, 1, 0.25)) {
        return m_DefaultShaderType;
    }
    // FAKE: FAKE_BARRIER has no effect; it keeps this test apart from the next ones.
    FAKE_BARRIER();
    if (__builtin_expect_with_probability(type != MODEL_SHADER_AUTO, 1, 0.55)) {
        if (type == MODEL_SHADER_MODEL_FADE) {
            return m_UsesAltShadowShader ? MODEL_SHADER_MODEL_FADE_GI : MODEL_SHADER_MODEL_FADE;
        }
        return type;
    }
    // MODEL_SHADER_AUTO: chosen from what the shape was collected for and how the model is shown.
    static const ModelShaderType LOW_COLLECT_TYPES[5] = {
        MODEL_SHADER_SHADOW,
        MODEL_SHADER_SHADOW,
        MODEL_SHADER_SHADOW,
        MODEL_SHADER_SHADOW,
        MODEL_SHADER_STATIC_SHADOW,
    };
    ModelShaderType result;
    u64 c5;
    if (__builtin_usubl_overflow(static_cast<u64>(collect), 5UL, &c5)) {
        result = LOW_COLLECT_TYPES[collect];
    } else if (c5 < 2) {
        result = MODEL_SHADER_SHADOW_DRAW_PASS;
    } else {
        ModelShaderType base = m_DefaultShaderType;
        switch (collect) {
        case COLLECT_TYPE_POINT_SHADOW:
            result = MODEL_SHADER_OMNI_SHADOW;
            break;
        case COLLECT_TYPE_SPOT_SHADOW:
            result = MODEL_SHADER_SPOT_SHADOW;
            break;
        case COLLECT_TYPE_OFFSCREEN_SHADOW:
            result = MODEL_SHADER_OFFSCREEN_SHADOW;
            break;
        case COLLECT_TYPE_PERA_SHADOW:
            result = MODEL_SHADER_PERA_SHADOW;
            break;
        case COLLECT_TYPE_PHOTO:
            if (m_DisplayType == DISPLAY_TYPE_PHOTO) {
                result = MODEL_SHADER_PHOTO;
                break;
            }
            // fallthrough
        default:
            switch (m_DisplayType) {
            case DISPLAY_TYPE_LAYER: {
                ModelShaderType layer = static_cast<ModelShaderType>(reinterpret_cast<uintptr_t>(m_ChangeLayerBase));
                if (layer != MODEL_SHADER_AUTO) {
                    return layer;
                }
                if (m_RenderPass == RENDER_PASS_AFTER_2D) {
                    result = MODEL_SHADER_CHANGE_LAYER_2D;
                } else if (m_RenderPass == RENDER_PASS_CAPTURE_UI || m_RenderPass == RENDER_PASS_LDR) {
                    result = MODEL_SHADER_BASE;
                } else {
                    result = MODEL_SHADER_CHANGE_LAYER;
                }
                break;
            }
            case DISPLAY_TYPE_MENU_STONE:
                result = MODEL_SHADER_CHANGE_LAYER_2D;
                break;
            case DISPLAY_TYPE_PLANE_CLIP:
            case 9:  // Unknown: nothing found sets this display type
                result = MODEL_SHADER_PLANE_CLIP;
                break;
            case DISPLAY_TYPE_LOD_FADE: {
                LodChangeComponent* lod = FindComponent<LodChangeComponent>(this);
                result = base;
                if (lod != nullptr && lod->isChanging(shapeIndex)) {
                    result = MODEL_SHADER_LOD_DITHER;
                }
                break;
            }
            default:
                result = base;
                break;
            }
            break;
        }
    }
    if (m_Scene != nullptr) {
        s32 drawStep = m_Scene->m_DrawStep;
        if (drawStep == SUB_RENDER_PASS_DEPTH) {
            result = MODEL_SHADER_SHADOW;
        } else if (drawStep == SUB_RENDER_PASS_COLOR && m_Shapes[shapeIndex]->m_UsesSceneShader &&
                   m_DisplayType != DISPLAY_TYPE_LOD_FADE) {
            result = MODEL_SHADER_DEPTH_EQUAL;
        }
    }
    switch (collect) {
    case COLLECT_TYPE_DEFAULT:
        if (m_Shapes[shapeIndex]->m_RenderCategory == RENDER_CATEGORY_PAPER_WATER_SURFACE) {
            result = MODEL_SHADER_SHADOW;
        }
        break;
    case COLLECT_TYPE_GFX_FILTER_MASK:
    case COLLECT_TYPE_SILHOUETTE:
    case COLLECT_TYPE_EVENT_SILHOUETTE:
        result = MODEL_SHADER_SHADOW;
        break;
    default:
        break;
    }
    if (m_DisplayType == DISPLAY_TYPE_PLANE_CLIP && result == MODEL_SHADER_SHADOW) {
        result = MODEL_SHADER_SHADOW_PLANE_CLIP;
    }
    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    s32 drawType = m_Materials[materialIndex]->m_DrawType;
    if (drawType == element::BLEND_TYPE_MUL && result == MODEL_SHADER_BASE) {
        result = MODEL_SHADER_MUL;
    }
    return result;
}

/**
 * Draws shape `shapeIndex` as an element collected for `type` with model shader `shaderType`: its setup,
 * material, textures and components, then drawShape (the function collect's draw lambdas call).
 */
void DefaultObj::drawElement(CommandBuffer& buffer, ModelShaderType shaderType, CollectType type, s32 shapeIndex) {
    ModelShaderType resolved = resolveShaderType(shaderType, type, shapeIndex);
    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    {
        std::shared_ptr<Shader> shader = m_Materials[materialIndex]->m_Shaders[resolved];
        if (shader == nullptr) {
            return;
        }
        auto* program = shader->m_Program;
        program->Load(&buffer.current());
        bindMaterial(buffer, type, shapeIndex);
        bindTextures(buffer, type, shapeIndex);
    }
    setupShape(buffer, type, shapeIndex);
    for (auto& component : m_Components) {
        component.second->beginShape(buffer, resolved, static_cast<ModelShaderType>(type), shapeIndex);
    }
    drawShape(buffer, shaderType, type, shapeIndex, true);
    for (auto& component : m_Components) {
        component.second->endShape(buffer, resolved, static_cast<ModelShaderType>(type), shapeIndex);
    }
}

/**
 * Binds the vertex data and the matrices of shape `shapeIndex`; what the renderer's cache already holds is
 * left out. `type` is what the shape was collected for.
 */
void DefaultObj::setupShape(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {
    // The skeleton's matrix palette (vertex constant buffer 5) and the shape's own block
    // (buffer 7, 0x100 bytes), each skipped when the renderer's per-thread cache already has it.
    const nn::g3d::SkeletonObj* skeleton = m_G3dModel.GetSkeleton();
    // FAKE: the branch weight only decides the order of the code.
    if (__builtin_expect_with_probability(skeleton->IsBlockBufferValid(), 0, 0.6)) {
        nn::gfx::GpuAddress address;
        address.ToData()->value = nvnBufferGetAddress(skeleton->GetMtxBlock(m_CalcBufferIndex)->GetNvnBuffer());
        size_t size = skeleton->GetMtxBlockSize();
        if (!m_Renderer->isCachedConstantBuffer(Renderer::DRAW_CACHE_SKELETON, address)) {
            nvnCommandBufferBindUniformBuffer(buffer.currentNvn(), 0, 5, address.ToData()->value, size);
        }
    }
    const nn::g3d::ShapeObj* shape = m_G3dModel.GetShape(shapeIndex);
    if (shape->IsBlockBufferValid()) {
        nn::gfx::GpuAddress address;
        address.ToData()->value = nvnBufferGetAddress(shape->GetShapeBlock(m_CalcBufferIndex)->GetNvnBuffer());
        // The hint may be in the original.
        if (__builtin_expect(!m_Renderer->isCachedConstantBuffer(Renderer::DRAW_CACHE_SHAPE, address), 0)) {
            nvnCommandBufferBindUniformBuffer(buffer.currentNvn(), 0, 7, address.ToData()->value, 0x100);
        }
    }
}

/** Binds the textures and samplers of the shape's material for the shader that the pass uses. */
void DefaultObj::bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {
    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    nn::g3d::MaterialObj* materialObj = m_G3dModel.GetMaterial(materialIndex);
    // The material is read from its element at each use.
    const std::unique_ptr<ModelMaterial>& material = m_Materials.begin()[materialIndex];
    ModelShaderType shaderType = resolveShaderType(MODEL_SHADER_AUTO, type, shapeIndex);
    Shader* shader = material->m_Shaders[shaderType].get();
    const nn::g3d::ResShadingModel* shadingModel = shader->m_ShadingModel;
    nn::g3d::ResShaderProgram* program = shader->m_Program;
    const nn::g3d::ResShadingModel* defaultModel = material->m_Shaders[0]->m_ShadingModel;
    s32 samplerCount = shadingModel->GetSamplerCount();
    for (s32 i = 0; i < samplerCount; i++) {
        const char* name = shadingModel->GetSamplerDic() != nullptr ? shadingModel->GetSamplerName(i) : nullptr;
        // The sampler of the default shader with the same name, and the material's slot for it.
        s32 samplerIndex = i;
        s32 slot = -1;
        if (shaderType != MODEL_SHADER_BASE) {
            s32 count = defaultModel->GetSamplerCount();
            if (count > 0) {
                s32 j = 0;
                do {
                    if (std::strcmp(name, defaultModel->GetSamplerName(j)) == 0) {
                        samplerIndex = j;
                        // FAKE: the assumption (an index is below 0x10000) adds no code; it keeps the index
                        // 32 bits wide.
                        __builtin_assume(static_cast<u32>(j) < 0x10000u);
                        slot = material->m_SamplerSlots[j];
                        break;
                    }
                } while (++j < count);
            }
        } else {
            slot = material->m_SamplerSlots[i];
        }
        if (slot < 0) {
            continue;
        }
        nn::gfx::DescriptorSlot textureSlot = materialObj->GetTexture(slot).descriptorSlot;
        nn::gfx::DescriptorSlot samplerSlot = materialObj->GetResource()->GetSamplerSlot(slot);
        const auto& extraMap = m_ExtraSamplers[materialIndex];
        auto found = extraMap.find(samplerIndex);
        if (found != extraMap.end()) {
            const ExtraSampler* entry = found->second.get();
            samplerSlot.ToData()->value = static_cast<u64>(entry->m_Slots[entry->m_LevelSlots[entry->m_DefaultIndex]]);
        }
        if (samplerSlot.IsValid()) {
            // FAKE: the texture's slot is passed as a copy, which keeps the value read above from being read
            // again.
            util::SetTextureAndSampler(&buffer.current(), nn::gfx::DescriptorSlot(textureSlot), samplerSlot, program,
                                       i);
        }
    }
}

/** Sets how see-through the model is as a whole (gfx::ModelTranslucentComponent). */
void DefaultObj::setTranslucentOpacity(f32 opacity) {
    getComponent<ModelTranslucentComponent>()->m_Ctrl->m_Opacity = opacity;
}

/** Steps the model's animations and works out its skeleton. A hidden model can leave part of that out. */
void DefaultObj::calcAnim() {
    // A hidden model with an update optimisation mode does not move its skeleton.
    bool deferred = (m_Manager->m_UpdateFlags & UPDATE_DEFERS_HIDDEN) != 0 && isHidden() &&
                    m_UpdateOptimizeMode != UPDATE_OPTIMIZE_NONE;
    bool worldOnly = deferred && m_UpdateOptimizeMode == UPDATE_OPTIMIZE_WORLD_ONLY;
    ModelAnimSet* set = m_AnimSet.get();
    for (size_t i = 0; i < set->m_Anims.size(); i++) {
        if (ModelAnim* anim = set->m_Anims[i].get()) {
            anim->calc();
        }
    }
    set->m_SkeletalBlend->calculate();
    if (!deferred) {
        set = m_AnimSet.get();
        for (const std::unique_ptr<gfx::anim::Anim>& animSlot : set->m_Anims) {
            ModelAnim* anim = animSlot.get();
            if (anim != nullptr) {
                anim->applyModelAnims();
            }
        }
        set->m_SkeletalBlend->applyTo();
    }
    m_AnimSet->calc();
    if (m_LightAnim != nullptr) {
        // The light animation writes the lights it animates.
        m_LightAnim->calc();
        for (ModelLight& light : m_Lights) {
            LightBase& handle = light.m_PointLight.isValid() ? static_cast<LightBase&>(light.m_PointLight)
                                                             : static_cast<LightBase&>(light.m_SpotLight);
            if (handle.m_Light->m_Animated) {
                m_LightAnim->applyTo(handle.m_Light, light.m_NameHash);
            }
        }
        if (m_UpdatesLightAnim) {
            updateLightAnim();
        }
    } else {
        // Each light fades by its step (per the animation clock) and stops at 0 or 1.
        for (ModelLight& light : m_Lights) {
            LightBase* handle;
            if (light.m_PointLight.isValid()) {
                if (!light.m_PointLight.m_Light->m_ModelControlled) {
                    continue;
                }
                handle = &light.m_PointLight;
            } else {
                if (!light.m_SpotLight.m_Light->m_ModelControlled) {
                    continue;
                }
                handle = &light.m_SpotLight;
            }
            handle->m_Light->m_AnimIntensity = light.m_Fade;
            const AnimClock* clock = reinterpret_cast<const AnimClock*>(m_AnimSet->m_Timer);
            light.m_Fade += light.m_FadeStep * clock->m_Step;
            f32 fade = light.m_Fade;
            if (fade <= 0.0f || fade >= 1.0f) {
                light.m_Fade = std::min(std::max(fade, 0.0f), 1.0f);
                light.m_FadeStep = 0.0f;
            }
        }
    }
    if (!deferred) {
        if (!worldOnly) {
            CalcLocatorsInline(this);
        } else {
            m_G3dModel.CalculateWorld(m_Srt->m_WorldMatrix);
        }
    }
}

/** Whether the model's tessellation component draws the shape in this pass. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline bool TessellatesShape(const DefaultObj* model, CollectType type,
                                                                   s32 shapeIndex) {
    auto it = model->m_Components.find(static_cast<u16>(TessellationComponent::KIND));
    if (it == model->m_Components.end() || it->second == nullptr) {
        return false;
    }
    const TessellationComponent* tess = static_cast<const TessellationComponent*>(it->second);
    if (!tess->m_Enabled || !(type == COLLECT_TYPE_DEFAULT || type == COLLECT_TYPE_GFX_FILTER_MASK) ||
        (tess->m_Model->isPeraChara() && !static_cast<PeraChara*>(tess->m_Model)->m_YFlipBits[4])) {
        return false;
    }
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(tess->m_Model->getG3dModel());
    s32 materialIndex = g3d->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    return tess->m_Shaders[materialIndex]->m_Program != nullptr;
}

/** One submesh of a mesh: where its indices start, in bytes, and how many there are. */
struct SubMeshData {
    u32 offset;
    u32 count;
};
/** The start of nn::g3d::ResMesh: what a run of submeshes is drawn from. */
struct MeshData {
    const SubMeshData* subMeshes;
    u64 pad_8;
    const nn::gfx::Buffer* indexBuffer;
    u64 pad_18[2];
    nn::gfx::IndexFormat indexFormat;
    u32 indexCount;
    s32 baseVertex;
};

/**
 * The number of indices from the first submesh of a run (at byte `firstOffset`) to the end of submesh `last`.
 */
static inline s32 PatchIndexCount(const MeshData* data, s64 firstOffset, s32 last) {
    s64 size = static_cast<s64>(data->subMeshes[last].offset) - firstOffset;
    return static_cast<s32>((size >> static_cast<s32>(data->indexFormat)) + data->subMeshes[last].count);
}

/** The level of detail a shape is drawn with: the model's `level`, clamped to the shape's levels. */
static inline s32 LodFor(const DefaultObj* model, s32 DefaultObj::* level, s32 shapeIndex) {
    if (model->m_RenderPass == DefaultObj::RENDER_PASS_AFTER_2D) {
        return 0;
    }
    s32 count = model->m_ShapeLodCounts[shapeIndex];
    s32 last = count - 1;
    s32 lod = model->*level;
    return count > lod ? lod : last;
}

/**
 * Binds the shape's constants and draws its mesh at the level of detail; with `useLod` only the submeshes in
 * view are drawn when the manager asks for that. The silhouette's visibility source has its samples counted.
 */
void DefaultObj::drawShape(CommandBuffer& buffer, ModelShaderType shaderType, CollectType type, s32 shapeIndex,
                           bool useLod) {
    bool doSubMesh = !(g_Manager->m_UpdateFlags & UPDATE_DRAWS_AS_TASKS) && useLod;
    const nn::g3d::ShapeObj* shapeObj = m_G3dModel.GetShape(shapeIndex);
    if (!m_IsWorldCalculated) {
        return;
    }
    // The shape's constants: buffer 3 of the pixel and vertex stages.
    {
        ShapeDraw* draw = m_ShapeDraws[shapeIndex].get();
        nn::gfx::GpuAddress address;
        draw->m_ParamBuffer.m_Buffers[draw->m_ParamBuffer.m_Current].m_Buffer.GetGpuAddress(&address);
        buffer.current().SetConstantBuffer(3, nn::gfx::ShaderStage_Pixel, address, draw->m_ParamBuffer.m_Size);
        buffer.current().SetConstantBuffer(3, nn::gfx::ShaderStage_Vertex, address, draw->m_ParamBuffer.m_Size);
    }
    Shape* shape = m_Shapes[shapeIndex];
    if (!shape->m_Drawers.empty()) {
        for (ShapeObj& drawer : shape->m_Drawers) {
            drawer.draw(buffer);
        }
        return;
    }
    nn::gfx::CommandBuffer& commands = buffer.current();
    commands.SetVertexState(&shape->m_VertexState);
    s32 vertexCount = shape->m_VertexBufferCount;
    NVNcommandBuffer* nvn = commands.GetNvnCommandBuffer();
    for (s32 i = 0; i < vertexCount; i++) {
        nvnCommandBufferBindVertexBuffer(nvn, i, shape->m_VertexBufferAddresses[i], shape->m_VertexBufferSizes[i]);
    }
    // The level of detail: the model's, clamped to the shape's levels; for a change of level, the level it
    // fades from.
    s32 lod;
    if (type == COLLECT_TYPE_LOD_CHANGE) {
        lod = LodFor(this, &DefaultObj::m_PreviousLodLevel, shapeIndex);
    } else {
        lod = LodFor(this, &DefaultObj::m_LodLevel, shapeIndex);
    }
    const nn::g3d::ResMesh* mesh = shapeObj->GetResource()->GetMesh(lod);
    if (type == COLLECT_TYPE_SILHOUETTE && m_SilhouetteVisibilitySource && m_ShapeDraws[shapeIndex]->m_CountsSamples) {
        nvnCommandBufferBeginQuery(buffer.currentNvn(), 1);
    }
    // With the manager's submesh culling on, only the submesh runs the view sees are drawn.
    if (doSubMesh && (m_Manager->m_UpdateFlags & UPDATE_CULLS_SUBMESHES) != 0 &&
        shapeObj->GetResource()->GetMesh(0)->GetSubMeshCount() > 1) {
        nn::g3d::SubMeshRange range;
        while (shapeObj->MakeSubMeshRange(&range, m_Renderer->m_Views[type], 0)) {
            if (TessellatesShape(this, type, shapeIndex)) {
                const MeshData* data = reinterpret_cast<const MeshData*>(mesh);
                s64 firstOffset = data->subMeshes[range.m_Start].offset;
                s32 indexCount = PatchIndexCount(data, firstOffset, range.m_Start + range.m_Count - 1);
                nn::gfx::GpuAddress indexAddress;
                data->indexBuffer->GetGpuAddress(&indexAddress);
                indexAddress.ToData()->value += firstOffset;
                s32 current = buffer.m_Current;
                nn::gfx::IndexFormat indexFormat = data->indexFormat;
                s32 baseVertex = data->baseVertex;
                buffer.m_Buffers[current].DrawIndexed(nn::gfx::PrimitiveTopology_PatchList, indexFormat,
                                                      indexAddress, indexCount, baseVertex, 1, 0);
            } else {
                mesh->Draw(&buffer.current(), range.m_Start, range.m_Count, 1);
            }
        }
    } else if (TessellatesShape(this, type, shapeIndex)) {
        const MeshData* data = reinterpret_cast<const MeshData*>(mesh);
        s64 firstOffset = data->subMeshes[0].offset;
        s32 indexCount = PatchIndexCount(data, firstOffset, mesh->GetSubMeshCount() - 1);
        nn::gfx::GpuAddress indexAddress;
        data->indexBuffer->GetGpuAddress(&indexAddress);
        indexAddress.ToData()->value += firstOffset;
        s32 current = buffer.m_Current;
        nn::gfx::IndexFormat indexFormat = data->indexFormat;
        s32 baseVertex = data->baseVertex;
        buffer.m_Buffers[current].DrawIndexed(nn::gfx::PrimitiveTopology_PatchList, indexFormat, indexAddress,
                                              indexCount, baseVertex, 1, 0);
    } else {
        mesh->Draw(&buffer.current(), 0, mesh->GetSubMeshCount(), 1);
    }
    if (type == COLLECT_TYPE_SILHOUETTE && m_SilhouetteVisibilitySource && m_ShapeDraws[shapeIndex]->m_CountsSamples) {
        nn::gfx::GpuAddress queryAddr;
        ShapeDraw* samples = m_ShapeDraws[shapeIndex].get();
        if (m_Renderer->m_SilhouetteDrawPass != 0) {
            samples->m_HiddenSamples.m_Buffers[samples->m_HiddenSamples.m_Current].m_Buffer.GetGpuAddress(&queryAddr);
        } else {
            samples->m_VisibleSamples.m_Buffers[samples->m_VisibleSamples.m_Current].m_Buffer.GetGpuAddress(&queryAddr);
        }
        nvnCommandBufferEndQuery(buffer.currentNvn(), 1, *reinterpret_cast<const NVNbufferAddress*>(&queryAddr));
    }
}

/** The texture called `name` in the last of the texture files that has one, or an empty reference. */
nn::g3d::TextureRef DefaultObj::findTexture(const char* name) {
    nn::g3d::TextureRef ref;
    ref.pTextureView = nullptr;
    for (nn::gfx::ResTextureFile* file : m_TextureFiles) {
        if (file == nullptr) {
            continue;
        }
        s32 index = file->GetTextureDic()->FindIndex(name);
        if (index != -1) {
            nn::gfx::ResTexture* texture = file->GetResTexture(index);
            nn::g3d::TextureRef found;
            found.descriptorSlot = texture->GetUserDescriptorSlot();
            found.pTextureView = texture->GetTextureView();
            ref = found;
        }
    }
    return ref;
}

/** Replaces the texture called `base` with the one called `sub`. */
void DefaultObj::replaceTexture(const char* base, const char* sub) {
    // The model file's embedded texture archive, "<model file>.bntx".
    char archiveName[0x40];
    sprintf(archiveName, "%s.bntx", m_G3dFile->GetName());
    // The SDK's ResFile::FindExternalFile written out.
    const nn::g3d::ResDic* externalDic = m_G3dFile->GetExternalFileDic();
    if (externalDic == nullptr) {
        return;
    }
    s32 externalIndex = externalDic->FindIndex(archiveName);
    if (externalIndex == -1) {
        return;
    }
    nn::g3d::ResExternalFile* external = m_G3dFile->GetExternalFile(externalIndex);
    if (external == nullptr) {
        return;
    }
    nn::gfx::ResTextureFile* archive = nn::gfx::ResTextureFile::ResCast(external->pData);
    size_t baseLength = strlen(base);
    s32 textureIndex = -1;
    if (sub != nullptr && sub[0] != '\0') {
        // The replacement is the archive's "<base>_<sub>".
        char name[0x40];
        sprintf(name, "%s_%s", base, sub);
        textureIndex = archive->FindTextureIndex(name);
        if (textureIndex == -1) {
            return;
        }
    } else {
        // The replacement is the archive's texture of the same name as the first texture of each
        // material that starts with `base` (the last material's wins).
        s32 materialCount = m_G3dModel.GetMaterialCount();
        for (s32 i = 0; i < materialCount; i++) {
            const nn::g3d::ResMaterial* res = m_G3dModel.GetMaterial(i)->GetResource();
            s32 texCount = res->GetTextureCount();
            for (s32 j = 0; j < texCount; j++) {
                const char* textureName = res->GetTextureName(j);
                if (strncmp(textureName, base, baseLength) == 0) {
                    textureIndex = archive->FindTextureIndex(textureName);
                    if (textureIndex == -1) {
                        return;
                    }
                    break;
                }
            }
        }
    }
    nn::gfx::ResTexture* texture = archive->GetResTexture(textureIndex);
    nn::g3d::TextureRef ref;
    ref.descriptorSlot = texture->GetUserDescriptorSlot();
    ref.pTextureView = texture->GetTextureView();
    s32 materialCount = m_G3dModel.GetMaterialCount();
    // Every sampler whose texture starts with `base` takes it.
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        s32 texCount = material->GetResource()->GetTextureCount();
        for (s32 j = 0; j < texCount; j++) {
            if (strncmp(material->GetResource()->GetTextureName(j), base, baseLength) == 0) {
                material->SetTexture(j, ref);
            }
        }
    }
}

/**
 * Gives each light of the model the settings its namesake has in the light animation that plays (a step of
 * calcAnim).
 */
void DefaultObj::updateLightAnim() {
    // The scene animation playing on the first channel gives each light of the model the values
    // of its light animation's "LightParams".
    const LightAnim& playing = m_LightAnim->m_Anims[0];
    if (!playing.m_IsPlaying) {
        return;
    }
    std::string target(playing.m_Name);
    nn::g3d::ResFile* file = nn::g3d::ResFile::ResCast(m_LightAnim->m_File->getData());
    const nn::g3d::ResSceneAnim* scene = file->FindSceneAnim(target.c_str());
    if (scene == nullptr) {
        return;
    }
    for (ModelLight light : m_Lights) {
        // Not tested for null: the scene animation always has a light of that name.
        const nn::g3d::ResLightAnim* anim = nn::g3d::ResSceneAnim::FindLightAnim(scene, light.m_Name.c_str());
        const nn::g3d::ResUserData* paramData = anim->FindUserData("LightParams");
        if (paramData == nullptr) {
            continue;
        }
        s32 count = paramData->GetCount();
        // FAKE: the branch weight only decides the order of the code.
        if (__builtin_expect_with_probability(strcmp(anim->GetLightType(), "point") == 0, 1, 0.33) &&
            light.m_PointLight.isValid()) {
            const f32* params = paramData->GetFloat();
            f32 intensity = params[0];
            f32 inner = params[1];
            f32 outer = params[2];
            auto point = light.m_PointLight;
            LightInfo* info = point.m_Light;
            info->m_OuterRadius = outer;
            info->m_InnerRadius = inner;
            info->m_Intensity = intensity;
            if (count >= 7) {
                info->m_ScalesWithProbes = static_cast<s32>(paramData->GetFloat()[6]) > 0;
            }
        } else if (strcmp(anim->GetLightType(), "spot") == 0 && !light.m_PointLight.isValid()) {
            // The point light is tested here too, the other way round.
            const f32* params = paramData->GetFloat();
            f32 intensity = params[0];
            f32 inner = params[1];
            f32 outerAngle = params[2];
            f32 innerRadius = params[3];
            f32 outer = params[4];
            auto spot = light.m_SpotLight;
            LightInfo* info = spot.m_Light;
            info->m_OuterConeAngle = outerAngle;
            info->m_InnerConeAngle = inner;
            info->m_OuterRadius = outer;
            info->m_InnerRadius = innerRadius;
            info->m_Intensity = intensity;
            if (count >= 8) {
                info->m_ScalesWithProbes = static_cast<s32>(paramData->GetFloat()[7]) > 0;
            }
        }
    }
}

/**
 * Makes the lights of the model's light file and gives them, and the lights of the bones, the file's
 * settings; then starts the file's light animations.
 */
void DefaultObj::createLights(const LightSetting& setting) {
    // The setting handed over is the light file.
    const fs::LightResFile& file = reinterpret_cast<const fs::LightResFile&>(setting);
    // The file's lights: a header (its count at +4) and 0x60-byte records of a name, the kind
    // (a Kind), a position and the direction of a spot light.
    struct LightRecord {
        enum Kind { KIND_POINT = 1,
                    KIND_SPOT = 2 };
        char m_Name[0x20];  // 0x00
        s32 m_Kind;         // 0x20
        f32 m_Position[3];  // 0x24
        f32 m_Azimuth;      // 0x30
        f32 m_Altitude;     // 0x34
        u8 pad_38[0x60 - 0x38];
    };
    static_assert(sizeof(LightRecord) == 0x60, "LightRecord size");
    const u32* header = static_cast<const u32*>(file.m_ExternalFile);
    const LightRecord* records = static_cast<const LightRecord*>(file.m_ExternalData);
    if (header != nullptr && records != nullptr) {
        for (u32 i = 0; i < header[1]; i++) {
            const LightRecord& record = records[i];
            u32 hash = crc32(0, record.m_Name, strlen(record.m_Name));
            // A light of that name already exists (from a bone).
            bool exists = false;
            for (const ModelLight& light : m_Lights) {
                if (light.m_NameHash == hash) {
                    exists = true;
                    break;
                }
            }
            if (exists) {
                continue;
            }
            // "<model>.<light>".
            std::string name(m_Name);
            name.append(std::string(".") + record.m_Name);
            if (record.m_Kind == LightRecord::KIND_POINT) {
                PointLight light = CreatePointLight(m_Scene);
                light.setName(name.c_str());
                light.m_Light->m_ScaleWithoutProbes = false;
                light.m_Light->reserved_d0 = false;
                ModelLight entry;
                entry.m_PointLight = light;
                entry.m_Locator = nullptr;
                entry.m_Name = record.m_Name;
                entry.m_NameHash = hash;
                entry.m_PointLight.setPosition(
                    {nn::util::neon::VectorSet(record.m_Position[0], record.m_Position[1], record.m_Position[2], 0.0f)});
                m_Lights.emplace_back(entry);
            } else if (record.m_Kind == LightRecord::KIND_SPOT) {
                SpotLight light = CreateSpotLight(m_Scene);
                light.setName(name.c_str());
                light.m_Light->m_ScaleWithoutProbes = false;
                light.m_Light->reserved_d0 = false;
                ModelLight entry;
                entry.m_SpotLight = light;
                entry.m_Locator = nullptr;
                entry.m_Name = record.m_Name;
                entry.m_NameHash = hash;
                entry.m_SpotLight.setPosition(
                    {nn::util::neon::VectorSet(record.m_Position[0], record.m_Position[1], record.m_Position[2], 0.0f)});
                entry.m_SpotLight.setDirection(record.m_Azimuth, record.m_Altitude);
                m_Lights.emplace_back(entry);
            }
        }
    }

    // Each light of the model takes the file's settings of the light of its name.
    for (ModelLight& modelLight : m_Lights) {
        const fs::LightResFile::Light* fileLight = nullptr;
        for (const fs::LightResFile::Light& candidate : file.m_Lights) {
            if (candidate.m_NameHash == modelLight.m_NameHash) {
                fileLight = &candidate;
                break;
            }
        }
        if (fileLight == nullptr) {
            continue;
        }
        const LightInfo& from = fileLight->m_Info;
        LightInfo* to;
        if (modelLight.m_PointLight.isValid()) {
            PointLight point = modelLight.m_PointLight;
            to = point.m_Light;
            to->reserved_d0 = true;
            to->m_Color = from.m_Color;
            to->m_OuterRadius = from.m_OuterRadius;
            to->m_InnerRadius = from.m_InnerRadius;
            to->m_AnimIntensity = from.m_AnimIntensity;
            to->m_Intensity = from.m_Intensity;
            to->m_ShaderParams[0] = from.m_ShaderParams[0];
            to->m_ShaderParams[1] = from.m_ShaderParams[1];
            to->m_CastShadow = from.m_CastShadow;
            to->m_DefaultCastShadow = from.m_CastShadow;
            to->m_UsesMatrix = from.m_UsesMatrix;
            to->m_ShaderParamTenths = from.m_ShaderParamTenths;
            to->m_ScalesWithProbes = from.m_ScalesWithProbes;
            to->m_DiffuseOff = from.m_DiffuseOff;
            to->m_ApplyBackSurface = from.m_ApplyBackSurface;
            to->m_ShaderFlag = from.m_ShaderFlag;
            to->m_UsesAltFalloff = from.m_UsesAltFalloff;
        } else {
            SpotLight spot = modelLight.m_SpotLight;
            to = spot.m_Light;
            to->reserved_d0 = true;
            to->m_Color = from.m_Color;
            to->m_OuterConeAngle = from.m_OuterConeAngle;
            to->m_InnerConeAngle = from.m_InnerConeAngle;
            to->m_OuterRadius = from.m_OuterRadius;
            to->m_InnerRadius = from.m_InnerRadius;
            to->m_AnimIntensity = from.m_AnimIntensity;
            to->m_Intensity = from.m_Intensity;
            to->m_ShaderParams[0] = from.m_ShaderParams[0];
            to->m_ShaderParams[1] = from.m_ShaderParams[1];
            to->m_CastShadow = from.m_CastShadow;
            to->m_DefaultCastShadow = from.m_CastShadow;
            to->m_UsesMatrix = from.m_UsesMatrix;
            to->m_ShaderParamTenths = from.m_ShaderParamTenths;
            to->m_ScalesWithProbes = from.m_ScalesWithProbes;
            to->m_DiffuseOff = from.m_DiffuseOff;
            to->m_ApplyBackSurface = from.m_ApplyBackSurface;
            to->m_ShaderFlag = from.m_ShaderFlag;
            to->m_UsesAltFalloff = from.m_UsesAltFalloff;
        }
    }

    // The file's light animations start on the model's clock.
    fs::LightResFile* animFile = const_cast<fs::LightResFile*>(&file);
    LightAnimSet* anims = new LightAnimSet(animFile);
    m_LightAnim.reset(anims);
    m_LightAnim->m_Clock = reinterpret_cast<const AnimClock*>(m_AnimSet->m_Timer);
    m_LightAnim->playDefault();
}

/**
 * Moves the model's lights with their bones, works out the model's bounding sphere and chooses its level of
 * detail (a step of calc).
 */
void DefaultObj::calcAttachments() {
    bool deferred = (m_Manager->m_UpdateFlags & UPDATE_DEFERS_HIDDEN) != 0 && isHidden() &&
                    m_UpdateOptimizeMode != UPDATE_OPTIMIZE_NONE;

    // The lights on the model's bones follow them: their place, their radius scale, and whether
    // they show (a hidden model, bone or locator hides them).
    for (ModelLight& light : m_Lights) {
        lct::Locator* locator = light.m_Locator;
        if (locator == nullptr) {
            continue;
        }
        bool visible = false;
        if (!isHidden()) {
            const nn::g3d::ModelObj* model =
                static_cast<const nn::g3d::ModelObj*>(locator->m_Manager->m_Model->getG3dModel());
            visible = model->IsBoneVisible(locator->m_BoneIndex) & (locator->m_IsShownByScale != 0);
        }
        LightBase* target;
        if (light.m_PointLight.isValid()) {
            if (!light.m_PointLight.m_Light->m_ModelControlled) {
                continue;
            }
            nn::util::MatrixRowMajor4x3fType mtx =
                light.m_Locator->m_Skeleton->GetWorldMtxArray()[light.m_Locator->m_BoneIndex];
            if (light.m_PointLight.isValid()) {
                light.m_PointLight.m_Light->m_Position._v = mtx._m.val[3];
                f32 scale = 1.0f;
                if (light.m_PointLight.m_Light->m_RadiusScale) {
                    f32 length0 = nn::util::neon::VectorLength(mtx._m.val[0]);
                    f32 length1 = nn::util::neon::VectorLength(mtx._m.val[1]);
                    f32 length2 = nn::util::neon::VectorLength(mtx._m.val[2]);
                    scale = length1 > length0 ? length1 : length0;
                    scale = scale < length2 ? length2 : scale;
                }
                light.m_PointLight.m_Light->m_RadiusScaleFactor = scale;
                if (light.m_PointLight.m_Light->m_UsesMatrix != 0) {
                    light.m_PointLight.m_Light->m_Matrix = mtx;
                }
            }
            target = &light.m_PointLight;
        } else {
            if (!light.m_SpotLight.m_Light->m_ModelControlled) {
                continue;
            }
            nn::util::MatrixRowMajor4x3fType mtx =
                light.m_Locator->m_Skeleton->GetWorldMtxArray()[light.m_Locator->m_BoneIndex];
            light.m_SpotLight.setMatrix(mtx);
            target = &light.m_SpotLight;
        }
        // The point or the spot light shows as its bone does.
        if (target->isValid()) {
            target->m_Light->m_Visible = visible;
        }
    }

    // The model's bounding sphere.
    if (!deferred) {
        m_BoundsKept = false;
        s32 type = m_BoundingType;
        bool keep = false;
        if (type == BOUNDING_TYPE_FIXED) {
            keep = true;
        } else if (type != BOUNDING_TYPE_DYNAMIC) {
            // Anything moving the skeleton, or the transform, makes it worth calculating.
            if (type != 0) {
                for (const std::unique_ptr<gfx::anim::Anim>& animSlot : m_AnimSet->m_Anims) {
                    ModelAnim* anim = animSlot.get();
                    if (anim == nullptr || !anim->m_SkeletalAnim.HasResource()) {
                        continue;
                    }
                    if (anim->m_BoundFrames != 2 || anim->m_SkeletalAnim.m_Context.m_FrameCacheCount != 0) {
                        m_LocatorChanged = true;
                        break;
                    }
                }
            }
            if (m_Srt->m_IsDirty) {
                m_LocatorChanged = true;
            }
            if ((m_Manager->m_UpdateFlags & UPDATE_KEEPS_UNCHANGED_BOUNDS) != 0 && !m_LocatorChanged) {
                keep = true;
            }
        }
        if (keep) {
            m_LocatorChanged = false;
            m_BoundsKept = true;
        } else {
            s32 shapeCount = m_G3dModel.GetShapeCount();
            m_LocatorChanged = false;
            if (shapeCount != 0) {
                nn::g3d::SkeletonObj* skeleton = m_G3dModel.GetSkeleton();
                nn::g3d::Sphere* modelBounds = m_G3dModel.GetBounding();
                // Shape `index` has a box in the first animation's collect boxes.
                auto hasAnimBox = [this](s32 index) {
                    return m_BoundingType == BOUNDING_TYPE_ANIM && m_AnimSet->hasCollectBox(index);
                };
                // The model's sphere is the shapes' spheres put together, except the shapes
                // that have a box from the animation.
                if (!hasAnimBox(0)) {
                    nn::g3d::ShapeObj* first = m_G3dModel.GetShape(0);
                    first->CalculateBounding(skeleton, 0);
                    *modelBounds = *first->GetBounding();
                }
                s32 mergeCount = m_G3dModel.GetShapeCount();
                for (s32 i = 1; i < mergeCount; i++) {
                    if (hasAnimBox(i)) {
                        continue;
                    }
                    nn::g3d::ShapeObj* shape = m_G3dModel.GetShape(i);
                    shape->CalculateBounding(skeleton, 0);
                    modelBounds->Merge(*modelBounds, *shape->GetBounding());
                }
                s32 count = m_G3dModel.GetShapeCount();
                for (s32 i = 0; i < count; i++) {
                    m_G3dModel.GetShape(i)->CalculateSubMeshBounding(m_G3dModel.GetSkeleton(), 0);
                }
            }
        }
    }

    // The sphere around the model in the world, while it is shown.
    if (!isHidden()) {
        if (m_BoundingType == BOUNDING_TYPE_FIXED) {
            float32x4_t fixedMin = m_FixedBounds.min._v;
            float32x4_t fixedMax = m_FixedBounds.max._v;
            float32x4_t min = vaddq_f32(fixedMin, m_Translate->m_Vec);
            float32x4_t max = vaddq_f32(fixedMax, m_Translate->m_Vec);
            m_HasWorldSphere = true;
            m_WorldBounds.min._v = min;
            m_WorldBounds.max._v = max;
            float32x4_t size = vsubq_f32(max, min);
            f32 largest = size[0] < size[1] ? size[1] : size[0];
            largest = largest < size[2] ? size[2] : largest;
            f32 radius = largest * 0.5f;
            float32x4_t center = vaddq_f32(min, vmulq_n_f32(size, 0.5f));
            m_WorldSphere.radius = radius;
            m_WorldSphere.center._v = center;
            m_WorldCenter._v = center;
        } else if (m_BoundingType == BOUNDING_TYPE_ANIM) {
            m_HasWorldSphere = false;
        } else if (const nn::g3d::Sphere* bounds = m_G3dModel.GetBounding()) {
            m_HasWorldSphere = true;
            m_WorldSphere = *bounds;
        }
    }

    // The level of detail: the scene's distances (the outermost scene's), the model's limit, or
    // the level a script asked for. A change starts the fade between the levels.
    s32 lod = 0;
    if (m_Scene != nullptr) {
        const SrtOrderVec3* translate = m_Translate;
        s32 level = 0;
        // Every scene up to the outermost one has to measure by distance.
        SceneObj* root = m_Scene;
        while ((root->m_Manager->m_UpdateFlags & UPDATE_LOD_BY_DISTANCE) != 0) {
            if (root->m_ModelScene != nullptr) {
                root = root->m_ModelScene;
                continue;
            }
            const std::vector<f32>& starts = root->m_LodStarts;
            // The first level whose start is farther than the model, or the last level.
            if (starts.size() != 0) {
                for (size_t i = 0; i < starts.size(); i++) {
                    float32x4_t delta = vsubq_f32(root->m_Camera->m_View->m_Eye._v, translate->m_Vec);
                    f32 distance = nn::util::neon::VectorLengthSquared(delta);
                    if (distance < starts[i] * starts[i]) {
                        level = static_cast<s32>(i);
                        goto found;
                    }
                }
            }
            level = static_cast<s32>(starts.size());
        found:
            break;
        }
        lod = m_MaxLodCount > level ? level : m_MaxLodCount - 1;
    }
    s32 previousLod = m_LodLevel;
    if (m_LodRequest >= 0) {
        lod = m_LodRequest;
    }
    m_LodLevel = lod;
    if (m_DisplayType == DISPLAY_TYPE_DEFAULT && previousLod != lod) {
        m_PreviousLodLevel = previousLod;
        if (LodChangeComponent* component = FindComponent<LodChangeComponent>(this)) {
            // The shapes start over, and the model fades between the levels.
            s32 shapeCount = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())->GetShapeCount();
            for (s32 i = 0; i < shapeCount; i++) {
                component->m_Model->m_Shapes[i]->m_UsesSceneShader = false;
            }
            component->m_Time = 0.0f;
            component->m_Enable = true;
            component->m_Model->m_DisplayType = DISPLAY_TYPE_LOD_FADE;
        }
    }

    for (std::pair<const u16, ModelComponent*>& component : m_Components) {
        component.second->calc();
    }
}

/**
 * The stencil shadows of kind `kind` on visible bones: a unit box at the model, placed by the bone (by its
 * bind scale and world position only when the model keeps its shadows upright).
 */
static inline void AddStencilShadows(const DefaultObj* model, CalcViewArg* arg, s32 kind) {
    if (!model->m_CastStencilShadow) {
        return;
    }
    for (const StencilShadow& shadow : model->m_StencilShadows) {
        if (!shadow.m_Kinds[kind] || !model->m_G3dModel.IsBoneVisible(shadow.m_BoneIndex)) {
            continue;
        }
        nn::g3d::Aabb box;
        nn::util::Vector3fType half = nn::util::MakeVector3fType(0.5f, 0.5f, 0.5f);
        box.min._v = vsubq_f32(model->m_Translate->m_Vec, half._v);
        box.max._v = vaddq_f32(model->m_Translate->m_Vec, half._v);
        s32 bone = shadow.m_BoneIndex;
        const nn::g3d::SkeletonObj* skeleton = model->m_G3dModel.GetSkeleton();
        const nn::util::MatrixRowMajor4x3fType& world = skeleton->GetWorldMtxArray()[bone];
        nn::util::MatrixRowMajor4x3fType mtx;
        if (!model->m_StencilShadowUpright) {
            mtx = world;
        } else {
            const nn::util::Float3& boneScale = skeleton->GetBoneArray()[bone].GetScale();
            math::Mtx43 upright;
            upright.SetScale(math::Vec3(boneScale.x, boneScale.y, boneScale.z));
            upright._m.val[3] = world._m.val[3];
            mtx = upright;
        }
        f32 length = shadow.m_InvertsLength ? -shadow.m_Length : shadow.m_Length;
        arg->addShapeBox(box, mtx, length, shadow.m_Darkness, shadow.m_Blur, shadow.m_Radius);
    }
}

/**
 * Adds what this model contributes to a question asked of all models, by the kind in `view`: the boxes of its
 * shapes that cast shadows, or its simple stencil shadows.
 */
void DefaultObj::calcView(const void* view) {
    CalcViewArg* arg = static_cast<CalcViewArg*>(const_cast<void*>(view));
    switch (arg->m_Type) {
    case CalcViewArg::TYPE_CASTER_BOUNDS:
    case CalcViewArg::TYPE_CASTER_BOUNDS_7:
    case CalcViewArg::TYPE_CASTER_BOUNDS_8:
    case CalcViewArg::TYPE_CASTER_BOUNDS_9: {
        // The boxes of the shapes of the shadow draw passes of a model that casts shadows
        // (none while its paper shadow casts instead).
        if (!m_CastShadow) {
            return;
        }
        if (g_Manager->m_Renderer->m_HasPeraShadow && castsPeraShadow()) {
            return;
        }
        s32 shapeCount = m_G3dModel.GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            if (m_Shapes[i]->m_CastsLateDepthShadow) {
                continue;
            }
            if (arg->m_SkipsScenery && isScenery()) {
                continue;
            }
            const nn::g3d::ShapeObj* shapeObj = m_G3dModel.GetShape(i);
            const nn::g3d::ResShape* res = shapeObj->GetResource();
            if (!m_G3dModel.IsMatVisible(res->GetMaterialIndex()) || !m_G3dModel.IsBoneVisible(res->GetBoneIndex())) {
                continue;
            }
            const Shape* shape = m_Shapes[i];
            if (!shape->m_Visible) {
                continue;
            }
            u32 drawPass = shape->m_DrawPass;
            if (drawPass != Shape::DRAW_PASS_SCENE_AND_SUN_SPOT && drawPass != Shape::DRAW_PASS_SUN_POINT_SHADOW &&
                drawPass != Shape::DRAW_PASS_SCENE_AND_SHADOWS && drawPass != Shape::DRAW_PASS_SHADOWS) {
                continue;
            }
            nn::g3d::Aabb box;
            if (m_HasViewBounds) {
                // One box for the whole model, at its position.
                box.min = m_ViewBounds.min;
                box.max = m_ViewBounds.max;
                box.min._v = vaddq_f32(box.min._v, m_Translate->m_Vec);
                box.max._v = vaddq_f32(m_Translate->m_Vec, box.max._v);
                arg->addBox(box);
                return;
            }
            if (m_BoundingType == BOUNDING_TYPE_FIXED) {
                box.min = m_FixedBounds.min;
                box.max = m_FixedBounds.max;
                box.min._v = vaddq_f32(box.min._v, m_Translate->m_Vec);
                box.max._v = vaddq_f32(m_Translate->m_Vec, box.max._v);
                arg->addBox(box);
                // FAKE: the assumption is true (addBox has just set the flag) and adds no code; it keeps the
                // two cases apart.
                __builtin_assume(arg->m_HasBounds);
                return;
            }
            if (m_BoundingType == BOUNDING_TYPE_ANIM && m_AnimSet->hasCollectBox(i)) {
                // The box of the animation's bounding table, at the model's position.
                // FAKE: the box is passed as its two corners, so that the function writes into it directly.
                m_AnimSet->getCollectBox(reinterpret_cast<math::Vec3*>(&box), i);
                box.min._v = vaddq_f32(box.min._v, m_Translate->m_Vec);
                box.max._v = vaddq_f32(m_Translate->m_Vec, box.max._v);
            } else {
                box = GetShapeAabb(m_G3dModel.GetShape(0), i);
            }
            arg->addBox(box);
        }
        return;
    }
    case CalcViewArg::TYPE_STENCIL_ELLIPSE:
        AddStencilShadows(this, arg, StencilShadow::KIND_ELLIPSE);
        return;
    case CalcViewArg::TYPE_STENCIL_BOX:
        AddStencilShadows(this, arg, StencilShadow::KIND_BOX);
        return;
    case CalcViewArg::TYPE_STENCIL_CIRCLE:
        AddStencilShadows(this, arg, StencilShadow::KIND_CIRCLE);
        return;
    case CalcViewArg::TYPE_STENCIL_RICH_BOX:
        AddStencilShadows(this, arg, StencilShadow::KIND_RICH_BOX);
        return;
    case CalcViewArg::TYPE_SHADOW_DRAW_PASS_10:
    case CalcViewArg::TYPE_SHADOW_DRAW_PASS_11: {
        // The shadow bones of the shapes of draw passes 10 and 11, with 0 for pass 10 and 1 for
        // pass 11.
        if (!m_CastShadow) {
            return;
        }
        s32 shapeCount = m_G3dModel.GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            const nn::g3d::ResShape* res = m_G3dModel.GetShape(i)->GetResource();
            if (!m_G3dModel.IsMatVisible(res->GetMaterialIndex()) || !m_G3dModel.IsBoneVisible(res->GetBoneIndex())) {
                continue;
            }
            const Shape* shape = m_Shapes[i];
            if (!shape->m_Visible || (shape->m_DrawPass != Shape::DRAW_PASS_SHADOW_10 &&
                                      shape->m_DrawPass != Shape::DRAW_PASS_SHADOW_11)) {
                continue;
            }
            s32 bone = shape->m_ShadowBoneIndex;
            if (bone < 0) {
                continue;
            }
            arg->addBoxMtx(m_G3dModel.GetSkeleton()->GetWorldMtxArray()[bone]);
            arg->addBoxLength(m_Shapes[i]->m_DrawPass == Shape::DRAW_PASS_SHADOW_10 ? 0.0f : 1.0f);
        }
        return;
    }
    case CalcViewArg::TYPE_PERA_SHADOW: {
        // The paper shadow's shapes: the box of each shape of the shadow draw passes (the sphere's
        // box shrunk to the sphere's inner cube for a skinned one) and its shadow bone.
        if (!castsPeraShadow()) {
            return;
        }
        s32 shapeCount = m_G3dModel.GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            const nn::g3d::ShapeObj* shapeObj = m_G3dModel.GetShape(i);
            const nn::g3d::ResShape* res = shapeObj->GetResource();
            if (!m_G3dModel.IsMatVisible(res->GetMaterialIndex()) || !m_G3dModel.IsBoneVisible(res->GetBoneIndex())) {
                continue;
            }
            const Shape* shape = m_Shapes[i];
            if (!shape->m_Visible) {
                continue;
            }
            u32 drawPass = shape->m_DrawPass;
            if (drawPass != Shape::DRAW_PASS_SCENE_AND_SUN_SPOT && drawPass != Shape::DRAW_PASS_SUN_POINT_SHADOW &&
                drawPass != Shape::DRAW_PASS_SCENE_AND_SHADOWS && drawPass != Shape::DRAW_PASS_SHADOWS) {
                continue;
            }
            nn::g3d::Aabb box;
            if (shapeObj->IsRigidBody()) {
                const nn::g3d::Aabb* boxes = m_G3dModel.GetShape(i)->GetSubMeshBoundingArray();
                box.min = boxes[0].min;
                box.max = boxes[0].max;
                for (s32 j = 1; j < shapeObj->GetResource()->GetSubMeshCount(); j++) {
                    box.Merge(box, boxes[j]);
                }
            } else {
                const nn::g3d::Sphere* sphere = m_G3dModel.GetShape(i)->GetBounding();
                f32 half = sphere->radius * (1.0 / 1.4142135f);
                box.min._v[0] = sphere->center._v[0] - half;
                box.min._v[1] = sphere->center._v[1] - half;
                box.min._v[2] = sphere->center._v[2] - half;
                box.max._v[0] = sphere->center._v[0] + half;
                box.max._v[1] = sphere->center._v[1] + half;
                box.max._v[2] = sphere->center._v[2] + half;
            }
            s32 bone = m_Shapes[i]->m_ShadowBoneIndex;
            if (bone >= 0) {
                arg->addBox(box);
                arg->addBoxMtx(m_G3dModel.GetSkeleton()->GetWorldMtxArray()[bone]);
            }
        }
        return;
    }
    default:
        return;
    }
}

/**
 * Adds the box of a shape placed by `mtx`, with the length and the darkness, blur and radius of
 * its shadow.
 */
void CalcViewArg::addShapeBox(const nn::g3d::Aabb& box, const nn::util::MatrixRowMajor4x3fType& mtx, f32 length,
                              f32 darkness, f32 blur, f32 radius) {
    m_Boxes.emplace_back(box);
    m_BoxMtxs.emplace_back(mtx);
    m_BoxLengths.emplace_back(length);
    m_BoxDarkness.emplace_back(darkness);
    m_BoxBlurs.emplace_back(blur);
    m_BoxRadii.emplace_back(radius);
}

/** Deletes the set; its destructor hands the pools back to their manager. */
inline void MemoryPoolSetDeleter::operator()(MemoryPoolSet* pools) const {
    delete pools;
}

/** Gives the model's lights back to the scene and frees its buffers, materials and components. */
DefaultObj::~DefaultObj() {
    // The scene lights of the model's lights go back to the light group: the point light while it
    // lives, else the spot light.
    for (ModelLight& light : m_Lights) {
        bool alive = static_cast<bool>(light.m_PointLight.m_Data.lock());
        SceneObj* owner = m_Scene;
        const LightBase* scene = &light.m_SpotLight;
        if (alive) {
            scene = &light.m_PointLight;
        }
        if (LightGroup* group = owner->m_LightGroup) {
            group->destroyLight(*scene);
        }
    }
    for (std::unique_ptr<ShapeDraw>& entry : m_ShapeDraws) {
        ShapeDraw* draw = entry.get();
        if (draw->m_CountsSamples) {
            draw->m_VisibleSamples.finalize();
            draw->m_HiddenSamples.finalize();
            draw->m_CountsSamples = false;
        }
        entry->m_ParamBuffer.finalize();
    }
    m_ShapeDraws.clear();
    m_Locators.reset();
    m_AnimSet.reset();
    m_Shapes.clear();
    m_ShapeBlockAddresses.clear();
    // The g3d model's GPU buffers and its work memory.
    if (void* buffer = m_G3dModel.GetBufferPtr()) {
        m_G3dModel.CleanupBlockBuffer(&g_Manager->m_Device);
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(buffer);
    }
    m_Materials.clear();
    for (std::pair<const u16, ModelComponent*>& component : m_Components) {
        delete component.second;
    }
    m_Components.clear();
    // The pool set is the model's own unless the scene's was used.
    if (m_SharedPools == nullptr) {
        m_BufferMemory.reset();
    } else {
        m_BufferMemory.release();
    }
}

/** The label the debug menu gives an "ExtraSampler" sampler, by the sampler's name. */
static std::string_view ExtraSamplerLabel(std::string_view name) {
    if (name == "_a0") {
        return "アルベドマップ";
    }
    if (name == "_d0") {
        return "ディティールマップ";
    }
    if (name == "_n0") {
        return "法線マップ";
    }
    if (name == "_m0") {
        return "マルチマップ";
    }
    if (name == "_l0") {
        return "マルチマップ2";
    }
    if (name == "_p0") {
        return "パターンマップ";
    }
    return "???";
}

/** Writes `value` into the shader parameter "resolution" of `material`, when it has one. */
static void SetResolutionParam(nn::g3d::MaterialObj* material, const nn::util::Vector4fType& value) {
    s32 index = material->FindShaderParamIndex("resolution");
    if (index >= 0) {
        *static_cast<nn::util::Vector4fType*>(material->EditShaderParam(index)) = value;
    }
}

/**
 * Writes the "PeraSize" values `values` (width, height, depth) into the shader parameter "resolution" of
 * `material` as (width, height, depth / width, 0), when it has one.
 */
static void SetPeraSizeParam(nn::g3d::MaterialObj* material, const f32* values) {
    s32 index = material->FindShaderParamIndex("resolution");
    if (index >= 0) {
        f32 depth = values[2];
        if (values[0] > 0.001f) {
            depth /= values[0];
        }
        *static_cast<nn::util::Vector4fType*>(material->EditShaderParam(index)) =
            nn::util::Vector4fType{nn::util::neon::VectorSet(values[0], values[1], depth, 0.0f)};
    }
}

/**
 * Writes (0, 0, `ratio`, 0) into shader parameter `index` of `material`: the thickness of a paper model
 * (PeraChara::calc).
 */
void SetResolutionRatio(nn::g3d::MaterialObj* material, s32 index, f32 ratio) {
    f32* resolution = static_cast<f32*>(material->EditShaderParam(index));
    *reinterpret_cast<float32x4_t*>(resolution) = float32x4_t{0.0f, 0.0f, ratio, 0.0f};
}

/**
 * The GPU memory the draw data of one shape takes: its two sample-count buffers and its constants, each
 * double-buffered.
 */
static size_t ShapeDrawMemorySize() {
    nn::gfx::BufferInfo info = {};
    info.SetGpuAccessFlags(nn::gfx::GpuAccess_QueryBuffer | nn::gfx::GpuAccess_Write);
    size_t queryAlignment = nn::gfx::Buffer::GetBufferAlignment(&g_Manager->m_Device, info);
    info.SetGpuAccessFlags(nn::gfx::GpuAccess_ConstantBuffer);
    size_t constantAlignment = nn::gfx::Buffer::GetBufferAlignment(&g_Manager->m_Device, info);
    return queryAlignment * 4 + constantAlignment * 2 + 0xe0;
}

/**
 * Whether the pool `pools` would take `size` bytes aligned to `alignment` from has room for them: its one
 * pool, or the third (a set with fewer pools grows by itself).
 */
static bool HasRoom(const MemoryPoolSet* pools, size_t size, size_t alignment) {
    const GpuMemory* memory;
    if (pools->m_Mode == MemoryPoolSet::MODE_ONE_POOL) {
        memory = pools->m_Pools[0];
    } else {
        if (pools->m_Pools.size() < 3) {
            return true;
        }
        memory = pools->m_Pools[2];
    }
    return ((memory->m_Offset + alignment - 1) & -alignment) + size <= memory->m_Size;
}

/** The GPU memory the components' constants of one shape take. */
static size_t ComponentMemorySize() {
    nn::gfx::BufferInfo info = {};
    info.SetGpuAccessFlags(nn::gfx::GpuAccess_ConstantBuffer);
    return nn::gfx::Buffer::GetBufferAlignment(&g_Manager->m_Device, info) * 2 + 0x200;
}

/** Model `index` of `file`. */
static inline nn::g3d::ResModel* GetModel(const nn::g3d::ResFile* file, s32 index) {
    return static_cast<nn::g3d::ResModel*>(file->GetModelArray()) + index;
}

/** Makes the g3d model object and the memory pools of its buffers. */
void DefaultObj::_initializeModel() {
    // The g3d model object: double-buffered skeleton and shapes, every level of detail the
    // shapes have, and bounding volumes; its work memory comes from the graphics heap.
    nn::gfx::Device* device = &g_Manager->m_Device;
    {
        nn::g3d::ModelObj::InitializeArgument init(resModel());
        for (s32 i = 0; i < resModel()->GetShapeCount(); i++) {
            init.SetLodCount(std::max(init.GetLodCount(), resModel()->GetShape(i)->GetMeshCount()));
        }
        init.SetMaterialBufferingCount(1);
        init.SetShapeBufferingCount(2);
        init.SetSkeletonBufferingCount(2);
        init.SetViewCount(2);
        init.SetBoundingEnabled(true);
        init.CalculateMemorySize();
        size_t workSize = init.GetWorkMemorySize();
        void* work = mem::g_Manager->Alloc(workSize, 0x10, Manager::HEAP);
        m_G3dModel.Initialize(init, work, workSize);

        // The GPU memory the model needs: the g3d blocks, per resource shape the two sample-count
        // buffers and the constants (each double-buffered), per g3d shape the components' constants,
        // and the skeleton's blocks.
        size_t blockSize = m_G3dModel.CalculateBlockBufferSize(device);
        size_t blockAlignment = m_G3dModel.GetBlockBufferAlignment(device);
        size_t shapeDrawSize = ShapeDrawMemorySize() * resModel()->GetShapeCount();
        size_t componentSize = ComponentMemorySize() * m_G3dModel.GetShapeCount();
        size_t skeletonSize = m_G3dModel.GetSkeleton()->CalculateBlockBufferSize(&g_Manager->m_Device);
        size_t memorySize = blockSize + (blockAlignment < 0x1000 ? 0 : blockAlignment - 0x1000) + shapeDrawSize +
                            componentSize + skeletonSize + 0x400;
        // The scene's pools serve when the pool they would take it from has room; otherwise the
        // model makes a pool of its own, named after it.
        if (m_SharedPools != nullptr && !HasRoom(m_SharedPools, memorySize, blockAlignment)) {
            m_SharedPools = nullptr;
        }
        if (m_SharedPools == nullptr) {
            GpuMemory::InitArg poolArg;
            poolArg.m_Name = m_Name;
            poolArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
            poolArg.m_Size = memorySize;
            Manager* manager = m_Manager;
            m_BufferMemory.reset(new MemoryPoolSet(manager));
            m_BufferMemory->addPool(poolArg);
        } else {
            m_BufferMemory.reset(m_SharedPools);
        }
        {
            MemoryPoolSet::Allocation block = m_BufferMemory->allocate(blockSize, blockAlignment);
            m_G3dModel.SetupBlockBuffer(device, block.m_Pool, block.m_Offset, blockSize);
        }
    }
}

/** Makes a gfx::Shape for every shape of the resource and counts the model's triangles. */
void DefaultObj::_createShapes() {
    const nn::g3d::ResModel* res = resModel();
    s32 shapeCount = res->GetShapeCount();
    m_Shapes.reserve(shapeCount);
    m_TriangleCount = 0;
    m_ShapeLodCounts.resize(shapeCount, 0);
    s32 maxLodCount = 0;
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ShapeObj* shapeObj = m_G3dModel.GetShape(i);
        const nn::g3d::ResShape* resShape = res->GetShape(i);
        s32 materialIndex = shapeObj->GetResource()->GetMaterialIndex();
        const nn::g3d::ResShaderAssign* shaderAssign = res->GetMaterial(materialIndex)->GetShaderAssign();
        auto& material = static_cast<std::vector<std::unique_ptr<ModelMaterial>>&>(m_Materials)[materialIndex];
        m_TriangleCount += shapeObj->GetResource()->GetMesh(0)->GetIndexCount() / 3;
        Shape::CreateArg shapeArg;
        shapeArg.m_Index = i;
        shapeArg.m_Model = resModel();
        shapeArg.m_Res = resShape;
        shapeArg.m_ShaderAssign = shaderAssign;
        shapeArg.m_ShadingModel = material->m_Shaders[MODEL_SHADER_BASE]->m_ShadingModel;
        m_Shapes.emplace_back(new Shape(this, shapeArg));
        m_ShapeLodCounts[i] = shapeObj->GetResource()->GetMeshCount();
        maxLodCount = std::max(maxLodCount, m_ShapeLodCounts[i]);
    }
    m_MaxLodCount = maxLodCount;
    m_Shapes.shrink_to_fit();

    // The GPU addresses of the g3d shapes' two shape blocks.
    m_ShapeBlockAddresses.resize(m_Shapes.size());
    for (s32 i = 0; i < shapeCount; i++) {
        for (s32 buffer = 0; buffer < 2; buffer++) {
            const nn::g3d::ShapeObj* shape = m_G3dModel.GetShape(i);
            if (shape->IsBlockBufferValid()) {
                const nn::gfx::Buffer* block = shape->GetShapeBlock(buffer);
                nn::gfx::GpuAddress address;
                block->GetGpuAddress(&address);
                m_ShapeBlockAddresses[i][buffer] = address.ToData()->value;
            } else {
                m_ShapeBlockAddresses[i][buffer] = 0;
            }
        }
    }
}

/** Makes the draw data of every shape: its constants in the model's pools. */
void DefaultObj::_createShapeDraws() {
    // The draw data of every shape: its constants in the model's pools.
    m_ShapeDraws.reserve(m_Shapes.size());
    for (size_t i = 0; i < m_Shapes.size(); i++) {
        ShapeDraw* draw = new ShapeDraw;
        draw->initializeParams(m_BufferMemory);
        m_ShapeDraws.emplace_back(draw);
    }
}

/** Makes the batched models (grass) of the archive's graphics objects. */
void DefaultObj::_createBatchObjs(const CreateArg& arg) {
    // The archive's graphics objects (grass): one gfx::GobjFile per model of the archive, made by
    // the first model object of it. Each of its groups becomes a batched model, whose shapes the
    // model itself no longer draws.
    if (m_File == nullptr) {
        m_GobjFile = nullptr;
    } else {
        fs::ResFile::BlockTable* blocks = m_File->m_Blocks;
        s32 modelIndex = arg.m_Flags;
        void* block = blocks->m_Blocks[modelIndex];
        if (block == nullptr) {
            blocks->m_Blocks[modelIndex] = new GobjFile(blocks);
            block = blocks->m_Blocks[modelIndex];
        }
        m_GobjFile = static_cast<GobjFile*>(block);
        const GobjFile::Header* header = m_GobjFile != nullptr ? m_GobjFile->getHeader() : nullptr;
        if (header != nullptr && header->m_Version > 1) {
            for (u32 i = 0; i < header->m_GroupCount; i++) {
                GobjManager::ModelEntry* entry = m_Manager->m_GobjManager->createBatchObj(this, header, i);
                // FAKE: the volatile reference has no effect on the value; it keeps the pointer's read after
                // the vector's capacity test.
                m_BatchObjs.emplace_back(reinterpret_cast<models::BatchObj* volatile&>(entry->m_Model));
                const GobjFile::Group& group = header->m_Groups[i];
                for (u32 k = 0; k < group.m_ShapeCount; k++) {
                    m_Shapes[group.m_Shapes[k].m_ShapeIndex]->m_Visible = false;
                }
            }
        }
    }
}

/** Sets the colour of `light` (LightBase::setColor). */
static inline void SetLightColor(LightBase& light, const nn::util::Vector3fType& color) {
    if (light.m_Data.lock() != nullptr) {
        light.m_Light->m_Color = color;
    }
}

/** Makes a point or spot light for each bone that asks for one. */
void DefaultObj::_createBoneLights() {
    // The lights of the bones, in a scene: a "LightType" bone ("pointLight" or "spotLight", set
    // from its "LightParams") or an old "PointLight" bone (colour and radius). Each follows its
    // bone through a locator; without a light group the handles stay empty.
    {
        if (m_Scene != nullptr) {
            size_t boneCount = resModel()->GetSkeleton()->GetBoneCount();
            for (s32 i = 0; i < boneCount; i++) {
                const nn::g3d::ResBone* bone = resModel()->GetSkeleton()->GetBone(i);
                const nn::g3d::ResUserData* type = bone->FindUserData("LightType");
                if (type == nullptr) {
                    const nn::g3d::ResUserData* old = bone->FindUserData("PointLight");
                    if (old == nullptr) {
                        continue;
                    }
                    const f32* values = old->GetFloat();
                    PointLight light = CreatePointLight(m_Scene);
                    SetLightColor(light, {nn::util::neon::VectorSet(values[0], values[1], values[2], 0.0f)});
                    light.setRadius(values[3], values[3]);
                    light.m_Light->reserved_d0 = false;
                    light.m_Light->m_ScaleWithoutProbes = true;
                    ModelLight entry;
                    entry.m_PointLight = light;
                    entry.m_Locator = lct::AddLocator(m_Locators, i);
                    m_Lights.emplace_back(entry);
                    continue;
                }
                const nn::g3d::ResUserData* paramData = bone->FindUserData("LightParams");
                const f32* params = paramData != nullptr ? paramData->GetFloat() : nullptr;
                const char* kind = type->GetString()[0]->chars;
                // The entry is named after the bone, without its "Lct_" prefix; the light is
                // "<model>.<bone>".
                std::string boneName(bone->GetName());
                if (boneName.find("Lct_") == 0) {
                    boneName = boneName.substr(4);
                }
                std::string name(m_Name);
                name.append("." + boneName);
                if (strcmp(kind, "pointLight") == 0) {
                    PointLight light = CreatePointLight(m_Scene);
                    if (params != nullptr) {
                        // The colour times the intensity, the radii and the shadow.
                        SetLightColor(light, {nn::util::neon::VectorSet(params[3] * params[0], params[1] * params[3],
                                                                        params[2] * params[3], 0.0f)});
                        light.setInnerRadius(params[4]);
                        light.setOuterRadius(params[5]);
                        if (paramData->GetCount() >= 7 && static_cast<s32>(params[6]) != 0) {
                            light.setCastShadow(true);
                        }
                    }
                    light.setName(name.c_str());
                    light.m_Light->reserved_d0 = false;
                    light.m_Light->m_ScaleWithoutProbes = true;
                    ModelLight entry;
                    entry.m_PointLight = light;
                    entry.m_Locator = lct::AddLocator(m_Locators, i);
                    entry.m_Name = boneName;
                    entry.m_NameHash = crc32(0, entry.m_Name.c_str(), strlen(entry.m_Name.c_str()));
                    m_Lights.emplace_back(entry);
                } else if (strcmp(kind, "spotLight") == 0) {
                    SpotLight light = CreateSpotLight(m_Scene);
                    if (params != nullptr) {
                        // The colour times the intensity, the cone angles, the radii and the shadow.
                        SetLightColor(light, {nn::util::neon::VectorSet(params[3] * params[0], params[1] * params[3],
                                                                        params[2] * params[3], 0.0f)});
                        light.setConeAngles(params[4], params[5]);
                        f32 innerRadius = params[6];
                        light.setRadius(params[7], innerRadius);
                        if (paramData->GetCount() >= 9 && static_cast<s32>(params[8]) != 0) {
                            light.setCastShadow(true);
                        }
                    }
                    light.setName(name.c_str());
                    light.m_Light->reserved_d0 = false;
                    light.m_Light->m_ScaleWithoutProbes = true;
                    ModelLight entry;
                    entry.m_SpotLight = light;
                    entry.m_Locator = lct::AddLocator(m_Locators, i);
                    entry.m_Name = boneName;
                    entry.m_NameHash = crc32(0, entry.m_Name.c_str(), strlen(entry.m_Name.c_str()));
                    m_Lights.emplace_back(entry);
                }
            }
        }
    }
}

/** Makes a stencil shadow for each bone that asks for one. */
void DefaultObj::_createStencilShadows() {
    // The stencil shadows of the bones ("ShadowType" or "shadow", 2-5, with the length, darkness,
    // blur and radius of "StencilShadowParams").
    s32 shadowBoneCount = resModel()->GetSkeleton()->GetBoneCount();
    for (s32 i = 0; i < shadowBoneCount; i++) {
        const nn::g3d::ResBone* bone = resModel()->GetSkeleton()->GetBone(i);
        const nn::g3d::ResUserData* type = bone->FindUserData("ShadowType");
        if (type == nullptr) {
            type = bone->FindUserData("shadow");
        }
        if (type == nullptr) {
            continue;
        }
        StencilShadow shadow;
        shadow.m_BoneIndex = i;
        if (const nn::g3d::ResUserData* params = bone->FindUserData("StencilShadowParams")) {
            shadow.m_Length = params->GetFloat()[0];
            shadow.m_Darkness = params->GetFloat()[1];
            shadow.m_Blur = params->GetFloat()[2];
            shadow.m_Radius = params->GetFloat()[3];
        }
        switch (type->GetInt()[0]) {
        case Shape::DRAW_PASS_STENCIL_ELLIPSE:
            shadow.m_Kinds[StencilShadow::KIND_ELLIPSE] = true;
            m_StencilShadows.emplace_back(shadow);
            break;
        case Shape::DRAW_PASS_STENCIL_BOX:
            shadow.m_Kinds[StencilShadow::KIND_BOX] = true;
            m_StencilShadows.emplace_back(shadow);
            break;
        case Shape::DRAW_PASS_STENCIL_CIRCLE:
            shadow.m_Kinds[StencilShadow::KIND_CIRCLE] = true;
            m_StencilShadows.emplace_back(shadow);
            break;
        case Shape::DRAW_PASS_STENCIL_RICH_BOX:
            shadow.m_Kinds[StencilShadow::KIND_RICH_BOX] = true;
            m_StencilShadows.emplace_back(shadow);
            break;
        default:
            break;
        }
    }
}

/** Makes the samplers that the materials' "ExtraSampler" user data adds. */
void DefaultObj::_createExtraSamplers() {
    // The materials' extra samplers ("ExtraSampler": "key=value" options, each ended by ';'; a
    // first "enable=0" turns them off). Each sampler of the material's shading model named by an
    // option gets an ExtraSampler of the material's sampler of that name, the option's value its
    // index.
    std::string separator(";");
    std::string key;
    std::string enableKey;
    std::string text("");
    std::vector<std::string> options;
    std::unordered_map<std::string, s32> values;
    s32 materialCount = m_G3dModel.GetMaterialCount();
    m_ExtraSamplers.reserve(materialCount);
    for (s32 i = 0; i < materialCount; i++) {
        const nn::g3d::ResMaterial* material = resModel()->GetMaterial(i);
        std::unordered_map<s32, std::shared_ptr<ExtraSampler>> samplers;
        key.clear();
        enableKey.clear();
        text = "";
        options.clear();
        values.clear();
        if (const nn::g3d::ResUserData* data = material->FindUserData("ExtraSampler")) {
            text = data->GetString()[0]->chars;
            for (size_t start = 0;;) {
                size_t end = text.find(separator, start);
                if (end == std::string::npos) {
                    break;
                }
                options.push_back(text.substr(start, end - start));
                start = end + 1;
            }
            s32 value;
            size_t equals = options[0].find("=");
            enableKey = options[0].substr(0, equals);
            value = std::stoi(options[0].substr(equals + 1));
            size_t first = 0;
            if (enableKey.size() == 6 && enableKey.compare(0, std::string::npos, "enable", 6) == 0) {
                if (value == 0) {
                    m_ExtraSamplers.push_back(std::move(samplers));
                    continue;
                }
                first = 1;
            }
            {
                for (size_t k = first; options.size() > k; k++) {
                    equals = options[k].find("=");
                    key = options[k].substr(0, equals);
                    value = std::stoi(options[k].substr(equals + 1));
                    values[key] = value;
                }
                const nn::g3d::ResShadingModel* shadingModel =
                    m_Materials[i]->m_Shaders[MODEL_SHADER_BASE]->m_ShadingModel;
                s32 samplerCount = shadingModel->GetSamplerCount();
                for (s32 sampler = 0; sampler < samplerCount; sampler++) {
                    const char* name =
                        shadingModel->GetSamplerDic() != nullptr ? shadingModel->GetSamplerName(sampler) : nullptr;
                    auto it = values.find(std::string(name));
                    if (it == values.end() || material->GetSamplerDic() == nullptr) {
                        continue;
                    }
                    s32 option = it->second;
                    s32 index = material->GetSamplerDic()->FindIndex(name);
                    if (index == -1 || material->GetSamplerArray() == nullptr) {
                        continue;
                    }
                    std::string_view label = ExtraSamplerLabel(name);
                    auto* samplerObj = &material->GetSamplerArray()[index];
                    Manager* manager = m_Manager;
                    ExtraSampler* entry = new ExtraSampler(label.data(), label.size(), manager, samplerObj, option,
                                                           name, strlen(name));
                    // FAKE: the deleter is named because this C++ library would give the pointer another type
                    // of deleter.
                    samplers[sampler].reset(entry, std::default_delete<ExtraSampler>());
                }
            }
        }
        m_ExtraSamplers.push_back(std::move(samplers));
    }
}

/** Sets the materials' "resolution" shader parameter from their "Thickness" and "PeraSize". */
void DefaultObj::_setResolutionParams() {
    // The materials' "Thickness" (written as (0, 0, thickness, 0)) and "PeraSize" (width, height
    // and depth; written as (width, height, depth / width, 0), the depth kept as it is for a width
    // of 0.001 or less) into their shader parameter "resolution".
    s32 resolutionCount = m_G3dModel.GetMaterialCount();
    for (s32 i = 0; i < resolutionCount; i++) {
        const nn::g3d::ResMaterial* material = resModel()->GetMaterial(i);
        nn::g3d::MaterialObj* materialObj = m_G3dModel.GetMaterial(i);
        const nn::g3d::ResUserData* thickness = material->FindUserData("Thickness");
        if (thickness != nullptr && thickness->GetType() == nn::g3d::ResUserData::Type_Float &&
            thickness->GetCount() > 0) {
            f32 value = thickness->GetFloat() != nullptr ? thickness->GetFloat()[0] : 0.0f;
            SetResolutionParam(materialObj, {nn::util::neon::VectorSet(0.0f, 0.0f, value, 0.0f)});
        }
        const nn::g3d::ResUserData* size = material->FindUserData("PeraSize");
        if (size != nullptr && size->GetType() == nn::g3d::ResUserData::Type_Float && size->GetCount() > 2) {
            SetPeraSizeParam(materialObj, size->GetFloat());
        }
    }
}

/** Keeps the GPU addresses of the skeleton's two matrix palettes. */
void DefaultObj::_setupSkeletonBlockAddresses() {
    // The GPU addresses of the skeleton's two matrix palettes.
    for (s32 buffer = 0; buffer < 2; buffer++) {
        const nn::g3d::SkeletonObj* skeletonObj = m_G3dModel.GetSkeleton();
        if (skeletonObj->IsBlockBufferValid()) {
            nn::gfx::GpuAddress address;
            skeletonObj->GetMtxBlock(buffer)->GetGpuAddress(&address);
            m_SkeletonBlockAddresses[buffer] = address.ToData()->value;
        } else {
            m_SkeletonBlockAddresses[buffer] = 0;
        }
    }
}

/** Builds the model of `arg`: its materials, shapes, animations, components, lights and shadows. */
DefaultObj::DefaultObj(Manager& manager, SceneObj* scene, const CreateArg& arg)
    : ModelObj(manager, scene, reinterpret_cast<const ModelObj::InitArg&>(arg)),
      m_Renderer(m_Manager->m_Renderer),
      m_File(static_cast<fs::ResFile*>(const_cast<void*>(arg.m_File))),
      m_GobjFile(nullptr),
      // The g3d file: the archive's data, or the one the argument gives without an archive.
      m_G3dFile(arg.m_File != nullptr
                    ? nn::g3d::ResFile::ResCast(static_cast<const fs::ResFile*>(arg.m_File)->getData())
                    : static_cast<nn::g3d::ResFile*>(const_cast<void*>(arg.m_Option))),
      m_ResFile(nullptr),
      m_SharedPools(arg.m_MemoryPoolSet),
      // The transform: a matrix, a rotation and a translation, applied in that order.
      m_Srt(new Srt()),
      m_Matrix(m_Srt->createSrtOrder_SetMtx43()),
      m_Rotate(m_Srt->createSrtOrder_MulRotateVec3(SrtOrderRotateVec3::AXIS_ORDER_XYZ, nullptr)),
      m_Translate(m_Srt->createSrtOrder_SetTranslateVec3()),
      m_LocatorChanged(false),
      m_BoundingType(BOUNDING_TYPE_DEFAULT),
      m_FixedBounds(),
      m_BoundsKept(false),
      m_SilhouetteVisibilitySource(false),
      m_SilhouetteSize(),
      m_TextureFiles(),
      m_UpdateOptimizeMode(UPDATE_OPTIMIZE_WORLD_ONLY),
      m_SkipFrustumCulling(false),
      m_HasWorldSphere(false),
      m_WorldBounds(),
      m_WorldCenter(),
      m_LightAnim(nullptr),
      m_CalcBufferIndex(0),
      m_SkipsAnim(false),
      m_TriangleCount(0),
      m_LodLevel(0),
      m_PreviousLodLevel(0),
      m_LodRequest(0),
      m_MaxLodCount(0),
      m_DisplayType(DISPLAY_TYPE_DEFAULT),
      m_RenderPass(RENDER_PASS_AFTER_PP),
      m_CastShadow(false),
      m_CastOmniShadow(false),
      m_CastStencilShadow(false),
      m_ReceiveStencilShadow(false),
      m_PlayerSilhouette(0),
      m_HasViewBounds(false),
      m_ViewBounds(),
      m_UpdatesLightAnim(false),
      m_IsScenery(false),
      m_DefaultShaderType(MODEL_SHADER_BASE),
      m_ChangeLayerBase(reinterpret_cast<void*>(MODEL_SHADER_AUTO)),
      m_FadeType(FADE_NONE),
      m_PrevFadeType(FADE_NONE),
      m_UsesAltShadowShader(false),
      m_CollectEnabled(true),
      m_StencilShadowUpright(false),
      m_CollectCount(0),
      m_IsWorldCalculated(false),
      m_VisibilityAnimToScale(false),
      m_TranslucencyRenderOrder(-1),
      m_ShapeLocatorsEnabled(true),
      m_ReflectionFlags(0),
      m_MenuDrawMode(0) {
    // The resource model: model arg.m_Flags of the file. The render object is named after the
    // argument, else after the model.
    m_ResFile = GetModel(m_G3dFile, arg.m_Flags);
    nn::util::Strlcpy(m_Name, arg.m_Name != nullptr ? arg.m_Name : resModel()->GetName(), sizeof(m_Name));
    _createMaterials(resModel());
    _initializeModel();
    _createShapes();

    // The animations of the file, the components the shapes and materials ask for, and the
    // locators on the bones.
    ModelAnimSet::CreateArg animArg;
    animArg.m_Model = this;
    animArg.m_ResFile = m_G3dFile;
    m_AnimSet.reset(new ModelAnimSet(animArg));
    _createComponents();
    m_Locators.reset(new lct::Manager(this));

    // The shapes' draw data, the batched graphics objects, the bones' lights and shadows, and
    // what the materials' user data sets up.
    _createShapeDraws();
    _createBatchObjs(arg);
    _createBoneLights();
    _createStencilShadows();
    _createExtraSamplers();
    _setResolutionParams();
    _setupSkeletonBlockAddresses();

    // The last defaults: the locators are recomputed on the first calc.
    m_LocatorChanged = true;
    m_BoundingType = BOUNDING_TYPE_DEFAULT;
    m_UpdateOptimizeMode = UPDATE_OPTIMIZE_WORLD_ONLY;
    m_LodLevel = 0;
    m_DisplayType = DISPLAY_TYPE_DEFAULT;
    m_RenderPass = RENDER_PASS_AFTER_PP;
    m_CastShadow = true;
    m_CastOmniShadow = false;
    m_CastStencilShadow = true;
    m_ReceiveStencilShadow = true;
    m_LodRequest = -1;
}

/** Shading model `model` of archive `archive` of the manager's shader library, or null. */
static inline const nn::g3d::ResShadingModel* FindShadingModel(const char* archive, const char* model) {
    nn::g3d::ResShaderArchive* found = g_Manager->m_ShaderLibrary->find(archive);
    return found != nullptr ? found->FindShadingModel(model) : nullptr;
}

/** Whether archive `archive` of the library has shading model `model`. */
static inline bool HasShadingModel(const char* archive, const char* model) {
    return FindShadingModel(archive, model) != nullptr;
}

/** The shader assignment of material `index` of `materials`. */
static inline const nn::g3d::ResShaderAssign* MaterialShaderAssign(const nn::g3d::ResMaterial* materials, s32 index) {
    return materials[index].GetShaderAssign();
}

/**
 * Makes a ModelMaterial for every material of `res`. Each gets one shader per ModelShaderType: the material's
 * own shading model for the ordinary passes, and the matching shading models of the shadow, filter, layer
 * change, model fade, reflection, decal and glow archives. A shader takes the material's static options and
 * the option its type needs.
 */
void DefaultObj::_createMaterials(nn::g3d::ResModel* res) {
    s32 count = res->GetMaterialCount();
    m_Materials.reserve(count);
    for (s32 i = 0; i < count; i++) {
        const nn::g3d::ResMaterial* materials = res->GetMaterial(0);
        const nn::g3d::ResShaderAssign* assign = MaterialShaderAssign(materials, i);
        nn::g3d::ResShaderArchive* ownArchive = g_Manager->m_ShaderLibrary->find(assign->GetShaderArchiveName());
        const nn::g3d::ResShadingModel* shadingModel =
            ownArchive != nullptr ? ownArchive->FindShadingModel(assign->GetShadingModelName()) : nullptr;

        std::shared_ptr<Shader> shaders[MODEL_SHADER_TYPE_COUNT];
        // Set for a shader type whose shader is a fallback made for other materials: it does not take the
        // material's static options.
        bool ignoresOptions[MODEL_SHADER_TYPE_COUNT] = {};
        char name[0x40];
        const char* archiveName = assign->GetShaderArchiveName();
        const char* modelName = assign->GetShadingModelName();

        sprintf(name, "%s_%s", archiveName, modelName);
        bool isBaseBase = strcmp(name, "base_base") == 0;

        // The material's own shading model, else the default one ("base" of "base"); the
        // shader is named after the material's pair either way.
        if (shadingModel == nullptr) {
            shadingModel = FindShadingModel("base", "base");
        }
        if (shadingModel != nullptr) {
            shaders[MODEL_SHADER_BASE] = std::make_shared<Shader>(archiveName, modelName);
        }

        const nn::g3d::ResMaterial* material = &materials[i];
        // The coating the material asks for (lighting's "<coating>_coating"). Forward materials
        // take none: the message is built and dropped.
        std::string coating = "";
        if (const nn::g3d::ResUserData* data = material->FindUserData("Coating")) {
            if (strcmp("forward", archiveName) == 0) {
                std::string message = "forwardにCoatingが設定されています。";
                message.append(m_Name);
                message.append(":");
                message.append(material->GetName());
            } else {
                coating.assign(data->GetString()[0]->chars);
            }
        }

        // Shadow casters: the archive's own caster, else the archive's, else "base".
        {
            char shadow[0x40];
            sprintf(shadow, "%s_%s", archiveName, modelName);
            if (!HasShadingModel("shadow", shadow)) {
                strcpy(shadow, archiveName);
                if (!HasShadingModel("shadow", shadow)) {
                    strcpy(shadow, "base");
                    HasShadingModel("shadow", shadow);
                }
            }
            shaders[MODEL_SHADER_SHADOW] = std::make_shared<Shader>("shadow", shadow);
            shaders[MODEL_SHADER_SHADOW_VSM] = std::make_shared<Shader>("shadow", shadow);
        }

        // The filter passes; "mario" models fall back on "<archive>_pera" first.
        {
            char filter[0x40];
            sprintf(filter, "%s_%s", archiveName, modelName);
            if (!HasShadingModel("filter", filter)) {
                bool found = false;
                if (strcmp(modelName, "mario") == 0) {
                    sprintf(filter, "%s_pera", archiveName);
                    found = HasShadingModel("filter", filter);
                }
                if (!found) {
                    strcpy(filter, archiveName);
                    if (!HasShadingModel("filter", filter)) {
                        strcpy(filter, "base");
                        HasShadingModel("filter", filter);
                    }
                }
            }
            shaders[MODEL_SHADER_FILTER] = std::make_shared<Shader>("filter", filter);
            shaders[MODEL_SHADER_FILTER_BLEND_EX] = std::make_shared<Shader>("filter", filter);
        }

        // The glow filter's mask.
        {
            char glow[0x40];
            sprintf(glow, "glow_mask_%s_%s", archiveName, modelName);
            if (!HasShadingModel("filter", glow)) {
                sprintf(glow, "glow_mask_%s", archiveName);
                if (!HasShadingModel("filter", glow)) {
                    strcpy(glow, "glow_mask");
                    HasShadingModel("filter", "glow_mask");
                }
            }
            shaders[MODEL_SHADER_GLOW_MASK] = std::make_shared<Shader>("filter", glow);
        }
        shaders[MODEL_SHADER_PLANAR_SHADOW_RECEIVE] = std::make_shared<Shader>("shadow", "planar_shadow_receive");

        // The point and spot lights' shadow casters.
        {
            char omni[0x40];
            sprintf(omni, "omni_%s_%s", archiveName, modelName);
            if (!HasShadingModel("shadow", omni)) {
                sprintf(omni, "omni_%s", archiveName);
                if (!HasShadingModel("shadow", omni)) {
                    strcpy(omni, "omni");
                    HasShadingModel("shadow", omni);
                }
            }
            shaders[MODEL_SHADER_OMNI_SHADOW] = std::make_shared<Shader>("shadow", omni);
        }
        {
            char spot[0x40];
            snprintf(spot, sizeof(spot), "spot_%s_%s", archiveName, modelName);
            if (!HasShadingModel("shadow", spot)) {
                snprintf(spot, sizeof(spot), "spot_%s", archiveName);
                if (!HasShadingModel("shadow", spot)) {
                    strcpy(spot, "spot");
                    HasShadingModel("shadow", spot);
                }
            }
            shaders[MODEL_SHADER_SPOT_SHADOW] = std::make_shared<Shader>("shadow", spot);
        }

        // The offscreen layers' shadows: "ui" models whose name starts with "offscreen", and
        // "vat" models whose name holds "offscreen".
        if (strcmp("ui", archiveName) == 0) {
            if (strncmp("offscreen", modelName, 9) == 0) {
                char offscreen[0x40];
                snprintf(offscreen, sizeof(offscreen), "%s_shadow", modelName);
                if (!HasShadingModel("ui", offscreen)) {
                    strcpy(offscreen, "offscreen_shadow");
                }
                shaders[MODEL_SHADER_OFFSCREEN_SHADOW] = std::make_shared<Shader>("ui", offscreen);
            }
        } else if (strcmp("vat", archiveName) == 0) {
            if (std::string(modelName).find("offscreen") != std::string::npos) {
                char offscreen[0x40];
                snprintf(offscreen, sizeof(offscreen), "%s_shadow", modelName);
                if (!HasShadingModel("vat", offscreen)) {
                    strcpy(offscreen, "offscreen_shadow");
                }
                shaders[MODEL_SHADER_OFFSCREEN_SHADOW] = std::make_shared<Shader>("vat", offscreen);
            }
        }

        // The paper shadow.
        {
            char pera[0x40];
            strcpy(pera, "pera_shadow");
            shaders[MODEL_SHADER_PERA_SHADOW] = std::make_shared<Shader>("shadow", pera);
        }

        {
            // The layer change (chr::ChangeLayer): "<archive>_<model>" then "<archive>", or the
            // coating's name when the material has one; else "base" without the material's options.
            std::string layerArchive = "change_layer";
            std::string layerModel = archiveName;
            bool layerFound;
            if (coating.empty()) {
                layerModel = archiveName;
                layerModel.append("_");
                layerModel.append(modelName);
                layerFound = HasShadingModel(layerArchive.c_str(), layerModel.c_str());
                if (!layerFound) {
                    layerModel = archiveName;
                    layerFound = HasShadingModel(layerArchive.c_str(), layerModel.c_str());
                }
            } else {
                layerModel = coating.c_str();
                layerFound = HasShadingModel(layerArchive.c_str(), layerModel.c_str());
            }
            if (layerFound) {
                shaders[MODEL_SHADER_CHANGE_LAYER] = std::make_shared<Shader>(layerArchive.c_str(), layerModel.c_str());
            } else {
                shaders[MODEL_SHADER_CHANGE_LAYER] = std::make_shared<Shader>(layerArchive.c_str(), "base");
                ignoresOptions[MODEL_SHADER_CHANGE_LAYER] = !isBaseBase;
            }
            {
                std::string layer2d = layerModel + "_2d";
                if (HasShadingModel(layerArchive.c_str(), layer2d.c_str())) {
                    shaders[MODEL_SHADER_CHANGE_LAYER_2D] =
                        std::make_shared<Shader>(layerArchive.c_str(), layer2d.c_str());
                } else {
                    shaders[MODEL_SHADER_CHANGE_LAYER_2D] = std::make_shared<Shader>(layerArchive.c_str(), "base_2d");
                    ignoresOptions[MODEL_SHADER_CHANGE_LAYER_2D] = !isBaseBase;
                }
            }

            // The model fades (chr fades, gfx::CalcModelAlpha), named after the coating when there
            // is one.
            {
                char fade[0x40];
                if (!coating.empty()) {
                    sprintf(fade, "model_fade_%s_%s", archiveName, coating.c_str());
                } else {
                    sprintf(fade, "model_fade_%s_%s", archiveName, modelName);
                }
                if (!HasShadingModel(layerArchive.c_str(), fade)) {
                    strcpy(fade, "model_fade");
                    ignoresOptions[MODEL_SHADER_MODEL_FADE] = !isBaseBase;
                    ignoresOptions[MODEL_SHADER_MODEL_FADE_GI] = !isBaseBase;
                }
                shaders[MODEL_SHADER_MODEL_FADE] = std::make_shared<Shader>(layerArchive.c_str(), fade);
                shaders[MODEL_SHADER_MODEL_FADE_GI] = std::make_shared<Shader>(layerArchive.c_str(), fade);
            }
        }

        // The alpha-only pass of the 2-D materials.
        if (strcmp("ui", archiveName) == 0 || strcmp("font", archiveName) == 0) {
            shaders[MODEL_SHADER_ALPHA_ONLY] = std::make_shared<Shader>(archiveName, "alpha_only");
        }
        // The combined albedo passes (UseCombineAlbedoComponent); without a shading pass of its
        // own the material shades with the combine shader.
        {
            char combine[0x40];
            snprintf(combine, sizeof(combine), "%s_combine", modelName);
            if (HasShadingModel(archiveName, combine)) {
                shaders[MODEL_SHADER_COMBINE] = std::make_shared<Shader>(archiveName, combine);
            }
            snprintf(combine, sizeof(combine), "%s_combine_shading", modelName);
            if (HasShadingModel(archiveName, combine)) {
                shaders[MODEL_SHADER_COMBINE_SHADING] = std::make_shared<Shader>(archiveName, combine);
            } else {
                shaders[MODEL_SHADER_COMBINE_SHADING] = shaders[MODEL_SHADER_COMBINE];
            }
        }

        if (HasShadingModel("reflection", "reflection_mesh")) {
            shaders[MODEL_SHADER_REFLECTION_MESH] = std::make_shared<Shader>("reflection", "reflection_mesh");
        }
        if (HasShadingModel("reflection", "ssr_raytrace_forward")) {
            shaders[MODEL_SHADER_SSR_FORWARD] = std::make_shared<Shader>("reflection", "ssr_raytrace_forward");
            shaders[MODEL_SHADER_SSR_FORWARD_SINGLE_DEPTH] =
                std::make_shared<Shader>("reflection", "ssr_raytrace_forward");
        }
        if (!isBaseBase) {
            shaders[MODEL_SHADER_REFLECTION] = std::make_shared<Shader>(archiveName, modelName);
            ignoresOptions[MODEL_SHADER_CHARGE] = true;
        } else {
            if (HasShadingModel("change_layer", "reflection")) {
                shaders[MODEL_SHADER_REFLECTION] = std::make_shared<Shader>("change_layer", "reflection");
            }
            shaders[MODEL_SHADER_CHARGE] = std::make_shared<Shader>("base_ex", "charge");
        }

        shaders[MODEL_SHADER_PLANE_CLIP] = std::make_shared<Shader>(archiveName, modelName);
        shaders[MODEL_SHADER_SHADOW_PLANE_CLIP] = std::make_shared<Shader>("shadow", "base_plane_clip");
        shaders[MODEL_SHADER_DEPTH_EQUAL] = std::make_shared<Shader>(archiveName, modelName);
        if (HasShadingModel(archiveName, "color_metal")) {
            shaders[MODEL_SHADER_COLOR_METAL] = std::make_shared<Shader>(archiveName, "color_metal");
        }
        if (!coating.empty()) {
            char coatingModel[0x40];
            sprintf(coatingModel, "%s_coating", coating.c_str());
            if (HasShadingModel("lighting", coatingModel)) {
                shaders[MODEL_SHADER_COATING] = std::make_shared<Shader>("lighting", coatingModel);
            }
        }
        shaders[MODEL_SHADER_DECAL_RECEIVE_MASK] = std::make_shared<Shader>("decal", "receive_mask");
        if (strcmp(archiveName, "base") == 0 && strcmp(modelName, "base") == 0) {
            shaders[MODEL_SHADER_LOD_DITHER] = std::make_shared<Shader>(archiveName, modelName);
        }

        // Every shader takes the material's static options (unless it is a fallback), then the
        // option of its slot, and picks its program.
        for (s32 slot = 0; slot < MODEL_SHADER_TYPE_COUNT; slot++) {
            Shader* shader = shaders[slot].get();
            if (shader == nullptr) {
                continue;
            }
            if (!ignoresOptions[slot]) {
                for (s32 j = 0; j < assign->GetShaderOptionCount(); j++) {
                    shaders[slot]->addOption(assign->GetShaderOptionName(j), atoi(assign->GetShaderOptionValue(j)));
                }
            }
            // Two-sided materials ("culling" "none") flip the normals of back faces.
            if (slot == MODEL_SHADER_BASE || slot == MODEL_SHADER_DEPTH_EQUAL) {
                const nn::g3d::ResDic* dic = material->GetRenderInfoDic();
                if (dic != nullptr) {
                    int index = dic->FindIndex("culling");
                    if (index != -1) {
                        const nn::g3d::ResRenderInfo* culling = material->GetRenderInfo(index);
                        if (culling != nullptr && culling->GetArrayLength() != 0 &&
                            culling->GetType() == nn::g3d::ResRenderInfo::Type_String &&
                            culling->GetString(0)[0] == 'n') {
                            shaders[slot]->addOption("modify_reverse_normal", 1);
                        }
                    }
                }
            }
            switch (slot) {
            case MODEL_SHADER_BASE:
                shaders[slot]->addOption("ocean_clip", 0);
                shaders[slot]->addOption("plane_clip", 0);
                break;
            case MODEL_SHADER_DEPTH_EQUAL:
                shaders[slot]->addOption("depth_test_equal", 1);
                break;
            case MODEL_SHADER_SHADOW_VSM:
                shaders[slot]->addOption("new_vsm_method", 1);
                break;
            case MODEL_SHADER_MODEL_FADE_GI:
                shaders[slot]->addOption("apply_gi", 1);
                break;
            case MODEL_SHADER_PLANE_CLIP:
                shaders[slot]->addOption("plane_clip", 1);
                break;
            case MODEL_SHADER_LOD_DITHER:
                shaders[slot]->addOption("lod_dither_change", 1);
                break;
            case MODEL_SHADER_FILTER_BLEND_EX:
                shaders[slot]->addOption("for_blend_ex", 1);
                break;
            case MODEL_SHADER_SSR_FORWARD_SINGLE_DEPTH:
                shaders[slot]->addOption("single_depth", 1);
                break;
            default:
                break;
            }
            shaders[slot]->m_IsFresh = false;
            if (ignoresOptions[slot]) {
                shaders[slot]->m_IgnoresMaterialOptions = true;
            }
            shaders[slot]->selectProgram();
        }

        ModelMaterial::CreateArg arg;
        arg.m_ModelName = nullptr;
        arg.m_Res = material;
        arg.m_ShaderAssign = assign;
        arg.m_DefaultShadingModel = shadingModel;
        for (s32 slot = 0; slot < MODEL_SHADER_TYPE_COUNT; slot++) {
            arg.m_Shaders[slot] = shaders[slot];
        }
        arg.m_ModelName = static_cast<nn::g3d::ResModel*>(m_ResFile)->GetName();
        m_Materials.emplace_back(new ModelMaterial(arg));
    }
    m_Materials.shrink_to_fit();
}

}  // namespace models

/** Binds the film to `model`, for the shapes of `shadingModel`. */
static inline void AttachAuroraFilm(AuroraFilmComponent* film, models::DefaultObj* model, const std::string& shadingModel) {
    film->m_Model = model;
    film->m_ShadingModel = shadingModel;
}

namespace models {

/** The model's component of type T, or null. */
template <class T>
static T* LookUpComponent(std::map<u16, ModelComponent*>& components) {
    auto it = components.find(T::KIND);
    return it != components.end() ? static_cast<T*>(it->second) : nullptr;
}

/** The g3d model and its resource, as the model's virtual accessors give them. */
static inline const nn::g3d::ModelObj* G3dModelOf(DefaultObj* model) {
    return static_cast<const nn::g3d::ModelObj*>(model->getG3dModel());
}
/** The model resource behind a model object. */
static inline const nn::g3d::ResModel* ResModelOf(DefaultObj* model) {
    return static_cast<const nn::g3d::ResModel*>(model->getResFile());
}

/**
 * Binds the component to shape `shapeIndex` of `model` and keeps the texture of the material's albedo sampler
 * ("_a0").
 */
static inline void AttachReplaceAlbedo(ReplaceAlbedoComponent* component, DefaultObj* model, s32 shapeIndex) {
    component->m_Model = model;
    component->m_ShapeIndex = shapeIndex;
    component->m_State = 0;
    s32 materialIndex = static_cast<const nn::g3d::ResModel*>(component->m_Model->getResFile())
                            ->GetShape(component->m_ShapeIndex)
                            ->GetMaterialIndex();
    nn::g3d::MaterialObj* material =
        static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())->GetMaterial(materialIndex);
    s32 samplerCount = material->GetResource()->GetSamplerCount();
    for (s32 sampler = 0; sampler < samplerCount; sampler++) {
        if (strcmp(material->GetResource()->GetSamplerName(sampler), "_a0") == 0) {
            component->m_Original = material->GetTexture(sampler);
        }
    }
}

/** The grey scale of the "ui" materials: the first "basic" one makes the component. */
void DefaultObj::_createUiGrayScale() {
    for (const std::unique_ptr<ModelMaterial>& entry : m_Materials) {
        const nn::g3d::ResShaderAssign* assign = entry->m_ShaderAssign;
        if (std::string_view(assign->GetShaderArchiveName()) == "ui" && entry->getShadingModelName().find("basic") != std::string::npos) {
            UiGrayScaleComponent* gray = addComponent<UiGrayScaleComponent>();
            gray->initialize(this);
            break;
        }
    }
}

/** The aurora coating, made for the model's first aurora shape `shapeIndex`. */
void DefaultObj::_createAuroraCoating(s32 shapeIndex) {
    AuroraCoatingComponent* aurora = addComponent<AuroraCoatingComponent>();
    aurora->initialize(this, shapeIndex);
    aurora->addShape(shapeIndex);
}

/**
 * Gives the model the components its shapes and bone data ask for: decals, reflection maps, coatings, after
 * reflections and others.
 */
void DefaultObj::_createComponents() {
    if (m_G3dModel.GetSkeleton()->GetBoneCount() == 0) {
        return;
    }

    // The decals: every shape drawn in the decal pass.
    DecalComponent* decal = nullptr;
    for (s32 i = 0; i < static_cast<s32>(m_Shapes.size()); i++) {
        if (m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY_DECAL) {
            if (decal == nullptr) {
                decal = addComponent<DecalComponent>();
            }
            decal->addShape(this, i);
        }
    }
    // Shapes with a reflection map of their own ("ReflectionMap" bone user data).
    ReflectionMapComponent* reflectionMap = nullptr;
    for (s32 i = 0; i < static_cast<s32>(m_Shapes.size()); i++) {
        if (m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY_REFLECTION_MAP) {
            if (reflectionMap == nullptr) {
                reflectionMap = addComponent<std::remove_pointer_t<decltype(reflectionMap)>>();
            }
            reflectionMap->addShape(this, i);
        }
    }
    // Shapes that keep decals off ("DecalShield" bone user data).
    DecalShieldComponent* decalShield = nullptr;
    for (s32 i = 0; i < static_cast<s32>(m_Shapes.size()); i++) {
        if (m_Shapes[i]->m_RenderCategory != RENDER_CATEGORY_DECAL_SHIELD) {
            continue;
        }
        if (decalShield == nullptr) {
            decalShield = addComponent<DecalShieldComponent>();
        }
        decalShield->addShape(this, i);
    }
    // Reflection coatings ("Coating" "reflection_cube" or "reflection_plane").
    ReflectionCoatingComponent* reflectionCoating = nullptr;
    for (s32 i = 0; i < static_cast<s32>(m_Shapes.size()); i++) {
        u32 mask = m_Shapes[i]->m_SpecialMask;
        s32 type;
        if (mask & Shape::SPECIAL_MASK_COATING_CUBE) {
            type = 0;
        } else if (mask & Shape::SPECIAL_MASK_COATING_PLANE) {
            type = 1;
        } else {
            continue;
        }
        if (reflectionCoating == nullptr) {
            reflectionCoating = addComponent<std::remove_pointer_t<decltype(reflectionCoating)>>();
        }
        reflectionCoating->addCoating(this, i, type);
    }

    // The first shape of a "forward" "monitor" material shows a monitor image in place of its
    // albedo ("_a0").
    s32 monitorShapeCount = G3dModelOf(this)->GetShapeCount();
    for (s32 i = 0; i < monitorShapeCount; i++) {
        s32 materialIndex = G3dModelOf(this)->GetShape(i)->GetResource()->GetMaterialIndex();
        const nn::g3d::ResShaderAssign* assign = m_Materials[materialIndex]->m_ShaderAssign;
        if (std::string_view(assign->GetShadingModelName()) != "monitor" ||
            std::string_view(assign->GetShaderArchiveName()) != "forward") {
            continue;
        }
        ReplaceAlbedoComponent* replace = addComponent<ReplaceAlbedoComponent>();
        AttachReplaceAlbedo(replace, this, i);
        MonitorComponent* monitor = addComponent<MonitorComponent>();
        monitor->initialize(this, i);
        break;
    }

    // Shading models with a component of their own: the first material of each kind adds it.
    for (const std::unique_ptr<ModelMaterial>& entry : m_Materials) {
        std::string_view model = entry->m_ShaderAssign->GetShadingModelName();
        if (model == "aurora_sheet") {
            AuroraSheetComponent* sheet = addComponent<AuroraSheetComponent>();
            sheet->m_Model = this;
            break;
        }
        // FAKE: the literal is the left operand here and in the "ex_emission" test, which decides the order
        // of the constants.
        if ("bubble_blower" == model || "aurora_film_pond" == model || "aurora_film_waterfall" == model) {
            AuroraFilmComponent* film = addComponent<AuroraFilmComponent>();
            // The film animates the "bubble_blower" shapes, whichever of the three models the
            // material that made it has.
            AttachAuroraFilm(film, this, "bubble_blower");
            break;
        }
    }
    for (const std::unique_ptr<ModelMaterial>& entry : m_Materials) {
        if (std::string_view(entry->m_ShaderAssign->GetShaderArchiveName()) == "layerd_tracing_paper") {
            TracingPaperComponent* tracing = addComponent<TracingPaperComponent>();
            tracing->initialize(this);
            break;
        }
    }
    for (const std::unique_ptr<ModelMaterial>& entry : m_Materials) {
        std::string_view model = entry->m_ShaderAssign->GetShadingModelName();
        if ("ex_emission" == model || "ex_emission_trans" == model) {
            ExtraEmissionComponent* emission = addComponent<ExtraEmissionComponent>();
            emission->m_Model = this;
            break;
        }
    }
    for (const std::unique_ptr<ModelMaterial>& entry : m_Materials) {
        if (std::string_view(entry->m_ShaderAssign->GetShadingModelName()) == "map_open") {
            MapOpenComponent* open = addComponent<MapOpenComponent>();
            open->m_Model = this;
            break;
        }
    }

    // The 2-D environment channels ("Env2d_Channel" material user data): once a shape asks, the
    // later shapes take channel 0.
    s32 env2dShapeCount = G3dModelOf(this)->GetShapeCount();
    for (s32 i = 0; i < env2dShapeCount; i++) {
        s32 materialIndex = ResModelOf(this)->GetShape(i)->GetMaterialIndex();
        const nn::g3d::ResModel* resModel = ResModelOf(this);
        Env2dComponent* env2d = LookUpComponent<Env2dComponent>(m_Components);
        const nn::g3d::ResUserData* data = resModel->GetMaterial(materialIndex)->FindUserData("Env2d_Channel");
        s32 channel = 0;
        if (data != nullptr) {
            channel = data->GetInt()[0];
            if (env2d == nullptr) {
                env2d = addComponent<std::remove_pointer_t<decltype(env2d)>>();
            }
        } else if (env2d == nullptr) {
            continue;
        }
        env2d->addShape(i, channel);
    }

    // The offscreen layer and the grey-scale of the "ui" materials.
    for (const std::unique_ptr<ModelMaterial>& entry : m_Materials) {
        const nn::g3d::ResShaderAssign* assign = entry->m_ShaderAssign;
        if (std::string_view(assign->GetShaderArchiveName()) == "ui" && entry->getShadingModelName().find("offscreen") != std::string::npos) {
            OffscreenComponent* offscreen = addComponent<OffscreenComponent>();
            offscreen->initialize(this);
            break;
        }
    }
    _createUiGrayScale();

    // Vertex animation textures ("vat" materials): the first such shape, and an offscreen
    // layer for a "vat" offscreen model.
    s32 vatShapeCount = G3dModelOf(this)->GetShapeCount();
    for (s32 i = 0; i < vatShapeCount; i++) {
        s32 materialIndex = G3dModelOf(this)->GetShape(i)->GetResource()->GetMaterialIndex();
        if (std::string_view(m_Materials[materialIndex]->m_ShaderAssign->GetShaderArchiveName()) != "vat") {
            continue;
        }
        VatComponent* vat = addComponent<VatComponent>();
        vat->attach(this, i);
        std::string shadingModel = m_Materials[materialIndex]->getShadingModelName();
        if (shadingModel.find("offscreen") != std::string::npos) {
            OffscreenComponent* offscreen = LookUpComponent<OffscreenComponent>(m_Components);
            if (offscreen == nullptr) {
                offscreen = addComponent<OffscreenComponent>();
                offscreen->initialize(this);
            }
        }
        break;
    }

    // Water surfaces ("wave" archive) and the star planes ("las_star_plane" shading model).
    s32 waveShapeCount = G3dModelOf(this)->GetShapeCount();
    for (s32 i = 0; i < waveShapeCount; i++) {
        s32 materialIndex = G3dModelOf(this)->GetShape(i)->GetResource()->GetMaterialIndex();
        if (std::string_view(m_Materials[materialIndex]->m_ShaderAssign->GetShaderArchiveName()) == "wave") {
            GerstnerWaveComponent* wave = LookUpComponent<GerstnerWaveComponent>(m_Components);
            if (wave == nullptr) {
                wave = addComponent<GerstnerWaveComponent>();
            }
            wave->addShape(this, i);
        }
    }
    s32 starShapeCount = G3dModelOf(this)->GetShapeCount();
    for (s32 i = 0; i < starShapeCount; i++) {
        s32 materialIndex = G3dModelOf(this)->GetShape(i)->GetResource()->GetMaterialIndex();
        if (std::string_view(m_Materials[materialIndex]->m_ShaderAssign->GetShadingModelName()) == "las_star_plane") {
            LasStarPlaneComponent* plane = LookUpComponent<LasStarPlaneComponent>(m_Components);
            if (plane == nullptr) {
                plane = addComponent<LasStarPlaneComponent>();
            }
            plane->addShape(i);
        }
    }
    if (LasStarPlaneComponent* plane = LookUpComponent<LasStarPlaneComponent>(m_Components)) {
        plane->initialize(this);
    }

    // The bones that push the grass ("GobjInfluencer": the radius).
    {
        std::vector<s32> bones;
        std::vector<f32> radii;
        for (s32 i = 0; i < resModel()->GetSkeleton()->GetBoneCount(); i++) {
            if (const nn::g3d::ResUserData* data = resModel()->GetSkeleton()->GetBone(i)->FindUserData("GobjInfluencer")) {
                bones.push_back(i);
                radii.push_back(data->GetFloat()[0]);
            }
        }
        if (bones.size() != 0) {
            GobjInfluencerComponent* influencer = addComponent<GobjInfluencerComponent>();
            influencer->initialize(this, bones, radii);
        }
    }

    // The shapes' render categories and special-mask bits.
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        if (m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY_TWO_PASS_TRANSPARENT) {
            TwoPassTransparentComponent* twoPass = addComponent<TwoPassTransparentComponent>();
            twoPass->initialize(this);
            break;
        }
    }
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        if (m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY_ANISO_COATING) {
            AnisoCoatingComponent* aniso = LookUpComponent<AnisoCoatingComponent>(m_Components);
            if (aniso == nullptr) {
                aniso = addComponent<AnisoCoatingComponent>();
            }
            aniso->addShape(this, i);
        }
    }
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        if (m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY_SPARKLY_COATING) {
            SparklyCoatingComponent* sparkly = addComponent<SparklyCoatingComponent>();
            sparkly->initialize(this);
            break;
        }
    }
    const std::unique_ptr<Shape>* shapes = m_Shapes.data();
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        if (shapes[i]->m_RenderCategory == RENDER_CATEGORY_HIGHLIGHT_COATING) {
            HighlightCoatingComponent* highlight = addComponent<HighlightCoatingComponent>();
            highlight->initialize(this);
            break;
        }
    }
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        if (m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY_AURORA_COATING) {
            // The first aurora shape makes the component; every aurora shape is marked in it.
            if (AuroraCoatingComponent* aurora = LookUpComponent<AuroraCoatingComponent>(m_Components)) {
                aurora->addShape(i);
            } else {
                _createAuroraCoating(i);
            }
        }
    }
    // Screen-space reflections on the "SsrFace" and "ReflectionFace" shapes, from the
    // renderer's "ReflectionObj".
    SsrFaceComponent* ssrFace = nullptr;
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        if ((m_Shapes[i]->m_SpecialMask & (Shape::SPECIAL_MASK_SSR_FACE | Shape::SPECIAL_MASK_REFLECTION_FACE)) == 0) {
            continue;
        }
        if (ssrFace == nullptr) {
            ssrFace = addComponent<SsrFaceComponent>();
            ssrFace->m_Renderer = g_Manager->m_Renderer->find<ReflectionObj>("ReflectionObj");
            ssrFace->m_Model = this;
        }
        ssrFace->addShape(i);
    }
    MeshFogComponent* meshFog = nullptr;
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        if (m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY_MESH_FOG) {
            if (meshFog == nullptr) {
                meshFog = addComponent<std::remove_pointer_t<decltype(meshFog)>>();
            }
            meshFog->addShape(this, i);
        }
    }

    // Materials drawn from combined albedo targets ("UseCombineAlbedo": one or two target
    // names).
    UseCombineAlbedoComponent* combine = nullptr;
    s32 materialCount = m_G3dModel.GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        const nn::g3d::ResUserData* data = resModel()->GetMaterial(i)->FindUserData("UseCombineAlbedo");
        if (data == nullptr) {
            continue;
        }
        // A name starting with '_' is relative to the render object's name.
        std::string name(data->GetString()[0]->chars);
        if (!name.empty() && name[0] == '_') {
            name = m_Name + name;
        }
        std::string name2;
        if (data->GetCount() > 1) {
            name2 = data->GetString()[1]->chars;
            if (!name2.empty() && name2[0] == '_') {
                name2 = m_Name + name2;
            }
        }
        if (combine == nullptr) {
            combine = addComponent<UseCombineAlbedoComponent>();
        }
        combine->addShape(this, i, name, name2);
    }

    // The shapes drawn after the reflections ("AfterReflection", or "DisableAfterReflection"
    // for the other half).
    AfterReflectionComponent* after = LookUpComponent<AfterReflectionComponent>(m_Components);
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        u32 mask = m_Shapes[i]->m_SpecialMask;
        if ((mask & (Shape::SPECIAL_MASK_AFTER_REFLECTION | Shape::SPECIAL_MASK_DISABLE_AFTER_REFLECTION)) == 0) {
            continue;
        }
        if (after == nullptr) {
            after = addComponent<AfterReflectionComponent>();
            AfterReflectionCore::InitArg arg = {};
            arg.m_Kind = "other";
            after->attach(this, nullptr, arg);
            // Shown from the start.
            AfterReflectionSetting* setting = after->m_Setting.get();
            setting->m_Enable = true;
            if (setting->m_Link != nullptr) {
                setting->m_Link->m_Target->m_Enable = true;
            }
        }
        after->addShape(i, (mask & Shape::SPECIAL_MASK_DISABLE_AFTER_REFLECTION) != 0);
    }
}

}  // namespace models

}  // namespace gfx

namespace nn {
namespace g3d {

/** The material's user data called `name`, null when it has none. */
const ResUserData* ResMaterial::FindUserData(const char* name) const {
    if (m_pUserDataDic == nullptr) {
        return nullptr;
    }
    int index = m_pUserDataDic->FindIndex(name);
    if (index == -1) {
        return nullptr;
    }
    const ResUserData* array = LoadMember(m_pUserDataArray);
    return &array[index];
}

/** The bone's user data called `name`, null when it has none. */
const ResUserData* ResBone::FindUserData(const char* name) const {
    if (m_pUserDataDic == nullptr) {
        return nullptr;
    }
    int index = m_pUserDataDic->FindIndex(name);
    return index != -1 ? &LoadMember(m_pUserDataArray)[index] : nullptr;
}

/** The material's render info called `name`, null when it has none. */
const ResRenderInfo* ResMaterial::FindRenderInfo(const char* name) const {
    if (m_pRenderInfoDic == nullptr) {
        return nullptr;
    }
    int index = m_pRenderInfoDic->FindIndex(name);
    return index != -1 ? &LoadMember(m_pRenderInfoArray)[index] : nullptr;
}

/** The value of the shader option called `name`, null when the material does not set it. */
const char* ResShaderAssign::FindShaderOption(const char* name) const {
    // FAKE: FAKE_CLOBBER has no effect; without it the compiler would keep values from before the call.
    FAKE_CLOBBER();
    if (m_pShaderOptionDic == nullptr) {
        return nullptr;
    }
    int index = m_pShaderOptionDic->FindIndex(name);
    return index != -1 ? m_pShaderOptionArray[index]->chars : nullptr;
}

}  // namespace g3d
}  // namespace nn

namespace nn {
namespace g3d {

/** The index of the material called `name`, -1 when the model has none. */
int ResModel::FindMaterialIndex(const char* name) const {
    const ResDic* dic = GetMaterialDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

}  // namespace g3d
}  // namespace nn
