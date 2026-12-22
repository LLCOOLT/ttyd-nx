// gfx::grass::GrassModel: a swaying gobj model (include/gfx/grass/grass_model.h). Drafted from
// the Ghidra output; not built or matched yet.

#include "gfx/grass/grass_model.h"

#include <cstring>

#include "fake.h"

#include "gfx/anim/anim_set.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/shader.h"
#include "gfx/shape.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_MathTypes.h"

extern void (*pfnc_nvnCommandBufferBindVertexBuffer)(NVNcommandBuffer* commandBuffer, int index,
                                                     NVNbufferAddress buffer, size_t size);
inline void nvnCommandBufferBindVertexBuffer(NVNcommandBuffer* commandBuffer, int index, NVNbufferAddress buffer,
                                             size_t size) {
    pfnc_nvnCommandBufferBindVertexBuffer(commandBuffer, index, buffer, size);
}

namespace gfx {
namespace grass {

namespace {

// Whether shader option `name` of `material` is "1".
s32 ReadSwitchOption(const models::ModelMaterial* material, const char* name) {
    const char* value = material->m_ShaderAssign->FindShaderOption(name);
    return value != nullptr && value[0] == '1' ? 1 : 0;
}

// The first int of user data `name` of `bone`, or `fallback` without one.
s32 ReadIntUserData(const nn::g3d::ResBone* bone, const char* name, s32 fallback) {
    const nn::g3d::ResUserData* data = bone->FindUserData(name);
    return data != nullptr ? data->GetInt()[0] : fallback;
}

// util::InitializeRasterizerState with the setup called directly rather than through a
// std::function: main inlines the lambda and keeps no function object for it.
template <typename Setup>
inline void InitializeRasterizerState(nn::gfx::RasterizerState* state, Setup setup) {
    nn::gfx::RasterizerStateInfo info = {};
    info.SetDefault();
    setup(info);
    state->Initialize(&g_Manager->m_Device, info);
}

}  // namespace

// 0x710038a93c
GrassModel::GrassModel(Manager& manager, SceneObj* scene, const models::DefaultObj::CreateArg& arg)
    : models::DefaultObj(manager, scene, arg), m_AnimSets{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr}, m_NextSlot(0), m_HitSlot(-1), m_ReturnSlot(-1),
      // The bounding box (min, max and the flag, 33 bytes) is cleared by one memset of its own
      // ahead of the texture file and vectors: main keeps it in place, before the 0x110-byte
      // clear MemCpyOpt makes of the vectors at the end of its scan.
      m_TextureFile((std::memset(&m_BoundingMin, 0, 33), nullptr)),
      m_RotationFlags(), m_BendStrength(1.0f), m_Memory(nullptr), m_Behavior(0), m_FitShader(0) {
    m_AnimSet->m_Timer = static_cast<const sys::time::Timer*>(manager.m_GobjManager->m_AnimClock);
    for (std::unique_ptr<ModelAnimSet>& set : m_AnimSets) {
        ModelAnimSet::CreateArg animArg = {this, m_G3dFile};
        set.reset(new ModelAnimSet(animArg));
        set->m_Timer = static_cast<const sys::time::Timer*>(manager.m_GobjManager->m_AnimClock);
    }
    std::memset(m_InstanceStates, 0, sizeof(m_InstanceStates));
    std::memset(m_SlotWeights, 0, sizeof(m_SlotWeights));

    m_MaterialParams.resize(m_Materials.size());  // m_Texture -1 (none), the rest 0
    m_UsesOcclusionMap.resize(m_Materials.size());
    m_UsesNormalMap.resize(m_Materials.size());
    m_UsesPatternMap.resize(m_Materials.size());
    m_UsesEdgeAreaMap.resize(m_Materials.size());
    for (size_t i = 0; i < m_UsesOcclusionMap.size(); i++) {
        if (ReadSwitchOption(m_Materials[i], "use_occlusion_map")) {
            m_UsesOcclusionMap[i] = 1;
        } else {
            m_UsesOcclusionMap[i] = 0;
        }
        if (ReadSwitchOption(m_Materials[i], "use_normal_map")) {
            m_UsesNormalMap[i] = 1;
        } else {
            m_UsesNormalMap[i] = 0;
        }
        m_UsesPatternMap[i] = ReadSwitchOption(m_Materials[i], "use_pattern_map");
        m_UsesEdgeAreaMap[i] = ReadSwitchOption(m_Materials[i], "use_edgearea_map");
    }

    m_BoneMatrices.resize(BONE_MATRIX_COUNT);
    for (nn::util::MatrixRowMajor4x4f& matrix : m_BoneMatrices) {
        matrix._m = nn::util::MatrixRowMajor4x3f::ConstantIdentity._m;  // main reads the 4x3 identity
    }
    m_BoneColors.resize(BONE_MATRIX_COUNT);
    for (nn::util::Vector4f& color : m_BoneColors) {
        color = nn::util::Vector4f::ConstantZero;
    }

    m_ShapeVisibility.resize(1);
    for (std::vector<s32>& shapes : m_ShapeVisibility) {
        shapes.resize(m_G3dModel.GetShapeCount(), 0);
    }

    GpuMemory* memory;
    {
        GpuMemory::InitArg memoryArg;
        memoryArg.m_Name = "Pool_GrassModel";
        memoryArg.m_Property = 0x22;
        memoryArg.m_Size = 0x6000;
        Manager* gfxManager = m_Manager;
        memory = new GpuMemory(gfxManager, memoryArg);
        gfxManager->addGpuMemory(memory);
    }
    m_Memory = memory;
    m_Bones.initialize(memory, sizeof(BonesBlock));
    m_Bones.zero();

    InitializeRasterizerState(&m_CullRasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
    });
    InitializeRasterizerState(&m_NoCullRasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetCullMode(nn::gfx::CullMode_None);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
    });

