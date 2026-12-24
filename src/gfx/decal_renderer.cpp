// gfx::DecalRenderer draws the decals of a scene's models: textures projected through a box onto whatever is
// behind them (paper stains, light pools, painted shadows). Each frame calc fills a table with the decals in
// view; drawEx draws those of one pass. gfx::DecalRendererOnShadow draws the shadow kind into the shadow
// target, and gfx::DecalRendererOnOcclusion the occlusion kind.

#include "gfx/decal_renderer.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <map>
#include <utility>

#include "fake.h"

#include "gfx/camera.h"
#include "gfx/decal_component.h"
#include "gfx/decal_renderer_on_occlusion.h"
#include "gfx/decal_shield_component.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/texture.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/make_function.h"
#include "gfx/manager.h"
#include "gfx/pre_hud.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/shader_archive_fields.h"
#include "gfx/util/shader_param.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_Bounding.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_MathTypes.h"

namespace nn {
namespace util {
/** The SDK's matrix of three rows of two numbers. */
struct MatrixRowMajor3x2fType {
    float32x2_t _m[3];
};
/** The SDK's class of that matrix, with its constants. */
class MatrixRowMajor3x2f : public MatrixRowMajor3x2fType {
public:
    static const MatrixRowMajor3x2f ConstantIdentity;
};
}  // namespace util
}  // namespace nn

namespace gfx {

static_assert(offsetof(DecalRenderer, m_Camera) == 0x5b8, "");
static_assert(offsetof(DecalRenderer, m_ShadowTarget) == 0x5c0, "");
static_assert(offsetof(DecalRenderer, m_BaseBlend) == 0x5d0, "");
static_assert(offsetof(DecalRenderer, m_MaskAll) == 0x828, "");
static_assert(offsetof(DecalRenderer, m_BoxLayout) == 0xcc0, "");
static_assert(offsetof(DecalRenderer, m_BoxVertices) == 0xcf8, "");
static_assert(offsetof(DecalRenderer, m_BoxIndices) == 0xd40, "");
static_assert(offsetof(DecalRenderer, m_BoxIndexCount) == 0xd8c, "");
static_assert(offsetof(DecalRenderer, m_DecalShader) == 0xd90, "");
static_assert(offsetof(DecalRenderer, m_OcclusionShader) == 0xde0, "");
static_assert(offsetof(DecalRenderer, m_FillShaders) == 0xf60, "");
static_assert(offsetof(DecalRenderer, m_ScreenShaders) == 0xfe0, "");
static_assert(offsetof(DecalRenderer, m_GBufferSampler) == 0x1010, "");
static_assert(offsetof(DecalRenderer, m_DecalConstants) == 0x1090, "");
static_assert(offsetof(DecalRenderer, m_Decals) == 0x4290, "");
static_assert(sizeof(DecalRenderer::LocalData) == 0x1d0, "");
static_assert(offsetof(DecalRenderer::LocalData, m_KindId) == 0xa4, "");
static_assert(offsetof(DecalRenderer::LocalData, m_Textures) == 0xa8, "");
static_assert(offsetof(DecalRenderer::LocalData, m_InvBox) == 0x140, "");
static_assert(offsetof(DecalRenderer::LocalData, m_Kinds) == 0x1a8, "");
static_assert(offsetof(DecalRenderer::LocalData, m_UsesDecalShield) == 0x1c0, "");
static_assert(offsetof(DecalRenderer, m_DetailOptions) == 0xd390, "");
static_assert(offsetof(DecalRenderer, m_OpaqueExtra) == 0xd4d0, "");
static_assert(offsetof(DecalRenderer, m_CullsDecals) == 0xd735, "");
static_assert(offsetof(DecalRenderer, m_DecalTableCount) == 0xd614, "");
static_assert(offsetof(DecalRenderer, m_DrawCache) == 0xd618, "");
static_assert(offsetof(DecalRenderer, m_OnForwardShadowOpacity) == 0xd610, "");
static_assert(offsetof(DecalRenderer, m_Kururin.m_Rasterizer) == 0xd640, "");
static_assert(offsetof(DecalRenderer, m_Kururin.m_MaskClear) == 0xd700, "");
static_assert(offsetof(DecalRenderer, m_Kururin.m_MaskClearShader) == 0xd720, "");
static_assert(offsetof(DecalRenderer, m_KururinEdgeColor) == 0xd730, "");
static_assert(offsetof(DecalRenderer, m_UsesKindShaders) == 0xd734, "");
static_assert(offsetof(DecalRendererOnOcclusion, m_Pass) == 0x650, "");
static_assert(offsetof(DecalRendererOnShadow, m_Renderer) == 0x5b0, "");
static_assert(offsetof(DecalRendererOnShadow, m_ShadowSampler) == 0x648, "");
static_assert(offsetof(DecalRendererOnOcclusion, m_Opacity) == 0x828, "");

namespace {

/**
 * The decal shader's constant buffer. The game's type names have "UniformBlock"; the fields are named after the
 * values the renderer writes.
 */
struct UniformBlock {
    // The decal's box (box to world) and its inverse; the constructor writes identities.
    nn::util::FloatColumnMajor4x3 m_Matrices[2];  // 0x000
    // The decal's shields (world to each shield's space), by DecalRenderer::calc.
    nn::util::FloatColumnMajor4x3 m_ShieldMatrices[DecalRenderer::DECAL_SHIELD_COUNT];  // 0x060
    u8 pad_2a0[0x360 - 0x2a0];
    nn::util::Float4 m_ViewNormal;  // 0x360: the box's normal in view space, w 1
    // DecalParams 4-7: the size of the part of the texture used, then its start.
    nn::util::Float4 m_TexRange;  // 0x370
    // The intensity (over the height for "fake_reflection", the edge colour for "kururin"),
    // DecalParams 10, 0 and the opacity.
    nn::util::Float4 m_Values;   // 0x380
    nn::util::Float4 m_Normal;   // 0x390: w 1
    nn::util::Float4 m_Tangent;  // 0x3a0: w 1
    union {
        // As the constructor writes them: a vector, then eight cleared values.
        struct {
            nn::util::Float4 m_Srt;  // 0x3b0
            f32 m_Cleared[8];        // 0x3c0
        } m_Tail;
        struct {
            f32 m_TexSrt[4];                   // 0x3b0: the material's "texsrt0", then m_TexSrtRest
            f32 m_TexSrtRest[2];               // 0x3c0: the rest of "texsrt0"
            f32 m_TexSrtPad[2];                // 0x3c8
            nn::util::Float4 m_EmissionRates;  // 0x3d0: the emission and the two apply rates
        };
    };
    // The shields' alpha textures, as NVN texture handles.
    u64 m_ShieldTextureHandles[DecalRenderer::DECAL_SHIELD_COUNT];  // 0x3e0
    u64 m_TextureHandle;  // 0x440: the decal's "_p0" texture
    f32 m_ShieldOpacities[DecalRenderer::DECAL_SHIELD_COUNT];  // 0x448
    u8 pad_478[0x488 - 0x478];
};
static_assert(sizeof(UniformBlock) == 0x488, "");
static_assert(offsetof(UniformBlock, m_TexSrt) == 0x3b0, "");
static_assert(offsetof(UniformBlock, m_EmissionRates) == 0x3d0, "");
static_assert(offsetof(UniformBlock, m_ShieldOpacities) == 0x448, "");

/** The decal shields of a frame, as DecalRenderer::calc gathers them on its stack. */
struct DecalShields {
    DecalShields(Manager* manager, const util::Sampler* sampler)
        : m_Count(0), m_HandleCount(0), m_MatrixCount(0), m_Manager(manager), m_Sampler(sampler) {
        for (s32 i = 0; i < DecalRenderer::SHIELD_COUNT; i++) {
            m_Opacities[i] = 1.0f;
        }
    }

    /** Whether there is no room for another shield. */
    // FAKE: the helper is invented.
    bool isFull() const {
        return m_Count >= DecalRenderer::SHIELD_COUNT || m_HandleCount >= DecalRenderer::DECAL_SHIELD_COUNT;
    }

