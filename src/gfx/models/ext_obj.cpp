// gfx::models::ExtObj: a model that is also drawn as many instances (one constant buffer of matrices per
// instance set) and with extra shader passes of its own.

#include "gfx/models/ext_obj.h"

#include <bitset>
#include <cstring>

#include "fake.h"
#include "gfx/anim/anim_set.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/camera.h"
#include "gfx/command_buffer.h"
#include "gfx/decal_component.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/models/sampler_entry.h"
#include "gfx/scene_obj.h"
#include "gfx/srt.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/shader_param.h"
#include "gfx/util/texture.h"
#include "mem/manager.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_StringUtil.h"
#include "nn/util/util_Vector.h"
#include "sys/time/manager.h"

extern "C" {
extern void (*pfnc_nvnCommandBufferBindVertexBuffer)(NVNcommandBuffer* commandBuffer, int index,
                                                     NVNbufferAddress buffer, unsigned long size);
/** Binds a vertex buffer. */
inline void nvnCommandBufferBindVertexBuffer(NVNcommandBuffer* commandBuffer, int index, NVNbufferAddress buffer,
                                             unsigned long size) {
    pfnc_nvnCommandBufferBindVertexBuffer(commandBuffer, index, buffer, size);
}
}

namespace gfx {
namespace models {

static_assert(offsetof(ExtObj, m_InstanceSets) == 0xa28, "");

/** Whether a shape of draw pass `drawPass` (Shape::m_DrawPass) is left to a pass of its own. */
static bool IsExtraDrawPass(u32 drawPass) {
    switch (drawPass) {
    case Shape::DRAW_PASS_STENCIL_ELLIPSE:
    case Shape::DRAW_PASS_STENCIL_BOX:
    case Shape::DRAW_PASS_STENCIL_CIRCLE:
    case Shape::DRAW_PASS_STENCIL_RICH_BOX:
    case Shape::DRAW_PASS_POINT_SHADOW:
    case Shape::DRAW_PASS_SUN_POINT_SHADOW:
    case Shape::DRAW_PASS_SHADOWS:
    case Shape::DRAW_PASS_SHADOW_10:
    case Shape::DRAW_PASS_SHADOW_11:
        return true;
    default:
        return false;
    }
}

/** Whether a shape of draw pass `drawPass` casts a shadow. */
static bool IsShadowDrawPass(u32 drawPass) {
    switch (drawPass) {
    case Shape::DRAW_PASS_SCENE_AND_SUN_SPOT:
    case Shape::DRAW_PASS_SUN_POINT_SHADOW:
    case Shape::DRAW_PASS_SCENE_AND_SHADOWS:
    case Shape::DRAW_PASS_SHADOWS:
        return true;
    default:
        return false;
    }
}

/** The point `v` transformed by the rows of `m`. */
static inline float32x4_t TransformPoint(float32x4_t v, const float32x4x4_t& m) {
    float32x4_t r = vmulq_f32(vdupq_laneq_f32(v, 0), m.val[0]);
    r = vfmaq_f32(r, m.val[1], vdupq_laneq_f32(v, 1));
    r = vfmaq_f32(r, m.val[2], vdupq_laneq_f32(v, 2));
    return vaddq_f32(m.val[3], r);
}

/**
 * Adds the model's elements: the normal draw, one element per visible instance and shape, and the extra
 * passes.
 */
bool ExtObj::collect(element::Manager& manager, CollectType type) const {
    if (type <= COLLECT_TYPE_SHADOW_CASCADE_2 && castsPeraShadow() && g_Manager->m_Renderer->m_HasPeraShadow) {
        return true;
    }
    bool hasShadow = false;
    for (const InstanceSet& set : m_InstanceSets) {
        if (set.m_ShadowCount >= 1) {
            hasShadow = true;
            break;
        }
    }
    if (!hasShadow) {
        return true;
    }
    if (type == COLLECT_TYPE_DEFAULT) {
        {
            element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<ExtObj*>(this)->draw(buffer);
            };
            element::ElementArg arg;
            arg.m_Name = m_Name;
            arg.m_CollectType = element::COLLECT_DEFAULT;
            arg.m_CullMode = ModelMaterial::CULL_NONE;
            arg.m_RenderFlags = element::RENDER_FLAG_CHARA;
            arg.m_Flags = m_ReflectionFlags;
            arg.m_Depth = m_ElementDepth;
            manager.add(std::move(draw), arg);
        }
        // FAKE: the two loops build their elements' arguments in the same buffer; __builtin_assume makes no
        // code.
        alignas(element::ElementArg) u8 argBuffer[sizeof(element::ElementArg)];
        element::ElementArg* instanceArg = reinterpret_cast<element::ElementArg*>(argBuffer);
        auto setIt = m_InstanceSets.begin();
        auto setEnd = m_InstanceSets.end();
        __builtin_assume_aligned(&instanceArg->m_RenderFlags, 4);
        __builtin_assume_aligned(&instanceArg->m_Priority, 4);
        for (; setIt != setEnd; ++setIt) {
            const InstanceSet& set = *setIt;
            const InstanceSet* instances = &set;
            if (set.m_First < 1) {
                continue;
            }
            const math::Mtx44* matrices =
                static_cast<const math::Mtx44*>(set.m_Matrices->m_Buffers[set.m_Matrices->m_Current].m_Buffer.Map());
            if (matrices == nullptr) {
                continue;
            }
            // FAKE: FAKE_BARRIER has no effect; it decides which value is kept on the stack.
            FAKE_BARRIER();
            FAKE_BARRIER();
            s32 shapeCount = m_G3dModel.GetShapeCount();
            for (s32 shapeIndex = 0; shapeIndex < shapeCount; shapeIndex++) {
                if (IsExtraDrawPass(m_Shapes[shapeIndex]->m_DrawPass)) {
                    continue;
                }
                if (!set.m_ShapeVisible[shapeIndex]) {
                    continue;
                }
                const auto* shape = m_G3dModel.GetShape(shapeIndex)->GetResource();
                u64 hiddenMaterials = m_HiddenMaterials;
                u64 matBit = 1ULL << shape->GetMaterialIndex();
                if ((hiddenMaterials & matBit) == 0) {
                    continue;
                }
                float32x4_t bounds = *reinterpret_cast<const float32x4_t*>(&set.m_ShapeBounds[shapeIndex]);
                for (s32 index = 0; index < set.m_First; index++) {
                    float32x4x4_t mtx;
                    nn::util::neon::MatrixTranspose4x3(&mtx, matrices[index]._m.val[0], matrices[index]._m.val[1],
                                                       matrices[index]._m.val[2]);
                    math::Vec3 pos;
                    pos._v = TransformPoint(bounds, mtx);
                    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
                    const std::unique_ptr<ModelMaterial>& material = m_Materials.begin()[materialIndex];
                    element::DrawFunc draw = [this, type, shapeIndex, instances, index](CommandBuffer& buffer,
                                                                                        ModelShaderType shaderType) {
                        // FAKE: the set is read before the shape index.
                        const InstanceSet* set = instances;
                        drawInstance(buffer, shapeIndex, set, index);
                    };
                    element::ElementArg& arg = *new (argBuffer) element::ElementArg();
                    arg.m_Name = m_Name;
                    arg.m_Position = &pos;
                    arg.m_CullMode = material->m_CullMode;
                    arg.m_CollectType = element::COLLECT_LAYER;
                    arg.m_SortOrder = m_TranslucencyRenderOrder;
                    arg.m_BlendType = (m_OpaqueMaterials & matBit) ? element::BLEND_TYPE_OPAQUE
                                                                   : element::BLEND_TYPE_TRANSLUCENT;
                    manager.add(std::move(draw), arg);
                }
            }
        }
        // FAKE: __builtin_assume makes no code; it keeps the test before the second loop.
        const InstanceSet* firstSet = m_InstanceSets.data();
        const InstanceSet* endSet = firstSet + m_InstanceSets.size();
        __builtin_assume(firstSet <= endSet);
        for (const InstanceSet& set : m_InstanceSets) {
            const InstanceSet* instances = &set;
            if (set.m_Count < 1) {
                continue;
            }
            const math::Mtx44* matrices =
                static_cast<const math::Mtx44*>(set.m_Matrices->m_Buffers[set.m_Matrices->m_Current].m_Buffer.Map());
            if (matrices == nullptr) {
                continue;
            }
            s32 shapeCount = m_G3dModel.GetShapeCount();
            for (s32 shapeIndex = 0; shapeIndex < shapeCount; shapeIndex++) {
                if (IsExtraDrawPass(m_Shapes[shapeIndex]->m_DrawPass)) {
                    continue;
                }
                if (!set.m_ShapeVisible[shapeIndex]) {
                    continue;
                }
                float32x4_t bounds = *reinterpret_cast<const float32x4_t*>(&set.m_ShapeBounds[shapeIndex]);
                for (s32 index = 0; index < set.m_Count; index++) {
                    const math::Mtx44& m = matrices[set.m_First + index];
                    float32x4x4_t mtx;
                    nn::util::neon::MatrixTranspose4x3(&mtx, m._m.val[0], m._m.val[1], m._m.val[2]);
                    math::Vec3 pos;
                    pos._v = TransformPoint(bounds, mtx);
                    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
                    const std::unique_ptr<ModelMaterial>& material = m_Materials.begin()[materialIndex];
                    element::DrawFunc draw = [this, type, shapeIndex, instances, index](CommandBuffer& buffer,
                                                                                        ModelShaderType shaderType) {
                        drawInstance(buffer, shapeIndex, instances, instances->m_First + index);
                    };
                    element::ElementArg& arg = *new (argBuffer) element::ElementArg();
                    arg.m_Name = m_Name;
                    arg.m_Position = &pos;
                    arg.m_CullMode = material->m_CullMode;
                    arg.m_CollectType = element::COLLECT_LAYER;
                    arg.m_BlendType = element::BLEND_TYPE_TRANSLUCENT;
                    arg.m_SortOrder = m_TranslucencyRenderOrder;
                    manager.add(std::move(draw), arg);
                }
            }
            set.m_Matrices->unmap();
        }
    } else if (type <= COLLECT_TYPE_SHADOW_CASCADE_2) {
        if (!m_CastShadow) {
            return true;
        }
        bool hasShadowShape = false;
        for (s32 shapeIndex = 0; shapeIndex < m_G3dModel.GetShapeCount(); shapeIndex++) {
            if (IsShadowDrawPass(m_Shapes[shapeIndex]->m_DrawPass)) {
                hasShadowShape = true;
                break;
            }
        }
        if (!hasShadowShape) {
            return true;
        }
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            drawShapes(buffer, MODEL_SHADER_AUTO);
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_CollectType = element::COLLECT_DEFAULT;
        arg.m_Depth = m_ElementDepth;
        arg.m_CullMode = ModelMaterial::CULL_NONE;
        manager.add(std::move(draw), arg);
    } else if (type == COLLECT_TYPE_PERA_SHADOW) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            drawShapes(buffer, MODEL_SHADER_PERA_SHADOW);
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_CollectType = element::COLLECT_DEFAULT;
        arg.m_Depth = m_ElementDepth;
        arg.m_CullMode = ModelMaterial::CULL_NONE;
        manager.add(std::move(draw), arg);
    }
    return true;
}
/** Marks the decals to be placed again. */
void ExtObj::calc() {
    DecalComponent* decal = FindComponent<DecalComponent>(this);
    if (decal != nullptr) {
        decal->m_NeedsUpdate = true;
    }
}

