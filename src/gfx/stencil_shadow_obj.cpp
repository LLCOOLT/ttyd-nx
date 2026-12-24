// gfx::StencilShadowObj: the simple box, circle and ellipse shadows of the map, drawn as volumes into the
// stencil. Keep the functions in this order: the names of the file's lambdas are numbered by it.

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
                                                     const NVNpolygonState* state);
/** Binds a polygon state. */
inline void nvnCommandBufferBindPolygonState(NVNcommandBuffer* commandBuffer, const NVNpolygonState* state) {
    pfnc_nvnCommandBufferBindPolygonState(commandBuffer, state);
}
}

namespace gfx {

namespace {

/** The per-instance constants of the box casters: a 3x4 matrix and a vector per instance. */
struct BoxSkeletonBlock {
    static const s32 BONE_COUNT = 0x400;
    nn::util::FloatColumnMajor4x3 m_Matrices[BONE_COUNT];  // 0x0000
    nn::util::Float4 m_Params[BONE_COUNT];                 // 0xc000
};
static_assert(sizeof(BoxSkeletonBlock) == StencilShadowObj::BOX_SKELETON_SIZE, "BoxSkeletonBlock size");

/**
 * The per-instance constants of the circle, ellipse and richbox casters: a 3x4 matrix and three vectors per
 * instance (the footprint, then darkness and length, then the soft edge and the top offset; calc writes
 * them).
 */
struct RichShapeSkeletonBlock {
    static const s32 BONE_COUNT = 0x200;
    nn::util::FloatColumnMajor4x3 m_Matrices[BONE_COUNT];  // 0x0000
    nn::util::Float4 m_Params[BONE_COUNT];                 // 0x6000
    nn::util::Float4 m_Params2[BONE_COUNT];                // 0x8000
    nn::util::Float4 m_Params3[BONE_COUNT];                // 0xa000
};
static_assert(sizeof(RichShapeSkeletonBlock) == StencilShadowObj::RICH_SKELETON_SIZE, "RichShapeSkeletonBlock size");

/** The constants of draw's slot 4: the shadow colour and its darkness (calc writes them). */
struct ShadowParams {
    f32 m_Color[3];
    f32 m_Darkness;
};

/** The camera's eye and the direction it looks in. */
struct EyeAndDir {
    nn::util::Vector3fType m_Eye;
    nn::util::Vector3fType m_Dir;
};

/** The camera's position and the direction it looks in, together. */
inline EyeAndDir GetEyeAndDir(const cam::View* view) {
    EyeAndDir result;
    view->getEyeAndDir(static_cast<math::Vec3*>(&result.m_Eye), static_cast<math::Vec3*>(&result.m_Dir));
    return result;
}

/** The point in front of the camera's eye on its near plane. */
inline math::Vec3 GetNearEye(const StencilShadowObj* obj) {
    EyeAndDir eyeAndDir = GetEyeAndDir(obj->m_Camera->m_View);
    return static_cast<const math::Vec3&>(eyeAndDir.m_Eye) +
           static_cast<const math::Vec3&>(eyeAndDir.m_Dir) * obj->m_Camera->m_Projection->m_Near;
}

/** Fills the block with identity matrices and zero vectors (m_Params3 is left as it is). */
void ResetBlock(BoxSkeletonBlock* block) {
    for (s32 i = 0; i < BoxSkeletonBlock::BONE_COUNT; i++) {
        nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
    }
}

/** Clears the bones of a shadow shape: no movement and no parameters. */
void ResetBlock(RichShapeSkeletonBlock* block) {
    for (s32 i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
        nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::VectorStore(&block->m_Params[i], nn::util::Vector4f::ConstantZero);
        nn::util::VectorStore(&block->m_Params2[i], nn::util::Vector4f::ConstantZero);
    }
}

}  // namespace

/** The shadow volume: a unit cube, four vertices per face (position, face normal). */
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

/** Its triangle list. */
static const u32 s_VolumeIndices[0x6c] = {
    0,
    1,
    2,
    1,
    3,
    2,
    4,
    5,
    6,
    5,
    7,
    6,
    8,
    9,
    10,
    9,
    11,
    10,
    12,
    13,
    14,
    13,
    15,
    14,
    16,
    17,
    18,
    17,
    19,
    18,
    20,
    21,
    22,
    21,
    23,
    22,
    18,
    19,
    0,
    19,
    1,
    0,
    1,
    4,
    3,
    4,
    6,
    3,
    2,
    3,
    20,
    3,
    21,
    20,
    0,
    2,
    13,
    2,
    15,
    13,
    16,
    18,
    12,
    18,
    13,
    12,
    19,
    17,
    4,
    17,
    5,
    4,
    6,
    7,
    21,
    7,
    23,
    21,
    20,
    22,
    15,
    22,
    14,
    15,
    17,
    16,
    8,
    16,
    9,
    8,
    7,
    5,
    10,
    5,
    8,
    10,
    10,
    11,
    23,
    11,
    22,
    23,
    11,
    9,
    14,
    9,
    12,
    14,
};

/** What the base class is given: a pass with a stencil test. */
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

StencilShadowObj::StencilShadowObj(Manager& manager) : ScreenSpaceObj(manager, MakeVolumeInitArg()) {
    m_BoxStencilShader = std::make_shared<Shader>("shadow", "stencil_box");
    m_BoxStencilShader->addOption("shader_pass", 0);
    m_BoxStencilShader->selectProgram();
    m_BoxShadeShader = std::make_shared<Shader>("shadow", "stencil_box");
    m_BoxShadeShader->addOption("shader_pass", 1);
    m_BoxShadeShader->selectProgram();

    m_CircleStencilShader = std::make_shared<Shader>("shadow", "stencil_circle");
    m_CircleStencilShader->addOption("shader_pass", 0);
    m_CircleStencilShader->selectProgram();
    m_CircleShadeShader = std::make_shared<Shader>("shadow", "stencil_circle");
    m_CircleShadeShader->addOption("shader_pass", 1);
    m_CircleShadeShader->selectProgram();

    m_EllipseStencilShader = std::make_shared<Shader>("shadow", "stencil_ellipse");
    m_EllipseStencilShader->addOption("shader_pass", 0);
    m_EllipseStencilShader->selectProgram();
    m_EllipseShadeShader = std::make_shared<Shader>("shadow", "stencil_ellipse");
    m_EllipseShadeShader->addOption("shader_pass", 1);
    m_EllipseShadeShader->selectProgram();

    m_RichBoxStencilShader = std::make_shared<Shader>("shadow", "stencil_richbox");
    m_RichBoxStencilShader->addOption("shader_pass", 0);
    m_RichBoxStencilShader->selectProgram();
    m_RichBoxShadeShader = std::make_shared<Shader>("shadow", "stencil_richbox");
    m_RichBoxShadeShader->addOption("shader_pass", 1);
    m_RichBoxShadeShader->selectProgram();

    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();
    m_PassShader = std::make_shared<Shader>("filter", "pass");
    m_PassShader->selectProgram();

    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_Box.m_Skeleton.initialize(memory, sizeof(BoxSkeletonBlock));
    m_Box.m_Skeleton.fill<BoxSkeletonBlock>([](BoxSkeletonBlock* block) { ResetBlock(block); });
    m_Circle.m_Skeleton.initialize(memory, sizeof(RichShapeSkeletonBlock));
    m_Circle.m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });
    m_Ellipse.m_Skeleton.initialize(memory, sizeof(RichShapeSkeletonBlock));
    m_Ellipse.m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });
    m_RichBox.m_Skeleton.initialize(memory, sizeof(RichShapeSkeletonBlock));
    m_RichBox.m_Skeleton.fill<RichShapeSkeletonBlock>(
        [](RichShapeSkeletonBlock* block) { ResetBlock(block); });

    m_ParamBuffer.initialize(memory, sizeof(ShadowParams));
    m_ParamBuffer.clear<ShadowParams>();

    {
        nn::gfx::SamplerInfo samplerInfo = {};
        samplerInfo.SetDefault();
        m_Sampler.Initialize(&g_Manager->m_Device, samplerInfo);
        m_SamplerSlot = g_Manager->registerSampler(&m_Sampler);
    }

    _initializeVolumePrimitive();

    {
        nn::gfx::BlendStateInfo blendInfo = {};
        blendInfo.SetDefault();
        nn::gfx::BlendTargetStateInfo* target = new nn::gfx::BlendTargetStateInfo();
        target->SetDefault();
        target->SetBlendEnabled(true);
        target->SetColorBlendFunction(static_cast<nn::gfx::BlendFunction>(0));
        target->SetSourceColorBlendFactor(nn::gfx::BlendFactor_One);
        target->SetDestinationColorBlendFactor(nn::gfx::BlendFactor_Zero);
        target->SetAlphaBlendFunction(static_cast<nn::gfx::BlendFunction>(4));
        target->SetSourceAlphaBlendFactor(nn::gfx::BlendFactor_One);
        target->SetDestinationAlphaBlendFactor(nn::gfx::BlendFactor_One);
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
    m_Box.m_Skeleton.finalize();
    m_Circle.m_Skeleton.finalize();
    m_Ellipse.m_Skeleton.finalize();
    m_RichBox.m_Skeleton.finalize();
    m_ParamBuffer.finalize();
}

