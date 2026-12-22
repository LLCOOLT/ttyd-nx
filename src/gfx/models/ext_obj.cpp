// gfx::models::ExtObj.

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
#include "gfx/util/texture.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_Vector.h"

extern "C" {
extern void (*pfnc_nvnCommandBufferBindVertexBuffer)(NVNcommandBuffer* commandBuffer, int index,
                                                     NVNbufferAddress buffer, unsigned long size);  // 0x7102501f40
inline void nvnCommandBufferBindVertexBuffer(NVNcommandBuffer* commandBuffer, int index, NVNbufferAddress buffer,
                                             unsigned long size) {
    pfnc_nvnCommandBufferBindVertexBuffer(commandBuffer, index, buffer, size);
}
}

namespace gfx {
namespace models {

static_assert(offsetof(ExtObj, m_InstanceSets) == 0xa28, "");

// Whether a shape of draw pass `drawPass` (Shape::m_DrawPass) is left to a pass of its own.
static bool IsExtraDrawPass(u32 drawPass) {
    switch (drawPass) {
    case 2: case 3: case 4: case 5: case 6: case 7: case 9: case 10: case 11:
        return true;
    default:
        return false;
    }
}

// Whether a shape of draw pass `drawPass` casts a shadow.
static bool IsShadowDrawPass(u32 drawPass) {
    switch (drawPass) {
    case 1: case 7: case 8: case 9:
        return true;
    default:
        return false;
    }
}

// The point `v` transformed by the rows of `m` (nn::util::neon::VectorTransform with whole-vector
// multiplies, which gives main's operand order).
static inline float32x4_t TransformPoint(float32x4_t v, const float32x4x4_t& m) {
    float32x4_t r = vmulq_f32(vdupq_laneq_f32(v, 0), m.val[0]);
    r = vfmaq_f32(r, m.val[1], vdupq_laneq_f32(v, 1));
    r = vfmaq_f32(r, m.val[2], vdupq_laneq_f32(v, 2));
    return vaddq_f32(m.val[3], r);
}

// 0x7100941844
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
    if (type == 9) {
        {
            element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<ExtObj*>(this)->draw(buffer);
            };
            element::ElementArg arg;
            arg.m_Name = m_Name;
            arg.m_CollectType = 1;
            arg.m_Pass = 0;
            arg.m_Priority = 0x40;
            arg.m_Flags = m_ReflectionFlags;
            arg.m_Depth = m_ElementDepth;
            manager.add(std::move(draw), arg);
        }
        // FAKE: the two loops build their elements' arguments in one buffer, and the two addresses are
        // formed ahead of the loops (the assumptions are no code): main keeps them in registers over both.
        alignas(element::ElementArg) u8 argBuffer[sizeof(element::ElementArg)];
        element::ElementArg* instanceArg = reinterpret_cast<element::ElementArg*>(argBuffer);
        auto setIt = m_InstanceSets.begin();
        auto setEnd = m_InstanceSets.end();
        __builtin_assume_aligned(&instanceArg->m_Priority, 4);
        __builtin_assume_aligned(&instanceArg->m_SortOffset, 4);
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
            // FAKE: two empty asms, no code: they make the manager's live range in the register allocator just
            // long enough to be the one that gives up its register, as in main.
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
                        // FAKE: the copy loads the set's capture before the shape index, as main does.
                        const InstanceSet* set = instances;
                        drawInstance(buffer, shapeIndex, set, index);
                    };
                    element::ElementArg& arg = *new (argBuffer) element::ElementArg();
                    arg.m_Name = m_Name;
                    arg.m_Position = &pos;
                    arg.m_Pass = material->m_CullMode;
                    arg.m_CollectType = 2;
                    arg.m_SortIndex = m_TranslucencyRenderOrder;
                    arg.m_SubType = (m_OpaqueMaterials & matBit) ? 0 : 2;
                    manager.add(std::move(draw), arg);
                }
            }
        }
        // FAKE: a no-code assumption that makes the test before the second loop too long for jump
        // threading: main still tests the second loop when there is no set for the first.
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
                    arg.m_Pass = material->m_CullMode;
                    arg.m_CollectType = 2;
                    arg.m_SubType = 2;
                    arg.m_SortIndex = m_TranslucencyRenderOrder;
                    manager.add(std::move(draw), arg);
                }
            }
            set.m_Matrices->unmap();
        }
    } else if (type <= 2) {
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
            drawShapes(buffer, static_cast<ModelShaderType>(0x25));
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_CollectType = 1;
        arg.m_Depth = m_ElementDepth;
        arg.m_Pass = 0;
        manager.add(std::move(draw), arg);
    } else if (type == 0x15) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            drawShapes(buffer, static_cast<ModelShaderType>(0x17));
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_CollectType = 1;
        arg.m_Depth = m_ElementDepth;
        arg.m_Pass = 0;
        manager.add(std::move(draw), arg);
    }
    return true;
}
// 0x7100940828
void ExtObj::calc() {
    DecalComponent* decal = FindComponent<DecalComponent>(this);
    if (decal != nullptr) {
        decal->m_NeedsUpdate = true;
    }
}

