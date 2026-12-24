// gfx::grass::GrassModel: a graphics object that sways in the wind and is crushed when something steps on it:
// the grass and models like it.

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
/** Binds a vertex buffer (the graphics library's function pointer). */
inline void nvnCommandBufferBindVertexBuffer(NVNcommandBuffer* commandBuffer, int index, NVNbufferAddress buffer,
                                             size_t size) {
    pfnc_nvnCommandBufferBindVertexBuffer(commandBuffer, index, buffer, size);
}

namespace gfx {
namespace grass {

namespace {

/** Whether shader option `name` of `material` is "1". */
s32 ReadSwitchOption(const models::ModelMaterial* material, const char* name) {
    const char* value = material->m_ShaderAssign->FindShaderOption(name);
    return value != nullptr && value[0] == '1' ? 1 : 0;
}

/** The first int of user data `name` of `bone`, or `fallback` without one. */
s32 ReadIntUserData(const nn::g3d::ResBone* bone, const char* name, s32 fallback) {
    const nn::g3d::ResUserData* data = bone->FindUserData(name);
    return data != nullptr ? data->GetInt()[0] : fallback;
}

/**
 * Builds a rasterizer state from the default description changed by `setup` (util::InitializeRasterizerState
 * without the std::function).
 */
template <typename Setup>
inline void InitializeRasterizerState(nn::gfx::RasterizerState* state, Setup setup) {
    nn::gfx::RasterizerStateInfo info = {};
    info.SetDefault();
    setup(info);
    state->Initialize(&g_Manager->m_Device, info);
}

}  // namespace

GrassModel::GrassModel(Manager& manager, SceneObj* scene, const models::DefaultObj::CreateArg& arg)
    : models::DefaultObj(manager, scene, arg), m_AnimSets{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr}, m_NextSlot(0), m_HitSlot(-1), m_ReturnSlot(-1),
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
        matrix._m = nn::util::MatrixRowMajor4x3f::ConstantIdentity._m;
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
        memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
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
                m_BoundingMin._v = nn::util::neon::VectorSet(box->GetFloat()[0], box->GetFloat()[1],
                                                                      box->GetFloat()[2]);
                m_BoundingMax._v = nn::util::neon::VectorSet(box->GetFloat()[3], box->GetFloat()[4],
                                                                      box->GetFloat()[5]);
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

/** Steps the animation sets and works out each set's bone matrices. */
void GrassModel::calc() {
    m_Srt->update();

    // Writes the posed skeleton into the bank at `base`: the skinning products of the smooth
    // matrices, the rigid ones as they are. The colours are 1 for the fit joints and
    // weights[slot] for the others.
    auto writeBank = [this](s32 base, const f32* weights, s32 slot, const nn::g3d::ResSkeleton* res,
                            const s16* table, const float* inverses) {
        s32 smooth = res->GetSmoothMtxCount();
        const f32* weight = &weights[slot];
        for (s32 i = 0; i < smooth; i++) {
            s32 bone = table[i];
            // The world matrix of the bone times the inverse bind matrix.
            const nn::util::MatrixRowMajor4x3fType* world = m_G3dModel.GetSkeleton()->GetWorldMtxArray();
            const float* inverse = inverses + i * 12;
            nn::util::MatrixRowMajor4x4fType& out = m_BoneMatrices[base + i];
            float32x4x4_t inverseRows;
            nn::util::neon::MatrixTranspose4x3(&inverseRows, vld1q_f32(inverse), vld1q_f32(inverse + 4),
                                               vld1q_f32(inverse + 8));
            out._m = nn::util::neon::MatrixMultiply4x3(inverseRows, world[bone]._m);
            m_BoneColors[base + i]._v =
                vsetq_lane_f32(m_FitJoints[bone] ? 1.0f : *weight, m_BoneColors[base + i]._v, 0);
        }
        s32 count = res->GetSmoothMtxCount() + res->GetRigidMtxCount();
        for (s32 i = smooth; i < count; i++) {
            const nn::util::MatrixRowMajor4x3fType* world = m_G3dModel.GetSkeleton()->GetWorldMtxArray();
            s32 bone = table[i];
            const nn::util::MatrixRowMajor4x3fType* source = &world[bone];
            std::memmove(&m_BoneMatrices[base + i], source, sizeof(*source));
            nn::util::Vector4f& color = m_BoneColors[base + i];
            color._v = vsetq_lane_f32(m_FitJoints[bone] ? 1.0f : *weight, color._v, 0);
        }
    };

    // The idle sway: each of the four sets plays "C1" a frame offset apart. Its pose goes into
    // bank 0 of the set's four banks, after the older poses were moved one bank on, so that an
    // instance picking bank `i & 3` of a set is `i & 3` frames behind.
    for (s32 set = 0; set < ANIMATED_SET_COUNT; set++) {
        m_G3dModel.GetSkeleton()->ClearLocalMtx();
        ModelAnimSet* animSet = m_AnimSets[set].get();
        for (size_t i = 0; i < animSet->m_Anims.size(); i++) {
            if (ModelAnim* anim = animSet->m_Anims[i].get()) {
                anim->calc();
            }
        }
        animSet->m_SkeletalBlend->calculate();
        ModelAnimSet* applySet = m_AnimSets[set].get();
        for (const std::unique_ptr<gfx::anim::Anim>& animSlot : applySet->m_Anims) {
            ModelAnim* anim = animSlot.get();
            if (anim != nullptr) {
                anim->applyModelAnims();
            }
        }
        applySet->m_SkeletalBlend->applyTo();
        if (!m_Manager->m_GobjManager->m_IsAnimePaused) {
            m_AnimSets[set]->calc();
        }
        m_G3dModel.CalculateWorld(m_Srt->m_WorldMatrix);
        const nn::g3d::ResSkeleton* res = m_G3dModel.GetSkeleton()->GetResource();
        const s16* table = res->GetMtxToBoneTable();
        const float* inverses = res->GetInvModelMtx(0);
        s32 base = set * BONES_PER_SET;
        for (s32 bank = BANKS_PER_SET - 1; bank >= 1; bank--) {
            for (s32 i = 0; i < BONES_PER_BANK; i++) {
                s32 to = base + bank * BONES_PER_BANK + i;
                s32 from = to - BONES_PER_BANK;
                m_BoneMatrices[to] = m_BoneMatrices[from];
                m_BoneColors[to] = m_BoneColors[from];
            }
        }
        const f32 idleWeight = 0.0f;
        writeBank(base, &idleWeight, 0, res, table, inverses);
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
    for (s32 slot = 0; slot <= SLOT_COUNT; slot++) {
        std::unique_ptr<ModelAnimSet>& anims = m_AnimSets[ANIMATED_SET_COUNT + slot];
        s32& state = m_InstanceStates[slot];
        f32& weight = m_SlotWeights[slot];
        weight = 0.0f;
        if (slot == SLOT_COUNT) {
            // The last slot always holds the crushed pose.
            if (anims->m_Anims[0] == nullptr && anims->hasAnime("C2")) {
                anims->play("C2", 0, 0);
            }
            state = STATE_CRUSH_OVER;
            weight = 1.0f;
        } else if (state == STATE_CRUSHED) {
            ModelAnim* first = anims->m_Anims[0].get();
            if (first == nullptr || first->m_IsLooped) {
                if (anims->hasAnime("C2")) {
                    anims->play("C2", 0, 0);
                }
                state++;
            }
            weight = 1.0f;
        } else if (state == STATE_CRUSH_OVER) {
            weight = 1.0f;
        } else if (state == STATE_RETURNING) {
            ModelAnim* first = anims->m_Anims[0].get();
            if (first == nullptr || first->m_IsLooped) {
                state = STATE_RETURNED;
                first = anims->m_Anims[0].get();
            }
            f32 value = 0.0f;
            if (first != nullptr && first->m_FrameCtrl != nullptr && first->m_FrameCtrl->m_EndFrame > 0.0f) {
                value = 1.0f - first->m_FrameCtrl->m_Frame / first->m_FrameCtrl->m_EndFrame;
            }
            weight = value;
        }
    }

    // Each slot's pose goes into its own bank, after the idle ones, the colour weighing it.
    for (s32 slot = 0; slot <= SLOT_COUNT; slot++) {
        m_G3dModel.GetSkeleton()->ClearLocalMtx();
        ModelAnimSet* animSet = m_AnimSets[ANIMATED_SET_COUNT + slot].get();
        for (size_t i = 0; i < animSet->m_Anims.size(); i++) {
            if (ModelAnim* anim = animSet->m_Anims[i].get()) {
                anim->calc();
            }
        }
        animSet->m_SkeletalBlend->calculate();
        ModelAnimSet* applySet = m_AnimSets[ANIMATED_SET_COUNT + slot].get();
        for (const std::unique_ptr<gfx::anim::Anim>& animSlot : applySet->m_Anims) {
            ModelAnim* anim = animSlot.get();
            if (anim != nullptr) {
                anim->applyModelAnims();
            }
        }
        applySet->m_SkeletalBlend->applyTo();
        if (!m_Manager->m_GobjManager->m_IsAnimePaused) {
            m_AnimSets[ANIMATED_SET_COUNT + slot]->calc();
        }
        m_G3dModel.CalculateWorld(m_Srt->m_WorldMatrix);
        const nn::g3d::ResSkeleton* res = m_G3dModel.GetSkeleton()->GetResource();
        const s16* table = res->GetMtxToBoneTable();
        const float* inverses = res->GetInvModelMtx(0);
        writeBank((ANIMATED_SET_COUNT * BANKS_PER_SET + slot) * BONES_PER_BANK, m_SlotWeights, slot, res, table,
                  inverses);
    }
    m_HitSlot = -1;
    m_ReturnSlot = -1;
}

/** The materials of the g3d model, then the bone matrices into the uniform buffer. */
void GrassModel::calcWorld() {
    m_CalcBufferIndex = 1 - m_CalcBufferIndex;
    m_G3dModel.CalculateMaterial(m_CalcBufferIndex);
    writeShapeParams();
    BonesBlock* block = m_Bones.map<BonesBlock>();
    if (block != nullptr) {
        for (s32 i = 0; i < BONE_MATRIX_COUNT; i++) {
            // FAKE: a cast to a matrix of another type: the first three columns of the 4x4 matrix are stored,
            // by columns.
            nn::util::MatrixStore(&block->m_Bones[i].m_Matrix, reinterpret_cast<const nn::util::MatrixRowMajor4x3fType&>(m_BoneMatrices[i]));
            nn::util::VectorStore(&block->m_Bones[i].m_Color, m_BoneColors[i]);
        }
        m_Bones.unmap();
    }
}

/** Binds the shape's parameter block as constant buffer 3 of the vertex and pixel stages. */
static void BindShapeParams(CommandBuffer& buffer, models::ShapeDraw* draw) {
    nn::gfx::GpuAddress params;
    draw->m_ParamBuffer.getGpuAddress(&params);
    buffer.current().SetConstantBuffer(3, nn::gfx::ShaderStage_Pixel, params, draw->m_ParamBuffer.m_Size);
    buffer.current().SetConstantBuffer(3, nn::gfx::ShaderStage_Vertex, params, draw->m_ParamBuffer.m_Size);
}

/**
 * Draws `count` instances of shape `shapeIndex` in the colour pass, with the grass program its material
 * picks.
 */
void DrawGrassShape(GrassModel* model, CommandBuffer& buffer, s32 count, s32 shapeIndex) {
    u32 kind = model->m_Shapes[shapeIndex]->m_DrawPass;
    // The shapes that belong only to shadow passes are left out.
    if ((kind >= Shape::DRAW_PASS_STENCIL_ELLIPSE && kind <= Shape::DRAW_PASS_SUN_POINT_SHADOW) ||
        kind == Shape::DRAW_PASS_SHADOWS || kind == Shape::DRAW_PASS_SHADOW_10 || kind == Shape::DRAW_PASS_SHADOW_11) {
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
        model->m_Manager->m_GobjManager->m_Shaders.m_Main[static_cast<s32>(options)]->m_Program->Load(&buffer.current());
    } else if (model->m_FitShader == 1) {
        model->m_Manager->m_GobjManager->m_Shaders.m_Fit[static_cast<s32>(options)]->m_Program->Load(&buffer.current());
    }
    CollectType type = COLLECT_TYPE_DEFAULT;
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

/**
 * Draws every shape the graphics-object manager's visibility set shows, with the grass program its material
 * picks.
 */
void GrassModel::drawShapes(CommandBuffer& buffer, s32 count) {
    nn::gfx::GpuAddress bones;
    m_Bones.getGpuAddress(&bones);
    buffer.current().SetConstantBuffer(5, nn::gfx::ShaderStage_Vertex, bones, sizeof(BonesBlock));

    GobjManager* gobj = m_Manager->m_GobjManager;
    s32 pass = gobj->m_DrawPass;
    const std::vector<s32>& visible = m_ShapeVisibility[gobj->m_VisibilitySet];
    s32 shapeCount = m_G3dModel.GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        if (visible[i] == 0 || m_G3dModel.GetShape(i)->GetResource()->GetVtxSkinCount() == 0) {
            continue;
        }
        // Only a two-sided material has a rasterizer of its own; every other cull mode draws the front faces.
        const models::ModelMaterial* cullMaterial =
            m_Materials[m_G3dModel.GetShape(i)->GetResource()->GetMaterialIndex()];
        bool isCulled = cullMaterial->m_CullMode != models::ModelMaterial::CULL_NONE;
        buffer.current().SetRasterizerState(isCulled ? &m_CullRasterizer : &m_NoCullRasterizer);

        if (pass == GobjManager::DRAW_PASS_SCENE) {
            DrawGrassShape(this, buffer, count, i);
        } else if (pass == GobjManager::DRAW_PASS_SHADOW) {
            // The shadow pass draws the shapes that cast the sun's shadow.
            switch (m_Shapes[i]->m_DrawPass) {
            case Shape::DRAW_PASS_SCENE_AND_SUN_SPOT:
            case Shape::DRAW_PASS_SUN_POINT_SHADOW:
            case Shape::DRAW_PASS_SCENE_AND_SHADOWS:
            case Shape::DRAW_PASS_SHADOWS:
                break;
            default:
                continue;
            }
            s32 program =
                m_G3dModel.GetShape(i)->GetResource()->GetVtxSkinCount() * 2 + ((m_Behavior & 2) != 0 ? -1 : -2);
            m_Manager->m_GobjManager->m_Shaders.m_Shadow[program]->m_Program->Load(&buffer.current());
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

/** Binds the textures DefaultObj binds, then the material's own texture and the "detail" texture. */
void GrassModel::bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex) {
    models::DefaultObj::bindTextures(buffer, type, shapeIndex);
    s32 materialIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    // Both textures take the sampler of the material's first sampler.
    // FAKE: each call takes a copy of it.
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

/** Gives each material whose name the texture file has ("Mt_" names) that texture. */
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
        nn::gfx::DescriptorSlot slot = texture->GetUserDescriptorSlot();
        s32 format = texture->GetTextureInfo().GetArrayLength();
        m_MaterialParams[matIndex].m_Texture = slot;
        // FAKE: FAKE_CLOBBER has no effect; it keeps the order of the two writes.
        FAKE_CLOBBER();
        m_MaterialParams[matIndex].m_Format = format;
    }
}

}  // namespace grass
}  // namespace gfx