/**
 * Collects the shadow shapes of all visible models of `scene` into `arg`. `type` says which kind is asked
 * for.
 */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) void GatherStencilCasters(SceneObj* scene, models::CalcViewArg* arg,
                                                                       models::CalcViewArg::Type type) {
    arg->m_Type = type;
    arg->m_Boxes.clear();
    arg->m_BoxMtxs.clear();
    arg->m_BoxLengths.clear();
    arg->m_BoxDarkness.clear();
    arg->m_BoxBlurs.clear();
    arg->m_BoxRadii.clear();
    arg->m_HasBounds = false;
    arg->m_Count = 0;
    arg->m_Bounds.min = {{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f}};
    arg->m_Bounds.max = {{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f}};
    scene->waitUpdateTask();
    for (ModelObj* model : scene->m_Models) {
        if ((model->m_HideFlags & RenderObj::HIDE_MASK) == 0) {
            model->calcView(arg);
        }
    }
}

/** The box of `min` and `max`, extended down by the shadow's length. */
static inline nn::g3d::Aabb MakeCasterAabb(const math::Vec3& min, const math::Vec3& max, const f32& length) {
    math::Vec3 lower;
    lower.set_x(min.get_x());
    lower.set_y(min.get_y() - std::fabs(length));
    lower.set_z(min.get_z());
    math::Vec3 upper;
    upper = max;
    nn::g3d::Aabb aabb;
    aabb.min = lower;
    aabb.max = upper;
    return aabb;
}