// 0x7100941fd4
void ExtObj::calcView(const void* view) {
    const CalcViewArg* arg = static_cast<const CalcViewArg*>(view);
    s32 type = arg->m_Type;
    if (type == 1 || (type >= 7 && type <= 9)) {
        // A paper shadow that casts is drawn by its own pass.
        if (g_Manager->m_Renderer->m_HasPeraShadow) {
            PeraShadowComponent* shadow = FindComponent<PeraShadowComponent>(this);
            if (shadow != nullptr && shadow->m_CastShadow) {
                return;
            }
        }
    } else if (type != 0xc) {
        return;
    }
    if (type == 1 || (type >= 7 && type <= 9)) {
        if (!m_CastShadow) {
            return;
        }
    } else if (type != 0xc) {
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

// 0x7100943414
void ExtObj::setupShape(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {}

// 0x7100943418
void ExtObj::bindMaterial(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {}

// Takes the model's file, makes the instance sets with their matrix buffers and animations, and
// the rasterizer states of the extra passes.
// 0x710093df7c
ExtObj::ExtObj(void* sceneData, SceneObj* scene, const InitArg& arg)
    : DefaultObj(*scene->m_Manager, scene, DefaultObj::CreateArg()),
      m_Instances(nullptr),
      m_InstanceMemory(nullptr),
      m_InstanceMax(arg.m_InstanceMax),
      m_SetCount(arg.m_SetCount),
      m_InstanceCount(0),
      m_OpaqueMaterials(0),
      m_HiddenMaterials(0),
      m_IsLot(arg.m_IsLot),
      m_EmissionScale(1.0f) {
    (void)sceneData;
    {
        std::string name = std::string("ExtObj:") + (arg.m_Name != nullptr ? arg.m_Name : "<noname>");
        std::strncpy(m_Name, name.c_str(), sizeof(m_Name) - 1);
        m_Name[sizeof(m_Name) - 1] = '\0';
    }

    {
        nn::gfx::RasterizerStateInfo info;
        info.SetDefault();
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetFrontFace(nn::gfx::FrontFace_Ccw);
        info.SetScissorEnabled(true);
        m_CullBackRasterizer.Initialize(&g_Manager->m_Device, info);
    }
    {
        nn::gfx::RasterizerStateInfo info;
        info.SetDefault();
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetCullMode(nn::gfx::CullMode_None);
        info.SetFrontFace(nn::gfx::FrontFace_Ccw);
        info.SetScissorEnabled(true);
        m_CullNoneRasterizer.Initialize(&g_Manager->m_Device, info);
    }

    m_ShadowShader = std::make_shared<Shader>("ext", "chara_pera_shadow");
    m_ShadowShader->selectProgram();
    m_PeraShadowShader = std::make_shared<Shader>("ext", "chara_pera_pera_shadow");
    m_PeraShadowShader->selectProgram();

    s32 matCount = m_G3dModel.GetMaterialCount();
    const nn::g3d::ResShaderArchive* extArchive = g_Manager->m_ShaderLibrary->find("ext");
    for (s32 i = 0; i < matCount; i++) {
        const nn::g3d::ResShaderAssign* assign = m_Materials[i]->m_ShaderAssign;
        std::string baseName = assign->GetShadingModelName();
        std::string transName = baseName + "_translucent";
        std::string depthName = baseName + "_depth";
        if (extArchive == nullptr || extArchive->FindShadingModel(baseName.c_str()) == nullptr) {
            baseName = "chara_pera";
        }
        if (extArchive == nullptr || extArchive->FindShadingModel(transName.c_str()) == nullptr) {
            transName = baseName;
        }
        if (extArchive == nullptr || extArchive->FindShadingModel(depthName.c_str()) == nullptr) {
            baseName = "chara_pera";
            transName = "chara_pera_translucent";
            depthName = "chara_pera_depth";
        }

        std::shared_ptr<Shader> baseShader = std::make_shared<Shader>("ext", baseName.c_str());
        std::shared_ptr<Shader> transShader = std::make_shared<Shader>("ext", transName.c_str());
        std::shared_ptr<Shader> depthShader = std::make_shared<Shader>("ext", depthName.c_str());
        for (s32 j = 0; j < assign->GetShaderOptionCount(); j++) {
            const char* key = assign->GetShaderOptionName(j);
            s32 val = std::atoi(assign->GetShaderOptionValue(j));
            baseShader->addOption(key, val);
            transShader->addOption(key, val);
            depthShader->addOption(key, val);
        }
        baseShader->selectProgram();
        transShader->selectProgram();
        depthShader->selectProgram();
        m_BaseShaders.emplace_back(baseShader);
        m_InstanceShaders.emplace_back(transShader);
        m_AltShaders.emplace_back(depthShader);
    }

    m_Instances.reset(new Instance[m_InstanceMax]());

    size_t skelAlign = 0x100;
    size_t skelSize = (m_G3dModel.GetSkeleton()->GetMtxBlockSize() + skelAlign - 1) & ~(skelAlign - 1);
    size_t setMemSize = skelSize + 0x10000;
    s32 shapeCount = m_G3dModel.GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        size_t shapeAlign = 0x100;
        setMemSize += (0x100 + shapeAlign - 1) & ~(shapeAlign - 1);
    }
    for (s32 i = 0; i < matCount; i++) {
        nn::g3d::MaterialObj* mat = m_G3dModel.GetMaterial(i);
        size_t matAlign = 0x100;
        setMemSize += (mat->GetMaterialBlockSize() + matAlign - 1) & ~(matAlign - 1);
    }

    for (s32 i = 0; i < matCount; i++) {
        const nn::g3d::ResShaderAssign* assign = m_Materials[i]->m_ShaderAssign;
        std::string archive = assign->GetShaderArchiveName();
        std::string model = assign->GetShadingModelName();
        if (archive == "forward" && model == "base") {
            m_HiddenMaterials |= (1ULL << i);
        }
        if (archive == "chara" && model == "kag") {
            s32 drawType = m_Materials[i]->m_DrawType;
            bool opaque = (drawType == -1) ? (((1 << m_Materials[i]->m_DefaultDrawType) & 0x600e) == 0) : (drawType == 0);
            if (opaque) {
                m_OpaqueMaterials |= (1ULL << i);
            }
            m_HiddenMaterials |= (1ULL << i);
        }
    }

    GpuMemory::InitArg poolArg;
    poolArg.m_Name = nullptr;
    poolArg.m_Property = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
    poolArg.m_Size = ((setMemSize * 2 + 0x1ff) & ~0x1ff) * m_SetCount;
    m_InstanceMemory = new GpuMemory(m_Manager, poolArg);
    m_Manager->addGpuMemory(m_InstanceMemory);

    for (s32 i = 0; i < m_SetCount; i++) {
        InstanceSet set = {};
        ModelAnimSet::CreateArg animArg;
        animArg.m_Model = this;
        animArg.m_ResFile = m_G3dFile;
        set.m_AnimSet.reset(new ModelAnimSet(animArg));
        set.m_Matrices.reset(new UniformBuffer());
        set.m_Matrices->initialize(m_InstanceMemory, 0x10000);
        size_t skelBufSize = m_G3dModel.GetSkeleton()->GetMtxBlockSize();
        if (skelBufSize != 0) {
            set.m_SkeletonBlock.reset(new UniformBuffer());
            set.m_SkeletonBlock->initialize(m_InstanceMemory, skelBufSize);
        }
        set.m_ShapeBlocks.reset(new UniformBuffer[shapeCount]());
        for (s32 j = 0; j < shapeCount; j++) {
            set.m_ShapeBlocks[j].initialize(m_InstanceMemory, 0x100);
        }
        set.m_ShapeBounds.reset(new nn::util::Float4[shapeCount]);
        set.m_MaterialBlocks.reset(new UniformBuffer[matCount]());
        for (s32 j = 0; j < matCount; j++) {
            size_t matBufSize = m_G3dModel.GetMaterial(j)->GetMaterialBlockSize();
            if (matBufSize != 0) {
                set.m_MaterialBlocks[j].initialize(m_InstanceMemory, matBufSize);
            }
        }
        set.m_ShapeVisible.reset(new bool[shapeCount]);
        std::memset(set.m_ShapeVisible.get(), 0, shapeCount);
        set.m_Textures.reset(new std::vector<nn::g3d::TextureRef>[matCount]());
        set.m_Samplers.reset(new std::vector<InstanceSet::SamplerRef>[matCount]());
        m_InstanceSets.push_back(std::move(set));
    }
}

// Finalizes the rasterizer states and buffers, frees the instances and the sets.
// 0x7100940260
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

// 0x71009408c8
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

    for (size_t setIdx = 0; setIdx < m_InstanceSets.size(); setIdx++) {
        InstanceSet& set = m_InstanceSets[setIdx];
        if (!activeSets.test(setIdx)) {
            set.m_ShadowCount = 0;
            set.m_First = 0;
            set.m_Count = 0;
            set.m_AnimSet->calc();
            if (!set.m_PlayAnime) {
                ModelAnim* anim = set.m_AnimSet->m_Anims[0].get();
                if (anim != nullptr && !anim->isEnd()) {
                    anim->setFrame(0.0f);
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
        for (const std::unique_ptr<gfx::anim::Anim>& animSlot : set.m_AnimSet->m_Anims) {
            ModelAnim* anim = animSlot.get();
            if (anim != nullptr) {
                anim->applyModelAnims();
            }
        }
        set.m_AnimSet->m_SkeletalBlend->applyTo();
        set.m_AnimSet->calc();

        if (set.m_PlayAnime) {
            s32 matCount = m_G3dModel.GetMaterialCount();
            for (s32 matIdx = 0; matIdx < matCount; matIdx++) {
                nn::g3d::MaterialObj* mat = m_G3dModel.GetMaterial(matIdx);
                const nn::g3d::ResDic* dic = mat->GetResource()->GetShaderParamDic();
                if (dic == nullptr) {
                    continue;
                }
                s32 paramIdx = dic->FindIndex("emission");
                if (paramIdx < 0) {
                    continue;
                }
                nn::util::Float3* param = static_cast<nn::util::Float3*>(mat->EditShaderParam(paramIdx));
                nn::util::Float3 val = *param;
                val.x *= m_EmissionScale;
                *param = val;
            }
        } else {
            ModelAnim* anim = set.m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && !anim->isEnd()) {
                anim->setFrame(0.0f);
            }
        }

        m_G3dModel.CalculateWorld(m_Srt->m_WorldMatrix);
        m_G3dModel.CalculateBounding(0);
        m_G3dModel.CalculateSkeleton(m_CalcBufferIndex);
        m_G3dModel.CalculateMaterial(m_CalcBufferIndex);
        m_G3dModel.CalculateShape(m_CalcBufferIndex);

        set.m_Bounds = *m_G3dModel.GetBounding();

        if (set.m_SkeletonBlock != nullptr) {
            if (void* dst = set.m_SkeletonBlock->map<void>()) {
                nn::g3d::SkeletonObj* skel = m_G3dModel.GetSkeleton();
                const void* src = const_cast<nn::gfx::Buffer*>(skel->GetMtxBlock(m_CalcBufferIndex))->Map();
                std::memcpy(dst, src, skel->GetMtxBlockSize());
                set.m_SkeletonBlock->unmap();
            }
        }

        s32 shapeCount = m_G3dModel.GetShapeCount();
        for (s32 shapeIdx = 0; shapeIdx < shapeCount; shapeIdx++) {
            if (void* dst = set.m_ShapeBlocks[shapeIdx].map<void>()) {
                nn::g3d::ShapeObj* shape = m_G3dModel.GetShape(shapeIdx);
                const void* src = const_cast<nn::gfx::Buffer*>(shape->GetShapeBlock(m_CalcBufferIndex))->Map();
                std::memcpy(dst, src, 0x100);
                set.m_ShapeBlocks[shapeIdx].unmap();
            }
            const nn::g3d::Sphere* sphere = m_G3dModel.GetShape(shapeIdx)->GetBounding();
            std::memcpy(&set.m_ShapeBounds[shapeIdx], sphere, sizeof(nn::util::Float4));
        }

        s32 matCount = m_G3dModel.GetMaterialCount();
        for (s32 matIdx = 0; matIdx < matCount; matIdx++) {
            if (void* dst = set.m_MaterialBlocks[matIdx].map<void>()) {
                nn::g3d::MaterialObj* mat = m_G3dModel.GetMaterial(matIdx);
                if (mat->IsBlockBufferValid()) {
                    const void* src = const_cast<nn::gfx::Buffer*>(mat->GetMaterialBlock(m_CalcBufferIndex))->Map();
                    std::memcpy(dst, src, mat->GetMaterialBlockSize());
                    set.m_MaterialBlocks[matIdx].unmap();
                }
            }
        }

        for (s32 shapeIdx = 0; shapeIdx < shapeCount; shapeIdx++) {
            const nn::g3d::ResShape* resShape = m_G3dModel.GetShape(shapeIdx)->GetResource();
            bool visible = false;
            if (m_G3dModel.IsMatVisible(resShape->GetMaterialIndex())) {
                visible = m_G3dModel.IsBoneVisible(resShape->GetBoneIndex());
            }
            set.m_ShapeVisible[shapeIdx] = visible;
        }

        for (s32 matIdx = 0; matIdx < matCount; matIdx++) {
            set.m_Textures[matIdx].clear();
            set.m_Samplers[matIdx].clear();
            nn::g3d::MaterialObj* mat = m_G3dModel.GetMaterial(matIdx);
            const nn::g3d::ResMaterial* resMat = mat->GetResource();
            for (s32 texIdx = 0; texIdx < resMat->GetTextureCount(); texIdx++) {
                set.m_Textures[matIdx].push_back(mat->GetTexture(texIdx));
            }
            for (s32 smpIdx = 0; smpIdx < resMat->GetSamplerCount(); smpIdx++) {
                set.m_Samplers[matIdx].push_back(
                    InstanceSet::SamplerRef{&resMat->GetSamplerArray()[smpIdx], resMat->GetSamplerSlot(smpIdx)});
            }
        }

        set.m_ShadowCount = 0;
        set.m_First = 0;
        set.m_Count = 0;
        float32x4x4_t* matrices = set.m_Matrices->map<float32x4x4_t>();
        if (matrices == nullptr) {
            continue;
        }

        opaqueInstances.clear();
        translucentInstances.clear();
        for (s32 i = 0; i < m_InstanceCount; i++) {
            const Instance& inst = m_Instances[i];
            if (inst.m_Set != static_cast<s32>(setIdx) || !inst.m_Visible || inst.m_Alpha <= 0.0f) {
                continue;
            }
            if (m_G3dModel.GetBounding() != nullptr) {
                nn::g3d::Sphere worldSphere;
                worldSphere.Transform(*m_G3dModel.GetBounding(),
                                      reinterpret_cast<const nn::util::MatrixRowMajor4x3fType&>(inst.m_Mtx));
                if (!m_Scene->m_Camera->m_RenderView.TestIntersection(worldSphere)) {
                    continue;
                }
            }
            if (inst.m_Alpha < 1.0f) {
                translucentInstances.push_back(i);
            } else {
                opaqueInstances.push_back(i);
            }
        }

        for (s32 idx : opaqueInstances) {
            const Instance& inst = m_Instances[idx];
            float32x4x4_t transposed =
                nn::util::neon::MatrixTranspose4x4(reinterpret_cast<const float32x4x4_t&>(inst.m_Mtx));
            matrices[set.m_ShadowCount] = transposed;
            reinterpret_cast<f32*>(&matrices[set.m_ShadowCount])[12] = inst.m_Alpha;
            set.m_ShadowCount++;
            set.m_First++;
        }

        for (s32 idx : translucentInstances) {
            const Instance& inst = m_Instances[idx];
            float32x4x4_t transposed =
                nn::util::neon::MatrixTranspose4x4(reinterpret_cast<const float32x4x4_t&>(inst.m_Mtx));
            matrices[set.m_ShadowCount] = transposed;
            reinterpret_cast<f32*>(&matrices[set.m_ShadowCount])[12] = inst.m_Alpha;
            set.m_ShadowCount++;
            set.m_Count++;
        }

        set.m_Matrices->unmap();
    }
}

namespace {

inline void setDepthFunc(NVNdepthStencilState* state, NVNdepthFunc func) {
    if (nvnPrivate0) {
        u32* data = reinterpret_cast<u32*>(state);
        *data = (*data & ~0xf0u) | (static_cast<u32>(func) << 4);
    } else {
        pfnc_nvnDepthStencilStateSetDepthFunc(state, func);
    }
}

inline void setDepthTestEnable(NVNdepthStencilState* state, NVNboolean enable) {
    if (nvnPrivate0) {
        u32* data = reinterpret_cast<u32*>(state);
        if (enable) {
            *data |= 2u;
        } else {
            *data &= ~2u;
        }
    } else {
        pfnc_nvnDepthStencilStateSetDepthTestEnable(state, enable);
    }
}

inline void setDepthWriteEnable(NVNdepthStencilState* state, NVNboolean enable) {
    if (nvnPrivate0) {
        u32* data = reinterpret_cast<u32*>(state);
        if (enable) {
            *data |= 1u;
        } else {
            *data &= ~1u;
        }
    } else {
        pfnc_nvnDepthStencilStateSetDepthWriteEnable(state, enable);
    }
}

}  // namespace

// 0x710094216c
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
    setDepthTestEnable(&dsState, 1);
    setDepthWriteEnable(&dsState, 1);
    nvnCommandBufferBindDepthStencilState(buffer.current().GetNvnCommandBuffer(), &dsState);

    drawInstances(buffer, 1);

    nvnChannelMaskStateSetDefaults(&colorState);
    nvnCommandBufferBindChannelMaskState(buffer.current().GetNvnCommandBuffer(), &colorState);

    nvnDepthStencilStateSetDefaults(&dsState);
    setDepthFunc(&dsState, NVN_DEPTH_FUNC_EQUAL);
    setDepthTestEnable(&dsState, 0);
    setDepthWriteEnable(&dsState, 1);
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
    setDepthTestEnable(&dsState, 1);
    setDepthWriteEnable(&dsState, 1);
    nvnCommandBufferBindDepthStencilState(buffer.current().GetNvnCommandBuffer(), &dsState);
}

// 0x710094265c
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
            case 2: case 3: case 4: case 5: case 6: case 7: case 9: case 10: case 11:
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
                // FAKE: opaque copies of shaderType and the first member pointer keep the select in the loop
                // (LICM hoists it otherwise) and the alt offset's mov before the test; main selects the field
                // offset here, not the address.
                std::vector<std::shared_ptr<Shader>> ExtObj::*altShaders = &ExtObj::m_AltShaders;
                u32 type = shaderType;
                FAKE_VALUE2_VOLATILE(type, altShaders);
                bool alt = (type & 1) != 0;
                // FAKE: a second (no-code) use of the condition, so InstCombine keeps main's csel ne
                // (it flips a one-use icmp ne to eq).
                __builtin_assume(alt || (shaderType & 1) == 0);
                std::vector<std::shared_ptr<Shader>> ExtObj::*shaders =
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

// 0x7100942ab4
__attribute__((noinline)) void ExtObj::bindInstanceTextures(CommandBuffer& buffer, s32 shapeIndex,
                                                            const InstanceSet* set) const {
    const nn::g3d::ResShape* resShape = m_G3dModel.GetShape(shapeIndex)->GetResource();
    u16 matIndex = resShape->GetMaterialIndex();
    // The element itself, by reference: main reads the material out of it again on each pass.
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
        // The texture goes in as a fresh copy (main's slot below the sampler's, stored at the call).
        util::SetTextureAndSampler(&buffer.current(), nn::gfx::DescriptorSlot(textureSlot), samplerSlot, program, i);
    }
}

// 0x7100942cc4
void ExtObj::drawShapes(CommandBuffer& buffer, ModelShaderType shaderType) const {
    (shaderType != 0x17 ? m_ShadowShader : m_PeraShadowShader)->m_Program->Load(&buffer.current());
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

// 0x7100943074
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

    // The shape's material index is read again from the shape at each use.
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