/** Adds the boxes of the visible instances to a bounds query. */
void ExtObj::calcView(const void* view) {
    const CalcViewArg* arg = static_cast<const CalcViewArg*>(view);
    s32 type = arg->m_Type;
    if (type == CalcViewArg::TYPE_CASTER_BOUNDS ||
        (type >= CalcViewArg::TYPE_CASTER_BOUNDS_7 && type <= CalcViewArg::TYPE_CASTER_BOUNDS_9)) {
        // A paper shadow that casts is drawn by its own pass.
        if (g_Manager->m_Renderer->m_HasPeraShadow) {
            PeraShadowComponent* shadow = FindComponent<PeraShadowComponent>(this);
            if (shadow != nullptr && shadow->m_CastShadow) {
                return;
            }
        }
    } else if (type != CalcViewArg::TYPE_PERA_SHADOW) {
        return;
    }
    if (type == CalcViewArg::TYPE_CASTER_BOUNDS ||
        (type >= CalcViewArg::TYPE_CASTER_BOUNDS_7 && type <= CalcViewArg::TYPE_CASTER_BOUNDS_9)) {
        if (!m_CastShadow) {
            return;
        }
    } else if (type != CalcViewArg::TYPE_PERA_SHADOW) {
        return;
    }
    for (s32 i = 0; i < m_InstanceCount; i++) {
        const Instance& instance = m_Instances[i];
        if (!instance.m_Visible) {
            continue;
        }
        nn::g3d::Sphere sphere;
        sphere.Transform(m_InstanceSets[instance.m_Set].m_Bounds,
                         reinterpret_cast<const nn::util::MatrixRowMajor4x3fType&>(instance.m_Mtx));
        nn::g3d::Aabb box;
        box.min._v[0] = sphere.center._v[0] - sphere.radius;
        box.min._v[1] = sphere.center._v[1] - sphere.radius;
        box.min._v[2] = sphere.center._v[2] - sphere.radius;
        box.max._v[0] = sphere.center._v[0] + sphere.radius;
        box.max._v[1] = sphere.center._v[1] + sphere.radius;
        box.max._v[2] = sphere.center._v[2] + sphere.radius;
        if (box.min._v[1] < -500.0f) {
            continue;
        }
        const_cast<CalcViewArg*>(arg)->addBox(box);
    }
}