/** The world bounds of a caster's unit box. */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) void ComputeCasterBounds(math::Vec3* min, math::Vec3* max,
                                                                      const nn::util::MatrixRowMajor4x3fType& mtx) {
    float32x4_t minV = {FLT_MAX, FLT_MAX, FLT_MAX, 0.0f};
    float32x4_t maxV = {-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f};
    math::Vec3 corners[8] = {
        math::Vec3(-0.5f, 0.5f, -0.5f),
        math::Vec3(-0.5f, -0.5f, -0.5f),
        math::Vec3(0.5f, 0.5f, -0.5f),
        math::Vec3(0.5f, -0.5f, -0.5f),
        math::Vec3(-0.5f, 0.5f, 0.5f),
        math::Vec3(-0.5f, -0.5f, 0.5f),
        math::Vec3(0.5f, 0.5f, 0.5f),
        math::Vec3(0.5f, -0.5f, 0.5f),
    };
    for (math::Vec3& corner : corners) {
        nn::util::VectorTransform(&corner, corner, mtx);
    }
    for (const math::Vec3& corner : corners) {
        minV = vminq_f32(corner._v, minV);
        maxV = vmaxq_f32(corner._v, maxV);
    }
    min->_v = minV;
    max->_v = maxV;
}

/** Stores a matrix column by column, as the shaders read it. */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) void StoreColumnMajor4x3(
    nn::util::FloatColumnMajor4x3* pOutValue, const nn::util::MatrixRowMajor4x3fType& source) {
    float32x4_t r0 = source._m.val[0];
    float32x4_t r1 = source._m.val[1];
    float32x4_t r2 = source._m.val[2];
    float32x4_t r3 = source._m.val[3];
    float32x4x2_t xz = vzipq_f32(r0, r2);
    float32x4x2_t yw = vzipq_f32(r1, r3);
    float32x4x2_t col01 = vzipq_f32(xz.val[0], yw.val[0]);
    float32x4x2_t col23 = vzipq_f32(xz.val[1], yw.val[1]);
    vst1q_f32(pOutValue->m[0], col01.val[0]);
    vst1q_f32(pOutValue->m[1], col01.val[1]);
    vst1q_f32(pOutValue->m[2], col23.val[0]);
}

