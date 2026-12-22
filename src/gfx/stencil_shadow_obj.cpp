// gfx::StencilShadowObj, the stencil shadows of the map.
//
// Lambda numbers: the constructor's skeleton fills are $_0-$_3 and _initializeVolumePrimitive's
// state lambdas $_6-$_13 ($_4 and $_5 are the local lambdas of calc and draw, so those come first).

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "fake.h"
#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/state.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_MathTypes.h"

extern "C" {
extern void (*pfnc_nvnCommandBufferBindPolygonState)(NVNcommandBuffer* commandBuffer,
                                                     const NVNpolygonState* state);  // 0x7102501f18
inline void nvnCommandBufferBindPolygonState(NVNcommandBuffer* commandBuffer, const NVNpolygonState* state) {
    pfnc_nvnCommandBufferBindPolygonState(commandBuffer, state);
}
}

namespace gfx {

namespace {

// The per-instance constants of the box casters: a 3x4 matrix and a vector per instance.
struct BoxSkeletonBlock {
    static const s32 BONE_COUNT = 0x400;
    nn::util::FloatColumnMajor4x3 m_Matrices[BONE_COUNT];  // 0x0000
    nn::util::Float4 m_Params[BONE_COUNT];                 // 0xc000
};
static_assert(sizeof(BoxSkeletonBlock) == StencilShadowObj::BOX_SKELETON_SIZE, "BoxSkeletonBlock size");

// The per-instance constants of the circle, ellipse and richbox casters: a 3x4 matrix and three
// vectors per instance (the footprint, then darkness and length, then the soft edge and the top
// offset; calc writes them).
struct RichShapeSkeletonBlock {
    static const s32 BONE_COUNT = 0x200;
    nn::util::FloatColumnMajor4x3 m_Matrices[BONE_COUNT];  // 0x0000
    nn::util::Float4 m_Params[BONE_COUNT];                 // 0x6000
    nn::util::Float4 m_Params2[BONE_COUNT];                // 0x8000
    nn::util::Float4 m_Params3[BONE_COUNT];                // 0xa000
};
static_assert(sizeof(RichShapeSkeletonBlock) == StencilShadowObj::RICH_SKELETON_SIZE, "RichShapeSkeletonBlock size");

// Identity matrices and zero vectors (the constructor's fills leave m_Params3 alone).
void ResetBlock(BoxSkeletonBlock* block) {
    for (s32 i = 0; i < BoxSkeletonBlock::BONE_COUNT; i++) {
        nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
    }
}

void ResetBlock(RichShapeSkeletonBlock* block) {
    for (s32 i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
        nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
        nn::util::VectorStore(&block->m_Params2[i], nn::util::Vector4f::ConstantZero);
    }
}

}  // namespace

// The shadow volume: a unit cube, four vertices per face (position, face normal), 0x7100d20240.
struct VolumeVertex {
    f32 m_Position[4];
    f32 m_Normal[3];
};
static_assert(sizeof(VolumeVertex) == 0x1c, "");

static const VolumeVertex s_VolumeVertices[24] = {
    {{-0.5f, 0.5f, -0.5f, 1.0f}, {0.0f, 0.0f, -1.0f}},
    {{0.5f, 0.5f, -0.5f, 1.0f}, {0.0f, 0.0f, -1.0f}},
    {{-0.5f, -0.5f, -0.5f, 1.0f}, {0.0f, 0.0f, -1.0f}},
    {{0.5f, -0.5f, -0.5f, 1.0f}, {0.0f, 0.0f, -1.0f}},
    {{0.5f, 0.5f, -0.5f, 1.0f}, {1.0f, 0.0f, 0.0f}},
    {{0.5f, 0.5f, 0.5f, 1.0f}, {1.0f, 0.0f, 0.0f}},
    {{0.5f, -0.5f, -0.5f, 1.0f}, {1.0f, 0.0f, 0.0f}},
    {{0.5f, -0.5f, 0.5f, 1.0f}, {1.0f, 0.0f, 0.0f}},
    {{0.5f, 0.5f, 0.5f, 1.0f}, {0.0f, 0.0f, 1.0f}},
    {{-0.5f, 0.5f, 0.5f, 1.0f}, {0.0f, 0.0f, 1.0f}},
    {{0.5f, -0.5f, 0.5f, 1.0f}, {0.0f, 0.0f, 1.0f}},
    {{-0.5f, -0.5f, 0.5f, 1.0f}, {0.0f, 0.0f, 1.0f}},
    {{-0.5f, 0.5f, 0.5f, 1.0f}, {-1.0f, 0.0f, 0.0f}},
    {{-0.5f, 0.5f, -0.5f, 1.0f}, {-1.0f, 0.0f, 0.0f}},
    {{-0.5f, -0.5f, 0.5f, 1.0f}, {-1.0f, 0.0f, 0.0f}},
    {{-0.5f, -0.5f, -0.5f, 1.0f}, {-1.0f, 0.0f, 0.0f}},
    {{-0.5f, 0.5f, 0.5f, 1.0f}, {0.0f, 1.0f, 0.0f}},
    {{0.5f, 0.5f, 0.5f, 1.0f}, {0.0f, 1.0f, 0.0f}},
    {{-0.5f, 0.5f, -0.5f, 1.0f}, {0.0f, 1.0f, 0.0f}},
    {{0.5f, 0.5f, -0.5f, 1.0f}, {0.0f, 1.0f, 0.0f}},
    {{-0.5f, -0.5f, -0.5f, 1.0f}, {0.0f, -1.0f, 0.0f}},
    {{0.5f, -0.5f, -0.5f, 1.0f}, {0.0f, -1.0f, 0.0f}},
    {{-0.5f, -0.5f, 0.5f, 1.0f}, {0.0f, -1.0f, 0.0f}},
    {{0.5f, -0.5f, 0.5f, 1.0f}, {0.0f, -1.0f, 0.0f}},
};

// Its triangle list (0x7100d204e0).
static const u32 s_VolumeIndices[0x6c] = {
    0, 1, 2, 1, 3, 2, 4, 5, 6, 5, 7, 6,
    8, 9, 10, 9, 11, 10, 12, 13, 14, 13, 15, 14,
    16, 17, 18, 17, 19, 18, 20, 21, 22, 21, 23, 22,
    18, 19, 0, 19, 1, 0, 1, 4, 3, 4, 6, 3,
    2, 3, 20, 3, 21, 20, 0, 2, 13, 2, 15, 13,
    16, 18, 12, 18, 13, 12, 19, 17, 4, 17, 5, 4,
    6, 7, 21, 7, 23, 21, 20, 22, 15, 22, 14, 15,
    17, 16, 8, 16, 9, 8, 7, 5, 10, 5, 8, 10,
    10, 11, 23, 11, 22, 23, 11, 9, 14, 9, 12, 14,
};

// The stencil settings are cleared as a whole (padding included), then set.
static ScreenSpaceObj::InitArg MakeVolumeInitArg() {
    ScreenSpaceObj::InitArg arg(1);
    arg.m_Stencil.m_StencilTest = true;
    arg.m_Stencil.m_StencilRef = 0;
    arg.m_Stencil.m_StencilReadMask = 7;
    arg.m_Stencil.m_StencilWriteMask = 7;
    arg.m_Stencil.m_StencilFunction = nn::gfx::ComparisonFunction_Less;
    arg.m_Stencil.m_ClearsStencil = true;
    return arg;
}

// 0x710036a85c
StencilShadowObj::StencilShadowObj(Manager& manager) : ScreenSpaceObj(manager, MakeVolumeInitArg()) {
    m_Kinds[KIND_BOX].m_StencilShader = std::make_shared<Shader>("shadow", "stencil_box");
    m_Kinds[KIND_BOX].m_StencilShader->addOption("shader_pass", 0);
    m_Kinds[KIND_BOX].m_StencilShader->selectProgram();
    m_Kinds[KIND_BOX].m_ShadeShader = std::make_shared<Shader>("shadow", "stencil_box");
    m_Kinds[KIND_BOX].m_ShadeShader->addOption("shader_pass", 1);
    m_Kinds[KIND_BOX].m_ShadeShader->selectProgram();

    m_Kinds[KIND_CIRCLE].m_StencilShader = std::make_shared<Shader>("shadow", "stencil_circle");
    m_Kinds[KIND_CIRCLE].m_StencilShader->addOption("shader_pass", 0);
    m_Kinds[KIND_CIRCLE].m_StencilShader->selectProgram();
    m_Kinds[KIND_CIRCLE].m_ShadeShader = std::make_shared<Shader>("shadow", "stencil_circle");
    m_Kinds[KIND_CIRCLE].m_ShadeShader->addOption("shader_pass", 1);
    m_Kinds[KIND_CIRCLE].m_ShadeShader->selectProgram();

    m_Kinds[KIND_ELLIPSE].m_StencilShader = std::make_shared<Shader>("shadow", "stencil_ellipse");
    m_Kinds[KIND_ELLIPSE].m_StencilShader->addOption("shader_pass", 0);
    m_Kinds[KIND_ELLIPSE].m_StencilShader->selectProgram();
    m_Kinds[KIND_ELLIPSE].m_ShadeShader = std::make_shared<Shader>("shadow", "stencil_ellipse");
    m_Kinds[KIND_ELLIPSE].m_ShadeShader->addOption("shader_pass", 1);
    m_Kinds[KIND_ELLIPSE].m_ShadeShader->selectProgram();

    m_Kinds[KIND_RICHBOX].m_StencilShader = std::make_shared<Shader>("shadow", "stencil_richbox");
    m_Kinds[KIND_RICHBOX].m_StencilShader->addOption("shader_pass", 0);
    m_Kinds[KIND_RICHBOX].m_StencilShader->selectProgram();
    m_Kinds[KIND_RICHBOX].m_ShadeShader = std::make_shared<Shader>("shadow", "stencil_richbox");
    m_Kinds[KIND_RICHBOX].m_ShadeShader->addOption("shader_pass", 1);
    m_Kinds[KIND_RICHBOX].m_ShadeShader->selectProgram();

    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();
    m_PassShader = std::make_shared<Shader>("filter", "pass");
    m_PassShader->selectProgram();

    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_Kinds[KIND_BOX].m_Skeleton.initialize(memory, sizeof(BoxSkeletonBlock));
    // 0x710036edd8
    m_Kinds[KIND_BOX].m_Skeleton.fill<BoxSkeletonBlock>([](BoxSkeletonBlock* block) { ResetBlock(block); });
    m_Kinds[KIND_CIRCLE].m_Skeleton.initialize(memory, sizeof(RichShapeSkeletonBlock));
    // 0x710036ef0c
    m_Kinds[KIND_CIRCLE].m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });
    m_Kinds[KIND_ELLIPSE].m_Skeleton.initialize(memory, sizeof(RichShapeSkeletonBlock));
    // 0x710036f050
    m_Kinds[KIND_ELLIPSE].m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });
    m_Kinds[KIND_RICHBOX].m_Skeleton.initialize(memory, sizeof(RichShapeSkeletonBlock));
    // 0x710036f190
    m_Kinds[KIND_RICHBOX].m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });

    m_ParamBuffer.initialize(memory, 0x10);
    m_ParamBuffer.clear<math::Vec4>();

    {
        nn::gfx::SamplerInfo samplerInfo;
        samplerInfo.SetDefault();
        m_Sampler.Initialize(&g_Manager->m_Device, samplerInfo);
        m_SamplerSlot = g_Manager->registerSampler(&m_Sampler);
    }

    nn::gfx::Device* device = &m_Manager->m_Device;
    m_VertexLayout.addAttribute(0, nn::gfx::AttributeFormat_32_32_32_32_Float);
    m_VertexLayout.addAttribute(1, nn::gfx::AttributeFormat_32_32_32_Float);
    m_VertexLayout.initialize(0x1c);

    GpuMemory* bufferMemory = m_Manager->m_BufferMemory;
    m_VertexCount = 0x18;
    m_IndexCount = 0x6c;
    {
        nn::gfx::BufferInfo bufInfo;
        bufInfo.SetDefault();
        bufInfo.SetSize(sizeof(s_VolumeVertices));
        bufInfo.SetGpuAccessFlags(nn::gfx::GpuAccess_VertexBuffer);
        size_t align = nn::gfx::Buffer::GetBufferAlignment(device, bufInfo);
        ptrdiff_t offset = bufferMemory->allocate(align, sizeof(s_VolumeVertices));
        m_VertexBuffer.Initialize(device, bufInfo, &bufferMemory->m_Pool, offset, bufInfo.GetSize());
        std::memcpy(m_VertexBuffer.Map(), s_VolumeVertices, sizeof(s_VolumeVertices));
        m_VertexBuffer.Unmap();
    }
    {
        nn::gfx::BufferInfo bufInfo;
        bufInfo.SetDefault();
        bufInfo.SetSize(sizeof(s_VolumeIndices));
        bufInfo.SetGpuAccessFlags(nn::gfx::GpuAccess_IndexBuffer);
        size_t align = nn::gfx::Buffer::GetBufferAlignment(device, bufInfo);
        ptrdiff_t offset = bufferMemory->allocate(align, sizeof(s_VolumeIndices));
        m_IndexBuffer.Initialize(device, bufInfo, &bufferMemory->m_Pool, offset, bufInfo.GetSize());
        std::memcpy(m_IndexBuffer.Map(), s_VolumeIndices, sizeof(s_VolumeIndices));
        m_IndexBuffer.Unmap();
    }

    util::InitializeBlendState(&m_VolumeBlendState, 0, 1, 0xf, false);

    {
        nn::gfx::RasterizerStateInfo rasterInfo = {};
        rasterInfo.SetDefault();
        rasterInfo.SetFillMode(nn::gfx::FillMode_Solid);
        rasterInfo.SetCullMode(nn::gfx::CullMode_Back);
        rasterInfo.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        rasterInfo.SetDepthClipEnabled(false);
        rasterInfo.SetScissorEnabled(true);
        m_Rasterizer.Initialize(&g_Manager->m_Device, rasterInfo);
    }

    _initializeVolumePrimitive();

    {
        nn::gfx::BlendStateInfo blendInfo = {};
        blendInfo.SetDefault();
        nn::gfx::BlendTargetStateInfo* target = new nn::gfx::BlendTargetStateInfo();
        target->SetDefault();
        target->SetBlendEnabled(true);
        target->SetSourceColorBlendFactor(nn::gfx::BlendFactor_One);
        target->SetDestinationColorBlendFactor(nn::gfx::BlendFactor_Zero);
        target->SetColorBlendFunction(static_cast<nn::gfx::BlendFunction>(0));
        target->SetSourceAlphaBlendFactor(nn::gfx::BlendFactor_One);
        target->SetDestinationAlphaBlendFactor(nn::gfx::BlendFactor_One);
        target->SetAlphaBlendFunction(static_cast<nn::gfx::BlendFunction>(4));
        target->SetChannelMask(0xf);
        blendInfo.SetBlendTargetStateInfoArray(target, 1);
        size_t memSize = nn::gfx::BlendState::GetRequiredMemorySize(blendInfo);
        void* mem = mem::g_Manager->Alloc(memSize, 8, 3);
        m_DarkenBlendState.SetMemory(mem, memSize);
        m_DarkenBlendState.Initialize(&g_Manager->m_Device, blendInfo);
        delete target;
    }

    m_ShadowTexture = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_Darkness = 0.5f;
    m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
}