/** Nothing to do: the instances are drawn with their own shape setup and materials. */
void ExtObj::setupShape(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {}

/** Nothing to bind: draw binds each instance set's own materials. */
void ExtObj::bindMaterial(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {}

/** `size` rounded up to a multiple of `alignment`. */
static inline size_t AlignUp(size_t size, size_t alignment) {
    return (size + alignment - 1) & -alignment;
}

/** Names a model as RenderObj's constructor does ("<noname>" for none). */
static inline void SetName(ExtObj* model, const char* name) {
    nn::util::Strlcpy(model->m_Name, name != nullptr ? name : "<noname>", static_cast<int>(sizeof(model->m_Name)));
}

/** Whether the extra shaders' archive has shading model `name`. */
static inline bool HasExtShadingModel(const char* name) {
    nn::g3d::ResShaderArchive* archive = g_Manager->m_ShaderLibrary->find("ext");
    return archive != nullptr && archive->FindShadingModel(name) != nullptr;
}

/**
 * Takes the model's file, makes the instance sets with their matrix buffers and animations, and the
 * rasterizer states of the extra passes.
 */
ExtObj::ExtObj(void* sceneData, SceneObj* scene, const InitArg& arg)
    : DefaultObj(*static_cast<Manager*>(sceneData), scene, reinterpret_cast<const DefaultObj::CreateArg&>(arg)),
      m_InstanceMax(arg.m_InstanceMax),
      m_SetCount(arg.m_SetCount),
      m_InstanceCount(0),
      m_OpaqueMaterials(0),
      m_HiddenMaterials(0),
      m_IsLot(arg.m_IsLot),
      m_EmissionScale(1.0f) {
    SetName(this, (std::string("ExtObj:") + m_Name).c_str());

    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_CullBackRasterizer.Initialize(&g_Manager->m_Device, info);
    }
    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_None);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_CullNoneRasterizer.Initialize(&g_Manager->m_Device, info);
    }

    m_ShadowShader = std::make_shared<Shader>("ext", "chara_pera_shadow");
    m_ShadowShader->m_IsFresh = false;
    m_ShadowShader->selectProgram();
    m_PeraShadowShader = std::make_shared<Shader>("ext", "chara_pera_pera_shadow");
    m_PeraShadowShader->m_IsFresh = false;
    m_PeraShadowShader->selectProgram();

    // Each material's shading model has a counterpart in "ext", with a translucent and a depth form;
    // without one it is drawn as the characters' paper.
    for (s32 i = 0; i < m_G3dModel.GetMaterialCount(); i++) {
        std::string archive = m_Materials[i]->getShaderArchiveName();
        std::string model = m_Materials[i]->getShadingModelName();
        std::string baseName = archive + "_" + model;
        std::string translucentName = archive + "_" + model + "_translucent";
        std::string depthName = archive + "_" + model + "_depth";
        if (!HasExtShadingModel(translucentName.c_str())) {
            translucentName = baseName;
        }
        if (!HasExtShadingModel(depthName.c_str())) {
            depthName = baseName;
        }
        if (!HasExtShadingModel(baseName.c_str())) {
            baseName = "chara_pera";
            translucentName = "chara_pera_translucent";
            depthName = "chara_pera_depth";
        }

        std::shared_ptr<Shader> baseShader = std::make_shared<Shader>("ext", baseName.c_str());
        std::shared_ptr<Shader> translucentShader = std::make_shared<Shader>("ext", translucentName.c_str());
        std::shared_ptr<Shader> depthShader = std::make_shared<Shader>("ext", depthName.c_str());
        const nn::g3d::ResShaderAssign* assign = m_G3dModel.GetResource()->GetMaterial(i)->GetShaderAssign();
        for (s32 j = 0; j < assign->GetShaderOptionCount(); j++) {
            baseShader->addOption(assign->GetShaderOptionName(j), std::atoi(assign->GetShaderOptionValue(j)));
            translucentShader->addOption(assign->GetShaderOptionName(j), std::atoi(assign->GetShaderOptionValue(j)));
            depthShader->addOption(assign->GetShaderOptionName(j), std::atoi(assign->GetShaderOptionValue(j)));
        }
        baseShader->m_IsFresh = false;
        baseShader->selectProgram();
        translucentShader->m_IsFresh = false;
        translucentShader->selectProgram();
        depthShader->m_IsFresh = false;
        depthShader->selectProgram();
        m_BaseShaders.emplace_back(baseShader);
        m_InstanceShaders.emplace_back(translucentShader);
        m_AltShaders.emplace_back(depthShader);
    }

    m_Instances.reset(new Instance[m_InstanceMax]());
    for (s32 i = 0; i < m_InstanceMax; i++) {
        Instance& instance = m_Instances[i];
        instance.m_Mtx = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
        instance.m_Set = 0;
        instance.m_Visible = true;
        instance.m_Alpha = 1.0f;
    }

    // The memory of one set, for one of the two buffers of each block.
    nn::gfx::Device* device = &m_Manager->m_Device;
    nn::g3d::SkeletonObj* skeleton = m_G3dModel.GetSkeleton();
    size_t memorySize = AlignUp(skeleton->GetMtxBlockSize(), skeleton->GetBlockBufferAlignment(device)) + 0x10000;
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        memorySize += AlignUp(0x100, m_G3dModel.GetShape(i)->GetBlockBufferAlignment(device));
    }
    for (s32 i = 0; i < m_G3dModel.GetMaterialCount(); i++) {
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        memorySize += AlignUp(material->GetMaterialBlockSize(), material->GetBlockBufferAlignment(device));
    }

    for (s32 i = 0; i < m_G3dModel.GetMaterialCount(); i++) {
        std::string archive = m_Materials[i]->getShaderArchiveName();
        std::string model = m_Materials[i]->getShadingModelName();
        if (archive == "forward" && model == "base") {
            m_HiddenMaterials |= 1ULL << i;
        }
        if (archive == "chara" && model == "kag") {
            if (m_Materials[i]->getDrawType() == ModelMaterial::DRAW_TYPE_OPAQUE) {
                m_OpaqueMaterials |= 1ULL << i;
            }
            m_HiddenMaterials |= 1ULL << i;
        }
    }

    Manager* manager = m_Manager;
    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = nullptr;
    memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
    memoryArg.m_Size = AlignUp(memorySize, 0x100) * 2 * m_SetCount;
    GpuMemory* memory = new GpuMemory(manager, memoryArg);
    manager->addGpuMemory(memory);
    m_InstanceMemory = memory;

    for (s32 i = 0; i < m_SetCount; i++) {
        InstanceSet set;
        ModelAnimSet::CreateArg animArg;
        animArg.m_Model = this;
        animArg.m_ResFile = m_G3dFile;
        set.m_AnimSet.reset(new ModelAnimSet(animArg));
        set.m_AnimSet->m_Timer = &sys::time::g_TimeManager->m_Timers[4];
        set.m_Matrices.reset(new UniformBuffer());
        set.m_Matrices->initialize(m_InstanceMemory, 0x10000);
        if (skeleton->GetMtxBlockSize() != 0) {
            set.m_SkeletonBlock.reset(new UniformBuffer());
            set.m_SkeletonBlock->initialize(m_InstanceMemory, skeleton->GetMtxBlockSize());
        }
        set.m_ShapeBlocks.reset(new UniformBuffer[m_G3dModel.GetShapeCount()]());
        for (s32 j = 0; j < m_G3dModel.GetShapeCount(); j++) {
            set.m_ShapeBlocks[j].initialize(m_InstanceMemory, 0x100);
        }
        set.m_ShapeBounds.reset(new nn::util::Float4[m_G3dModel.GetShapeCount()]);
        set.m_MaterialBlocks.reset(new UniformBuffer[m_G3dModel.GetMaterialCount()]());
        for (s32 j = 0; j < m_G3dModel.GetMaterialCount(); j++) {
            set.m_MaterialBlocks[j].initialize(m_InstanceMemory, m_G3dModel.GetMaterial(j)->GetMaterialBlockSize());
        }
        set.m_ShapeVisible.reset(new bool[m_G3dModel.GetShapeCount()]());
        // FAKE: __builtin_assume makes no code; the heap manager is read before the materials are counted.
        __builtin_assume(mem::g_Manager != nullptr);
        set.m_Textures.reset(new std::vector<nn::g3d::TextureRef>[m_G3dModel.GetMaterialCount()]());
        set.m_Samplers.reset(new std::vector<InstanceSet::SamplerRef>[m_G3dModel.GetMaterialCount()]());
        set.m_ShadowCount = 0;
        set.m_First = 0;
        set.m_Count = 0;
        set.m_PlayAnime = false;
        m_InstanceSets.push_back(std::move(set));
    }
}