/** How far `p` is from `aabb` on each axis (0 inside). */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) void OffsetPointAabb(f32 (&d)[3], const math::Vec3& p,
                                                                  const nn::g3d::Aabb& aabb) {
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
    d[0] = dx;
    d[1] = dy;
    d[2] = dz;
}

/** The squared distance from `p` to `aabb` (0 inside). */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) f32 DistanceSqPointAabb(const math::Vec3& p, const nn::g3d::Aabb& aabb) {
    f32 d[3];
    OffsetPointAabb(d, p, aabb);
    f32 distSq = 0.0f;
    for (f32 v : d) {
        distSq += v * v;
    }
    return distSq;
}

/** Gathers the shadow casters and fills the skeleton blocks. */
void StencilShadowObj::calc() {
    ScreenSpaceObj::calc();

    models::CalcViewArg* boxArg = &m_CasterArgs[KIND_BOX];
    models::CalcViewArg* circleArg = &m_CasterArgs[KIND_CIRCLE];
    models::CalcViewArg* ellipseArg = &m_CasterArgs[KIND_ELLIPSE];
    models::CalcViewArg* richBoxArg = &m_CasterArgs[KIND_RICHBOX];

    GatherStencilCasters(m_Scene, ellipseArg, models::CalcViewArg::TYPE_STENCIL_ELLIPSE);
    GatherStencilCasters(m_Scene, boxArg, models::CalcViewArg::TYPE_STENCIL_BOX);
    GatherStencilCasters(m_Scene, circleArg, models::CalcViewArg::TYPE_STENCIL_CIRCLE);
    GatherStencilCasters(m_Scene, richBoxArg, models::CalcViewArg::TYPE_STENCIL_RICH_BOX);

    m_Box.m_Skeleton.m_Current ^= 1;
    m_Circle.m_Skeleton.m_Current ^= 1;
    m_Ellipse.m_Skeleton.m_Current ^= 1;
    m_RichBox.m_Skeleton.m_Current ^= 1;
    m_ParamBuffer.m_Current ^= 1;

    math::Vec3 nearEye = GetNearEye(this);
    // A corner of the near plane: the casters that come within its distance of the eye may hold it.
    math::Vec3 nearCorner;
    m_Camera->calcWorldPos(&nearCorner, math::Vec3(1.0f, -1.0f, 0.0f), 0.0f);
    f32 nearDist = (nearCorner - nearEye).Length();

    // FAKE: always_inline, so that it is inlined at every use.
    auto fillRichKind = [&](VolumeInstances& vk, models::CalcViewArg* arg, bool isRichBox) __attribute__((always_inline)) {
        vk.m_Count = 0;
        void* blockRaw = vk.m_Skeleton.m_Buffers[vk.m_Skeleton.m_Current].m_Buffer.Map();
        for (size_t i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
            if (i == static_cast<u32>(arg->m_Boxes.size())) {
                break;
            }
            const nn::util::MatrixRowMajor4x3fType& mtx = arg->m_BoxMtxs[i];
            const f32& length = arg->m_BoxLengths[i];
            const f32& darkness = arg->m_BoxDarkness[i];
            const f32& blur = arg->m_BoxBlurs[i];
            const f32* radii = isRichBox ? &arg->m_BoxRadii[i] : nullptr;
            math::Vec3 casterMin;
            math::Vec3 casterMax;
            ComputeCasterBounds(&casterMin, &casterMax, mtx);
            nn::g3d::Aabb aabb = MakeCasterAabb(casterMin, casterMax, length);
            if (!m_Camera->m_RenderView.TestIntersection(aabb)) {
                continue;
            }
            f32 distSq = DistanceSqPointAabb(nearEye, aabb);
            // How far the caster stands over the near plane when it may hold the plane.
            f32 topOffset = casterMax.get_y() - nearCorner.get_y();
            if (!(distSq <= nearDist * nearDist)) {
                topOffset = 0.0f;
            }
            math::Vec3 pos;
            nn::util::MatrixGetAxisW(&pos, mtx);
            StoreColumnMajor4x3(&static_cast<nn::util::FloatColumnMajor4x3*>(blockRaw)[vk.m_Count], mtx);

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
            math::Vec3 majorDir;
            majorDir._v = axX._v;
            f32 majorLen = lenX;
            if (majorLen < lenY) {
                majorLen = lenY;
                majorDir._v = axY._v;
            }
            if (majorLen < lenZ) {
                majorLen = lenZ;
                majorDir._v = axZ._v;
            }
            majorDir.Normalize();
            math::Vec3 perp(majorDir.get_z(), 0.0f, -majorDir.get_x());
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
                                      math::Vec4(darkness, length, majorDir.get_x(), majorDir.get_z()));
                f32 minR = std::min(*radii, std::min(halfExt, halfMajor));
                *const_cast<f32*>(radii) = minR;
                f32 blurRad = blur * minR;
                nn::util::Float4* params3 = &static_cast<nn::util::Float4*>(blockRaw)[vk.m_Count];
                params3 += 0xa00;
                // FAKE: FAKE_VALUE has no effect; it decides how the address is computed.
                FAKE_VALUE(params3);
                if (blurRad > 0.0f) {
                    nn::util::VectorStore(params3, math::Vec4(blurRad, 1.0f / blurRad, minR, topOffset));
                } else {
                    nn::util::VectorStore(params3, math::Vec4(0.0f, 0.0f, minR, topOffset));
                }
            } else {
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0x600 + vk.m_Count],
                                      math::Vec4(pos.get_x(), pos.get_z(), 1.0f / halfExt,
                                                 halfExt / halfMajor));
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0x800 + vk.m_Count],
                                      math::Vec4(darkness, length, majorDir.get_x(), majorDir.get_z()));
                f32 soft = (blur <= 1e-4f) ? 0.0f : (1.0f / blur);
                nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0xa00 + vk.m_Count],
                                      math::Vec4(1.0f - blur, soft, 1.0f, topOffset));
            }
            vk.m_Count++;
        }
        vk.m_Skeleton.unmap();
    };

    fillRichKind(m_Ellipse, ellipseArg, false);
    fillRichKind(m_RichBox, richBoxArg, true);

    {
        VolumeInstances& vk = m_Box;
        vk.m_Count = 0;
        void* blockRaw = vk.m_Skeleton.m_Buffers[vk.m_Skeleton.m_Current].m_Buffer.Map();
        for (size_t i = 0; i < BoxSkeletonBlock::BONE_COUNT; i++) {
            if (i == static_cast<u32>(boxArg->m_Boxes.size())) {
                break;
            }
            const nn::util::MatrixRowMajor4x3fType& mtx = boxArg->m_BoxMtxs[i];
            const f32& length = boxArg->m_BoxLengths[i];
            math::Vec3 casterMin;
            math::Vec3 casterMax;
            ComputeCasterBounds(&casterMin, &casterMax, mtx);
            nn::g3d::Aabb aabb = MakeCasterAabb(casterMin, casterMax, length);
            if (!m_Camera->m_RenderView.TestIntersection(aabb)) {
                continue;
            }
            f32 topY = casterMax.get_y();
            f32 distSq = DistanceSqPointAabb(nearEye, aabb);
            f32 nearY = nearCorner.get_y();
            f32 topOffset = topY - nearY;
            if (!(distSq <= nearDist * nearDist)) {
                topOffset = 0.0f;
            }
            StoreColumnMajor4x3(&static_cast<nn::util::FloatColumnMajor4x3*>(blockRaw)[vk.m_Count], mtx);
            nn::util::VectorStore(&static_cast<nn::util::Float4*>(blockRaw)[0xc00 + vk.m_Count],
                                  math::Vec4(length, topOffset, 0.0f, 1.0f));
            vk.m_Count++;
        }
        vk.m_Skeleton.unmap();
    }

    {
        VolumeInstances& vk = m_Circle;
        vk.m_Count = 0;
        void* blockRaw = vk.m_Skeleton.m_Buffers[vk.m_Skeleton.m_Current].m_Buffer.Map();
        for (size_t i = 0; i < RichShapeSkeletonBlock::BONE_COUNT; i++) {
            if (i == static_cast<u32>(circleArg->m_Boxes.size())) {
                break;
            }
            const nn::util::MatrixRowMajor4x3fType& mtx = circleArg->m_BoxMtxs[i];
            const f32& length = circleArg->m_BoxLengths[i];
            const f32& darkness = circleArg->m_BoxDarkness[i];
            const f32& blur = circleArg->m_BoxBlurs[i];
            math::Vec3 casterMin;
            math::Vec3 casterMax;
            ComputeCasterBounds(&casterMin, &casterMax, mtx);
            nn::g3d::Aabb aabb = MakeCasterAabb(casterMin, casterMax, length);
            if (!m_Camera->m_RenderView.TestIntersection(aabb)) {
                continue;
            }
            f32 topY = casterMax.get_y();
            // The squared distance again.
            f32 d[3];
            OffsetPointAabb(d, nearEye, aabb);
            for (f32& v : d) {
                v *= v;
            }
            f32 distSq = 0.0f;
            for (f32 v : d) {
                distSq += v;
            }
            f32 nearY = nearCorner.get_y();
            f32 topOffset = topY - nearY;
            math::Vec3 pos;
            nn::util::MatrixGetAxisW(&pos, mtx);
            StoreColumnMajor4x3(&static_cast<nn::util::FloatColumnMajor4x3*>(blockRaw)[vk.m_Count], mtx);

            math::Vec3 pX, pZ;
            nn::util::VectorTransform(&pX, math::Vec3(1.0f, 0.0f, 0.0f), mtx);
            if (!(distSq <= nearDist * nearDist)) {
                topOffset = 0.0f;
            }
            f32 lenX = (pX - pos).Length();
            nn::util::VectorTransform(&pZ, math::Vec3(0.0f, 0.0f, 1.0f), mtx);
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
        vk.m_Skeleton.unmap();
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

/**
 * Draws the simple box, circle and ellipse shadows of the map into the shadow texture, and that texture into
 * the scene. Nothing is drawn when no model has any.
 */
void StencilShadowObj::draw(CommandBuffer& buffer) {
    if (m_Box.m_Count + m_Circle.m_Count + m_Ellipse.m_Count + m_RichBox.m_Count == 0) {
        return;
    }

    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    s32 current = buffer.m_Current;
    nn::gfx::ColorTargetView* clearTarget = m_ShadowTexture->m_Targets.get();
    buffer.m_Buffers[current].ClearColor(clearTarget, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);

    nn::gfx::ColorTargetView* colorTarget = m_ShadowTexture->m_Targets.get();
    nn::gfx::DepthStencilView* depthTarget =
        std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer()->m_Targets.get();
    buffer.current().SetRenderTargets(1, &colorTarget, depthTarget);
    m_Manager->setScreenViewport(buffer);

    {
        nn::gfx::GpuAddress viewAddr;
        m_Camera->m_Uniform.getGpuAddress(&viewAddr);
        s32 current = buffer.m_Current;
        buffer.m_Buffers[current].SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, viewAddr, 0x1f0);
        buffer.m_Buffers[current].SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, viewAddr, 0x1f0);
    }
    m_ParamBuffer.bindVertexPixel(buffer, 4, sizeof(ShadowParams));

    VolumeInstances& box = m_Box;
    if (box.m_Count >= 1) {
        box.m_Skeleton.bindVertexPixel(buffer, 5, BOX_SKELETON_SIZE);

        m_BoxStencilShader->m_Program->Load(&buffer.current());
        buffer.current().SetBlendState(&m_VolumeBlendState);
        buffer.current().SetVertexState(&m_VertexLayout.m_State);

        {
            nn::gfx::GpuAddress vtxAddr;
            m_VertexBuffer.GetGpuAddress(&vtxAddr);
            s32 current = buffer.m_Current;
            size_t size = m_VertexCount * 0x1c;
            buffer.m_Buffers[current].SetVertexBuffer(0, vtxAddr, 0x1c, size);
        }

        nn::gfx::GpuAddress idxAddr;
        m_IndexBuffer.GetGpuAddress(&idxAddr);
        buffer.current().SetDepthStencilState(&m_VolumeStates[0]);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, box.m_Count, 0);

        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        buffer.current().SetDepthStencilState(&m_VolumeStates[1]);
        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_FRONT);
        nvnCommandBufferBindPolygonState(buffer.current().GetNvnCommandBuffer(), m_Rasterizer.GetNvnPolygonState());
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, box.m_Count, 0);

        nvnPolygonStateSetCullFace(m_Rasterizer.GetNvnPolygonState(), NVN_FACE_BACK);
        buffer.current().SetBlendState(&m_DarkenBlendState);
        m_BoxShadeShader->m_Program->Load(&buffer.current());
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&this->ScreenSpaceObj::m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }

    // FAKE: always_inline, so that it is inlined at every use.
    auto drawRichPass = [&](const std::shared_ptr<Shader>& stencilShader, const std::shared_ptr<Shader>& shadeShader,
                            const VolumeInstances& kind) __attribute__((always_inline)) {
        if (kind.m_Count < 1) {
            return;
        }
        nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot, m_SamplerSlot);
        nn::gfx::BlendState* blend = &m_VolumeBlendState;
        buffer.current().SetVertexState(&m_VertexLayout.m_State);

        {
            nn::gfx::GpuAddress vtxAddr;
            m_VertexBuffer.GetGpuAddress(&vtxAddr);
            s32 current = buffer.m_Current;
            size_t size = m_VertexCount * 0x1c;
            buffer.m_Buffers[current].SetVertexBuffer(0, vtxAddr, 0x1c, size);
        }

        nn::gfx::GpuAddress idxAddr;
        m_IndexBuffer.GetGpuAddress(&idxAddr);

        kind.m_Skeleton.bindVertexPixel(buffer, 5, RICH_SKELETON_SIZE);

        nn::gfx::RasterizerState* rasterizer = &m_Rasterizer;
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        stencilShader->m_Program->Load(&buffer.current());
        nvnPolygonStateSetCullFace(rasterizer->GetNvnPolygonState(), NVN_FACE_BACK);
        buffer.current().SetRasterizerState(rasterizer);
        buffer.current().SetDepthStencilState(&m_VolumeStates2[0]);
        buffer.current().SetBlendState(blend);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, kind.m_Count, 0);

        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        shadeShader->m_Program->Load(&buffer.current());
        nvnPolygonStateSetCullFace(rasterizer->GetNvnPolygonState(), NVN_FACE_FRONT);
        nvnCommandBufferBindPolygonState(buffer.currentNvn(), rasterizer->GetNvnPolygonState());
        buffer.current().SetDepthStencilState(&m_VolumeStates2[1]);
        buffer.current().SetBlendState(&m_DarkenBlendState);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, idxAddr,
                                     m_IndexCount, 0, kind.m_Count, 0);

        nvnPolygonStateSetCullFace(rasterizer->GetNvnPolygonState(), NVN_FACE_BACK);
    };

    drawRichPass(m_EllipseStencilShader, m_EllipseShadeShader, m_Ellipse);
    drawRichPass(m_CircleStencilShader, m_CircleShadeShader, m_Circle);
    drawRichPass(m_RichBoxStencilShader, m_RichBoxShadeShader, m_RichBox);

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        std::shared_ptr<FrameBuffer> fb = m_Manager->m_FrameBuffer;
        fb->setRenderTarget(buffer, 0);
    }
    m_Manager->setScreenViewport(buffer);
    m_CopyShader->m_Program->Load(&buffer.current());
    {
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot shadowSlot = m_ShadowTexture->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, shadowSlot, m_SamplerSlot);
    }
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&this->ScreenSpaceObj::m_Rasterizer);
    buffer.current().SetDepthStencilState(&m_ClearState);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