    // The animated sets play "C1", each a frame offset further on.
    for (s32 i = 0; i < ANIMATED_SET_COUNT; i++) {
        if (m_AnimSets[i]->hasAnime("C1")) {
            m_AnimSets[i]->play("C1", 0, 0);
        }
        ModelAnim* anim = m_AnimSets[i]->getAnime(0);
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            anim->setFrame(m_Manager->m_GobjManager->m_AnimFrameOffset * static_cast<f32>(i));
        }
    }

    m_HasBoundingBox = false;
    m_RotationFlags[0] = 1;
    m_RotationFlags[1] = 1;
    m_BendStrength = 1.0f;
    m_FitShader = 0;

    // The bones' user data.
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_ResFile);
    size_t boneCount = resModel->GetSkeleton()->GetBoneCount();
    m_FitJoints.resize(boneCount);
    for (size_t i = 0; i < boneCount; i++) {
        const nn::g3d::ResBone* bone =
            static_cast<const nn::g3d::ResModel*>(m_ResFile)->GetSkeleton()->GetBone(i);
        if (!m_HasBoundingBox) {
            const nn::g3d::ResUserData* box = bone->FindUserData("BoundingBox");
            if (box != nullptr) {
                m_HasBoundingBox = true;
                vst1q_f32(&m_BoundingMin.x, nn::util::neon::VectorSet(box->GetFloat()[0], box->GetFloat()[1],
                                                                      box->GetFloat()[2]));
                vst1q_f32(&m_BoundingMax.x, nn::util::neon::VectorSet(box->GetFloat()[3], box->GetFloat()[4],
                                                                      box->GetFloat()[5]));
            }
        }
        const nn::g3d::ResUserData* rotation = bone->FindUserData("GobjRotationFlag");
        if (rotation != nullptr) {
            m_RotationFlags[0] = rotation->GetInt()[0];
            m_RotationFlags[1] = rotation->GetInt()[1];
            // The third value counts only when the user data holds one (else it stays 1).
            if (rotation->GetCount() >= 3) {
                m_BendStrength = static_cast<f32>(rotation->GetInt()[2]) * 0.01f;
            }
        }
        const nn::g3d::ResUserData* behavior = bone->FindUserData("GobjBehavior");
        if (behavior != nullptr) {
            m_Behavior = behavior->GetInt()[0];
        }
        const nn::g3d::ResUserData* fitShader = bone->FindUserData("GobjFitShader");
        if (fitShader != nullptr && fitShader->GetInt()[0] == 1) {
            m_FitShader = 1;
        }
        const nn::g3d::ResUserData* fitJoint = bone->FindUserData("GobjFitJoint");
        if (fitJoint != nullptr && fitJoint->GetInt()[0] == 1) {
            m_FitJoints[i] = true;
        }
    }
    m_LocatorChanged = true;
}