    // World to each shield's space.
    nn::util::MatrixRowMajor4x3fType m_Matrices[DecalRenderer::SHIELD_COUNT];
    // The alpha texture of each shield's material, as an NVN texture handle.
    u64 m_TextureHandles[DecalRenderer::SHIELD_COUNT];
    f32 m_Opacities[DecalRenderer::SHIELD_COUNT];
    // The shields' indices by "Tag".
    std::map<std::string, std::vector<s32>> m_IndicesByTag;
    s32 m_Count;
    s32 m_HandleCount;
    s32 m_MatrixCount;
    Manager* m_Manager;
    const util::Sampler* m_Sampler;
};

/**
 * Whether `decal` is shown: the shape's bone visible to the locators and to the model, its material visible,
 * and the decal not hidden by chr::SetDecalVisible.
 */
// FAKE: the helper is invented; its code is part of the functions that call it in the original.
bool IsDecalShown(const DecalComponent* component, const DecalComponent::Decal& decal) {
    s32 boneIndex = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                        ->GetShape(decal.m_ShapeIndex)
                        ->GetResource()
                        ->GetBoneIndex();
    bool locatorVisible = component->m_Model->m_Locators->isBoneVisible(boneIndex, true);
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
    const nn::g3d::ResShape* shape = g3dModel->GetShape(decal.m_ShapeIndex)->GetResource();
    if (!g3dModel->IsMatVisible(shape->GetMaterialIndex())) {
        return false;
    }
    bool boneVisible = g3dModel->IsBoneVisible(shape->GetBoneIndex());
    return locatorVisible && boneVisible && !decal.m_Hidden;
}

/** Whether a model has decals and they need not be placed again first. */
// FAKE: the helper is invented.
bool IsUpdated(const DecalComponent* component) {
    return component != nullptr && !component->m_NeedsUpdate;
}

/** The value of shader parameter `name` of the material of shape `shapeIndex`, or null. */
const f32* FindMaterialParam(models::DefaultObj* model, s32 shapeIndex, const char* name) {
    s32 materialIndex =
        static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    const nn::g3d::MaterialObj* material = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetMaterial(materialIndex);
    s32 param = material->FindShaderParamIndex(name);
    return param >= 0 ? static_cast<const f32*>(material->GetShaderParam(param)) : nullptr;
}

/** The inverse of the 4x3 matrix `m`; zeros when it has none. */
// FAKE: the SDK's function written out with its multiplications in another order.
static inline float32x4x4_t MatrixInverse4x3Local(float32x4x4_t m) {
    float32x4_t r1_yzxw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r2_yzxw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    // FAKE: __builtin_annotation has no effect; it keeps the order of the multiplications.
    uint64x2_t r0Bits = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t r0Ranked = {__builtin_annotation(vgetq_lane_u64(r0Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r0Bits, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(r0Ranked);
    uint64x2_t r2Bits = vreinterpretq_u64_f32(r2_yzxw);
    // FAKE: __builtin_annotation has no effect; it keeps the order of the multiplications.
    uint64x2_t r2Ranked = {__builtin_annotation(vgetq_lane_u64(r2Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r2Bits, 1), "fake")};
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), vreinterpretq_f32_u64(r2Ranked));
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    rcp = vmulq_f32(rcp, rcpStep2);

    float32x4x4_t t;
    nn::util::neon::MatrixTranspose4x3(&t, m.val[0], m.val[1], m.val[2]);
    float32x4_t t1_yzxw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t2_zxyw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t1_zxyw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t c1 = vfmsq_f32(c1_mul, t0_yzxw, t2_zxyw);
    float32x4_t row1 = vmulq_f32(rcp, c1);

    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

/** How the loop over a decal's shield tags goes on. */
enum ShieldTagCode : s32 {
    SHIELD_TAG_LAST = 0x15,  // no room for another shield
    SHIELD_TAG_NEXT = 0x16,  // no shield has the tag
};

/** The resource of shape `index` of `model`. */
// FAKE: `index` is taken by reference, which only decides the order of two reads.
const nn::g3d::ResShape* GetResShape(const nn::g3d::ModelObj* model, const s32& index) {
    return model->GetShape(index)->GetResource();
}

/** The world matrix of the bone that holds shape `shapeIndex`, by value. */
// FAKE: both parameters are taken by reference, which only decides the order of two reads.
nn::util::MatrixRowMajor4x3fType GetShapeMatrix(models::DefaultObj* const& model, const s32& shapeIndex) {
    s32 boneIndex =
        static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetShape(shapeIndex)->GetResource()->GetBoneIndex();
    return static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton()->GetWorldMtxArray()[boneIndex];
}

/** Has no effect. */
// FAKE: it keeps the null test in the vector's destructor.
void HideStorage(std::vector<s32>& values) {
    uintptr_t& begin = *reinterpret_cast<uintptr_t*>(&values);
    begin = __builtin_annotation(begin, "fake");
}

/** `v` with 1 in w. */
// FAKE: the vector is put together from its two halves, which only changes the instructions used.
float32x4_t SetPointW(float32x4_t v) {
    return vcombine_f32(vget_low_f32(v), vset_lane_f32(vgetq_lane_f32(v, 2), vdup_n_f32(1.0f), 0));
}

/** The second constant buffer of a decal draw: the opacity it is drawn with (0x10 bytes, slot 11). */
struct ExtraBlock {
    f32 m_Opacity;  // 0x00
    u8 pad_04[0x10 - 0x04];
};

/** The occlusion decals' constant buffer. */
struct OcclusionBlock {
    nn::util::Float4 m_Color;  // 0x00
};

/** The name of each DecalRenderer::Kind and the DrawPass values (bits) its decals are drawn in. */
struct KindInfo {
    const char* m_Name;
    u32 m_Passes;
};
const u32 PASSES_SURFACE = 1 << DecalRenderer::DRAW_PASS_DEFAULT | 1 << DecalRenderer::DRAW_PASS_FORWARD;
const KindInfo s_KindInfos[DecalRenderer::KIND_COUNT] = {
    {"_any", PASSES_SURFACE},
    {"base", PASSES_SURFACE},
    {"occlusion", PASSES_SURFACE},
    {"detail", PASSES_SURFACE},
    {"multimap", PASSES_SURFACE},
    {"multimap_hdr", PASSES_SURFACE},
    {"fake_reflection", PASSES_SURFACE},
    {"shadow", 1 << DecalRenderer::DRAW_PASS_SHADOW | 1 << DecalRenderer::DRAW_PASS_FORWARD},
    {"occlusion_ex", 0},  // drawn by DecalRendererOnOcclusion
    {"light", 1 << DecalRenderer::DRAW_PASS_POST_LIGHTING},
    {"kururin", 1 << DecalRenderer::DRAW_PASS_KURURIN},
    {"dark_flame", 1 << DecalRenderer::DRAW_PASS_POST_REFLECTION},
};

/** The kind called `name`; an unknown name counts as "_any". */
DecalRenderer::Kind FindKind(const char* name) {
    for (s32 i = 0; i < DecalRenderer::KIND_COUNT; i++) {
        if (std::strcmp(s_KindInfos[i].m_Name, name) == 0) {
            return static_cast<DecalRenderer::Kind>(i);
        }
    }
    return DecalRenderer::KIND_ANY;
}

}  // namespace

/** Two triangles for each face of the box. */
const u32 DecalRenderer::BOX_INDICES[36] = {
    0,
    1,
    2,
    2,
    1,
    3,  // y = 0
    1,
    5,
    3,
    3,
    5,
    7,  // z = 0.5
    3,
    7,
    2,
    2,
    7,
    6,  // x = 0.5
    0,
    4,
    1,
    1,
    4,
    5,  // x = -0.5
    2,
    6,
    4,
    2,
    4,
    0,  // z = -0.5
    5,
    4,
    6,
    5,
    6,
    7,  // y = -1
};

namespace {

/** The unit box: x and z from -0.5 to 0.5, y from 0 down to -1 (the decal projects along y). */
const nn::util::Float4 s_BoxVertices[8] = {
    {-0.5f, 0.0f, -0.5f, 1.0f},
    {-0.5f, 0.0f, 0.5f, 1.0f},
    {0.5f, 0.0f, -0.5f, 1.0f},
    {0.5f, 0.0f, 0.5f, 1.0f},
    {-0.5f, -1.0f, -0.5f, 1.0f},
    {-0.5f, -1.0f, 0.5f, 1.0f},
    {0.5f, -1.0f, -0.5f, 1.0f},
    {0.5f, -1.0f, 0.5f, 1.0f},
};

/** The depth test and the stencil bit of a receive-mask variant. */
struct DecalMaskTests {
    u8 m_Depth;
    u8 m_StencilBit;
};

/**
 * Builds `state` from a solid, back-culled triangle rasterizer with the scissor test and without depth
 * clipping, changed by `setup`; with a finalizer, also hands the state to it.
 */
inline void InitializeSolidRasterizerState(nn::gfx::RasterizerState* state,
                                           const std::function<void(nn::gfx::RasterizerStateInfo&)>& setup,
                                           Finalizer* finalizer = nullptr) {
    nn::gfx::RasterizerStateInfo info = {};
    info.SetDefault();
    info.SetCullMode(nn::gfx::CullMode_Back);
    info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
    info.SetFillMode(nn::gfx::FillMode_Solid);
    info.SetDepthClipEnabled(false);
    info.SetScissorEnabled(true);
    if (setup) {
        setup(info);
    }
    state->Initialize(&g_Manager->m_Device, info);
    if (finalizer != nullptr) {
        *finalizer += state;
    }
}

/**
 * Gives `buffer` `size` bytes of `memory` for the GPU accesses `gpuAccessFlags` and copies `data` into it.
 */
void InitializeStaticBuffer(nn::gfx::Device* device, nn::gfx::Buffer* buffer, GpuMemory* memory, const void* data, size_t size,
                            s32 gpuAccessFlags) {
    nn::gfx::BufferInfo info = {};
    info.SetDefault();
    info.SetSize(size);
    info.SetGpuAccessFlags(gpuAccessFlags);
    size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
    ptrdiff_t offset = memory->allocate(alignment, size);
    buffer->Initialize(device, info, &memory->m_Pool, offset, info.GetSize());
    std::memcpy(buffer->Map(), data, size);
    buffer->Unmap();
}

}  // namespace

/**
 * Builds the states of every kind of decal, the unit box and the decals' constant buffers, and loads the
 * shaders of the "decal" archive.
 */
DecalRenderer::DecalRenderer(Manager& manager)
    : RenderObj(manager), m_Scene(nullptr), m_Camera(nullptr), m_DetailOptions() {
    m_ShadowTarget = m_Manager->findColorBuffer("full_r8g8b8a8");
    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_BoxVertexCount = 8;
    m_BoxIndexCount = 36;
    nn::gfx::Device* device = &m_Manager->m_Device;
    InitializeStaticBuffer(device, &m_BoxVertices, memory, s_BoxVertices, sizeof(s_BoxVertices), nn::gfx::GpuAccess_VertexBuffer);
    InitializeStaticBuffer(device, &m_BoxIndices, memory, BOX_INDICES, sizeof(BOX_INDICES), nn::gfx::GpuAccess_IndexBuffer);

    util::InitializeBlendState(&m_BaseBlend, util::BLEND_MODE_ALPHA_TARGET_0, 1, nn::gfx::ChannelMask_All,
                               false, &m_Finalizer);
    util::InitializeBlendState(&m_GBufferBlend, util::BLEND_MODE_ALPHA_TARGETS_0_2, 3,
                               nn::gfx::ChannelMask_All, true, &m_Finalizer,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   if (index != 0) {
                                       info.SetChannelMask(nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Green |
                                                           nn::gfx::ChannelMask_Alpha);
                                   }
                               });
    util::InitializeBlendState(&m_EmissionBlend, util::BLEND_MODE_ALPHA_TARGETS_0_2, 3,
                               nn::gfx::ChannelMask_All, true, &m_Finalizer,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   switch (index) {
                                   case 1:
                                       info.SetChannelMask(nn::gfx::ChannelMask_Blue);
                                       break;
                                   case 2:
                                       info.SetChannelMask(nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Green |
                                                           nn::gfx::ChannelMask_Alpha);
                                       break;
                                   }
                               });
    util::InitializeBlendState(&m_EmissionNormalBlend, util::BLEND_MODE_ALPHA_TARGETS_0_2, 3,
                               nn::gfx::ChannelMask_All, true, &m_Finalizer,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   if (index == 2) {
                                       info.SetChannelMask(nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Green |
                                                           nn::gfx::ChannelMask_Alpha);
                                   }
                               });
    util::InitializeBlendState(&m_OcclusionBlend, util::BLEND_MODE_MIN_ALPHA, 1, nn::gfx::ChannelMask_All,
                               false, &m_Finalizer);
    util::InitializeBlendState(&m_MultimapBlend, util::BLEND_MODE_MIN_ALPHA_MAX_COLOR, 3,
                               nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeBlendState(&m_ShadowBlend, util::BLEND_MODE_MIN, 1, nn::gfx::ChannelMask_Red, false,
                               &m_Finalizer);
    util::InitializeBlendState(&m_ShadowForwardBlend, util::BLEND_MODE_MULTIPLY, 1, nn::gfx::ChannelMask_All,
                               false, &m_Finalizer);
    util::InitializeBlendState(&m_MultimapForwardBlend, util::BLEND_MODE_MULTIPLY, 1, nn::gfx::ChannelMask_All,
                               false, &m_Finalizer);
    util::InitializeBlendState(&m_LightBlend, util::BLEND_MODE_SUM, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeBlendState(&m_UnusedBlend, util::BLEND_MODE_OPAQUE, 1, nn::gfx::ChannelMask_All, false,
                               &m_Finalizer);

    InitializeSolidRasterizerState(&m_Rasterizer, nullptr, &m_Finalizer);
    InitializeSolidRasterizerState(
        &m_CullBackRasterizer,
        [](nn::gfx::RasterizerStateInfo& info) {
            info.SetCullMode(nn::gfx::CullMode_Back);
            info.SetDepthClipEnabled(true);
        },
        &m_Finalizer);

    util::InitializeDepthStencilState(
        &m_StencilWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(4);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            back.SetStencilRef(4);
        },
        &m_Finalizer);

    // The receive-mask states of each variant (MASK_VARIANT_COUNT). The elements have
    // written their element::RENDER_FLAG_* into the stencil: the map, the characters, neither for objects.
    for (s32 i = 0; i < MASK_VARIANT_COUNT; i++) {
        bool testsDepth = i == 0;
        bool testsStencil = i == 2 || i == 3;
        u8 stencilBit = testsStencil << 3;
        util::InitializeDepthStencilState(
            &m_MaskAll[i],
            [testsDepth, testsStencil, stencilBit](nn::gfx::DepthStencilStateInfo& info) {
                info.SetDepthTestEnabled(testsDepth);
                info.SetDepthWriteEnabled(false);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                if (testsStencil) {
                    // FAKE: the captured value is copied into a local before the first member is set; so are
                    // those of the functions below.
                    u8 ref = stencilBit;
                    info.SetStencilTestEnabled(true);
                    info.SetStencilWriteMask(0);
                    nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                    front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
                    front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
                    front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
                    front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                    info.SetStencilReadMask(ref);
                    front.SetStencilRef(ref);
                }
            },
            &m_Finalizer);
        DecalMaskTests tests = {testsDepth, stencilBit};
        u8 mapBit = element::RENDER_FLAG_SCENERY;
        util::InitializeDepthStencilState(
            &m_MaskNoMap[i],
            [tests, mapBit](nn::gfx::DepthStencilStateInfo& info) {
                u8 testsDepth = tests.m_Depth;
                u8 ref = tests.m_StencilBit;
                u8 map = mapBit;
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(map | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(ref);
            },
            &m_Finalizer);
        u8 charaBit = element::RENDER_FLAG_CHARA;
        util::InitializeDepthStencilState(
            &m_MaskNoObj[i],
            [stencilBit, testsDepth, mapBit, charaBit](nn::gfx::DepthStencilStateInfo& info) {
                u8 map = mapBit;
                u8 chara = charaBit;
                u8 ref = stencilBit;
                bool depthTest = testsDepth;
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(depthTest);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(map | chara | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
                info.EditFrontStencilStateInfo().SetStencilRef(ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
                info.EditBackStencilStateInfo().SetStencilRef(ref);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskNoChara[i],
            [tests, charaBit](nn::gfx::DepthStencilStateInfo& info) {
                u8 testsDepth = tests.m_Depth;
                u8 ref = tests.m_StencilBit;
                u8 chara = charaBit;
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(chara | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(ref);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskNoMapObj[i],
            [tests, mapBit, charaBit](nn::gfx::DepthStencilStateInfo& info) {
                u8 testsDepth = tests.m_Depth;
                u8 map = mapBit;
                u8 chara = charaBit;
                u8 ref = tests.m_StencilBit;
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(map | chara | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(chara | ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(chara | ref);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskNoMapChara[i],
            [tests, mapBit, charaBit](nn::gfx::DepthStencilStateInfo& info) {
                u8 testsDepth = tests.m_Depth;
                u8 map = mapBit;
                u8 chara = charaBit;
                u8 ref = tests.m_StencilBit;
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(map | chara | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(ref);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskNoObjChara[i],
            [tests, mapBit, charaBit](nn::gfx::DepthStencilStateInfo& info) {
                u8 testsDepth = tests.m_Depth;
                u8 map = mapBit;
                u8 chara = charaBit;
                u8 ref = tests.m_StencilBit;
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(ref | map | chara);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(ref | map);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(ref | map);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskOnlyMap[i],
            [depthTest = tests.m_Depth, testsStencil](nn::gfx::DepthStencilStateInfo& info) {
                u8 testsDepth = depthTest;
                u8 bits = testsStencil ? 0x88 : 0x80;
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(bits);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(bits);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(bits);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskOffMap[i],
            [depthTest = tests.m_Depth, testsStencil](nn::gfx::DepthStencilStateInfo& info) {
                u8 testsDepth = depthTest;
                bool stencil = testsStencil;
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(stencil ? 0x88 : 0x80);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(stencil ? element::RENDER_FLAG_AFTER_REFLECTION : 0);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(stencil ? element::RENDER_FLAG_AFTER_REFLECTION : 0);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskForward[i],
            [depthTest = tests.m_Depth](nn::gfx::DepthStencilStateInfo& info) {
                u8 testsDepth = depthTest;
                info.SetStencilWriteMask(7);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(7);
                nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
                front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                front.SetStencilRef(4);
                nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
                back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
                back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            },
            &m_Finalizer);
    }
    util::InitializeDepthStencilState(
        &m_DepthTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthTestOff,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
        },
        &m_Finalizer);

    // The box's vertices: one float4 position.
    m_BoxLayout.addAttribute(0, nn::gfx::AttributeFormat_32_32_32_32_Float);
    m_BoxLayout.initialize(sizeof(nn::util::Float4));

    // Every decal's constants start as an identity box.
    for (UniformBuffer& constants : m_DecalConstants) {
        constants.initialize(memory, sizeof(UniformBlock));
        constants.fill<UniformBlock>(MakeFunction<void(UniformBlock*)>([](UniformBlock* block) {
            nn::util::MatrixStore(&block->m_Matrices[0], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::MatrixStore(&block->m_Matrices[1], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::Vector4fType params0 = {nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f, 0.0f)};
            nn::util::VectorStore(&block->m_ViewNormal, params0);
            nn::util::Vector4fType params1 = {nn::util::neon::VectorSet(1.0f, 1.0f, 0.0f, 0.0f)};
            nn::util::VectorStore(&block->m_TexRange, params1);
            nn::util::Vector4fType params2 = {nn::util::neon::VectorSet(0.0f, 0.0f, 0.0f, 0.0f)};
            nn::util::VectorStore(&block->m_Values, params2);
            nn::util::Vector4fType params3 = {nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f, 1.0f)};
            nn::util::VectorStore(&block->m_Normal, params3);
            nn::util::Vector4fType params4 = {nn::util::neon::VectorSet(1.0f, 0.0f, 0.0f, 1.0f)};
            nn::util::VectorStore(&block->m_Tangent, params4);
            nn::util::Vector4fType params5 = {nn::util::neon::VectorSet(1.0f, 0.0f, 0.0f, 1.0f)};
            nn::util::VectorStore(&block->m_Tail.m_Srt, params5);
            std::memset(block->m_Tail.m_Cleared, 0, sizeof(block->m_Tail.m_Cleared));
        }));
    }

    // The shaders of each kind ("_any" uses "base"), by their options.
    m_DecalShader.load("base");
    m_OcclusionShader.load("occlusion");
    m_DetailShader.load("detail");
    m_ShadowShader.load("shadow");
    m_MultimapShader.load("multimap");
    m_MultimapHdrShader.load("multimap_hdr");
    m_LightShader.load("light");
    m_KururinShader.load("kururin");
    m_DarkFlameShader.load("dark_flame");
    // "fill": a plain colour, by paste type (1), screen quad (2) and for-forward (4).
    for (s32 i = 0; i < 8; i++) {
        m_FillShaders[i] = std::make_shared<Shader>("decal", "fill");
        if (i & 2) {
            m_FillShaders[i]->addOption("use_screen_quad", 1);
        }
        if (i & 4) {
            m_FillShaders[i]->addOption("for_forward", 1);
        }
        m_FillShaders[i]->addOption("paste_type", i & 1)->selectProgram();
    }
    for (s32 i = 0; i < 2; i++) {
        m_ScreenShaders[i] = std::make_shared<Shader>("decal", "fake_reflection");
        m_ScreenShaders[i]->addOption("paste_type", i)->selectProgram();
    }
    m_ScreenShaders[PASS_SHADER] = std::make_shared<Shader>("decal", "pass");
    m_ScreenShaders[PASS_SHADER]->selectProgram();
    m_GBufferSampler.initialize(nullptr, &m_Finalizer);

    m_OpaqueExtra.initialize(memory, sizeof(ExtraBlock));
    m_OpaqueExtra.fill<ExtraBlock>(MakeFunction<void(ExtraBlock*)>([](ExtraBlock* block) { block->m_Opacity = 1.0f; }));
    m_Finalizer += &m_OpaqueExtra;
    m_ShadowExtra.initialize(memory, sizeof(ExtraBlock));
    m_ShadowExtra.fill<ExtraBlock>(
        MakeFunction<void(ExtraBlock*)>([this](ExtraBlock* block) { block->m_Opacity = m_OnForwardShadowOpacity; }));
    m_Finalizer += &m_ShadowExtra;

    InitializeSolidRasterizerState(&m_Kururin.m_Rasterizer, nullptr, &m_Finalizer);
    // FAKE: the index is always 0. __builtin_constant_p hides that until the link, so that the members'
    // addresses are computed again.
    KururinStates& kururin = (&m_Kururin)[__builtin_constant_p(reinterpret_cast<uintptr_t>(this))];
    util::InitializeDepthStencilState(
        &kururin.m_MaskTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &kururin.m_MaskWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            info.EditFrontStencilStateInfo().SetStencilRef(1);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            info.EditBackStencilStateInfo().SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeBlendState(&kururin.m_MaskClearBlend, util::BLEND_MODE_OPAQUE, 1, nn::gfx::ChannelMask_All, false,
                               &m_Finalizer);
    InitializeSolidRasterizerState(
        &kururin.m_MaskClearRasterizer,
        [](nn::gfx::RasterizerStateInfo& info) {
            info.SetDefault();
            info.SetCullMode(nn::gfx::CullMode_Back);
            info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
            info.SetFillMode(nn::gfx::FillMode_Solid);
            info.SetDepthClipEnabled(true);
            info.SetScissorEnabled(true);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &kururin.m_MaskClear,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        },
        &m_Finalizer);
    // FAKE: both choices are the same pointer; the test disappears at the link and keeps a second copy of the
    // member's address.
    kururin.m_MaskClearShader = __builtin_constant_p(reinterpret_cast<uintptr_t>(this)) ? std::shared_ptr<Shader>() : std::make_shared<Shader>("filter", "pass");
    kururin.m_MaskClearShader->selectProgram();
    m_UsesKindShaders = true;
    m_CullsDecals = true;
}

/** Nothing to wait for: the caller may delete the object at once. */
bool DecalRenderer::destroy() {
    return true;
}

/** Draws the default pass, without a filter. */
void DecalRenderer::draw(CommandBuffer& buffer) {
    drawEx(buffer, DRAW_PASS_DEFAULT, false, false, nullptr);
}

/**
 * Draws the decals of `pass` unless the renderer is hidden, without a filter (for the transfer objects of
 * wld::GfxObj).
 */
void DecalRenderer::drawPassIfShown(CommandBuffer& buffer, DrawPass pass) {
    if (!isHidden()) {
        drawEx(buffer, pass, false, false, nullptr);
    }
}

/**
 * Whether the camera's near plane may cut the box of `decal`: the eye, in the box's space, is within the box
 * grown by the length of the near distance (moved into the box's space) and half the box. Such a decal is
 * drawn as a triangle over the screen.
 */
bool IsCameraInBox(const DecalRenderer::LocalData& decal, const Camera* camera) {
    math::Vec3 eye = camera->m_View->m_Eye;
    math::Vec3 p;
    math::Vec3 q;
    nn::util::VectorTransform(&p, eye, decal.m_InvBox);
    eye.set_y(eye.get_y() + camera->m_Projection->m_Near * 1.01f);
    nn::util::VectorTransform(&q, eye, decal.m_InvBox);
    f32 r = (p - q).Length();
    p.set_y(p.get_y() + 0.5f);
    p = math::Vec3(std::fabs(p.get_x()), std::fabs(p.get_y()), std::fabs(p.get_z()));
    math::Vec3 rest = math::Vec3(vdupq_n_f32(r + 0.5f)) - p;
    // FAKE: one component at a time; a single `&&` would compare y and z in the other order.
    bool inside = !(rest.get_x() < 0.0f);
    bool insideY = !(rest.get_y() < 0.0f);
    inside = inside && insideY;
    bool insideZ = !(rest.get_z() < 0.0f);
    inside = inside && insideZ;
    return inside;
}

namespace {

/**
 * The G-buffer or frame buffer targets a decal kind draws into (drawEx switches between them in the G-buffer
 * passes).
 */
enum DecalTarget : s32 {
    DECAL_TARGET_ALBEDO = 0,    // the G-buffer's first colour target
    DECAL_TARGET_GBUFFER = 1,   // all the G-buffer's colour targets
    DECAL_TARGET_FRAME = 2,     // the frame buffer (Manager::setFrameBufferView)
    DECAL_TARGET_OVERRIDE = 3,  // DecalRenderer::m_OverrideTarget
};

/** A decal drawEx draws: its index and, for the stencil state, the receivers it is drawn on (8 bytes). */
struct DecalEntry {
    s32 m_Index;
    bool m_OnForward = false;      // only on the forward receivers (the forward pass)
    bool m_ExcludesMap = false;    // not on the map, the objects, the characters
    bool m_ExcludesObj = false;
    bool m_ExcludesChara = false;
};

/** Forgets the states set last. */
void ClearDrawCache(DecalRenderer::DrawCache& cache) {
    cache.m_Blend = nullptr;
    cache.m_DepthStencil = nullptr;
    cache.m_Rasterizer = nullptr;
    cache.m_Shader = nullptr;
}

/** Forgets the states set last and takes drawEx's flags. */
void InitDrawCache(DecalRenderer::DrawCache& cache, bool usesReceiveMask, bool testsStencil) {
    ClearDrawCache(cache);
    cache.m_TestsStencil = testsStencil;
    cache.m_UsesReceiveMask = usesReceiveMask;
}

/** Sets `state` unless it is the one set last. */
void SetBlend(CommandBuffer& buffer, DecalRenderer::DrawCache& cache, const nn::gfx::BlendState* state) {
    if (cache.m_Blend != state) {
        buffer.current().SetBlendState(state);
        // FAKE: stored through a void pointer, so that the compiler does not reuse the stored value.
        *reinterpret_cast<const void**>(&cache.m_Blend) = state;
    }
}

/** Sets the depth-stencil state unless it is the one set last. */
void SetDepthStencil(CommandBuffer& buffer, DecalRenderer::DrawCache& cache, const nn::gfx::DepthStencilState* state) {
    if (cache.m_DepthStencil != state) {
        buffer.current().SetDepthStencilState(state);
        cache.m_DepthStencil = state;
    }
}

/** Sets the rasterizer state unless it is the one set last. */
void SetRasterizer(CommandBuffer& buffer, DecalRenderer::DrawCache& cache, const nn::gfx::RasterizerState* state) {
    if (cache.m_Rasterizer != state) {
        buffer.current().SetRasterizerState(state);
        cache.m_Rasterizer = state;
    }
}

/** Loads the shader unless it is the one loaded last. */
void SetShader(CommandBuffer& buffer, DecalRenderer::DrawCache& cache, const std::shared_ptr<Shader>& shader) {
    if (cache.m_Shader != &shader) {
        shader->m_Program->Load(&buffer.current());
        cache.m_Shader = &shader;
    }
}

}  // namespace

/**
 * Draws the decals of `pass` that `filter` accepts, as boxes projected onto the scene: each pixel inside the
 * box takes the decal texture at its x and z in the box.
 * - The decals are picked by kind and pass (s_KindInfos; with m_UsesKindShaders clear, only in the default
 *   and forward passes), by their receiver flags, and by `filter`.
 * - With `usesReceiveMask` the receivers (elements of RENDER_CATEGORY_DECAL_RECEIVER) are first drawn into
 *   stencil bit 0 and the decals only there; the bit is cleared at the end.
 * - The forward pass draws the forward receivers (RENDER_CATEGORY_DECAL_RECEIVER_ON_FORWARD) into the stencil
 *   of a copy of the frame buffer's depth ("full_d24s8").
 * - The targets are the G-buffer (default, after grass, override), the shadow target "full_r8g8b8a8" (shadow
 *   pass) or the frame buffer (post lighting, post reflection, forward).
 * - The kind chooses the shader variation, the blend state and, in the G-buffer passes, the targets; the
 *   stencil state keeps each decal on the receivers it may draw on.
 */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void DecalRenderer::drawEx(CommandBuffer& buffer, DrawPass pass, bool usesReceiveMask,
                                                     bool testsStencil, std::function<bool(const LocalData&)> filter) {
    if (m_DecalTableCount == 0) {
        return;
    }
    InitDrawCache(m_DrawCache, usesReceiveMask, testsStencil);

    bool onFrameBuffer = (pass & ~1) == DRAW_PASS_POST_LIGHTING;
    // Draws a decal of the "shadow" kind into the picture of the shadows, or as a darkening onto the forward
    // receivers.
    auto drawShadow = [&](const DecalEntry& entry) {
        const LocalData& decal = m_Decals[entry.m_Index];
        bool inside = IsCameraInBox(decal, m_Camera);
        SetBlend(buffer, m_DrawCache, entry.m_OnForward ? &m_ShadowForwardBlend : &m_ShadowBlend);
        m_ShadowShader.find(
                          {decal.m_PasteType, inside, entry.m_OnForward, decal.m_UsesDecalShield, decal.m_UsesDistanceAtten})
            ->m_Program->Load(&buffer.current());
        if (m_DrawCache.m_UsesReceiveMask) {
            SetDepthStencil(buffer, m_DrawCache, &m_Kururin.m_MaskTest);
        } else {
            const nn::gfx::DepthStencilState* depthStencil;
            s32 variant = m_DrawCache.m_TestsStencil ? (inside ? 3 : 2) : inside;
            if (entry.m_OnForward) {
                depthStencil = &m_MaskForward[variant];
            } else {
                bool chara = entry.m_ExcludesChara;
                if (entry.m_ExcludesMap) {
                    if (entry.m_ExcludesObj) {
                        depthStencil = chara ? &m_MaskAll[variant] : &m_MaskNoMapObj[variant];
                    } else {
                        depthStencil = chara ? &m_MaskNoMapChara[variant] : &m_MaskNoMap[variant];
                    }
                } else if (entry.m_ExcludesObj) {
                    depthStencil = chara ? &m_MaskNoObjChara[variant] : &m_MaskNoObj[variant];
                } else {
                    depthStencil = chara ? &m_MaskNoChara[variant] : &m_MaskAll[variant];
                }
            }
            SetDepthStencil(buffer, m_DrawCache, depthStencil);
        }
        SetRasterizer(buffer, m_DrawCache,
                      m_DrawCache.m_UsesReceiveMask ? &m_Kururin.m_Rasterizer : &m_CullBackRasterizer);
        drawDecal(buffer, entry.m_Index, inside);
    };

    // The decals to draw.
    std::vector<DecalEntry> entries;
    for (s32 i = 0; i < m_DecalTableCount; i++) {
        const LocalData& decal = m_Decals[i];
        if (!decal.m_Textures[0].m_Texture.IsValid() || !decal.m_Textures[0].m_Sampler.IsValid()) {
            continue;
        }
        if (filter && !filter(decal)) {
            continue;
        }
        // The passes the decal is drawn in: its kind's, except that a decal placed after the
        // grass is drawn there unless it is one of the later kinds, and one placed after the
        // reflection is drawn there if it is a light.
        u32 passes = s_KindInfos[decal.m_KindId].m_Passes;
        if (decal.m_Pass == DecalComponent::Decal::PASS_AFTER_GRASS) {
            passes = static_cast<u64>(decal.m_KindId) - KIND_SHADOW < 5 ? passes : 1 << DRAW_PASS_AFTER_GRASS;
        } else if (decal.m_Pass == DecalComponent::Decal::PASS_POST_REFLECTION) {
            passes = decal.m_KindId == KIND_LIGHT ? 1 << DRAW_PASS_POST_REFLECTION : passes;
        }
        DecalEntry entry;
        entry.m_Index = i;
        if (m_DrawCache.m_UsesReceiveMask) {
            if (!decal.m_TargetsReceiver) {
                continue;
            }
        } else if (pass == DRAW_PASS_FORWARD) {
            if (!decal.m_TargetsReceiverOnForward) {
                continue;
            }
            entry.m_OnForward = true;
        } else {
            if (decal.m_ExcludesMap && decal.m_ExcludesObj && decal.m_ExcludesChara) {
                continue;
            }
            entry.m_ExcludesMap = decal.m_ExcludesMap;
            entry.m_ExcludesObj = decal.m_ExcludesObj;
            entry.m_ExcludesChara = decal.m_ExcludesChara;
        }
        if (m_UsesKindShaders) {
            if ((passes & (1 << pass)) == 0 && pass != DRAW_PASS_OVERRIDE) {
                continue;
            }
        } else if (((1 << pass) & ((1 << DRAW_PASS_DEFAULT) | (1 << DRAW_PASS_FORWARD))) == 0) {
            continue;
        }
        entries.push_back(std::move(entry));
    }
    if (entries.empty()) {
        return;
    }

    if (m_DrawCache.m_UsesReceiveMask && _drawReceiveMask(buffer, onFrameBuffer) < 1) {
        return;
    }

    // The targets, and the depth texture the decals place themselves with.
    if (pass != DRAW_PASS_FORWARD) {
        if (onFrameBuffer) {
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            m_Manager->setFrameBufferView(buffer);
            nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
            s32 current = buffer.m_Current;
            const nn::gfx::DescriptorSlot& sampler = m_GBufferSampler.m_Slot;
            buffer.m_Buffers[current].SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depthSlot, sampler);
        } else if (pass == DRAW_PASS_SHADOW) {
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            const nn::gfx::ColorTargetView* color = m_ShadowTarget->m_Targets.get();
            nn::gfx::DepthStencilView* depth =
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthBuffer()->m_Targets.get();
            buffer.current().SetRenderTargets(1, &color, depth);
            m_Manager->setScreenViewport(buffer);
            nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
            s32 current = buffer.m_Current;
            const nn::gfx::DescriptorSlot& sampler = m_GBufferSampler.m_Slot;
            buffer.m_Buffers[current].SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depthSlot, sampler);
        } else {
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTarget(buffer, 0);
            m_Manager->setScreenViewport(buffer);
            nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
            s32 current = buffer.m_Current;
            const nn::gfx::DescriptorSlot& sampler = m_GBufferSampler.m_Slot;
            buffer.m_Buffers[current].SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depthSlot, sampler);
        }
    } else {
        // The forward receivers into the stencil of a copy of the frame buffer's depth.
        if (m_Scene->m_ElementManager->pickup(element::MakeFilter([](const element::Element* e) {
                                                  return e->m_RenderCategory ==
                                                         RENDER_CATEGORY_DECAL_RECEIVER_ON_FORWARD;
                                              }),
                                              0) == 0) {
            return;
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        DepthBuffer* copy = m_Manager->findDepthBuffer("full_d24s8");
        if (copy != nullptr) {
            {
                nn::gfx::TextureSubresource subresource;
                subresource.SetDefault();
                subresource.SetMipLevel(0);
                subresource.SetArrayIndex(0);
                nn::gfx::TextureCopyRegion region;
                region.SetDefault();
                region.SetWidth(copy->m_Info->GetWidth());
                region.SetHeight(copy->m_Info->GetHeight());
                region.EditSubresource().SetDefault();
                region.SetMipLevel(0);
                region.SetArrayIndex(0);
                DepthBuffer* source = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer();
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
                nn::gfx::Texture* src = source->m_Texture.get();
                buffer.current().CopyImage(copy->m_Texture.get(), subresource, 0, 0, 0, src, region);
            }
            const nn::gfx::ColorTargetView* none = nullptr;
            buffer.current().SetRenderTargets(0, &none, copy->m_Targets.get());
        } else {
            std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setDepthTarget(buffer);
        }
        m_Camera->setConstantBuffer(buffer, true, true, false, false);
        buffer.current().SetDepthStencilState(&m_StencilWrite);
        Renderer* renderer = m_Manager->m_Renderer;
        renderer->m_Views[COLLECT_TYPE_DEFAULT] = m_Camera->m_RenderView;
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_SHADOW);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        if (copy != nullptr) {
            std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setColorTarget(buffer, 0, copy->m_Targets.get());
        } else {
            m_Manager->setFrameBufferView(buffer);
        }
        nn::gfx::DescriptorSlot depthSlot =
            std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer()->getSlot();
        if (copy != nullptr) {
            depthSlot = copy->getSlot();
        }
        s32 current = buffer.m_Current;
        const nn::gfx::DescriptorSlot& sampler = m_GBufferSampler.m_Slot;
        buffer.m_Buffers[current].SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depthSlot, sampler);
    }
    bindGBuffer(buffer);
    // The forward decals take the forward shadow opacity, the others an opacity of 1.
    bool forward = pass == DRAW_PASS_FORWARD;
    bool overrides = pass == DRAW_PASS_OVERRIDE;
    UniformBuffer& extra = forward ? m_ShadowExtra : m_OpaqueExtra;
    extra.bindVertexPixel(buffer, 11, sizeof(ExtraBlock));
    m_Camera->setConstantBuffer(buffer, true, true, false, false);
    buffer.current().SetVertexState(&m_BoxLayout.m_State);
    {
        nn::gfx::GpuAddress address;
        m_BoxVertices.GetGpuAddress(&address);
        s32 current = buffer.m_Current;
        size_t size = m_BoxVertexCount * sizeof(nn::util::Float4);
        buffer.m_Buffers[current].SetVertexBuffer(0, address, sizeof(nn::util::Float4), size);
    }

    ClearDrawCache(m_DrawCache);
    DecalTarget currentTarget = DECAL_TARGET_ALBEDO;
    for (const DecalEntry& entry : entries) {
        s32 index = entry.m_Index;
        const LocalData& decal = m_Decals[index];
        if (!decal.m_Textures[0].m_Texture.IsValid() || !decal.m_Textures[0].m_Sampler.IsValid()) {
            continue;
        }
        bool inside = IsCameraInBox(decal, m_Camera);
        bool usesKind = m_UsesKindShaders;
        s32 paste = decal.m_PasteType;
        DecalTarget target = DECAL_TARGET_ALBEDO;
        bool isShadow = false;
        if (!usesKind) {
            // Without the kind shaders every decal is a "base" one (as the switch's default).
            SetShader(buffer, m_DrawCache,
                      m_DecalShader.select({paste, decal.m_UsesDecalShield, decal.m_UsesDistanceAtten}));
            SetBlend(buffer, m_DrawCache, &m_BaseBlend);
        } else {
            switch (decal.m_KindId) {
            default:
                // "base": alpha-blended into the albedo.
                SetShader(buffer, m_DrawCache,
                          m_DecalShader.select({paste, decal.m_UsesDecalShield, decal.m_UsesDistanceAtten}));
                SetBlend(buffer, m_DrawCache, &m_BaseBlend);
                break;
            case KIND_OCCLUSION:
                SetShader(buffer, m_DrawCache,
                          m_OcclusionShader.select({paste, decal.m_UsesDecalShield, decal.m_UsesDistanceAtten}));
                SetBlend(buffer, m_DrawCache, &m_OcclusionBlend);
                inside = false;
                break;
            case KIND_DETAIL: {
                // Into every G-buffer target; with emission, by the normal option.
                const DetailOptions& options = m_DetailOptions[index];
                SetShader(buffer, m_DrawCache,
                          m_DetailShader.select({paste, inside, 0, options.m_UsesAlbedo, options.m_UsesDetail,
                                                 options.m_UsesNormal, options.m_AppliesEmission,
                                                 decal.m_UsesDecalShield, decal.m_UsesDistanceAtten}));
                if (options.m_AppliesEmission) {
                    if (options.m_UsesNormal) {
                        SetBlend(buffer, m_DrawCache, &m_EmissionNormalBlend);
                    } else {
                        SetBlend(buffer, m_DrawCache, &m_EmissionBlend);
                    }
                } else {
                    SetBlend(buffer, m_DrawCache, &m_GBufferBlend);
                }
                target = DECAL_TARGET_GBUFFER;
                break;
            }
            case KIND_MULTIMAP:
            case KIND_MULTIMAP_HDR: {
                // "multimap", "multimap_hdr": into every G-buffer target, or the albedo when forward.
                const DecalShader& kindShader =
                    decal.m_KindId == KIND_MULTIMAP ? m_MultimapShader : m_MultimapHdrShader;
                SetShader(buffer, m_DrawCache,
                          kindShader.select({paste, inside, forward, decal.m_UsesDecalShield,
                                             decal.m_UsesDistanceAtten}));
                if (forward) {
                    SetBlend(buffer, m_DrawCache, &m_MultimapForwardBlend);
                } else {
                    SetBlend(buffer, m_DrawCache, &m_MultimapBlend);
                    target = DECAL_TARGET_GBUFFER;
                }
                break;
            }
            case KIND_FAKE_REFLECTION:
                SetShader(buffer, m_DrawCache, m_ScreenShaders[paste]);
                SetBlend(buffer, m_DrawCache, &m_BaseBlend);
                inside = false;
                break;
            case KIND_SHADOW:
                isShadow = true;
                break;
            case KIND_OCCLUSION_EX:
                // Drawn by DecalRendererOnOcclusion.
                continue;
            case KIND_LIGHT:
                // Added to the frame buffer, in the post-lighting passes only.
                if ((pass & ~1) != DRAW_PASS_POST_LIGHTING) {
                    continue;
                }
                SetShader(buffer, m_DrawCache,
                          m_LightShader.select({paste, inside, forward, decal.m_Params._v[2] > 0.0f,
                                                decal.m_Params._v[3] > 0.0f, decal.m_LightParam,
                                                decal.m_UsesDecalShield > 0, decal.m_UsesDistanceAtten}));
                SetBlend(buffer, m_DrawCache, &m_LightBlend);
                break;
            case KIND_KURURIN:
                SetShader(buffer, m_DrawCache, m_KururinShader.m_Variations[paste]);
                SetBlend(buffer, m_DrawCache, &m_GBufferBlend);
                target = DECAL_TARGET_FRAME;
                break;
            case KIND_DARK_FLAME:
                SetShader(buffer, m_DrawCache, m_DarkFlameShader.m_Variations[paste]);
                SetBlend(buffer, m_DrawCache, &m_GBufferBlend);
                target = DECAL_TARGET_FRAME;
                break;
            }
        }

        if (overrides) {
            target = DECAL_TARGET_OVERRIDE;
            if (m_OverrideBlend != nullptr) {
                SetBlend(buffer, m_DrawCache, m_OverrideBlend);
            }
        }
        if (isShadow) {
            drawShadow(entry);
            continue;
        }
        // The G-buffer passes switch the targets the kind draws into.
        if (currentTarget != target && static_cast<u32>(pass - DRAW_PASS_POST_LIGHTING) > 2) {
            switch (target) {
            case DECAL_TARGET_ALBEDO:
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTarget(buffer, 0);
                break;
            case DECAL_TARGET_GBUFFER:
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTargets(buffer);
                break;
            case DECAL_TARGET_FRAME:
                m_Manager->setFrameBufferView(buffer);
                break;
            case DECAL_TARGET_OVERRIDE:
                if (m_OverrideTarget != nullptr) {
                    nn::gfx::DepthStencilView* depth =
                        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthBuffer()->m_Targets.get();
                    const nn::gfx::ColorTargetView* color = m_OverrideTarget->m_Targets.get();
                    buffer.current().SetRenderTargets(1, &color, depth);
                }
                break;
            }
            currentTarget = target;
        }

        // The stencil keeps the decal on its receivers.
        if (m_DrawCache.m_UsesReceiveMask) {
            SetDepthStencil(buffer, m_DrawCache, &m_Kururin.m_MaskTest);
        } else {
            const nn::gfx::DepthStencilState* depthStencil;
            // Variants: 0 tests the depth (the box from outside), 1 does not (from inside); 2 and 3
            // the same, but only on the after-reflection elements.
            s32 variant = m_DrawCache.m_TestsStencil ? (inside ? 3 : 2) : inside;
            if (entry.m_OnForward) {
                depthStencil = &m_MaskForward[variant];
            } else {
                // Kept off the map, the objects and the characters as the flags say (all three
                // are never drawn).
                bool map = entry.m_ExcludesMap;
                bool obj = entry.m_ExcludesObj;
                bool chara = entry.m_ExcludesChara;
                if (map) {
                    if (obj) {
                        depthStencil = chara ? &m_MaskAll[variant] : &m_MaskNoMapObj[variant];
                    } else {
                        depthStencil = chara ? &m_MaskNoMapChara[variant] : &m_MaskNoMap[variant];
                    }
                } else if (obj) {
                    depthStencil = chara ? &m_MaskNoObjChara[variant] : &m_MaskNoObj[variant];
                } else {
                    depthStencil = chara ? &m_MaskNoChara[variant] : &m_MaskAll[variant];
                }
            }
            SetDepthStencil(buffer, m_DrawCache, depthStencil);
        }
        SetRasterizer(buffer, m_DrawCache,
                      m_DrawCache.m_UsesReceiveMask ? &m_Kururin.m_Rasterizer : &m_CullBackRasterizer);
        drawDecal(buffer, index, inside);
    }

    if (m_DrawCache.m_UsesReceiveMask) {
        // Clears the receive mask with a triangle over the screen.
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        if (onFrameBuffer) {
            std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setDepthTarget(buffer);
        } else {
            std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
        }
        m_Manager->setScreenViewport(buffer);
        m_Kururin.m_MaskClearShader->m_Program->Load(&buffer.current());
        buffer.current().SetBlendState(&m_Kururin.m_MaskClearBlend);
        buffer.current().SetDepthStencilState(&m_Kururin.m_MaskClear);
        buffer.current().SetRasterizerState(&m_Kururin.m_MaskClearRasterizer);
        m_Manager->m_Renderer->clearDrawCache();
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
}

/** Exchanges the "decal" parameters with `archive`, the "kururin" ones inside them. */
void DecalRenderer::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_OnForwardShadowOpacity = 0.5f;
        m_KururinEdgeColor = 0.9f;
    }
    archive.pushPrefix("decal");
    archive.exchange("OnForward_ShadowOpacity", &m_OnForwardShadowOpacity, m_OnForwardShadowOpacity);
    archive.pushPrefix("kururin");
    archive.exchange("EdgeColor", &m_KururinEdgeColor, m_KururinEdgeColor);
    archive.popPrefix();
    archive.popPrefix();
}

/**
 * Marks the elements that receive the decals (RENDER_CATEGORY_DECAL_RECEIVER) in bit 0 of the stencil: they are
 * drawn once more, nearest first, and set it where the depth is their own. Returns how many there are.
 */
s32 DecalRenderer::_drawReceiveMask(CommandBuffer& buffer, bool onFrameBuffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_RenderCategory == RENDER_CATEGORY_DECAL_RECEIVER; },
        element::MakeCompare([](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; }));
    if (count < 1) {
        return count;
    }
    if (onFrameBuffer) {
        std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setDepthTarget(buffer);
    } else {
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    m_Camera->setConstantBuffer(buffer, true, true, false, false);
    buffer.current().SetDepthStencilState(&m_Kururin.m_MaskWrite);
    m_Manager->m_Renderer->clearDrawCache();
    m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_DECAL_RECEIVE_MASK);
    return count;
}

/** Nothing to wait for: the caller may delete the object at once. */
bool DecalRendererOnShadow::destroy() {
    return true;
}

/** Nothing to update. */
void DecalRendererOnShadow::calc() {}

/** Draws the shadow pass of the decal renderer it belongs to. */
void DecalRendererOnShadow::draw(CommandBuffer& buffer) {
    drawShadow(buffer, false);
}

DecalRendererOnShadow::~DecalRendererOnShadow() {
    m_Finalizer.finalize();
}

/**
 * Draws the decals of the shadow pass, first those of ordinary surfaces, then those for the decal receivers.
 * `skipsReceivers` leaves out the second part and draws the first only on the after-reflection elements.
 */
void DecalRendererOnShadow::drawShadow(CommandBuffer& buffer, bool skipsReceivers) {
    if ((m_Renderer->m_HideFlags & RenderObj::HIDE_MASK) != 0) {
        return;
    }
    m_Renderer->drawEx(buffer, DecalRenderer::DRAW_PASS_SHADOW, false, skipsReceivers, nullptr);
    if (!skipsReceivers) {
        m_Renderer->drawEx(buffer, DecalRenderer::DRAW_PASS_SHADOW, true, false, nullptr);
    }
    {
        auto* tex = m_ShadowTexture;
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot slot = tex->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(11, nn::gfx::ShaderStage_Pixel, slot, m_ShadowSampler.m_Slot);
    }
    {
        auto* tex = m_ShadowTexture;
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot slot = tex->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(11, nn::gfx::ShaderStage_Compute, slot, m_ShadowSampler.m_Slot);
    }
}

/** Loads the "occlusion_ex" shaders of the "decal" archive and builds the states, blending as `mode` says. */
DecalRendererOnOcclusion::DecalRendererOnOcclusion(Manager& manager, ::util::PtrHolder<DecalRenderer> renderer,
                                                   BlendMode mode)
    : RenderObj(manager), m_Renderer(renderer.get()), m_OpacitySource(nullptr), m_Camera(nullptr), m_Pass(mode) {
    m_Opacity = 0.5f;
    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_Shader.load("occlusion_ex");
    m_Samplers[0].initialize(nullptr);
    m_Samplers[1].initialize(nullptr);
    if (m_Pass == BLEND_MODE_MIN_ALPHA) {
        util::InitializeBlendState(&m_Blend, util::BLEND_MODE_MIN_ALPHA, 1, nn::gfx::ChannelMask_Alpha, false);
    } else if (m_Pass == BLEND_MODE_MULTIPLY) {
        util::InitializeBlendState(&m_Blend, util::BLEND_MODE_MULTIPLY, 1, nn::gfx::ChannelMask_All, false);
    }
    InitializeSolidRasterizerState(&m_Rasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetCullMode(nn::gfx::CullMode_None);
        info.SetDepthClipEnabled(true);
    });
    util::InitializeDepthStencilState(&m_DepthTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
    });
    util::InitializeDepthStencilState(&m_DepthTestOff, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
    });
    m_Uniform.initialize(memory, sizeof(OcclusionBlock));
    m_Uniform.fill<OcclusionBlock>(MakeFunction<void(OcclusionBlock*)>([](OcclusionBlock* block) {
        vst1q_f32(&block->m_Color.x, nn::util::neon::VectorSet(1.0f, 0.0f, 0.0f, 0.0f));
    }));
}

DecalRendererOnOcclusion::~DecalRendererOnOcclusion() {
    util::FinalizeBlendState(&m_Blend);
    m_Rasterizer.Finalize(&g_Manager->m_Device);
    m_DepthTest.Finalize(&g_Manager->m_Device);
    m_DepthTestOff.Finalize(&g_Manager->m_Device);
    m_Samplers[0].finalize();
    m_Samplers[1].finalize();
    m_Uniform.finalize();
}

/** Writes the opacity (the source's, if any) into the constant buffer. */
void DecalRendererOnOcclusion::calc() {
    OcclusionBlock* block = m_Uniform.map<OcclusionBlock>();
    if (block == nullptr) {
        return;
    }
    const DecalRendererOnOcclusion* source = m_OpacitySource != nullptr ? m_OpacitySource : this;
    vst1q_f32(&block->m_Color.x, vld1q_lane_f32(&source->m_Opacity, vdupq_n_f32(0.0f), 0));
    m_Uniform.unmap();
}

/** Nothing to wait for: the caller may delete the object at once. */
bool DecalRendererOnOcclusion::destroy() {
    return true;
}

/**
 * Exchanges "visible" in the property set of the pass and the shared "occlusiondecal/opacity", which a renderer
 * that draws with another's opacity does not write.
 */
void DecalRendererOnOcclusion::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Opacity = 0.5f;
    }
    switch (m_Pass) {
    case PASS_OCCLUSION:
        archive.pushPrefix("occlusiondecal");
        break;
    case PASS_POST_LIGHTING:
        archive.pushPrefix("occlusiondecal_postlighting");
        break;
    }
    exchangeVisible(archive);
    archive.popPrefix();
    if (m_OpacitySource == nullptr || archive.m_IsReading) {
        archive.pushPrefix("occlusiondecal");
        archive.exchange("opacity", &m_Opacity, m_Opacity);
        archive.popPrefix();
    }
}

/**
 * Finds the shader `name` in the "decal" archive, records its options' value counts and loads its variations.
 */
void DecalShader::load(const std::string& name) {
    std::vector<std::shared_ptr<Shader>> none;
    ShaderVariations variations = {};
    variations.m_Options.reserve(16);
    const nn::g3d::ResShaderArchive* archive = g_Manager->m_ShaderLibrary->find("decal");
    const nn::g3d::ResShadingModel* model = FindShadingModelOutOfLine(archive, name.c_str());
    s32 count = model->GetStaticOptionCount();
    for (s32 i = 0; i < count; i++) {
        const nn::g3d::ResShaderOption* option = model->GetStaticOption(i);
        const char* optionName = option->GetName();
        s32 choiceCount = option->GetChoiceCount();
        variations.addOption(optionName, strlen(optionName), choiceCount);
        m_OptionCounts.push_back(choiceCount);
    }
    m_Variations = std::move(variations.build(g_Manager, "decal", 5, name.c_str(), name.size()));
}

DecalRenderer::~DecalRenderer() {
    for (UniformBuffer& constants : m_DecalConstants) {
        constants.finalize();
    }
    nn::gfx::Device* device = &g_Manager->m_Device;
    void* memory = m_BoxLayout.m_State.GetMemory();
    m_BoxLayout.m_State.Finalize(device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(memory);
    }
    device = &m_Manager->m_Device;
    for (nn::gfx::Buffer* buffer : {&m_BoxIndices, &m_BoxVertices}) {
        buffer->Finalize(device);
    }
    m_Finalizer.finalize();
}

/**
 * Gathers this frame's decals: flips the decal constant buffers, collects the scene's decal shields by tag,
 * then fills one decal table (and its constant buffer) for each shown decal of the scene's models, up to
 * DECAL_TABLE_COUNT.
 */
void DecalRenderer::calc() {
    m_DecalTableCount = 0;
    for (UniformBuffer& constants : m_DecalConstants) {
        constants.m_Current ^= 1;
    }
    if (ExtraBlock* block = m_ShadowExtra.map<ExtraBlock>()) {
        block->m_Opacity = m_OnForwardShadowOpacity;
        m_ShadowExtra.unmap();
    }

    // 1. The decal shields of the scene's shown models (their visible shapes), by tag.
    // FAKE: an extra local for the manager.
    Manager* manager = m_Manager;
    DecalShields shields(manager, &m_GBufferSampler);
    SceneObj* scene = m_Scene;
    scene->waitUpdateTask();
    {
        std::vector<std::pair<DecalShieldComponent*, const DecalShieldComponent::Entry*>> entries;
        for (ModelObj* model : scene->m_Models) {
            if (model->isHidden()) {
                continue;
            }
            DecalShieldComponent* component = FindComponent<DecalShieldComponent>(model);
            if (component == nullptr) {
                continue;
            }
            for (const DecalShieldComponent::Entry& entry : component->m_Entries) {
                nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
                const nn::g3d::ResShape* shape = g3dModel->GetShape(entry.m_ShapeIndex)->GetResource();
                if (g3dModel->IsMatVisible(shape->GetMaterialIndex()) && g3dModel->IsBoneVisible(shape->GetBoneIndex())) {
                    entries.push_back(std::make_pair(component, &entry));
                }
            }
        }
        for (const auto [component, entry] : entries) {
            for (const std::string& name : entry->m_Names) {
                std::string tag = name;
                if (shields.isFull()) {
                    continue;
                }
                s32 sampler = entry->m_AlphaSampler;
                const NVNdevice* device = shields.m_Manager->m_Device.ToNvnDevice();
                nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
                if (sampler < 0) {
                    continue;
                }
                s32 materialIndex = GetResShape(g3dModel, entry->m_ShapeIndex)->GetMaterialIndex();
                nn::gfx::DescriptorSlot texture = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                                                      ->GetMaterial(materialIndex)
                                                      ->GetTexture(sampler)
                                                      .descriptorSlot;
                shields.m_IndicesByTag[tag].emplace_back(shields.m_Count);
                shields.m_Opacities[shields.m_Count] = component->getOpacity(*entry);
                shields.m_TextureHandles[shields.m_Count] =
                    nvnDeviceGetTextureHandle(device, texture.GetIndex(), shields.m_Sampler->m_Slot.GetIndex());
                // The shield's plane: world to the space of the shield's bone.
                shields.m_Matrices[shields.m_Count] = GetShapeMatrix(component->m_Model, entry->m_ShapeIndex);
                shields.m_Matrices[shields.m_Count]._m =
                    MatrixInverse4x3Local(shields.m_Matrices[shields.m_Count]._m);
                shields.m_Count++;
                shields.m_HandleCount++;
                shields.m_MatrixCount++;
            }
        }
    }

    // 2. The decals of the scene's shown models.
    scene = m_Scene;
    scene->waitUpdateTask();
    for (ModelObj* model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        DecalComponent* component = FindComponent<DecalComponent>(model);
        if (!IsUpdated(component)) {
            continue;
        }
        for (const DecalComponent::Decal& decal : component->m_Decals) {
            if (!IsDecalShown(component, decal)) {
                continue;
            }
            LocalData& table = m_Decals[m_DecalTableCount];

            // The kind: the shading model of the decal's material (one with an alpha sampler).
            {
                std::string kindName;
                if (decal.m_Samplers[DecalComponent::Decal::SAMPLER_ALPHA] >= 0) {
                    s32 materialIndex = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                                            ->GetShape(decal.m_ShapeIndex)
                                            ->GetResource()
                                            ->GetMaterialIndex();
                    kindName = static_cast<const nn::g3d::ResModel*>(component->m_Model->getResFile())
                                   ->GetMaterial(materialIndex)
                                   ->GetShaderAssign()
                                   ->GetShadingModelName();
                }
                // FAKE: a spare local for the name.
                const char* name = kindName.c_str();
                std::strncpy(table.m_KindName, name, sizeof(table.m_KindName));
                table.m_KindName[sizeof(table.m_KindName) - 1] = '\0';
            }
            Kind kind = FindKind(table.m_KindName);
            table.m_KindId = kind;

            // The box: the unit square on the bone's x-z plane with the y axis as its normal, scaled by
            // DecalParams 1-3 and placed by the bone's world matrix.
            // FAKE: a loop over the four corners, which makes the compiler work out their addresses again.
            for (s32 i = 0; i < 4; i++) {
                f32 x = i < 2 ? -0.5f : 0.5f;
                f32 z = i == 1 || i == 2 ? 0.5f : -0.5f;
                table.m_Corners[i]._v = (float32x4_t){x, 0.0f, z, 0.0f};
            }
            table.m_Normal._v = ((float32x4_t){0.0f, 1.0f, 0.0f, 0.0f});
            table.m_Tangent._v = ((float32x4_t){1.0f, 0.0f, 0.0f, 0.0f});
            uint32x4_t scale = vreinterpretq_u32_f32(decal.m_Size._v);
            const uint32x4_t maskX = {0xffffffff, 0, 0, 0};
            const uint32x4_t maskY = {0, 0xffffffff, 0, 0};
            const uint32x4_t maskZ = {0, 0, 0xffffffff, 0};
            float32x4x4_t scaleMtx = {{vreinterpretq_f32_u32(vandq_u32(scale, maskX)),
                                       vreinterpretq_f32_u32(vandq_u32(scale, maskY)),
                                       vreinterpretq_f32_u32(vandq_u32(scale, maskZ)), vdupq_n_f32(0.0f)}};
            s32 boneIndex = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                                ->GetShape(decal.m_ShapeIndex)
                                ->GetResource()
                                ->GetBoneIndex();
            const nn::util::MatrixRowMajor4x3fType& world =
                static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                    ->GetSkeleton()
                    ->GetWorldMtxArray()[boneIndex];
            nn::util::MatrixRowMajor4x3fType box;
            box._m = nn::util::neon::MatrixMultiply4x3(scaleMtx, world._m);
            nn::util::MatrixRowMajor4x3fType invBox;
            invBox._m = MatrixInverse4x3Local(box._m);
            table.m_InvBox = invBox;

            // The material's "opacity", "emission" and "texsrt0" shader parameters.
            // FAKE: MaterialObj::GetShaderParam is written out all three times.
            f32 opacity = 1.0f;
            {
                s32 materialIndex = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                                        ->GetShape(decal.m_ShapeIndex)
                                        ->GetResource()
                                        ->GetMaterialIndex();
                nn::g3d::MaterialObj* material =
                    static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())->GetMaterial(materialIndex);
                s32 param = material->FindShaderParamIndex("opacity");
                if (param >= 0) {
                    opacity = util::GetSourceParam<f32>(material, param);
                }
            }
            f32 emission = 1.0f;
            {
                s32 materialIndex = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                                        ->GetShape(decal.m_ShapeIndex)
                                        ->GetResource()
                                        ->GetMaterialIndex();
                nn::g3d::MaterialObj* material =
                    static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())->GetMaterial(materialIndex);
                s32 param = material->FindShaderParamIndex("emission");
                if (param >= 0) {
                    emission = util::GetSourceParam<f32>(material, param);
                }
            }
            // As the shader takes it: the first two pairs swapped; the identity without one.
            nn::util::MatrixRowMajor3x2f texSrt;
            {
                // FAKE: a spare local for the index.
                s32 shapeIndex = decal.m_ShapeIndex;
                s32 materialIndex = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                                        ->GetShape(shapeIndex)
                                        ->GetResource()
                                        ->GetMaterialIndex();
                nn::g3d::MaterialObj* material =
                    static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())->GetMaterial(materialIndex);
                s32 param = material->FindShaderParamIndex("texsrt0");
                // FAKE: the branch weight only decides the order of the code.
                if (__builtin_expect_with_probability(param >= 0, 1, 0.7)) {
                    const f32* srt = &util::GetSourceParam<f32>(material, param);
                    texSrt._m[0] = vrev64_f32(vld1_f32(&srt[0]));
                    texSrt._m[1] = vrev64_f32(vld1_f32(&srt[2]));
                    texSrt._m[2] = vld1_f32(&srt[4]);
                } else {
                    texSrt = nn::util::MatrixRowMajor3x2f::ConstantIdentity;
                }
            }

            // The box in world space: its corners as points, its axes as normals (by the inverse transpose),
            // its centre and its height.
            // FAKE: a loop over the four corners, which makes the compiler work out their addresses again.
            for (s32 i = 0; i < 4; i++) {
                table.m_Corners[i]._v = nn::util::neon::VectorTransform(table.m_Corners[i]._v, box._m);
            }
            float32x4x4_t inverseTranspose;
            nn::util::neon::MatrixTranspose4x3(&inverseTranspose, invBox._m.val[0], invBox._m.val[1], invBox._m.val[2]);
            table.m_Normal._v = nn::util::neon::VectorTransformNormal(table.m_Normal._v, inverseTranspose);
            table.m_Tangent._v = nn::util::neon::VectorTransformNormal(table.m_Tangent._v, inverseTranspose);
            // FAKE: read here, before their first use.
            f32 colorRate = decal.m_ApplyRates[0];
            f32 normalRate = decal.m_ApplyRates[1];
            const float32x4_t up = {0.0f, 1.0f, 0.0f, 0.0f};
            f32 lengthSquared;
            table.m_Height = nn::util::neon::VectorLength(nn::util::neon::VectorTransformNormal(up, box._m));
            table.m_Center._v = box._m.val[3];
            table.m_Normal._v = nn::util::neon::VectorNormalize(&lengthSquared, table.m_Normal._v);
            table.m_Tangent._v = nn::util::neon::VectorNormalize(&lengthSquared, table.m_Tangent._v);

            // The surfaces the decal leaves alone or targets, by its DecalParams kind.
            table.m_PasteType = decal.m_PasteType;
            table.m_ParamKind = decal.m_Kind;
            table.m_ExcludesMap = false;
            table.m_ExcludesObj = false;
            table.m_ExcludesChara = false;
            table.m_TargetsReceiver = false;
            table.m_TargetsReceiverOnForward = false;
            switch (decal.m_Kind) {
            case DecalComponent::Decal::KIND_MAP:
                table.m_ExcludesObj = true;
                table.m_ExcludesChara = true;
                break;
            case DecalComponent::Decal::KIND_RECEIVER:
                table.m_ExcludesMap = true;
                table.m_ExcludesObj = true;
                table.m_ExcludesChara = true;
                table.m_TargetsReceiver = true;
                break;
            case DecalComponent::Decal::KIND_RECEIVER_ON_FORWARD:
                // FAKE: set first, which only decides the order of the writes.
                table.m_TargetsReceiverOnForward = true;
                table.m_ExcludesMap = true;
                table.m_ExcludesObj = true;
                table.m_ExcludesChara = true;
                break;
            case DecalComponent::Decal::KIND_ALL:
                table.m_TargetsReceiverOnForward = true;
                break;
            case DecalComponent::Decal::KIND_NOT_MAP:
                table.m_ExcludesMap = true;
                break;
            case DecalComponent::Decal::KIND_EXCLUSIVE:
                table.m_ExcludesMap = decal.m_ExcludesMap;
                table.m_ExcludesObj = decal.m_ExcludesObj;
                table.m_ExcludesChara = decal.m_ExcludesChara;
                table.m_TargetsReceiver = decal.m_TargetsReceiver;
                table.m_TargetsReceiverOnForward = decal.m_TargetsReceiverOnForward;
                break;
            }

            // The intensity and DecalParams 10, 12 and 13.
            std::memcpy(&table.m_Params, &decal.m_ShaderParams, sizeof(nn::util::Float4));
            std::memcpy(&table.m_ParamsOpacity, &decal.m_ShaderParams, sizeof(nn::util::Float4));
            reinterpret_cast<nn::util::Float4&>(table.m_ParamsOpacity).w = opacity;
            vst1_f32(&table.m_TexSrt[0], texSrt._m[0]);
            vst1_f32(&table.m_TexSrt[2], texSrt._m[1]);
            vst1_f32(&table.m_TexSrt[4], texSrt._m[2]);
            float32x4_t emissionRates = {emission, colorRate, normalRate, 0.0f};
            table.m_EmissionRates._v = emissionRates;
            table.m_Shields = decal.m_Shields;
            table.m_UsesDistanceAtten = decal.m_UsesDistanceAtten;
            table.m_Kinds = decal.m_Tags;
            table.m_LightParam = decal.m_LightParam;
            table.m_Pass = decal.m_Pass;

            // Culled by the camera's view volume: the box around the square's corners and the
            // corners moved back by the height along the normal.
            if (m_CullsDecals) {
                // FAKE: a spare local for the height.
                f32 height = table.m_Height;
                float32x4_t offset = vmulq_n_f32(table.m_Normal._v, height);
                nn::util::Vector3fType points[8];
                std::memcpy(&points[0], &table.m_Corners[0], sizeof(nn::util::Float4));
                std::memcpy(&points[1], &table.m_Corners[1], sizeof(nn::util::Float4));
                std::memcpy(&points[2], &table.m_Corners[2], sizeof(nn::util::Float4));
                std::memcpy(&points[3], &table.m_Corners[3], sizeof(nn::util::Float4));
                points[4]._v = vsubq_f32(table.m_Corners[0]._v, offset);
                points[5]._v = vsubq_f32(table.m_Corners[1]._v, offset);
                points[6]._v = vsubq_f32(table.m_Corners[2]._v, offset);
                points[7]._v = vsubq_f32(table.m_Corners[3]._v, offset);
                nn::g3d::Aabb bounds;
                bounds.Set(points, 8);
                if (!m_Camera->m_RenderView.TestIntersection(bounds)) {
                    continue;
                }
            }

            DetailOptions& options = m_DetailOptions[m_DecalTableCount];
            options.m_UsesAlbedo = decal.m_UsesAlbedo;
            options.m_UsesNormal = decal.m_UsesNormal;
            options.m_UsesDetail = decal.m_UsesDetail;
            options.m_AppliesEmission = decal.m_AppliesEmission;

            // The normal in view space.
            float32x4_t viewNormal = nn::util::neon::VectorTransformNormal(table.m_Normal._v, m_Camera->m_ViewMtx._m);

            // The decal's constants (the buffer flipped above).
            UniformBuffer& constants = m_DecalConstants[m_DecalTableCount];
            if (UniformBlock* block = static_cast<UniformBlock*>(constants.m_Buffers[constants.m_Current].m_Buffer.Map())) {
                nn::util::MatrixStore(&block->m_Matrices[0], box);
                nn::util::MatrixStore(&block->m_Matrices[1], invBox);
                vst1q_f32(&block->m_ViewNormal.x, SetPointW(viewNormal));
                // DecalParams 4-7: the part of the texture used (its size, then its start).
                float32x4_t texParams = decal.m_TexRange._v;
                // FAKE: the vector is put together from two halves, which only changes the instructions used.
                float32x2_t start = vget_low_f32(texParams);
                float32x2_t end = vget_high_f32(texParams);
                float32x4_t texRange = vcombine_f32((float32x2_t){end[0] - start[0], end[1] - start[1]}, start);
                vst1q_f32(&block->m_TexRange.x, texRange);
                float32x2_t values;
                // FAKE: spare locals, read before both tests.
                bool usesKinds = m_UsesKindShaders;
                Kind kindId = table.m_KindId;
                if (usesKinds && kindId == KIND_FAKE_REFLECTION) {
                    float32x4_t params = decal.m_ShaderParams._v;
                    values = (float32x2_t){params[0] / table.m_Height, params[1] / table.m_Height};
                } else if (usesKinds && kindId == KIND_KURURIN) {
                    values = (float32x2_t){m_KururinEdgeColor, decal.m_ShaderParams._v[1]};
                } else {
                    values = vget_low_f32(decal.m_ShaderParams._v);
                }
                vst1q_f32(&block->m_Values.x, vcombine_f32(values, (float32x2_t){0.0f, opacity}));
                vst1q_f32(&block->m_Normal.x, SetPointW(table.m_Normal._v));
                vst1q_f32(&block->m_Tangent.x, SetPointW(table.m_Tangent._v));
                vst1_f32(&block->m_TexSrt[0], texSrt._m[0]);
                vst1_f32(&block->m_TexSrt[2], texSrt._m[1]);
                vst1_f32(block->m_TexSrtRest, texSrt._m[2]);
                vst1q_f32(&block->m_EmissionRates.x, emissionRates);
                block->m_TexSrtPad[0] = 0.0f;
                block->m_TexSrtPad[1] = 0.0f;
                for (u64& handle : block->m_ShieldTextureHandles) {
                    handle = 0;
                }
                // The shields that carry one of the decal's "Decal_Shield" tags, at most
                // DECAL_SHIELD_COUNT.
                s32 shieldCount = 0;
                u8 usesShields = 0;
                // FAKE: the loop's way out is kept in the variables `exit`, `full` and `code`, with the test
                // in a lambda, as the original's code shows them.
                for (const std::string& name : decal.m_Shields) {
                    s32 code = SHIELD_TAG_NEXT;
                    // FAKE: __builtin_annotation has no effect; it decides in which order the constants are
                    // loaded before the loop.
                    s32 lastCode = __builtin_annotation(static_cast<s32>(SHIELD_TAG_LAST), "fake");
                    const DecalShields& gathered = *reinterpret_cast<const DecalShields*>(
                        __builtin_annotation(reinterpret_cast<uintptr_t>(&shields), "fake"));
                    {
                        std::string tag = name;
                        if (shields.m_IndicesByTag.find(tag) != shields.m_IndicesByTag.end()) {
                            bool full = false;
                            s32 exit = 0;
                            {
                                const std::vector<s32>& found = shields.m_IndicesByTag[tag];
                                std::vector<s32> indices(found.data(), found.data() + found.size());
                                if (!indices.empty()) {
                                    [&]() {
                                        for (u32 shield : indices) {
                                            // FAKE: no effect; it only puts the read of the flag before that
                                            // of the count.
                                            usesShields |= 0;
                                            full = shieldCount >= DECAL_SHIELD_COUNT;
                                            if (full) {
                                                exit = lastCode;
                                                return;
                                            }
                                            block->m_ShieldTextureHandles[shieldCount] = gathered.m_TextureHandles[shield];
                                            block->m_ShieldOpacities[shieldCount] = gathered.m_Opacities[shield];
                                            nn::util::MatrixStore(&block->m_ShieldMatrices[shieldCount],
                                                                  gathered.m_Matrices[shield]);
                                            shieldCount++;
                                            usesShields = 1;
                                        }
                                    }();
                                    HideStorage(indices);
                                    code = 0;
                                }
                            }
                            if (code == 0) {
                                // FAKE: the annotation has no effect; it keeps `exit` as a variable.
                                s32 last = __builtin_annotation(exit, "fake");
                                code = full ? last : 0;
                            }
                        }
                    }
                    if (code != 0 && code != SHIELD_TAG_NEXT) {
                        break;
                    }
                }
                table.m_UsesDecalShield = usesShields;
                // The "_p0" texture, which the shader reads through its handle.
                s32 sampler = decal.m_Samplers[DecalComponent::Decal::SAMPLER_P0];
                nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
                if (sampler >= 0) {
                    s32 materialIndex = GetResShape(g3dModel, decal.m_ShapeIndex)->GetMaterialIndex();
                    nn::gfx::DescriptorSlot texture = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())
                                                          ->GetMaterial(materialIndex)
                                                          ->GetTexture(sampler)
                                                          .descriptorSlot;
                    block->m_TextureHandle = nvnDeviceGetTextureHandle(m_Manager->m_Device.ToNvnDevice(),
                                                                       texture.GetIndex(), m_GBufferSampler.m_Slot.GetIndex());
                }
                // FAKE: constants.unmap() written out: the index of the current buffer is read before the
                // size.
                s32 current = constants.m_Current;
                size_t size = constants.m_Size;
                nn::gfx::Buffer& buffer = constants.m_Buffers[current].m_Buffer;
                buffer.FlushMappedRange(0, size);
                buffer.Unmap();
            }

            // The material's textures for the _a0, _n0, _d0 and _m0 samplers.
            for (s32 i = 0; i < LocalData::TEXTURE_COUNT; i++) {
                LocalData::TextureSlot& tex = table.m_Textures[i];
                s32 sampler = decal.m_Samplers[i];
                nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
                if (sampler < 0) {
                    tex = LocalData::TextureSlot();
                    continue;
                }
                s32 materialIndex = GetResShape(g3dModel, decal.m_ShapeIndex)->GetMaterialIndex();
                const nn::g3d::MaterialObj* material =
                    static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel())->GetMaterial(materialIndex);
                tex.m_Texture = material->GetTexture(sampler).descriptorSlot;
                tex.m_Sampler = material->GetResource()->GetSamplerSlot(sampler);
            }
            if (++m_DecalTableCount == DECAL_TABLE_COUNT) {
                break;
            }
        }
        if (m_DecalTableCount == DECAL_TABLE_COUNT) {
            break;
        }
    }
}