// 0x710036bfc8
StencilShadowObj::~StencilShadowObj() {
    nn::gfx::Device* managerDevice = &m_Manager->m_Device;
    util::FinalizeBlendState(&m_VolumeBlendState);
    m_Rasterizer.Finalize(&g_Manager->m_Device);
    m_VolumeRasterizer.Finalize(&g_Manager->m_Device);
    for (nn::gfx::DepthStencilState& state : m_VolumeStates) {
        state.Finalize(&g_Manager->m_Device);
    }
    for (nn::gfx::DepthStencilState& state : m_VolumeStates2) {
        state.Finalize(&g_Manager->m_Device);
    }
    m_ClearState.Finalize(&g_Manager->m_Device);
    nn::gfx::Device* vertexDevice = &g_Manager->m_Device;
    void* vertexMemory = m_VertexLayout.m_State.GetMemory();
    m_VertexLayout.m_State.Finalize(vertexDevice);
    if (vertexMemory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(vertexMemory);
    }
    for (nn::gfx::Buffer* buffer : {&m_IndexBuffer, &m_VertexBuffer}) {
        buffer->Finalize(managerDevice);
    }
    util::FinalizeBlendState(&m_DarkenBlendState);
    m_Sampler.Finalize(&g_Manager->m_Device);
    for (VolumeKind& kind : m_Kinds) {
        kind.m_Skeleton.finalize();
    }
    m_ParamBuffer.finalize();
}