// 0x710038be8c
GrassModel::~GrassModel() {
    Manager* manager = g_Manager;
    m_CullRasterizer.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_NoCullRasterizer.Finalize(&manager->m_Device);
    m_Bones.finalize();
    for (std::unique_ptr<ModelAnimSet>& set : m_AnimSets) {
        set.reset();
    }
    m_Memory->destroy();
}

// Inline (hint threshold 325 > its cost 305): main has no copy and inlines both calls in calc.
inline void GrassModel::StepAnims(ModelAnimSet* anims) {
    for (const std::unique_ptr<gfx::anim::Anim>& animSlot : anims->m_Anims) {
        ModelAnim* anim = animSlot.get();
        if (anim != nullptr) {
            anim->calc();
        }
    }
    anims->m_SkeletalBlend->calculate();
    for (const std::unique_ptr<gfx::anim::Anim>& animSlot : anims->m_Anims) {
        ModelAnim* anim = animSlot.get();
        if (anim != nullptr) {
            anim->applyModelAnims();
        }
    }
    anims->m_SkeletalBlend->applyTo();
}

void GrassModel::writeBank(s32 matrixBase, s32 colorBase, f32 weight) {
    const nn::g3d::SkeletonObj* skeleton = m_G3dModel.GetSkeleton();
    const nn::g3d::ResSkeleton* res = skeleton->GetResource();
    const nn::util::MatrixRowMajor4x3fType* world = skeleton->GetWorldMtxArray();
    const s16* table = res->GetMtxToBoneTable();
    s32 smooth = res->GetSmoothMtxCount();
    s32 count = smooth + res->GetRigidMtxCount();
    for (s32 i = 0; i < count; i++) {
        s32 bone = table[i];
        nn::util::MatrixRowMajor4x4fType& out = m_BoneMatrices[matrixBase + i];
        if (i < smooth) {
            // The world matrix of the bone times the inverse bind matrix.
            const float* inverse = res->GetInvModelMtx(i);
            float32x4_t i0 = vld1q_f32(inverse);
            float32x4_t i1 = vld1q_f32(inverse + 4);
            float32x4_t i2 = vld1q_f32(inverse + 8);
            const float32x4x4_t& w = world[bone]._m;
            float32x4_t r0 = vmulq_laneq_f32(w.val[0], i0, 0);
            r0 = vfmaq_laneq_f32(r0, w.val[1], i1, 0);
            float32x4_t r1 = vmulq_laneq_f32(w.val[0], i0, 1);
            r1 = vfmaq_laneq_f32(r1, w.val[1], i1, 1);
            float32x4_t r2 = vmulq_laneq_f32(w.val[0], i0, 2);
            r2 = vfmaq_laneq_f32(r2, w.val[1], i1, 2);
            float32x4_t r3 = vmulq_laneq_f32(w.val[0], i0, 3);
            r3 = vfmaq_laneq_f32(r3, w.val[1], i1, 3);
            r3 = vfmaq_laneq_f32(r3, w.val[2], i2, 3);
            r0 = vfmaq_laneq_f32(r0, w.val[2], i2, 0);
            r1 = vfmaq_laneq_f32(r1, w.val[2], i2, 1);
            r2 = vfmaq_laneq_f32(r2, w.val[2], i2, 2);
            r3 = vaddq_f32(w.val[3], r3);
            out._m.val[0] = r0;
            out._m.val[1] = r1;
            out._m.val[2] = r2;
            out._m.val[3] = r3;
        } else {
            std::memcpy(&out, &world[bone], sizeof(world[bone]));
        }
        m_BoneColors[colorBase + i]._v = vsetq_lane_f32(m_FitJoints[bone] ? 1.0f : weight,
                                                        m_BoneColors[colorBase + i]._v, 0);
    }
}