ExtObj::InstanceSet::~InstanceSet() = default;

/** Finalizes the rasterizer states and buffers, frees the instances and the sets. */
ExtObj::~ExtObj() {
    for (InstanceSet& set : m_InstanceSets) {
        set.m_Matrices->finalize();
        if (set.m_SkeletonBlock != nullptr) {
            set.m_SkeletonBlock->finalize();
        }
        for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
            set.m_ShapeBlocks[i].finalize();
        }
        for (s32 i = 0; i < m_G3dModel.GetMaterialCount(); i++) {
            set.m_MaterialBlocks[i].finalize();
        }
    }
    m_InstanceMemory->destroy();
    Manager* manager = g_Manager;
    m_CullBackRasterizer.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_CullNoneRasterizer.Finalize(&manager->m_Device);
}

/** Starts an animation that ended again. */
static inline void RewindAnim(ModelAnim* anim) {
    if (anim->m_FrameCtrl != nullptr) {
        anim->setFrame(0.0f);
    }
}

/** Maps the buffer in use of `block`. */
static inline void* MapCurrent(UniformBuffer& block) {
    return block.m_Buffers[block.m_Current].m_Buffer.Map();
}

/** Sampler `samplerIndex` of `material` with its descriptor slot. */
static inline ExtObj::InstanceSet::SamplerRef GetSampler(const nn::g3d::ResMaterial* material, s32 samplerIndex) {
    ExtObj::InstanceSet::SamplerRef ref;
    ref.m_Slot = material->GetSamplerSlot(samplerIndex);
    ref.m_Sampler = &material->GetSamplerArray()[samplerIndex];
    return ref;
}

/** Flushes and unmaps the buffer in use of `block`. */
static inline void UnmapCurrent(UniformBuffer& block) {
    s32 current = block.m_Current;
    size_t size = block.m_Size;
    nn::gfx::Buffer& buffer = block.m_Buffers[current].m_Buffer;
    buffer.FlushMappedRange(0, size);
    buffer.Unmap();
}

/** The material block of calculation buffer `bufferIndex`, or null without one. */
static inline const nn::gfx::Buffer* GetMaterialBlock(const nn::g3d::MaterialObj* material, s32 bufferIndex) {
    return material->GetMaterialBlockArray() != nullptr ? material->GetMaterialBlock(bufferIndex) : nullptr;
}