static inline __attribute__((always_inline)) void GatherStencilCasters(SceneObj* scene, models::CalcViewArg* arg,
                                                                      models::CalcViewArg::Type type) {
    arg->m_Type = type;
    arg->m_HasBounds = false;
    arg->m_Boxes.clear();
    arg->m_BoxMtxs.clear();
    arg->m_BoxShapes.clear();
    arg->m_BoxDarkness.clear();
    arg->m_BoxBlurs.clear();
    arg->m_BoxRadii.clear();
    arg->m_Count = 0;
    arg->m_Bounds.min = {{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f}};
    arg->m_Bounds.max = {{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f}};
    scene->waitUpdateTask();
    for (ModelObj* model : scene->m_Models) {
        if ((model->m_HideFlags & 7) == 0) {
            model->calcView(arg);
        }
    }
}

static inline __attribute__((always_inline)) nn::g3d::Aabb ComputeCasterAabb(
    const nn::util::MatrixRowMajor4x3fType& mtx, f32 length, float32x4_t* outMaxRaw = nullptr) {
    float32x4_t minV = {FLT_MAX, FLT_MAX, FLT_MAX, 0.0f};
    float32x4_t maxV = {-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f};
    for (s32 sz = -1; sz <= 1; sz += 2) {
        for (s32 sx = -1; sx <= 1; sx += 2) {
            for (s32 sy = 1; sy >= -1; sy -= 2) {
                math::Vec3 corner(sx * 0.5f, sy * 0.5f, sz * 0.5f);
                math::Vec3 p;
                nn::util::VectorTransform(&p, corner, mtx);
                minV = vminq_f32(minV, p._v);
                maxV = vmaxq_f32(maxV, p._v);
            }
        }
    }
    if (outMaxRaw != nullptr) {
        *outMaxRaw = maxV;
    }
    nn::g3d::Aabb aabb;
    float32x4_t minVec = vdupq_n_f32(0.0f);
    minVec = vsetq_lane_f32(vgetq_lane_f32(minV, 0), minVec, 0);
    minVec = vsetq_lane_f32(vgetq_lane_f32(minV, 1) - std::fabs(length), minVec, 1);
    minVec = vsetq_lane_f32(vgetq_lane_f32(minV, 2), minVec, 2);
    aabb.min._v = minVec;
    aabb.max._v = maxV;
    aabb.max._v[3] = 0.0f;
    return aabb;
}