// 0x710038c6e4
void GrassModel::calc() {
    m_Srt->update();
    GobjManager* gobj = m_Manager->m_GobjManager;

    // The idle sway: each of the four sets plays "C1" a frame offset apart. Its pose goes into
    // bank 0 of the set's four banks, after the older poses were moved one bank on, so that an
    // instance picking bank `i & 3` of a set is `i & 3` frames behind.
    for (s32 set = 0; set < ANIMATED_SET_COUNT; set++) {
        m_G3dModel.GetSkeleton()->ClearLocalMtx();
        ModelAnimSet* anims = m_AnimSets[set].get();
        StepAnims(anims);
        if (!gobj->m_IsAnimePaused) {
            anims->calc();
        }
        m_G3dModel.CalculateWorld(m_Srt->m_WorldMatrix);

        s32 base = set * BONES_PER_SET;
        for (s32 bank = BANKS_PER_SET - 1; bank >= 1; bank--) {
            for (s32 i = 0; i < BONES_PER_BANK; i++) {
                m_BoneMatrices[base + bank * BONES_PER_BANK + i] = m_BoneMatrices[base + (bank - 1) * BONES_PER_BANK + i];
                m_BoneColors[base + bank * BONES_PER_BANK + i] = m_BoneColors[base + (bank - 1) * BONES_PER_BANK + i];
            }
        }
        // FIXME: main stores the colours of the idle sets from set * BONES_PER_BANK, not from
        // `base` as it does the matrices and the moved colours above.
        writeBank(base, set * BONES_PER_BANK, 0.0f);
    }

    if (m_LocatorChanged) {
        m_G3dModel.CalculateBounding(0);
        m_LocatorChanged = false;
    }

    // Shapes shown by the first visibility set: material and bone visible.
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        const nn::g3d::ResShape* res = m_G3dModel.GetShape(i)->GetResource();
        m_ShapeVisibility[0][i] = m_G3dModel.IsMatVisible(res->GetMaterialIndex()) &&
                                  m_G3dModel.IsBoneVisible(res->GetBoneIndex());
    }

    // The crush slots. A slot a crush took waits for its crush animation ("C1_H_Hit_C2") to end,
    // then holds the crushed pose ("C2") at full weight; a slot that grows back
    // ("C2_H_Return_C1") fades out as its animation runs, and is done at its end.
    m_SlotWeights[0] = 0.0f;
    for (s32 slot = 0; slot < SLOT_COUNT; slot++) {
        ModelAnimSet* anims = m_AnimSets[ANIMATED_SET_COUNT + slot].get();
        ModelAnim* first = anims->m_Anims[0].get();
        s32 state = m_InstanceStates[slot];
        f32 weight = 1.0f;
        bool store = true;
        if (state == STATE_RETURNING) {
            if (first == nullptr || first->m_IsLooped) {
                m_InstanceStates[slot] = STATE_RETURNED;
                first = anims->m_Anims[0].get();
            }
            weight = 0.0f;
            if (first != nullptr && first->m_FrameCtrl != nullptr && first->m_FrameCtrl->m_EndFrame > 0.0f) {
                weight = 1.0f - first->m_FrameCtrl->m_Frame / first->m_FrameCtrl->m_EndFrame;
            }
        } else if (state == STATE_CRUSHED) {
            if (first == nullptr || first->m_IsLooped) {
                if (anims->hasAnime("C2")) {
                    anims->play("C2", 0, 0);
                }
                m_InstanceStates[slot] = STATE_CRUSH_OVER;
            }
        } else if (state != STATE_CRUSH_OVER) {
            store = false;
        }
        if (store) {
            m_SlotWeights[slot] = weight;
        }
        m_SlotWeights[slot + 1] = 0.0f;
    }
    // The last slot always holds the crushed pose.
    {
        ModelAnimSet* anims = m_AnimSets[ANIMATED_SET_COUNT + SLOT_COUNT].get();
        if (anims->m_Anims[0] == nullptr && anims->hasAnime("C2")) {
            anims->play("C2", 0, 0);
        }
        m_InstanceStates[SLOT_COUNT] = STATE_CRUSH_OVER;
        m_SlotWeights[SLOT_COUNT] = 1.0f;
    }

    // Each slot's pose goes into its own bank, after the idle ones, the colour weighing it.
    for (s32 slot = 0; slot <= SLOT_COUNT; slot++) {
        m_G3dModel.GetSkeleton()->ClearLocalMtx();
        ModelAnimSet* anims = m_AnimSets[ANIMATED_SET_COUNT + slot].get();
        StepAnims(anims);
        if (!gobj->m_IsAnimePaused) {
            anims->calc();
        }
        m_G3dModel.CalculateWorld(m_Srt->m_WorldMatrix);
        s32 base = (ANIMATED_SET_COUNT * BANKS_PER_SET + slot) * BONES_PER_BANK;
        writeBank(base, base, m_SlotWeights[slot]);
    }
    m_HitSlot = -1;
    m_ReturnSlot = -1;
}