/** Places the instances of every set and updates their animations and matrices. */
void ExtObj::calcWorld() {
    m_Srt->update();
    m_CalcBufferIndex = 1 - m_CalcBufferIndex;

    std::bitset<512> activeSets;
    for (s32 i = 0; i < m_InstanceCount; i++) {
        activeSets.set(m_Instances[i].m_Set);
    }

    std::vector<s32> opaqueInstances;
    std::vector<s32> translucentInstances;
    opaqueInstances.reserve(m_InstanceCount);
    translucentInstances.reserve(m_InstanceCount);

    size_t setIdx = 0;
    for (auto it = m_InstanceSets.begin(), end = m_InstanceSets.end(); it != end; ++it, ++setIdx) {
        InstanceSet& set = *it;
        if (!activeSets.test(setIdx)) {
            set.m_ShadowCount = 0;
            set.m_First = 0;
            set.m_Count = 0;
            set.m_AnimSet->calc();
            if (!set.m_PlayAnime) {
                ModelAnim* anim = set.m_AnimSet->m_Anims[0].get();
                if (anim != nullptr && anim->isEnd()) {
                    RewindAnim(anim);
                }
            }
            continue;
        }

        m_G3dModel.GetSkeleton()->ClearLocalMtx();
        m_G3dModel.ClearBoneVisibility();
        m_G3dModel.ClearMatVisibility();

        ModelAnimSet* animSet = set.m_AnimSet.get();
        for (size_t i = 0; i < animSet->m_Anims.size(); i++) {
            if (ModelAnim* anim = animSet->m_Anims[i].get()) {
                anim->calc();
            }
        }
        animSet->m_SkeletalBlend->calculate();
        ModelAnimSet* appliedSet = set.m_AnimSet.get();
        for (const std::unique_ptr<gfx::anim::Anim>& animSlot : appliedSet->m_Anims) {
            ModelAnim* anim = animSlot.get();
            if (anim != nullptr) {
                anim->applyModelAnims();
            }
        }
        appliedSet->m_SkeletalBlend->applyTo();
        set.m_AnimSet->calc();

        if (!set.m_PlayAnime) {
            ModelAnim* anim = set.m_AnimSet->m_Anims[0].get();
            // FAKE: the last test is always true; it keeps the null test inside RewindAnim.
            if (anim != nullptr && anim->isEnd() &&
                !__builtin_constant_p(reinterpret_cast<uintptr_t>(anim->m_FrameCtrl))) {
                RewindAnim(anim);
            }
        }

        for (s32 matIdx = 0; matIdx < m_G3dModel.GetMaterialCount(); matIdx++) {
            nn::g3d::MaterialObj* mat = m_G3dModel.GetMaterial(matIdx);
            const nn::g3d::ResDic* dic = mat->GetResource()->GetShaderParamDic();
            if (dic == nullptr) {
                continue;
            }
            s32 paramIdx = dic->FindIndex("emission");
            if (paramIdx < 0) {
                continue;
            }
            nn::util::Float3 val = util::GetSourceParam<nn::util::Float3>(mat, paramIdx);
            val.x *= m_EmissionScale;
            *static_cast<nn::util::Float3*>(mat->EditShaderParam(paramIdx)) = val;
        }

        m_G3dModel.CalculateWorld(m_Srt->m_WorldMatrix);
        m_G3dModel.CalculateBounding(0);
        m_G3dModel.CalculateSkeleton(m_CalcBufferIndex);
        m_G3dModel.CalculateMaterial(m_CalcBufferIndex);
        m_G3dModel.CalculateShape(m_CalcBufferIndex);

        set.m_Bounds = *m_G3dModel.GetBounding();

        if (set.m_SkeletonBlock != nullptr) {
            nn::g3d::SkeletonObj* skel = m_G3dModel.GetSkeleton();
            set.m_SkeletonBlock->m_Current ^= 1;
            if (void* dst = MapCurrent(*set.m_SkeletonBlock)) {
                const void* src = const_cast<nn::gfx::Buffer*>(skel->GetMtxBlock(m_CalcBufferIndex))->Map();
                std::memcpy(dst, src, skel->GetMtxBlockSize());
                UnmapCurrent(*set.m_SkeletonBlock);
            }
        }

        for (s32 shapeIdx = 0; shapeIdx < m_G3dModel.GetShapeCount(); shapeIdx++) {
            nn::g3d::ShapeObj* shape = m_G3dModel.GetShape(shapeIdx);
            set.m_ShapeBlocks[shapeIdx].m_Current ^= 1;
            if (void* dst = MapCurrent(set.m_ShapeBlocks[shapeIdx])) {
                const void* src = const_cast<nn::gfx::Buffer*>(shape->GetShapeBlock(m_CalcBufferIndex))->Map();
                std::memcpy(dst, src, 0x100);
                UnmapCurrent(set.m_ShapeBlocks[shapeIdx]);
            }
            float32x4_t center = shape->GetBounding()->center._v;
            vst1q_f32(&set.m_ShapeBounds[shapeIdx].x, center);
        }

        for (s32 matIdx = 0; matIdx < m_G3dModel.GetMaterialCount(); matIdx++) {
            nn::g3d::MaterialObj* mat = m_G3dModel.GetMaterial(matIdx);
            set.m_MaterialBlocks[matIdx].m_Current ^= 1;
            if (void* dst = MapCurrent(set.m_MaterialBlocks[matIdx])) {
                if (mat->IsBlockBufferValid()) {
                    const void* src = const_cast<nn::gfx::Buffer*>(GetMaterialBlock(mat, m_CalcBufferIndex))->Map();
                    std::memcpy(dst, src, mat->GetMaterialBlockSize());
                    UnmapCurrent(set.m_MaterialBlocks[matIdx]);
                }
            }
        }

        s32 shapeCount = m_G3dModel.GetShapeCount();
        for (s32 shapeIdx = 0; shapeIdx < shapeCount; shapeIdx++) {
            const nn::g3d::ResShape* resShape = m_G3dModel.GetShape(shapeIdx)->GetResource();
            bool visible = false;
            if (m_G3dModel.IsMatVisible(resShape->GetMaterialIndex())) {
                visible = m_G3dModel.IsBoneVisible(resShape->GetBoneIndex());
            }
            set.m_ShapeVisible[shapeIdx] = visible;
        }

        for (s32 matIdx = 0; matIdx < m_G3dModel.GetMaterialCount(); matIdx++) {
            set.m_Textures[matIdx].clear();
            set.m_Samplers[matIdx].clear();
            nn::g3d::MaterialObj* mat = m_G3dModel.GetMaterial(matIdx);
            for (s32 texIdx = 0; texIdx < mat->GetResource()->GetTextureCount(); texIdx++) {
                set.m_Textures[matIdx].push_back(mat->GetTexture(texIdx));
            }
            for (s32 smpIdx = 0; smpIdx < mat->GetResource()->GetSamplerCount(); smpIdx++) {
                set.m_Samplers[matIdx].push_back(GetSampler(mat->GetResource(), smpIdx));
            }
        }

        set.m_Matrices->m_Current ^= 1;
        set.m_ShadowCount = 0;
        set.m_First = 0;
        set.m_Count = 0;
        float32x4x4_t* matrices = static_cast<float32x4x4_t*>(MapCurrent(*set.m_Matrices));
        if (matrices == nullptr) {
            continue;
        }

        opaqueInstances.clear();
        translucentInstances.clear();
        for (s32 i = 0; i < m_InstanceCount; i++) {
            const Instance& inst = m_Instances[i];
            if (setIdx != static_cast<u32>(inst.m_Set) || !inst.m_Visible) {
                continue;
            }
            f32 alpha = inst.m_Alpha;
            if (alpha <= 0.0f) {
                continue;
            }
            if (const nn::g3d::Sphere* bounds = m_G3dModel.GetBounding()) {
                nn::g3d::Sphere worldSphere;
                worldSphere.Transform(*bounds,
                                      reinterpret_cast<const nn::util::MatrixRowMajor4x3fType&>(inst.m_Mtx));
                if (!m_Scene->m_Camera->m_RenderView.TestIntersection(worldSphere)) {
                    continue;
                }
            }
            if (alpha < 1.0f) {
                translucentInstances.emplace_back(i);
            } else {
                opaqueInstances.emplace_back(i);
            }
        }

        for (s32 idx : opaqueInstances) {
            nn::util::MatrixStore(reinterpret_cast<nn::util::FloatColumnMajor4x3*>(&matrices[set.m_ShadowCount]),
                                  m_Instances[idx].m_Mtx);
            reinterpret_cast<f32*>(&matrices[set.m_ShadowCount])[12] = m_Instances[idx].m_Alpha;
            set.m_ShadowCount++;
            set.m_First++;
        }

        for (s32 idx : translucentInstances) {
            nn::util::MatrixStore(reinterpret_cast<nn::util::FloatColumnMajor4x3*>(&matrices[set.m_ShadowCount]),
                                  m_Instances[idx].m_Mtx);
            reinterpret_cast<f32*>(&matrices[set.m_ShadowCount])[12] = m_Instances[idx].m_Alpha;
            set.m_ShadowCount++;
            set.m_Count++;
        }

        UnmapCurrent(*set.m_Matrices);
    }
}