/**
 * Binds the G-buffer's colour buffers as textures 2-4 of the pixel stage (also
 * DecalRendererOnOcclusion::draw).
 */
void DecalRenderer::bindGBuffer(CommandBuffer& buffer) {
    // The deferred G-buffer's colour targets as textures of the pixel stage: 2 the normal and
    // emission target, 3 the albedo target, 4 the depth-and-material target. The decals read
    // them to place themselves on the surface and to blend with it.
    nn::gfx::DescriptorSlot normals = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(1);
    nn::gfx::DescriptorSlot albedo = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(0);
    nn::gfx::DescriptorSlot material = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(2);
    s32 current = buffer.m_Current;
    const nn::gfx::DescriptorSlot& sampler = m_GBufferSampler.m_Slot;
    buffer.m_Buffers[current].SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, normals, sampler);
    buffer.current().SetTextureAndSampler(3, nn::gfx::ShaderStage_Pixel, albedo, sampler);
    buffer.current().SetTextureAndSampler(4, nn::gfx::ShaderStage_Pixel, material, sampler);
}

/**
 * Draws decal `index`: binds its texture (slot 0), the material's other textures if any (4 to 6) and the
 * decal's constants (buffer 7), then draws its box (`mode` 0) or, when the camera is inside the box, a triangle
 * over the screen (`mode` 1).
 */