// 0x710038d5ec
void GrassModel::calcWorld() {
    m_CalcBufferIndex = 1 - m_CalcBufferIndex;
    m_G3dModel.CalculateMaterial(m_CalcBufferIndex);
    writeShapeParams();
    BonesBlock* block = m_Bones.map<BonesBlock>();
    if (block != nullptr) {
        for (s32 i = 0; i < BONE_MATRIX_COUNT; i++) {
            // The 4x4 matrix's rows taken as a 4x3 one, stored by columns (FAKE: the cast; see docs/FAKES.md).
            nn::util::MatrixStore(&block->m_Bones[i].m_Matrix, reinterpret_cast<const nn::util::MatrixRowMajor4x3fType&>(m_BoneMatrices[i]));
            nn::util::VectorStore(&block->m_Bones[i].m_Color, m_BoneColors[i]);
        }
        m_Bones.unmap();
    }
}

// The shape's parameter block, to both stages' constant buffer 3.
static void BindShapeParams(CommandBuffer& buffer, models::ShapeDraw* draw) {
    nn::gfx::GpuAddress params;
    draw->m_ParamBuffer.getGpuAddress(&params);
    buffer.current().SetConstantBuffer(3, nn::gfx::ShaderStage_Pixel, params, draw->m_ParamBuffer.m_Size);
    buffer.current().SetConstantBuffer(3, nn::gfx::ShaderStage_Vertex, params, draw->m_ParamBuffer.m_Size);
}