namespace {

/** Sets the depth test's function: in the state's own bits, or through the driver. */
inline void setDepthFunc(NVNdepthStencilState* state, NVNdepthFunc func) {
    if (nvnPrivate0) {
        u32* data = reinterpret_cast<u32*>(state);
        *data = (*data & ~0xf0u) | (static_cast<u32>(func) << 4);
    } else {
        pfnc_nvnDepthStencilStateSetDepthFunc(state, func);
    }
}

/** Turns the depth writes on or off: in the state's own bits, or through the driver. */
inline void setDepthWriteEnable(NVNdepthStencilState* state, NVNboolean enable) {
    if (nvnPrivate0) {
        u32* data = reinterpret_cast<u32*>(state);
        if (enable) {
            *data |= 2u;
        } else {
            *data &= ~2u;
        }
    } else {
        pfnc_nvnDepthStencilStateSetDepthWriteEnable(state, enable);
    }
}

/** Turns the depth test on or off: in the state's own bits, or through the driver. */
inline void setDepthTestEnable(NVNdepthStencilState* state, NVNboolean enable) {
    if (nvnPrivate0) {
        u32* data = reinterpret_cast<u32*>(state);
        if (enable) {
            *data |= 1u;
        } else {
            *data &= ~1u;
        }
    } else {
        pfnc_nvnDepthStencilStateSetDepthTestEnable(state, enable);
    }
}

}  // namespace

/** Draws the instances; a lot of them is drawn in two passes, the depth first. */
void ExtObj::draw(CommandBuffer& buffer) {
    if (!m_IsLot) {
        drawInstances(buffer, 0);
        return;
    }

    NVNchannelMaskState colorState;
    nvnChannelMaskStateSetDefaults(&colorState);
    for (s32 i = 0; i < 8; i++) {
        nvnChannelMaskStateSetChannelMask(&colorState, i, 0, 0, 0, 0);
    }
    nvnCommandBufferBindChannelMaskState(buffer.current().GetNvnCommandBuffer(), &colorState);

    NVNdepthStencilState dsState;
    nvnDepthStencilStateSetDefaults(&dsState);
    setDepthFunc(&dsState, NVN_DEPTH_FUNC_LESS);
    setDepthWriteEnable(&dsState, 1);
    setDepthTestEnable(&dsState, 1);
    nvnCommandBufferBindDepthStencilState(buffer.current().GetNvnCommandBuffer(), &dsState);

    drawInstances(buffer, 1);

    nvnChannelMaskStateSetDefaults(&colorState);
    nvnCommandBufferBindChannelMaskState(buffer.current().GetNvnCommandBuffer(), &colorState);

    nvnDepthStencilStateSetDefaults(&dsState);
    setDepthFunc(&dsState, NVN_DEPTH_FUNC_EQUAL);
    setDepthWriteEnable(&dsState, 0);
    setDepthTestEnable(&dsState, 1);
    nvnDepthStencilStateSetStencilTestEnable(&dsState, 1);
    nvnDepthStencilStateSetStencilOp(&dsState, NVN_FACE_FRONT_AND_BACK, NVN_STENCIL_OP_KEEP, NVN_STENCIL_OP_KEEP,
                                     NVN_STENCIL_OP_REPLACE);
    nvnCommandBufferSetStencilValueMask(buffer.current().GetNvnCommandBuffer(), NVN_FACE_FRONT_AND_BACK, 0x40);
    nvnCommandBufferSetStencilMask(buffer.current().GetNvnCommandBuffer(), NVN_FACE_FRONT_AND_BACK, 0xff);
    nvnCommandBufferSetStencilRef(buffer.current().GetNvnCommandBuffer(), NVN_FACE_FRONT_AND_BACK, 0x40);
    nvnCommandBufferBindDepthStencilState(buffer.current().GetNvnCommandBuffer(), &dsState);

    drawInstances(buffer, 0);

    nvnDepthStencilStateSetDefaults(&dsState);
    setDepthFunc(&dsState, NVN_DEPTH_FUNC_LESS);
    setDepthWriteEnable(&dsState, 1);
    setDepthTestEnable(&dsState, 1);
    nvnCommandBufferBindDepthStencilState(buffer.current().GetNvnCommandBuffer(), &dsState);
}