void DecalRenderer::drawDecal(CommandBuffer& buffer, s32 index, s32 mode) {
    LocalData& decal = m_Decals[index];
    s32 cur = buffer.m_Current;
    const auto& tex0 = decal.m_Textures[0].m_Texture;
    const auto& samp0 = decal.m_Textures[0].m_Sampler;
    buffer.m_Buffers[cur].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, tex0, samp0);
    for (s32 i = 1; i < LocalData::TEXTURE_COUNT; i++) {
        if (decal.m_Textures[i].m_Texture.IsValid() && decal.m_Textures[i].m_Sampler.IsValid()) {
            buffer.current().SetTextureAndSampler(3 + i, nn::gfx::ShaderStage_Pixel, decal.m_Textures[i].m_Texture,
                                                  decal.m_Textures[i].m_Sampler);
        }
    }
    UniformBuffer& constants = m_DecalConstants[index];
    nn::gfx::GpuAddress address = constants.gpuAddress();
    size_t size = constants.m_Size;
    buffer.current().SetConstantBuffer(7, nn::gfx::ShaderStage_Vertex, address, size);
    buffer.current().SetConstantBuffer(7, nn::gfx::ShaderStage_Pixel, address, size);
    // FAKE: the branch weight only decides the order of the code.
    if (__builtin_expect_with_probability(mode == 1, 0, 0.505)) {
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    } else if (__builtin_expect(__builtin_annotation(mode, "fake") == 0, 1)) {
        nn::gfx::GpuAddress indices;
        m_BoxIndices.GetGpuAddress(&indices);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32, indices,
                                     m_BoxIndexCount, 0);
    }
}