static inline __attribute__((always_inline)) f32 DistanceSqPointAabb(const math::Vec3& p, const nn::g3d::Aabb& aabb) {
    f32 dx = 0.0f;
    if (p.get_x() > aabb.max._v[0]) {
        dx = p.get_x() - aabb.max._v[0];
    } else if (p.get_x() < aabb.min._v[0]) {
        dx = aabb.min._v[0] - p.get_x();
    }
    f32 dy = 0.0f;
    if (p.get_y() > aabb.max._v[1]) {
        dy = p.get_y() - aabb.max._v[1];
    } else if (p.get_y() < aabb.min._v[1]) {
        dy = aabb.min._v[1] - p.get_y();
    }
    f32 dz = 0.0f;
    if (p.get_z() > aabb.max._v[2]) {
        dz = p.get_z() - aabb.max._v[2];
    } else if (p.get_z() < aabb.min._v[2]) {
        dz = aabb.min._v[2] - p.get_z();
    }
    f32 distSq = 0.0f;
    distSq += dx * dx;
    distSq += dy * dy;
    distSq += dz * dz;
    return distSq;
}

// 0x710036ca14
void StencilShadowObj::calc() {
    ScreenSpaceObj::calc();

    models::CalcViewArg* boxArg = &m_CasterArgs[KIND_BOX];
    models::CalcViewArg* circleArg = &m_CasterArgs[KIND_CIRCLE];
    models::CalcViewArg* ellipseArg = &m_CasterArgs[KIND_ELLIPSE];
    models::CalcViewArg* richBoxArg = &m_CasterArgs[KIND_RICHBOX];

    GatherStencilCasters(m_Scene, ellipseArg, models::CalcViewArg::TYPE_STENCIL_SHADOW_2);
    GatherStencilCasters(m_Scene, boxArg, models::CalcViewArg::TYPE_STENCIL_SHADOW_3);
    GatherStencilCasters(m_Scene, circleArg, models::CalcViewArg::TYPE_STENCIL_SHADOW_4);
    GatherStencilCasters(m_Scene, richBoxArg, models::CalcViewArg::TYPE_STENCIL_SHADOW_5);

    m_Kinds[KIND_BOX].m_Skeleton.m_Current ^= 1;
    m_Kinds[KIND_CIRCLE].m_Skeleton.m_Current ^= 1;
    m_Kinds[KIND_ELLIPSE].m_Skeleton.m_Current ^= 1;
    m_Kinds[KIND_RICHBOX].m_Skeleton.m_Current ^= 1;
    m_ParamBuffer.m_Current ^= 1;

    nn::util::Vector3f nearEye;
    {
        nn::util::Vector3f eyeAndDir[2];
        m_Camera->m_View->getEyeAndDir(static_cast<math::Vec3*>(&eyeAndDir[0]),
                                       static_cast<math::Vec3*>(&eyeAndDir[1]));
        nearEye = static_cast<math::Vec3&>(eyeAndDir[0]) +
                  static_cast<math::Vec3&>(eyeAndDir[1]) * m_Camera->m_Projection->m_Near;
    }
    math::Vec3 worldZero;
    m_Camera->calcWorldPos(&worldZero, math::Vec3(1.0f, -1.0f, 0.0f), 0.0f);
    f32 nearDist = (worldZero - static_cast<math::Vec3&>(nearEye)).Length();

    auto fillRichKind = [&](Kind kind, models::CalcViewArg* arg, bool isRichBox) __attribute__((always_inline)) {
        VolumeKind& vk = m_Kinds[kind];
        vk.m_Count = 0;
        UniformBuffer* skel = &vk.m_Skeleton;
        // FAKE: FAKE_VALUE_VOLATILE (docs/FAKES.md): keeps &m_Skeleton materialized so Map uses add+madd+add #0x10.
        FAKE_VALUE_VOLATILE(skel);
        void* blockRaw = skel->m_Buffers[skel->m_Current].m_Buffer.Map();
        f32 nearDistSq = nearDist * nearDist;
        for (size_t i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
            if (i == static_cast<u32>(arg->m_Boxes.size())) {
                break;
            }
            const nn::util::MatrixRowMajor4x3fType& mtx = arg->m_BoxMtxs[i];
            const f32& length = arg->m_BoxShapes[i];
            const f32& darkness = arg->m_BoxDarkness[i];
            const f32& blur = arg->m_BoxBlurs[i];
            const f32* radii = isRichBox ? &arg->m_BoxRadii[i] : nullptr;
            float32x4_t maxRaw;
            nn::g3d::Aabb aabb = ComputeCasterAabb(mtx, length, &maxRaw);
            if (!m_Camera->m_RenderView.TestIntersection(aabb)) {
                continue;
            }
            f32 distSq = DistanceSqPointAabb(static_cast<math::Vec3&>(nearEye), aabb);
            f32 topOffset = vgetq_lane_f32(maxRaw, 1) - worldZero.get_y();
            if (!(distSq <= nearDistSq)) {
                topOffset = 0.0f;
            }
            nn::util::MatrixStore(&static_cast<nn::util::FloatColumnMajor4x3*>(blockRaw)[vk.m_Count], mtx);

            math::Vec3 pos;
            nn::util::MatrixGetAxisW(&pos, mtx);
            math::Vec3 axX, axY, axZ;
            nn::util::VectorTransformNormal(&axX, math::Vec3(1.0f, 0.0f, 0.0f), mtx);
            nn::util::VectorTransformNormal(&axY, math::Vec3(0.0f, 1.0f, 0.0f), mtx);
            nn::util::VectorTransformNormal(&axZ, math::Vec3(0.0f, 0.0f, 1.0f), mtx);
            axX.set_y(0.0f);
            axY.set_y(0.0f);
            axZ.set_y(0.0f);
            f32 lenX = axX.Length();
            f32 lenY = axY.Length();
            f32 lenZ = axZ.Length();
            nn::util::Vector3f majorDir = axX;
            f32 majorLen = lenX;
            if (lenY > majorLen) {
                majorDir = axY;
                majorLen = lenY;
            }
            if (lenZ > majorLen) {
                majorDir = axZ;
                majorLen = lenZ;
            }
            math::Vec3 majorNorm(majorDir);
            majorNorm.Normalize();
            math::Vec3 perp(majorNorm.get_z(), 0.0f, -majorNorm.get_x());
            f32 e0 = std::fabs(axX.Dot(perp));
            f32 e1 = std::fabs(axY.Dot(perp));
            f32 e2 = std::fabs(axZ.Dot(perp));
            f32 maxExt = std::max(std::max(e0, e1), e2);
            f32 halfMajor = majorLen * 0.5f;
            f32 halfExt = maxExt * 0.5f;

            if (isRichBox) {
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0x600 + vk.m_Count],
                                      math::Vec4(pos.get_x(), pos.get_z(), halfExt, halfMajor));
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0x800 + vk.m_Count],
                                      math::Vec4(darkness, length, majorNorm.get_x(), majorNorm.get_z()));
                f32 minR = std::min(std::min(halfMajor, halfExt), *radii);
                *const_cast<f32*>(radii) = minR;
                f32 blurRad = blur * minR;
                float32x2_t soft = {0.0f, 0.0f};
                if (blurRad > 0.0f) {
                    soft = {blurRad, 1.0f / blurRad};
                }
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0xa00 + vk.m_Count],
                                      math::Vec4(vget_lane_f32(soft, 0), vget_lane_f32(soft, 1), minR, topOffset));
            } else {
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0x600 + vk.m_Count],
                                      math::Vec4(pos.get_x(), pos.get_z(), 1.0f / halfExt,
                                                 halfExt / halfMajor));
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0x800 + vk.m_Count],
                                      math::Vec4(darkness, length, majorNorm.get_x(), majorNorm.get_z()));
                f32 soft = (blur <= 1e-4f) ? 0.0f : (1.0f / blur);
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0xa00 + vk.m_Count],
                                      math::Vec4(1.0f - blur, soft, 1.0f, topOffset));
            }
            vk.m_Count++;
        }
        UniformBuffer* skelEnd = &vk.m_Skeleton;
        // FAKE: FAKE_VALUE_VOLATILE (docs/FAKES.md): keeps &m_Skeleton materialized so unmap uses add+madd+add #0x10.
        FAKE_VALUE_VOLATILE(skelEnd);
        skelEnd->unmap();
    };

    fillRichKind(KIND_ELLIPSE, ellipseArg, false);
    fillRichKind(KIND_RICHBOX, richBoxArg, true);

    {
        VolumeKind& vk = m_Kinds[KIND_BOX];
        vk.m_Count = 0;
        UniformBuffer* skel = &vk.m_Skeleton;
        // FAKE: FAKE_VALUE_VOLATILE (docs/FAKES.md): keeps &m_Skeleton materialized so Map uses add+madd+add #0x10.
        FAKE_VALUE_VOLATILE(skel);
        void* blockRaw = skel->m_Buffers[skel->m_Current].m_Buffer.Map();
        f32 nearDistSq = nearDist * nearDist;
        for (size_t i = 0; i < BoxSkeletonBlock::BONE_COUNT; i++) {
            if (i == static_cast<u32>(boxArg->m_Boxes.size())) {
                break;
            }
            const nn::util::MatrixRowMajor4x3fType& mtx = boxArg->m_BoxMtxs[i];
            const f32& length = boxArg->m_BoxShapes[i];
            float32x4_t maxRaw;
            nn::g3d::Aabb aabb = ComputeCasterAabb(mtx, length, &maxRaw);
            if (!m_Camera->m_RenderView.TestIntersection(aabb)) {
                continue;
            }
            f32 distSq = DistanceSqPointAabb(static_cast<math::Vec3&>(nearEye), aabb);
            f32 topOffset = vgetq_lane_f32(maxRaw, 1) - worldZero.get_y();
            if (!(distSq <= nearDistSq)) {
                topOffset = 0.0f;
            }
            nn::util::MatrixStore(&static_cast<nn::util::FloatColumnMajor4x3*>(blockRaw)[vk.m_Count], mtx);
            nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0xc00 + vk.m_Count],
                                  math::Vec4(length, topOffset, 0.0f, 1.0f));
            vk.m_Count++;
        }
        UniformBuffer* skelEnd = &vk.m_Skeleton;
        // FAKE: FAKE_VALUE_VOLATILE (docs/FAKES.md): keeps &m_Skeleton materialized so unmap uses add+madd+add #0x10.
        FAKE_VALUE_VOLATILE(skelEnd);
        skelEnd->unmap();
    }

    {
        VolumeKind& vk = m_Kinds[KIND_CIRCLE];
        vk.m_Count = 0;
        UniformBuffer* skel = &vk.m_Skeleton;
        // FAKE: FAKE_VALUE_VOLATILE (docs/FAKES.md): keeps &m_Skeleton materialized so Map uses add+madd+add #0x10.
        FAKE_VALUE_VOLATILE(skel);
        void* blockRaw = skel->m_Buffers[skel->m_Current].m_Buffer.Map();
        f32 nearDistSq = nearDist * nearDist;
        for (size_t i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
            if (i == static_cast<u32>(circleArg->m_Boxes.size())) {
                break;
            }
            const nn::util::MatrixRowMajor4x3fType& mtx = circleArg->m_BoxMtxs[i];
            const f32& length = circleArg->m_BoxShapes[i];
            const f32& darkness = circleArg->m_BoxDarkness[i];
            const f32& blur = circleArg->m_BoxBlurs[i];
            float32x4_t maxRaw;
            nn::g3d::Aabb aabb = ComputeCasterAabb(mtx, length, &maxRaw);
            if (!m_Camera->m_RenderView.TestIntersection(aabb)) {
                continue;
            }
            f32 distSq = DistanceSqPointAabb(static_cast<math::Vec3&>(nearEye), aabb);
            f32 topOffset = vgetq_lane_f32(maxRaw, 1) - worldZero.get_y();
            if (!(distSq <= nearDistSq)) {
                topOffset = 0.0f;
            }
            nn::util::MatrixStore(&static_cast<nn::util::FloatColumnMajor4x3*>(blockRaw)[vk.m_Count], mtx);

            math::Vec3 pos, pX, pZ;
            nn::util::MatrixGetAxisW(&pos, mtx);
            nn::util::VectorTransform(&pX, math::Vec3(1.0f, 0.0f, 0.0f), mtx);
            nn::util::VectorTransform(&pZ, math::Vec3(0.0f, 0.0f, 1.0f), mtx);
            f32 lenX = (pX - pos).Length();
            f32 lenZ = (pZ - pos).Length();
            nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0x600 + vk.m_Count],
                                  math::Vec4(pos.get_x(), pos.get_z(), 1.0f / (0.5f * lenX),
                                             1.0f / (0.5f * lenZ)));
            nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0x800 + vk.m_Count],
                                  math::Vec4(darkness, length, 0.0f, 0.0f));
            f32 soft = (blur <= 1e-4f) ? 0.0f : (1.0f / blur);
            nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0xa00 + vk.m_Count],
                                  math::Vec4(1.0f - blur, soft, 1.0f, topOffset));
            vk.m_Count++;
        }
        UniformBuffer* skelEnd = &vk.m_Skeleton;
        // FAKE: FAKE_VALUE_VOLATILE (docs/FAKES.md): keeps &m_Skeleton materialized so unmap uses add+madd+add #0x10.
        FAKE_VALUE_VOLATILE(skelEnd);
        skelEnd->unmap();
    }

    {
        f32* params = static_cast<f32*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map());
        params[0] = m_Color.get_x();
        params[1] = m_Color.get_y();
        params[2] = m_Color.get_z();
        params[3] = m_Darkness;
        m_ParamBuffer.unmap();
    }
}