// Draws `count` instances of shape `shapeIndex` in the colour pass, with the grass program its
// material picks. Not static: main has only an inlined copy, taken in at the link (it widens the
// index again for each use).
void DrawGrassShape(GrassModel* model, CommandBuffer& buffer, s32 count, s32 shapeIndex) {
    u32 kind = model->m_Shapes[shapeIndex]->m_DrawPass;
    // Not the shapes of these kinds.
    if ((kind >= 2 && kind <= 7) || kind == 9 || kind == 10 || kind == 11) {
        return;
    }
    const nn::g3d::ResShape* res = model->m_G3dModel.GetShape(shapeIndex)->GetResource();
    s32 materialIndex = res->GetMaterialIndex();
    const models::ModelMaterial* material = model->m_Materials[materialIndex];
    // The program's option bits.
    u32 options = (material->m_UsesAltProgram ? -0x3ff : -0x400) + res->GetVtxSkinCount() * 0x400;
    // Option bit 2 "albedo_pattern": the albedo is a texture array (the instance's variant
    // picks its layer).
    if (model->m_MaterialParams[materialIndex].m_Texture.IsValid()) {
        options |= 2;
    }
    if (model->m_List68.size() != 0) {
        options |= 0x40;
    }
    if (model->m_DetailLayers.size() != 0) {
        options |= 4;
    }
    if (material->m_CullMode == 0) {  // two-sided
        options += 8;
    }
    if (model->m_UsesOcclusionMap[materialIndex] != 0) {
        options += 0x10;
    }
    if ((model->m_Behavior & 2) != 0) {
        options += 0x20;
    }
    if ((model->m_Behavior & 8) != 0 && model->m_UsesNormalMap[materialIndex] != 0) {
        options += 0x80;
    }
    if (model->m_UsesPatternMap[materialIndex] != 0) {
        options += 0x100;
    }
    if (model->m_UsesEdgeAreaMap[materialIndex] != 0) {
        options += 0x200;
    }
    if (model->m_FitShader == 0) {
        model->m_Manager->m_GobjManager->m_GrassShaders[static_cast<s32>(options)]->m_Program->Load(&buffer.current());
    } else if (model->m_FitShader == 1) {
        model->m_Manager->m_GobjManager->m_FitShaders[static_cast<s32>(options)]->m_Program->Load(&buffer.current());
    }
    CollectType type = static_cast<CollectType>(9);
    model->bindMaterial(buffer, type, shapeIndex);
    model->bindTextures(buffer, type, shapeIndex);
    BindShapeParams(buffer, model->m_ShapeDraws[shapeIndex].get());
    Shape* shape = model->m_Shapes[shapeIndex];
    nn::gfx::CommandBuffer& commands = buffer.current();
    commands.SetVertexState(&shape->m_VertexState);
    s32 vertexCount = shape->m_VertexBufferCount;
    NVNcommandBuffer* nvn = commands.GetNvnCommandBuffer();
    for (s32 j = 0; j < vertexCount; j++) {
        nvnCommandBufferBindVertexBuffer(nvn, j, shape->m_VertexBufferAddresses[j],
                                         shape->m_VertexBufferSizes[j]);
    }
    const nn::g3d::ResMesh* mesh = model->m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMesh(0);
    mesh->Draw(&buffer.current(), 0, mesh->GetSubMeshCount(), count);
}