DecalRendererOnShadow::DecalRendererOnShadow(Manager& manager, ::util::PtrHolder<DecalRenderer> renderer)
    : RenderObj(manager), m_Renderer(renderer.get()), reserved_5b8(nullptr), m_ShadowTexture(nullptr) {
    m_ShadowTexture = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_Sampler.initialize(nullptr, &m_Finalizer);
    m_ShadowSampler.initialize(nullptr, &m_Finalizer);
}

namespace {

/** Whether `point` is outside `box` (on the box counts as inside). */
bool IsOutside(const nn::g3d::Aabb& box, const nn::util::Vector3fType& point) {
    return vgetq_lane_f32(box.min._v, 0) > vgetq_lane_f32(point._v, 0) ||
           vgetq_lane_f32(box.min._v, 1) > vgetq_lane_f32(point._v, 1) ||
           vgetq_lane_f32(box.min._v, 2) > vgetq_lane_f32(point._v, 2) ||
           vgetq_lane_f32(point._v, 0) > vgetq_lane_f32(box.max._v, 0) ||
           vgetq_lane_f32(point._v, 1) > vgetq_lane_f32(box.max._v, 1) ||
           vgetq_lane_f32(point._v, 2) > vgetq_lane_f32(box.max._v, 2);
}

}  // namespace