// 0x710036de50
void StencilShadowObj::draw(CommandBuffer& buffer) {
    if (m_Kinds[KIND_BOX].m_Count + m_Kinds[KIND_CIRCLE].m_Count + m_Kinds[KIND_ELLIPSE].m_Count +
            m_Kinds[KIND_RICHBOX].m_Count ==
        0) {
        return;
    }

    nvnCommandBufferBarrier(buffer.currentNvn(), 1);
    buffer.current().ClearColor(m_ShadowTexture->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);

    nn::gfx::ColorTargetView* colorTarget = m_ShadowTexture->m_Targets.get();
    nn::gfx::DepthStencilView* depthTarget = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthTarget();
    buffer.current().SetRenderTargets(1, &colorTarget, depthTarget);
    m_Manager->setScreenViewport(buffer);

    {
        nn::gfx::GpuAddress viewAddr;
        m_Camera->m_Uniform.getGpuAddress(&viewAddr);
        s32 current = buffer.m_Current;
        buffer.m_Buffers[current].SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, viewAddr, 0x1f0);
        buffer.m_Buffers[current].SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, viewAddr, 0x1f0);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress paramAddr;
        m_ParamBuffer.getGpuAddress(&paramAddr);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, paramAddr, 0x10);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, paramAddr, 0x10);
    }

    VolumeKind& box = m_Kinds[KIND_BOX];
    if (box.m_Count >= 1) {
        {
            s32 current = buffer.m_Current;
            nn::gfx::GpuAddress skelAddr;
            box.m_Skeleton.getGpuAddress(&skelAddr);
            buffer.m_Buffers[current].SetConstantBuffer(5, nn::gfx::ShaderStage_Vertex, skelAddr, BOX_SKELETON_SIZE);
            buffer.m_Buffers[current].SetConstantBuffer(5, nn::gfx::ShaderStage_Pixel, skelAddr, BOX_SKELETON_SIZE);
        }

        box.m_StencilShader->load(buffer.current());
        buffer.current().SetBlendState(&m_VolumeBlendState);
        buffer.current().SetVertexState(&m_VertexLayout.m_State);

        {
            nn::gfx::GpuAddress vtxAddr;
            m_VertexBuffer.GetGpuAddress(&vtxAddr);
            buffer.current().SetVertexBuffer(0, vtxAddr, 0x1c, m_VertexCount * 0x1c);
        }

        nn::gfx::GpuAddress idxAddr;
        m_IndexBuffer.GetGpuAddress(&idxAddr);
        buffer.current().SetDepthStencilState(&m_VolumeStates[0]);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, box.m_Count, 0);

        nvnCommandBufferBarrier(buffer.currentNvn(), 1);
        buffer.current().SetDepthStencilState(&m_VolumeStates[1]);
        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_FRONT);
        nvnCommandBufferBindPolygonState(buffer.currentNvn(), m_Rasterizer.GetNvnPolygonState());
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, box.m_Count, 0);

        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_BACK);
        buffer.current().SetBlendState(&m_DarkenBlendState);
        box.m_ShadeShader->load(buffer.current());
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&this->ScreenSpaceObj::m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }

    auto drawRichPass = [&](VolumeKind& kind) __attribute__((always_inline)) {
        s32 count = kind.m_Count;
        if (count < 1) {
            return;
        }
        nn::gfx::DescriptorSlot depthSlot =
            std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthBuffer()->getSlot();
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot, m_SamplerSlot);
        buffer.current().SetVertexState(&m_VertexLayout.m_State);

        {
            nn::gfx::GpuAddress vtxAddr;
            m_VertexBuffer.GetGpuAddress(&vtxAddr);
            buffer.current().SetVertexBuffer(0, vtxAddr, 0x1c, m_VertexCount * 0x1c);
        }

        nn::gfx::GpuAddress idxAddr;
        m_IndexBuffer.GetGpuAddress(&idxAddr);

        nn::gfx::GpuAddress skelAddr;
        kind.m_Skeleton.getGpuAddress(&skelAddr);
        buffer.current().SetConstantBuffer(5, nn::gfx::ShaderStage_Vertex, skelAddr, RICH_SKELETON_SIZE);
        buffer.current().SetConstantBuffer(5, nn::gfx::ShaderStage_Pixel, skelAddr, RICH_SKELETON_SIZE);

        nvnCommandBufferBarrier(buffer.currentNvn(), 1);
        kind.m_StencilShader->load(buffer.current());
        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_BACK);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetDepthStencilState(&m_VolumeStates2[0]);
        buffer.current().SetBlendState(&m_VolumeBlendState);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, count, 0);

        nvnCommandBufferBarrier(buffer.currentNvn(), 1);
        kind.m_ShadeShader->load(buffer.current());
        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_FRONT);
        nvnCommandBufferBindPolygonState(buffer.currentNvn(), m_Rasterizer.GetNvnPolygonState());
        buffer.current().SetDepthStencilState(&m_VolumeStates2[1]);
        buffer.current().SetBlendState(&m_DarkenBlendState);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, count, 0);

        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_BACK);
    };

    drawRichPass(m_Kinds[KIND_ELLIPSE]);
    drawRichPass(m_Kinds[KIND_CIRCLE]);
    drawRichPass(m_Kinds[KIND_RICHBOX]);

    nvnCommandBufferBarrier(buffer.currentNvn(), 0x11);
    {
        std::shared_ptr<FrameBuffer> fb = m_Manager->m_FrameBuffer;
        fb->setRenderTargets(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    m_CopyShader->load(buffer.current());
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_ShadowTexture->getSlot(),
                                          m_SamplerSlot);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&this->ScreenSpaceObj::m_Rasterizer);
    buffer.current().SetDepthStencilState(&m_ClearState);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