// 0x710038d6e8
void GrassModel::drawShapes(CommandBuffer& buffer, s32 count) {
    nn::gfx::GpuAddress bones;
    m_Bones.getGpuAddress(&bones);
    buffer.current().SetConstantBuffer(5, nn::gfx::ShaderStage_Vertex, bones, sizeof(BonesBlock));

    GobjManager* gobj = m_Manager->m_GobjManager;
    s32 pass = gobj->m_DrawPass;
    const std::vector<s32>& visible = m_ShapeVisibility[gobj->pad_3a4];
    s32 shapeCount = m_G3dModel.GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        if (visible[i] == 0 || m_G3dModel.GetShape(i)->GetResource()->GetVtxSkinCount() == 0) {
            continue;
        }
        // The material's cull mode is 0 for none, 1 for front and 2 for back faces; only the
        // two-sided case has its own rasterizer here, every other mode is drawn back-culled.
        const models::ModelMaterial* cullMaterial =
            m_Materials[m_G3dModel.GetShape(i)->GetResource()->GetMaterialIndex()];
        bool isCulled = cullMaterial->m_CullMode != 0;
        buffer.current().SetRasterizerState(isCulled ? &m_CullRasterizer : &m_NoCullRasterizer);

        if (pass == 0) {
            DrawGrassShape(this, buffer, count, i);
        } else if (pass == 1) {
            // The shadow pass draws the shapes of kinds 1, 7, 8 and 9.
            switch (m_Shapes[i]->m_DrawPass) {
            case 1:
            case 7:
            case 8:
            case 9:
                break;
            default:
                continue;
            }
            s32 program =
                m_G3dModel.GetShape(i)->GetResource()->GetVtxSkinCount() * 2 + ((m_Behavior & 2) != 0 ? -1 : -2);
            m_Manager->m_GobjManager->m_ShadowShaders[program]->m_Program->Load(&buffer.current());
            Shape* shape = m_Shapes[i];
            nn::gfx::CommandBuffer& commands = buffer.current();
            commands.SetVertexState(&shape->m_VertexState);
            s32 vertexCount = shape->m_VertexBufferCount;
            NVNcommandBuffer* nvn = commands.GetNvnCommandBuffer();
            for (s32 j = 0; j < vertexCount; j++) {
                nvnCommandBufferBindVertexBuffer(nvn, j, shape->m_VertexBufferAddresses[j],
                                                 shape->m_VertexBufferSizes[j]);
            }
            const nn::g3d::ResMesh* mesh = m_G3dModel.GetShape(i)->GetResource()->GetMesh(0);
            mesh->Draw(&buffer.current(), 0, mesh->GetSubMeshCount(), count);
        }
    }
}

// 0x710038dbc0
void GrassModel::bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {
    models::DefaultObj::bindTextures(buffer, type, shapeIndex);
    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    // Both textures take the sampler of the material's first sampler. FAKE: each call takes a copy of
    // it (main keeps the slot in a register and stores it for each call).
    nn::gfx::DescriptorSlot sampler = m_G3dModel.GetMaterial(materialIndex)->GetResource()->GetSamplerSlot(0);
    const MaterialParam& param = m_MaterialParams[materialIndex];
    if (param.m_Texture.IsValid()) {
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, param.m_Texture,
                                              nn::gfx::DescriptorSlot(sampler));
    }
    if (m_DetailLayers.size() != 0) {
        nn::gfx::DescriptorSlot detail = m_Manager->m_TextureLibrary->findTexture(2, "detail");
        buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, detail, nn::gfx::DescriptorSlot(sampler));
    }
}

// 0x710038dcac
void GrassModel::setMaterialTextures(const void* textureFile) {
    m_TextureFile = textureFile;
    for (s32 i = 0; i < static_cast<const nn::gfx::ResTextureFile*>(m_TextureFile)->GetTextureCount(); i++) {
        const nn::gfx::ResTexture* texture =
            static_cast<const nn::gfx::ResTextureFile*>(m_TextureFile)->GetResTexture(i);
        const char* name = texture->GetName();
        if (std::strstr(name, "Mt_") == nullptr) {
            continue;
        }
        const nn::g3d::ResDic* dic = static_cast<const nn::g3d::ResModel*>(m_ResFile)->GetMaterialDic();
        if (dic == nullptr) {
            continue;
        }
        s32 matIndex = dic->FindIndex(name);
        if (matIndex == -1) {
            continue;
        }
        // Main reads the array length before it stores the slot.
        nn::gfx::DescriptorSlot slot = texture->GetUserDescriptorSlot();
        s32 format = texture->GetTextureInfo().GetArrayLength();
        m_MaterialParams[matIndex].m_Texture = slot;
        // FAKE: (docs/FAKES.md) memory clobber between the two element stores (gives main's x20/x21 allocation).
        FAKE_CLOBBER();
        m_MaterialParams[matIndex].m_Format = format;
    }
}

}  // namespace grass
}  // namespace gfx