/**
 * Draws the "occlusion_ex" decals of the decal renderer into m_FrameBuffer's first colour target over the
 * G-buffer's depth: each as the decal box, or, when the camera's eye is inside the box around the decal's
 * square and its far face (the square moved back by the height along the normal), as a screen triangle
 * without the depth test. The shader variation follows the paste type, whether the eye is inside, the shields
 * and the distance attenuation.
 */
void DecalRendererOnOcclusion::draw(CommandBuffer& buffer) {
    if ((m_Renderer->m_HideFlags & RenderObj::HIDE_MASK) != 0) {
        return;
    }
    DecalRenderer::DrawCache& cache = m_Renderer->m_DrawCache;
    cache.m_Blend = nullptr;
    cache.m_DepthStencil = nullptr;
    cache.m_Rasterizer = nullptr;
    cache.m_Shader = nullptr;
    cache.m_UsesReceiveMask = false;
    cache.m_TestsStencil = false;
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    if (std::shared_ptr<FrameBuffer> target = m_FrameBuffer.lock()) {
        target->setRenderTarget(buffer, 0);
        m_Manager->setScreenViewport(buffer);
        m_Camera->setConstantBuffer(buffer, true, true, false, false);
        nn::gfx::DescriptorSlot depthSlot = target->getDepthSlot();
        buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depthSlot, m_Samplers[0].m_Slot);
        m_Renderer->bindGBuffer(buffer);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetBlendState(&m_Blend);
    }
    {
        DecalRenderer* renderer = m_Renderer;
        buffer.current().SetVertexState(&renderer->m_BoxLayout.m_State);
        nn::gfx::GpuAddress address;
        renderer->m_BoxVertices.GetGpuAddress(&address);
        s32 current = buffer.m_Current;
        size_t size = renderer->m_BoxVertexCount * sizeof(nn::util::Float4);
        buffer.m_Buffers[current].SetVertexBuffer(0, address, sizeof(nn::util::Float4), size);
    }
    {
        nn::gfx::GpuAddress address = m_Uniform.gpuAddress();
        size_t size = m_Uniform.m_Size;
        buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, size);
        buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, size);
    }

    for (s32 i = 0; i < m_Renderer->m_DecalTableCount; i++) {
        const DecalRenderer::LocalData& decal = m_Renderer->m_Decals[i];
        if (std::memcmp(decal.m_KindName, "occlusion_ex", sizeof("occlusion_ex")) != 0) {
            continue;
        }
        // The box around the square and its far face.
        nn::util::Vector3fType points[8];
        std::memcpy(&points[0], &decal.m_Corners[0], sizeof(nn::util::Float4));
        std::memcpy(&points[1], &decal.m_Corners[1], sizeof(nn::util::Float4));
        std::memcpy(&points[2], &decal.m_Corners[2], sizeof(nn::util::Float4));
        std::memcpy(&points[3], &decal.m_Corners[3], sizeof(nn::util::Float4));
        for (s32 j = 0; j < 4; j++) {
            f32 height = decal.m_Height;
            float32x4_t depth = vmulq_n_f32(decal.m_Normal._v, height);
            points[4 + j]._v = vsubq_f32(decal.m_Corners[j]._v, depth);
        }
        nn::g3d::Aabb bounds;
        bounds.Set(points, 8);
        if (IsOutside(bounds, m_Camera->m_View->m_Eye)) {
            buffer.current().SetDepthStencilState(&m_DepthTest);
            m_Shader.select({decal.m_PasteType, 0, decal.m_UsesDecalShield, decal.m_UsesDistanceAtten})
                ->m_Program->Load(&buffer.current());
            m_Renderer->drawDecal(buffer, i, 0);
        } else {
            buffer.current().SetDepthStencilState(&m_DepthTestOff);
            m_Shader.select({decal.m_PasteType, 1, decal.m_UsesDecalShield, decal.m_UsesDistanceAtten})
                ->m_Program->Load(&buffer.current());
            m_Renderer->drawDecal(buffer, i, 1);
        }
    }
}

}  // namespace gfx