void StencilShadowObj::_initializeVolumePrimitive() {
    // 0x710036f2d0
    util::InitializeRasterizerState(&m_VolumeRasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetDepthClipEnabled(true);
    });
    // 0x710036f3b0
    // VS0: front faces in front of the surface count up (z-pass), only where (s & 0x17) < 7.
    util::InitializeDepthStencilState(&m_VolumeStates[0], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(0x17);
        info.SetStencilWriteMask(0x17);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_IncrementClamp);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        front.SetStencilRef(7);
    });
    // 0x710036f4ac
    // VS1: back faces in front of the surface count down.
    util::InitializeDepthStencilState(&m_VolumeStates[1], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(7);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(7);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilRef(0);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_DecrementClamp);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
    });
    // 0x710036f5a8
    // Built but never bound.
    util::InitializeDepthStencilState(&m_VolumeStates[2], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(0x17);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(0x17);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_IncrementClamp);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        back.SetStencilRef(7);
    });
    // 0x710036f6a0
    // RS0: marks 1 where a front face lies in front of the surface and (s & 0x17) == 0.
    util::InitializeDepthStencilState(&m_VolumeStates2[0], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(7);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(0x17);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        front.SetStencilRef(1);
    });
    // 0x710036f798
    // RS1: back faces behind the surface on marked pixels.
    util::InitializeDepthStencilState(&m_VolumeStates2[1], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
        back.SetStencilRef(0);
    });
    // 0x710036f88c
    // Built but never bound.
    util::InitializeDepthStencilState(&m_VolumeStates2[2], [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(7);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(0x17);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        back.SetStencilRef(1);
    });
    // 0x710036f988
    // Clears the counts: stencil test only, no depth test.
    util::InitializeDepthStencilState(&m_ClearState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
    });
}

// 0x710036ed1c
bool StencilShadowObj::onEvent(s32 event, const void* arg) {
    return event == 0;
}

}  // namespace gfx