/** Builds the states the shadow volumes are drawn with. */
void StencilShadowObj::_initializeVolumePrimitive() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_VertexLayout.addAttribute(0, nn::gfx::AttributeFormat_32_32_32_32_Float);
    m_VertexLayout.addAttribute(1, nn::gfx::AttributeFormat_32_32_32_Float);
    m_VertexLayout.initialize(0x1c);

    GpuMemory* bufferMemory = m_Manager->m_BufferMemory;
    m_VertexCount = 0x18;
    m_IndexCount = 0x6c;
    {
        nn::gfx::BufferInfo bufInfo = {};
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
        nn::gfx::BufferInfo bufInfo = {};
        bufInfo.SetDefault();
        bufInfo.SetSize(sizeof(s_VolumeIndices));
        bufInfo.SetGpuAccessFlags(nn::gfx::GpuAccess_IndexBuffer);
        size_t align = nn::gfx::Buffer::GetBufferAlignment(device, bufInfo);
        ptrdiff_t offset = bufferMemory->allocate(align, sizeof(s_VolumeIndices));
        m_IndexBuffer.Initialize(device, bufInfo, &bufferMemory->m_Pool, offset, bufInfo.GetSize());
        std::memcpy(m_IndexBuffer.Map(), s_VolumeIndices, sizeof(s_VolumeIndices));
        m_IndexBuffer.Unmap();
    }

    util::InitializeBlendState(&m_VolumeBlendState, util::BLEND_MODE_OPAQUE, 1, 0xf, false);

    util::InitializeRasterizerState(&m_Rasterizer, nullptr);
    util::InitializeRasterizerState(&m_VolumeRasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetDepthClipEnabled(true);
    });
    // Volume state 0: front faces in front of the surface count up, only where (s & 0x17) < 7.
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
    // Volume state 1: back faces in front of the surface count down.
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
    // Second set, state 0: marks 1 where a front face lies in front of the surface and (s & 0x17) == 0.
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
    // Second set, state 1: back faces behind the surface on marked pixels.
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

/** EVENT_RESIZE is the only one that is reported as handled. */
bool StencilShadowObj::onEvent(s32 event, const void* arg) {
    return event == Renderer::EVENT_RESIZE;
}

}  // namespace gfx