/** Draws every visible instance with shader `shaderType`. */
void ExtObj::drawInstances(CommandBuffer& buffer, u32 shaderType) {
    buffer.current().SetRasterizerState(&m_CullNoneRasterizer);
    s32 prevMatIndex = -1;
    bool prevCullNone = true;
    const void* prevProgram = nullptr;
    for (const InstanceSet& set : m_InstanceSets) {
        if (set.m_First < 1) {
            continue;
        }
        set.m_Matrices->bindVertexPixel(buffer, 9, 0x10000);

        const nn::g3d::SkeletonObj* skeleton = m_G3dModel.GetSkeleton();
        if (skeleton->GetMtxBlockSize() != 0) {
            nvnCommandBufferBindUniformBuffer(
                buffer.currentNvn(), 0, 5,
                nvnBufferGetAddress(
                    set.m_SkeletonBlock->m_Buffers[set.m_SkeletonBlock->m_Current].m_Buffer.GetNvnBuffer()),
                skeleton->GetMtxBlockSize());
        }

        s32 shapeCount = m_G3dModel.GetShapeCount();
        for (s32 shapeIndex = 0; shapeIndex < shapeCount; shapeIndex++) {
            switch (m_Shapes[shapeIndex]->m_DrawPass) {
            case Shape::DRAW_PASS_STENCIL_ELLIPSE:
            case Shape::DRAW_PASS_STENCIL_BOX:
            case Shape::DRAW_PASS_STENCIL_CIRCLE:
            case Shape::DRAW_PASS_STENCIL_RICH_BOX:
            case Shape::DRAW_PASS_POINT_SHADOW:
            case Shape::DRAW_PASS_SUN_POINT_SHADOW:
            case Shape::DRAW_PASS_SHADOWS:
            case Shape::DRAW_PASS_SHADOW_10:
            case Shape::DRAW_PASS_SHADOW_11:
                continue;
            }
            if (!set.m_ShapeVisible[shapeIndex]) {
                continue;
            }
            s32 matIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
            if ((m_HiddenMaterials & (1ULL << matIndex)) != 0) {
                continue;
            }
            if (prevMatIndex != matIndex) {
                // FAKE: the two members are chosen by their offsets, through values that FAKE_VALUE hides; no
                // effect on the result.
                std::vector<std::shared_ptr<Shader>> ExtObj::* altShaders = &ExtObj::m_AltShaders;
                u32 type = shaderType;
                FAKE_VALUE2_VOLATILE(type, altShaders);
                bool alt = (type & 1) != 0;
                // FAKE: __builtin_assume makes no code; it decides how the condition is tested.
                __builtin_assume(alt || (shaderType & 1) == 0);
                std::vector<std::shared_ptr<Shader>> ExtObj::* shaders =
                    alt ? altShaders : &ExtObj::m_BaseShaders;
                const std::shared_ptr<Shader>* shader = &(this->*shaders)[matIndex];
                if (prevProgram != (*shader)->m_Program) {
                    (*shader)->load(buffer.current());
                    prevProgram = (*shader)->m_Program;
                }
                bool isCullNone = (m_Materials[matIndex]->m_CullMode == ModelMaterial::CULL_NONE);
                if (prevCullNone != isCullNone) {
                    buffer.current().SetRasterizerState(isCullNone ? &m_CullNoneRasterizer : &m_CullBackRasterizer);
                    prevCullNone = isCullNone;
                }
                prevMatIndex = matIndex;
            }
            nvnCommandBufferBindUniformBuffer(
                buffer.currentNvn(), 0, 7,
                nvnBufferGetAddress(
                    set.m_ShapeBlocks[shapeIndex].m_Buffers[set.m_ShapeBlocks[shapeIndex].m_Current].m_Buffer.GetNvnBuffer()),
                0x100);

            s32 blockIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
            m_Manager->m_Renderer->bindMaterialBlock(buffer, *m_G3dModel.GetMaterial(blockIndex),
                                                     set.m_MaterialBlocks[blockIndex]);

            bindInstanceTextures(buffer, shapeIndex, &set);

            Shape* shape = m_Shapes[shapeIndex];
            nn::gfx::CommandBuffer& commands = buffer.current();
            commands.SetVertexState(&shape->m_VertexState);
            s32 vbCount = shape->m_VertexBufferCount;
            NVNcommandBuffer* nvnCommands = commands.GetNvnCommandBuffer();
            for (s32 i = 0; i < vbCount; i++) {
                nvnCommandBufferBindVertexBuffer(nvnCommands, i, shape->m_VertexBufferAddresses[i],
                                                 shape->m_VertexBufferSizes[i]);
            }
            const nn::g3d::ResMesh* mesh = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMesh(0);
            mesh->Draw(&buffer.current(), 0, mesh->GetSubMeshCount(), set.m_First);
        }
    }
    buffer.current().SetRasterizerState(&m_CullNoneRasterizer);
}

/** Binds the textures and samplers of shape `shapeIndex`'s material that `set` replaces. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void ExtObj::bindInstanceTextures(CommandBuffer& buffer, s32 shapeIndex,
                                                            const InstanceSet* set) const {
    const nn::g3d::ResShape* resShape = m_G3dModel.GetShape(shapeIndex)->GetResource();
    u16 matIndex = resShape->GetMaterialIndex();
    const std::unique_ptr<ModelMaterial>& mat =
        m_Materials.std::vector<std::unique_ptr<ModelMaterial>>::operator[](matIndex);
    const Shader* shader = mat->m_Shaders[0].get();
    s32 samplerCount = shader->m_ShadingModel->GetSamplerCount();
    const nn::g3d::ResShaderProgram* program = shader->m_Program;
    for (s32 i = 0; i < samplerCount; i++) {
        s32 slot = mat->m_SamplerSlots[i];
        if (slot < 0) {
            continue;
        }
        nn::gfx::DescriptorSlot textureSlot = set->m_Textures[matIndex][slot].descriptorSlot;
        nn::gfx::DescriptorSlot samplerSlot = set->m_Samplers[matIndex][slot].m_Slot;
        const auto& extraMap = m_ExtraSamplers[matIndex];
        auto found = extraMap.find(i);
        if (found != extraMap.end()) {
            const ExtraSampler* entry = found->second.get();
            samplerSlot.ToData()->value = static_cast<u64>(entry->m_Slots[entry->m_LevelSlots[entry->m_DefaultIndex]]);
        }
        // FAKE: the texture's slot is copied at the call.
        util::SetTextureAndSampler(&buffer.current(), nn::gfx::DescriptorSlot(textureSlot), samplerSlot, program, i);
    }
}

/** Draws every shape with shader `shaderType`. */
void ExtObj::drawShapes(CommandBuffer& buffer, ModelShaderType shaderType) const {
    (shaderType != MODEL_SHADER_PERA_SHADOW ? m_ShadowShader : m_PeraShadowShader)->m_Program->Load(&buffer.current());
    for (const InstanceSet& set : m_InstanceSets) {
        if (set.m_ShadowCount < 1) {
            continue;
        }
        set.m_Matrices->bindVertexPixel(buffer, 9, 0x10000);

        s32 shapeCount = m_G3dModel.GetShapeCount();
        for (s32 shapeIndex = 0; shapeIndex < shapeCount; shapeIndex++) {
            const nn::g3d::ShapeObj* shapeObj = m_G3dModel.GetShape(shapeIndex);
            // Only the shapes of passes 1, 7, 8 and 9 cast the shadow.
            if (!IsShadowDrawPass(m_Shapes[shapeIndex]->m_DrawPass)) {
                continue;
            }
            if (!set.m_ShapeVisible[shapeIndex]) {
                continue;
            }
            bool isCulled = (m_Materials[shapeObj->GetResource()->GetMaterialIndex()]->m_CullMode !=
                             ModelMaterial::CULL_NONE);
            buffer.current().SetRasterizerState(isCulled ? &m_CullBackRasterizer : &m_CullNoneRasterizer);

            const nn::g3d::SkeletonObj* skeleton = m_G3dModel.GetSkeleton();
            if (skeleton->GetMtxBlockSize() != 0) {
                nvnCommandBufferBindUniformBuffer(
                    buffer.currentNvn(), 0, 5,
                    nvnBufferGetAddress(
                        set.m_SkeletonBlock->m_Buffers[set.m_SkeletonBlock->m_Current].m_Buffer.GetNvnBuffer()),
                    skeleton->GetMtxBlockSize());
            }
            nvnCommandBufferBindUniformBuffer(
                buffer.currentNvn(), 0, 7,
                nvnBufferGetAddress(
                    set.m_ShapeBlocks[shapeIndex].m_Buffers[set.m_ShapeBlocks[shapeIndex].m_Current].m_Buffer.GetNvnBuffer()),
                0x100);

            s32 matIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
            m_Manager->m_Renderer->bindMaterialBlock(buffer, *m_G3dModel.GetMaterial(matIndex), set.m_MaterialBlocks[matIndex]);

            bindInstanceTextures(buffer, shapeIndex, &set);

            Shape* shape = m_Shapes[shapeIndex];
            nn::gfx::CommandBuffer& commands = buffer.current();
            commands.SetVertexState(&shape->m_VertexState);
            s32 vbCount = shape->m_VertexBufferCount;
            NVNcommandBuffer* nvnCommands = commands.GetNvnCommandBuffer();
            for (s32 i = 0; i < vbCount; i++) {
                nvnCommandBufferBindVertexBuffer(nvnCommands, i, shape->m_VertexBufferAddresses[i],
                                                 shape->m_VertexBufferSizes[i]);
            }
            const nn::g3d::ResMesh* mesh = shapeObj->GetResource()->GetMesh(0);
            mesh->Draw(&buffer.current(), 0, mesh->GetSubMeshCount(), set.m_ShadowCount);
        }
    }
}

/** Draws shape `shapeIndex` of instance `index` of `set`. */
void ExtObj::drawInstance(CommandBuffer& buffer, s32 shapeIndex, const InstanceSet* set, s32 index) const {
    m_Manager->m_Renderer->clearDrawCache();

    set->m_Matrices->bindVertexPixel(buffer, 9, 0x10000);

    const nn::g3d::SkeletonObj* skeleton = m_G3dModel.GetSkeleton();
    if (skeleton->GetMtxBlockSize() != 0) {
        nvnCommandBufferBindUniformBuffer(
            buffer.currentNvn(), 0, 5,
            nvnBufferGetAddress(
                set->m_SkeletonBlock->m_Buffers[set->m_SkeletonBlock->m_Current].m_Buffer.GetNvnBuffer()),
            skeleton->GetMtxBlockSize());
    }

    m_InstanceShaders[m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex()]->m_Program->Load(
        &buffer.current());

    nvnCommandBufferBindUniformBuffer(
        buffer.currentNvn(), 0, 7,
        nvnBufferGetAddress(
            set->m_ShapeBlocks[shapeIndex].m_Buffers[set->m_ShapeBlocks[shapeIndex].m_Current].m_Buffer.GetNvnBuffer()),
        0x100);

    s32 matIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    m_Manager->m_Renderer->bindMaterialBlock(buffer, *m_G3dModel.GetMaterial(matIndex), set->m_MaterialBlocks[matIndex]);

    bindInstanceTextures(buffer, shapeIndex, set);

    Shape* shape = m_Shapes[shapeIndex];
    nn::gfx::CommandBuffer& commands = buffer.current();
    commands.SetVertexState(&shape->m_VertexState);
    s32 vbCount = shape->m_VertexBufferCount;
    NVNcommandBuffer* nvn = commands.GetNvnCommandBuffer();
    for (s32 i = 0; i < vbCount; i++) {
        nvnCommandBufferBindVertexBuffer(nvn, i, shape->m_VertexBufferAddresses[i], shape->m_VertexBufferSizes[i]);
    }
    const nn::g3d::ResMesh* mesh = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMesh(0);
    mesh->Draw(&buffer.current(), 0, mesh->GetSubMeshCount(), 1, index);

    m_Manager->m_Renderer->clearDrawCache();
}

}  // namespace models
}  // namespace gfx
