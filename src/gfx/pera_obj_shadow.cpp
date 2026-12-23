// gfx::PeraObjShadow.

#include "gfx/pera_obj_shadow.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "fake.h"
#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/gaussian_filter.h"
#include "gfx/light_base.h"
#include "gfx/make_function.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/shadow_receiver.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "gfx/util/texture.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

// Element::FILTER_FLAG_NO_SUN_SHADOW in the whole flag word (the sun shadow masks' filters test
// the word, which the back end narrows to a byte load and a shift).
static const u32 ELEMENT_FLAG_NO_SUN_SHADOW = static_cast<u32>(element::Element::FILTER_FLAG_NO_SUN_SHADOW) << 8;

// 0x71009e1e9c
PeraObjShadow::PeraObjShadow(Manager& manager)
    : RenderObj(manager),
      m_CasterScene(nullptr),
      m_Camera(nullptr),
      m_BlurSamplingCount(8),
      m_BlurIntensity(10.0f),
      m_BlurBias(20.0f),
      m_MaxCasterCount(0),
      m_ShadowTexture(nullptr),
      m_MaxChannelCount(CHANNEL_COUNT),
      m_SunShadowToOcclusion(0),
      m_LimitBreakMode(true),
      m_UsesHighQualityForNpc(false),
      m_UsesSmallTexture(false),
      m_DisableScaleOffsetVolumeForNpc(false) {
    {
        CommandBuffer::InitArg cbArg;
        cbArg.m_Type = nn::gfx::CommandBufferType_Nested;
        cbArg.m_CommandSize = 0x40000;
        cbArg.m_ControlSize = 0x2000;
        cbArg.m_Name = m_Name;
        Manager* gfxManager = m_Manager;
        CommandBuffer* cb = new CommandBuffer(gfxManager, cbArg);
        gfxManager->addCommandBuffer(cb);
        m_CommandBuffer = cb;
    }

    element::Manager::InitArg elemArg;
    elemArg.m_Flag = false;
    elemArg.m_FrontFace = 0;
    elemArg.m_DisablesDepthClip = true;
    elemArg.m_Capacity = 0x400;
    elemArg.m_Name = "PeraObjShadow";
    m_ElementManager.reset(new element::Manager(elemArg));

    {
        static const nn::util::Float4 CUBE_VERTICES[8] = {
            {-0.5f, 0.5f, -0.5f, 1.0f},  {-0.5f, 0.5f, 0.5f, 1.0f},
            {0.5f, 0.5f, -0.5f, 1.0f},   {0.5f, 0.5f, 0.5f, 1.0f},
            {-0.5f, -0.5f, -0.5f, 1.0f}, {-0.5f, -0.5f, 0.5f, 1.0f},
            {0.5f, -0.5f, -0.5f, 1.0f},  {0.5f, -0.5f, 0.5f, 1.0f},
        };
        static const u32 CUBE_INDICES[36] = {
            0, 1, 2, 2, 1, 3, 1, 5, 3, 3, 5, 7, 3, 7, 2, 2, 7, 6,
            0, 4, 1, 1, 4, 5, 2, 6, 4, 2, 4, 0, 5, 4, 6, 5, 6, 7,
        };

        Mesh* mesh = new Mesh(&manager.m_Device);
        GpuMemory* memory = manager.m_BufferMemory;
        mesh->m_VertexCount.m_Value = 8;
        mesh->m_VertexBufferSize = sizeof(CUBE_VERTICES);
        mesh->m_IndexCount.m_Value = 36;
        mesh->m_IndexBufferSize = sizeof(CUBE_INDICES);

        {
            nn::gfx::BufferInfo info = {};
            info.SetDefault();
            info.SetSize(mesh->m_VertexBufferSize);
            info.SetGpuAccessFlags(nn::gfx::GpuAccess_VertexBuffer);
            size_t blockSize = info.GetSize();
            size_t alignment = nn::gfx::Buffer::GetBufferAlignment(&manager.m_Device, info);
            ptrdiff_t offset = memory->allocate(alignment, blockSize);
            mesh->m_VertexBuffer.Initialize(&manager.m_Device, info, &memory->m_Pool, offset, info.GetSize());
        }
        void* vtxDst = mesh->m_VertexBuffer.Map();
        std::memcpy(vtxDst, CUBE_VERTICES, mesh->m_VertexCount.m_Value * sizeof(nn::util::Float4));
        mesh->m_VertexBuffer.Unmap();

        {
            nn::gfx::BufferInfo info = {};
            info.SetDefault();
            info.SetSize(mesh->m_IndexBufferSize);
            info.SetGpuAccessFlags(nn::gfx::GpuAccess_IndexBuffer);
            size_t blockSize = info.GetSize();
            size_t alignment = nn::gfx::Buffer::GetBufferAlignment(&manager.m_Device, info);
            ptrdiff_t offset = memory->allocate(alignment, blockSize);
            mesh->m_IndexBuffer.Initialize(&manager.m_Device, info, &memory->m_Pool, offset, info.GetSize());
        }
        void* idxDst = mesh->m_IndexBuffer.Map();
        std::memcpy(idxDst, CUBE_INDICES, mesh->m_IndexBufferSize);
        mesh->m_IndexBuffer.Unmap();

        mesh->m_Layout.addAttribute(0, nn::gfx::AttributeFormat_32_32_32_32_Float);
        mesh->m_Layout.initialize(sizeof(nn::util::Float4));
        m_Mesh = std::unique_ptr<Mesh>(mesh);
    }

    for (s32 i = 0; i < TEXTURE_SIZE_COUNT; i++) {
        SizeLevel& level = m_Levels[i];
        s32 size = TEXTURE_SIZES[i];
        FrameBuffer::Info fbInfo;
        fbInfo.m_HasColor = true;
        fbInfo.m_HasDepth = true;
        fbInfo.m_ColorCount = 1;
        fbInfo.m_ViewKind = 1;
        fbInfo.m_Width = size;
        fbInfo.m_Height = size;
        std::memset(fbInfo.m_ColorFormats, 0, sizeof(fbInfo.m_ColorFormats));
        fbInfo.m_ColorFormats[0] = static_cast<nn::gfx::ImageFormat>(0x1505);
        std::memset(fbInfo.m_MipCounts, 0, sizeof(fbInfo.m_MipCounts));
        fbInfo.m_MipCounts[0] = 1;
        fbInfo.m_DepthFormat = static_cast<nn::gfx::ImageFormat>(0x1407);

        level.m_BlurBuffer = std::make_unique<FrameBuffer>(m_Manager);
        level.m_BlurBuffer->initialize(fbInfo, nullptr);
        std::fill(level.m_BlurBuffer->m_ClearColor, level.m_BlurBuffer->m_ClearColor + 4, 1.0f);

        s32 halfSize = static_cast<s32>(size * 0.5f);
        level.m_Maps[0].initialize(halfSize, halfSize, static_cast<nn::gfx::ImageFormat>(0x1505), nullptr, nullptr);
        level.m_Maps[1].initialize(halfSize, halfSize, static_cast<nn::gfx::ImageFormat>(0x1505), nullptr, nullptr);
        m_Finalizer += level.m_BlurBuffer.get();
        level.m_Gaussian.reset(new GaussianFilter(manager));
    }

    util::InitializeBlendState(&m_Blend, 0, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeBlendState(&m_MaskBlend, 10, 1, nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Alpha, false,
                               &m_Finalizer);
    _initializeDepthStencilState();

    util::InitializeRasterizerState(&m_Rasterizer, nullptr, &m_Finalizer);
    // 0x71009e94ac
    util::InitializeRasterizerState(
        &m_ScissorRasterizer,
        [](nn::gfx::RasterizerStateInfo& info) {
            info.SetDefault();
            info.SetCullMode(nn::gfx::CullMode_Back);
            info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
            info.SetFillMode(nn::gfx::FillMode_Solid);
            info.SetDepthClipEnabled(true);
            info.SetScissorEnabled(true);
        },
        &m_Finalizer);

    // 0x71009e95b4, 0x71009e9684 and 0x71009e9764
    m_ShadowSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);
    m_BorderLinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        },
        &m_Finalizer);
    m_BorderPointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        },
        &m_Finalizer);

    // Each caster slot's constant buffers start zeroed and are handed to the finalizer.
    GpuMemory* memory = m_Manager->m_BufferMemory;
    for (s32 i = 0; i < MAX_CASTERS; i++) {
        m_SlotConstants[i] = std::make_unique<Volume>(*m_Manager);
        m_ReceiveConstants[i].initialize(memory, sizeof(ReceiveConstants));
        m_ReceiveConstants[i].zero();
        m_Finalizer += &m_ReceiveConstants[i];
        m_CasterConstants[i].initialize(memory, sizeof(CasterConstants));
        m_CasterConstants[i].zero();
        m_Finalizer += &m_CasterConstants[i];
        m_BlurScaleConstants[i].initialize(memory, sizeof(f32));
        m_BlurScaleConstants[i].zero();
        m_Finalizer += &m_BlurScaleConstants[i];
    }

    m_ShadowTexture = m_Manager->findColorBuffer("full_r8g8b8a8");

    m_Shaders[0] = std::make_shared<Shader>("receive_shadow", "receive_pera_shadow");
    m_Shaders[0]->addOption("use_darkness_fade", false);
    m_Shaders[0]->addOption("ignore_minimum_variance", false);
    m_Shaders[0]->selectProgram();

    m_Shaders[1] = std::make_shared<Shader>("receive_shadow", "receive_pera_shadow");
    m_Shaders[1]->addOption("use_darkness_fade", true);
    m_Shaders[1]->addOption("ignore_minimum_variance", false);
    m_Shaders[1]->selectProgram();

    m_Shaders[2] = std::make_shared<Shader>("receive_shadow", "receive_pera_shadow");
    m_Shaders[2]->addOption("use_darkness_fade", false);
    m_Shaders[2]->addOption("ignore_minimum_variance", true);
    m_Shaders[2]->selectProgram();

    m_Shaders[3] = std::make_shared<Shader>("receive_shadow", "receive_pera_shadow");
    m_Shaders[3]->addOption("use_darkness_fade", true);
    m_Shaders[3]->addOption("ignore_minimum_variance", true);
    m_Shaders[3]->selectProgram();
    m_Shaders[4] = std::make_shared<Shader>("filter", "copy");
    m_Shaders[4]->selectProgram();
    m_Shaders[5] = std::make_shared<Shader>("shadow", "pera_shadow_mask");
    m_Shaders[5]->selectProgram();

    // The channels start from Channel's defaults; the second one differs in these.
    m_Channels[1].m_EnableBlurFade = false;
    m_Channels[1].m_EnableDarknessFade = false;
    m_Channels[1].m_UseOffsetLightDir = false;
    m_Channels[1].m_DarknessMappingMin = 0.2f;
    m_Channels[1].m_IgnoreMinimumVariance = false;
}

// The buffers with the mesh's device, then the layout's vertex state and its memory.
// FAKE: always_inline: main inlines it into the out-of-line reset (0x71009e4240); ours keeps a call.
__attribute__((always_inline)) inline PeraObjShadow::Mesh::~Mesh() {
    nn::gfx::VertexState* state = &m_Layout.m_State;
    nn::gfx::Device* device = m_Device;
    m_IndexBuffer.Finalize(device);
    m_VertexBuffer.Finalize(device);
    nn::gfx::Device* stateDevice = &g_Manager->m_Device;
    void* memory = state->GetMemory();
    state->Finalize(stateDevice);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(memory);
    }
}

// The volumes' destructors finalize their buffers (Volume::~Volume, inlined here); the depth-stencil
// pairs are destroyed as two element arrays.
// 0x71009e3b30
PeraObjShadow::~PeraObjShadow() {
    m_Casters.clear();
    m_Levels[0].m_Maps[0].finalize();
    m_Levels[0].m_Maps[1].finalize();
    m_Levels[1].m_Maps[0].finalize();
    m_Levels[1].m_Maps[1].finalize();
    m_Levels[2].m_Maps[0].finalize();
    m_Levels[2].m_Maps[1].finalize();
    m_Levels[3].m_Maps[0].finalize();
    m_Levels[3].m_Maps[1].finalize();
    m_Finalizer.finalize();
    m_Mesh.reset();
}

namespace {

// The shadow maps come in four sizes (PeraObjShadow::TEXTURE_SIZES: 128, 64, 256 and 512 texels
// square); calc picks one per caster by its index.
const s32 SMALL_TEXTURE_INDEX = 1;
const s32 MIDDLE_TEXTURE_INDEX = 2;
const s32 LARGE_TEXTURE_INDEX = 3;

// Casters of the field kind (PeraShadowComponent kind 2) are sized by the area of their shadow
// volume: a small one gets the 128 map, a large one the 512 map.
const f32 SMALL_VOLUME_AREA = 75.0f;
const f32 LARGE_VOLUME_AREA = 4900.0f;

// The corners of clip space the shadow volume is the world image of (depth 0 to 1): the near face
// from the top left and round, then the far one (the order g3d's volume planes are built in).
const f32 VOLUME_CORNERS[8][3] = {
    {-1.0f, 1.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f},
    {-1.0f, 1.0f, 1.0f}, {-1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, 1.0f}, {1.0f, 1.0f, 1.0f},
};

// The mesh the shadow volume is drawn with (m_Mesh) is the cube from -0.5 to 0.5; this places it
// on the light's view volume: twice as wide and high (the map's cross-section), and its depth
// (0.5 to -0.5) onto light depth 0 to 100, so the volume runs from the shadow camera's eye down the
// light for 100 times the far distance.
const float32x4x4_t VOLUME_MESH_TO_CLIP = {{
    {2.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 2.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, -100.0f, 0.0f},
    {0.0f, 0.0f, 50.0f, 1.0f},
}};

// The weights of the blur of the shadow maps: a Gaussian of variance `bias` over `count` taps (the
// middle one counts once, the others twice), normalized. The filter hands `intensity` and `bias` on
// to its shader as they are.
void SetBlur(GaussianFilter* filter, s32 count, f32 intensity, f32 bias) {
    for (s32 i = 0; i < GaussianFilter::WEIGHT_COUNT; i++) {
        filter->m_Weights[i] = 0.0f;
    }
    filter->m_Param3d0 = intensity;
    filter->m_Param3d4 = bias;
    filter->m_Spread = count;
    if (count > 0) {
        f32 sum = 0.0f;
        for (s32 i = 0; i < count; i++) {
            f32 weight = std::exp(static_cast<f32>(static_cast<f32>(i * i) * -0.5 / filter->m_Param3d4));
            filter->m_Weights[i] = weight;
            sum += i == 0 ? weight : weight + weight;
        }
        f32 scale = 1.0f / sum;
        for (s32 i = 0; i < count; i++) {
            filter->m_Weights[i] *= scale;
        }
    }
}

// nn::util::neon::MatrixInverse4x3 in the order main computes it here: the determinant and its reciprocal first,
// then each cofactor row with its swizzles (as in pera_calculator_have_back_model.cpp). rankLast: the annotation
// below on the last factor too; main has the other operand order in the second inverse.
template <bool rankLast>
inline float32x4x4_t MatrixInverse4x3Local(float32x4x4_t m) {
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
    // FAKE: __builtin_annotation: rank r0 and r2_yzxw late so Reassociate keeps (r1_zxyw * r0) *
    // r2_yzxw, without an asm that would hold back the transpose's zips.
    uint64x2_t r0Bits = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t r0Ranked = {__builtin_annotation(vgetq_lane_u64(r0Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r0Bits, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(r0Ranked);
    uint64x2_t r2Bits = vreinterpretq_u64_f32(r2_yzxw);
    // FAKE: the annotation hides `vgetq_lane_u64(r2Bits, 1)` from the optimiser.
    uint64x2_t r2Ranked = {__builtin_annotation(vgetq_lane_u64(r2Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r2Bits, 1), "fake")};
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), rankLast ? vreinterpretq_f32_u64(r2Ranked) : r2_yzxw);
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
    nn::util::neon::MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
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

// nn::util::neon::MatrixInverse4x4 with the four rows scaled before the test of the determinant.
// FAKE: row0Last: calc scales the first row last in its first inverse and first in its second.
template <bool row0Last>
inline float32x4x4_t MatrixInverse4x4Local(float* pOutDeterminant, const float32x4x4_t& matrix) {
    using namespace nn::util::neon;
    float32x4_t r0 = matrix.val[0];
    float32x4_t r1 = matrix.val[1];
    float32x4_t r2 = matrix.val[2];
    float32x4_t r3 = matrix.val[3];

    float32x4x2_t xz0 = vzipq_f32(r0, r2);
    float32x4x2_t yw0 = vzipq_f32(r1, r3);
    float32x4_t c0 = vzip1q_f32(xz0.val[0], yw0.val[0]);
    float32x4_t c1 = vzip2q_f32(xz0.val[0], yw0.val[0]);
    float32x4_t c2 = vzip1q_f32(xz0.val[1], yw0.val[1]);
    float32x4_t c3 = vzip2q_f32(xz0.val[1], yw0.val[1]);

    // The swizzles are table lookups (tbl), as in the game.
    const uint8x8_t SwizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t SwizzleXX = {0, 1, 2, 3, 0, 1, 2, 3};
    const uint8x8_t SwizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    const uint8x8_t SwizzleWZ = {12, 13, 14, 15, 8, 9, 10, 11};
    auto shuf1000 = [&](float32x4_t v) { return VectorSwizzle(v, SwizzleYX, SwizzleXX); };
    auto shuf2211 = [&](float32x4_t v) { return VectorSwizzle(v, SwizzleZZ, detail::SwizzleYY); };
    auto shuf3332 = [&](float32x4_t v) { return VectorSwizzle(v, detail::SwizzleWW, SwizzleWZ); };

    // Columns 0 to 3 in order (c3's 2211 before its 1000): the tbl lookups are calls to Reassociate,
    // which ranks them by position, so this order gives every product the game's operand order and
    // leaves rcp*cof0, rcp*cof1 but cof2*rcp, cof3*rcp. cof0 and cof1 follow the p23 products, before
    // the p01 ones (the game's schedule; UnprojectCorners, Viewproj::calcWorldPos).
    float32x4_t c0_1000 = shuf1000(c0);
    float32x4_t c0_2211 = shuf2211(c0);
    float32x4_t c0_3332 = shuf3332(c0);
    float32x4_t c1_1000 = shuf1000(c1);
    float32x4_t c1_2211 = shuf2211(c1);
    float32x4_t c1_3332 = shuf3332(c1);
    float32x4_t c2_1000 = shuf1000(c2);
    float32x4_t c2_2211 = shuf2211(c2);
    float32x4_t c2_3332 = shuf3332(c2);
    float32x4_t c3_2211 = shuf2211(c3);
    float32x4_t c3_1000 = shuf1000(c3);
    float32x4_t c3_3332 = shuf3332(c3);

    float32x4_t p23_1 = vsubq_f32(vmulq_f32(c2_2211, c3_3332), vmulq_f32(c3_2211, c2_3332));
    float32x4_t p23_2 = vsubq_f32(vmulq_f32(c2_1000, c3_3332), vmulq_f32(c3_1000, c2_3332));
    float32x4_t p23_3 = vsubq_f32(vmulq_f32(c2_1000, c3_2211), vmulq_f32(c3_1000, c2_2211));

    const float32x4_t sign0 = {1.0f, -1.0f, 1.0f, -1.0f};
    const float32x4_t sign1 = {-1.0f, 1.0f, -1.0f, 1.0f};
    float32x4_t cof0 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c1_1000, p23_1), c1_2211, p23_2), c1_3332, p23_3), sign0);
    float32x4_t cof1 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c0_1000, p23_1), c0_2211, p23_2), c0_3332, p23_3), sign1);

    float32x4_t p01_1 = vsubq_f32(vmulq_f32(c0_2211, c1_3332), vmulq_f32(c1_2211, c0_3332));
    float32x4_t p01_2 = vsubq_f32(vmulq_f32(c0_1000, c1_3332), vmulq_f32(c1_1000, c0_3332));
    float32x4_t p01_3 = vsubq_f32(vmulq_f32(c0_1000, c1_2211), vmulq_f32(c1_1000, c0_2211));


    float32x4_t cof2 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c3_1000, p01_1), c3_2211, p01_2), c3_3332, p01_3), sign0);
    float32x4_t cof3 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c2_1000, p01_1), c2_2211, p01_2), c2_3332, p01_3), sign1);

    float32x4_t prod = vmulq_f32(c0, cof0);
    // High half first: the game adds the upper pair to the lower.
    float32x2_t sum = vadd_f32(vget_high_f32(prod), vget_low_f32(prod));
    float32x2_t detPair = vpadd_f32(sum, sum);
    float det = vget_lane_f32(detPair, 0);
    float32x4_t det4 = vcombine_f32(detPair, detPair);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t row0;
    if constexpr (!row0Last) {
        row0 = vmulq_f32(rcp, cof0);
    }
    float32x4_t row1 = vmulq_f32(rcp, cof1);
    float32x4_t row2 = vmulq_f32(rcp, cof2);
    float32x4_t row3 = vmulq_f32(rcp, cof3);
    if constexpr (row0Last) {
        row0 = vmulq_f32(rcp, cof0);
    }

    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    float32x4x4_t inv;
    inv.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inv.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inv.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inv.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    *pOutDeterminant = det;
    return inv;
}

// The light frame the casters' boxes are fitted in: x = normalize(cross(Y, -lightDir)),
// y = cross(-lightDir, x) and z = lightDir, with no translation, so a world point p goes to
// (p.x, p.y, p.lightDir). A pure rotation.
nn::util::MatrixRowMajor4x4fType MakeLightRotation(const nn::util::Vector3fType& lightDir) {
    float32x4x4_t lookAt;
    nn::util::neon::MatrixLookAtRightHanded(&lookAt, vdupq_n_f32(0.0f), lightDir._v,
                                            nn::util::Vector3f::ConstantUnitY._v);
    // Turns the look-at frame (z toward the light) into the light frame of calcShadowMtxs: z flipped,
    // so that light depth grows along the light's travel.
    float32x4x4_t lookAtToLight;
    lookAtToLight.val[0] = {1.0f, 0.0f, 0.0f, 0.0f};
    lookAtToLight.val[1] = {0.0f, 1.0f, 0.0f, 0.0f};
    lookAtToLight.val[2] = {0.0f, 0.0f, -1.0f, 0.0f};
    lookAtToLight.val[3] = {-0.0f, -0.0f, -0.0f, 1.0f};
    nn::util::MatrixRowMajor4x4fType rotation;
    // The look-at is a 4x3 matrix: its rows have w 0, the last one (the translation) w 1.
    for (s32 i = 0; i < 4; i++) {
        float32x4_t row = nn::util::neon::VectorTransformNormal(lookAt.val[i], lookAtToLight);
        rotation._m.val[i] = i == 3 ? vaddq_f32(row, lookAtToLight.val[3])
                                    : vfmaq_f32(row, lookAtToLight.val[3], vdupq_n_f32(0.0f));
    }
    return rotation;
}

// The camera's position and direction, by value: calc copies them into its own local after the
// call, as main does.
struct EyeAndDir {
    nn::util::Vector3fType m_Eye;
    nn::util::Vector3fType m_Dir;
};

// The camera's position and the direction it looks in, together.
inline EyeAndDir GetEyeAndDir(const cam::View* view) {
    EyeAndDir result;
    view->getEyeAndDir(static_cast<math::Vec3*>(&result.m_Eye), static_cast<math::Vec3*>(&result.m_Dir));
    return result;
}

}  // namespace

const s32 PeraObjShadow::TEXTURE_SIZES[PeraObjShadow::TEXTURE_SIZE_COUNT] = {128, 64, 256, 512};

// 0x71009e4468
// An object found by name whose type is not told (never defined).
struct FoundObj;

// Every frame the paper characters' shadows are rebuilt from nothing. A caster is made for each
// model of the caster scene that has a PeraShadowComponent that casts (at most 64); its light
// direction, its light-space camera and its constants are worked out here, and _drawCore draws the
// maps afterwards.
void PeraObjShadow::calc() {
    m_CasterCounts[0] = 0;
    m_CasterCounts[1] = 0;
    m_MaxCasterCount = MAX_CASTERS;
    m_ElementManager->m_ViewMode = 0;
    m_Casters.clear();
    SceneObj* scene = m_CasterScene;
    scene->waitUpdateTask();

    // The casters, in the order the scene lists their models.
    for (ModelObj* const& entry : scene->m_Models) {
        if (entry->isHidden()) {
            continue;
        }
        s32 slot = static_cast<s32>(m_Casters.size());
        if (slot >= m_MaxCasterCount) {
            break;
        }
        PeraShadowComponent* component = FindComponent<PeraShadowComponent>(entry);
        if (component == nullptr || !component->m_CastShadow) {
            continue;
        }
        // A model of the mass-instanced kind (ExtObj, like the Moamoa crowd) gathers its bounds
        // through the caster's bounds instead of its shapes.
        bool isMassInstanced = std::string(entry->m_Name).find("ExtObj") != std::string::npos;
        // The NPC kind (and any kind but 0 and 2) casts only in limit break mode.
        s32 kind = component->kind();
        s32 channel = component->m_Channel;
        bool flag75 = component->m_Flag75;
        bool usesDarknessFade = component->m_UsesDarknessFade;
        if (kind != 0 && kind != 2 && !m_LimitBreakMode) {
            continue;
        }

        const char* name = entry->m_Name;
        m_Casters[name] = Caster();
        m_Casters[name].m_Model = entry;
        m_Casters[name].m_Arg.reset();
        m_Casters[name].m_Arg.m_Type = models::CalcViewArg::TYPE_PERA_SHADOW;
        m_Casters[name].m_Index = slot;
        m_Casters[name].m_Slot = slot;
        m_Casters[name].m_Enable = true;
        m_Casters[name].m_IsMainKind = kind == 0 || kind == 2;
        m_Casters[name].m_Kind = kind;
        m_Casters[name].m_Channel = channel;
        m_Casters[name].m_Flag228 = flag75;
        m_Casters[name].m_UsesDarknessFade = usesDarknessFade;
        m_Casters[name].m_IsMassInstanced = isMassInstanced;
        if (isMassInstanced) {
            // The model adds the boxes of its instances to the caster's bounds.
            entry->calcView(&m_Casters[name]);
        }
    }

    // The blur of each size of map, from the shared "pera_shadow" settings.
    SetBlur(m_Levels[0].m_Gaussian.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias);
    m_Levels[0].m_Gaussian->updateParams(128.0f, 128.0f);
    SetBlur(m_Levels[1].m_Gaussian.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias);
    m_Levels[1].m_Gaussian->updateParams(64.0f, 64.0f);
    SetBlur(m_Levels[2].m_Gaussian.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias);
    m_Levels[2].m_Gaussian->updateParams(256.0f, 256.0f);
    SetBlur(m_Levels[3].m_Gaussian.get(), m_BlurSamplingCount, m_BlurIntensity, m_BlurBias);
    m_Levels[3].m_Gaussian->updateParams(512.0f, 512.0f);

    Renderer* renderer = m_Manager->m_Renderer;

    // The light the channels follow unless they have their own direction: the event's shadow
    // light, else the baked sun, else the global sun when it replaces the baked one.
    const DirectionalLight& sceneLight = renderer->m_EventShadowLightEnable ? renderer->m_EventShadowLight.m_Handle
                                         : renderer->m_ManualSunEnable      ? renderer->m_GlobalLight.m_Handle
                                                                            : renderer->m_BakeSunLight.m_Handle;

    // The iterator is declared before the loop: main's loop keeps a preheader block of its own.
    std::map<std::string, Caster>::iterator it = m_Casters.begin();
    for (; it != m_Casters.end(); it++) {
        Caster& caster = it->second;

        // The direction the shadow is cast along: the channel's own azimuth and altitude, or the
        // scene's light, normalized.
        float32x4_t direction = m_Channels[caster.m_Channel].m_UsesDir
                                    ? CalcLightDirection(m_Channels[caster.m_Channel].m_Azimuth,
                                                         m_Channels[caster.m_Channel].m_Altitude)._v
                                    : sceneLight.m_Light->m_Direction._v;
        f32 lengthSquared;
        nn::util::Vector3fType lightDir;
        lightDir._v = nn::util::neon::VectorNormalize(&lengthSquared, direction);
        nn::util::Vector3fType castDir = lightDir;

        if (!caster.m_IsMassInstanced) {
            // A model outside the camera's view (or without a bounding sphere) casts nothing this
            // frame: its sphere is tested against the camera's view, copied into view 11.
            Renderer* viewRenderer = m_Manager->m_Renderer;
            viewRenderer->m_Views[11] = m_Camera->m_RenderView;
            const models::DefaultObj* model = static_cast<const models::DefaultObj*>(caster.m_Model);
            caster.m_Enable = model->m_HasWorldSphere && model->m_Renderer->m_Views[11].TestIntersection(model->m_WorldSphere);
            if (!caster.m_Enable) {
                continue;
            }
        }
        if (m_Channels[caster.m_Channel].m_UseOffsetLightDir) {
            // The light may turn only so far (m_ThresholdAngleDeg) from the camera's line of sight.
            PeraShadowComponent* component = FindComponent<PeraShadowComponent>(caster.m_Model);
            f32 maxAngle = m_Channels[caster.m_Channel].m_ThresholdAngleDeg;
            EyeAndDir eyeAndDir;
            const nn::util::Vector3fType& reference = eyeAndDir.m_Dir;
            eyeAndDir = GetEyeAndDir(m_Camera->m_View);
            lightDir = component->clampLightDirection(maxAngle, castDir, reference);
        }

        // The shadow camera, looking along the light with Y up: calcShadowMtxs* fit it to the
        // caster's box in the light frame and fill the view and the orthographic projection.
        nn::util::MatrixRowMajor4x4fType lightRotation = MakeLightRotation(lightDir);
        nn::util::MatrixRowMajor4x3fType view = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
        nn::util::MatrixRowMajor4x4fType proj = nn::util::MatrixRowMajor4x4f::ConstantIdentity;
        PeraShadowComponent* component = FindComponent<PeraShadowComponent>(caster.m_Model);
        if (caster.m_IsMassInstanced) {
            caster.m_HasSkinnedShape = component->calcShadowMtxsFromBounds(
                m_NearOffset, m_FarDepth, &view, &proj, caster.m_Arg.m_Bounds.max, caster.m_Arg.m_Bounds.min,
                lightRotation, lightDir);
        } else {
            bool hasShapes = false;
            component->m_ClipsToRay = m_Channels[caster.m_Channel].m_EnableCutY;
            if (component->kind() == 1) {
                // The NPC kind fits its volume as a circle unless the parameters turn that off.
                component->m_FitsCircle = !m_DisableScaleOffsetVolumeForNpc;
            }
            caster.m_HasSkinnedShape = component->calcShadowMtxs(
                &hasShapes, &view, &proj, lightRotation, lightDir, m_NearOffset, m_FarDepth,
                m_Channels[caster.m_Channel].m_ThresholdCutY);
            if (!hasShapes) {
                caster.m_Enable = false;
                continue;
            }
        }
        nn::util::Vector3fType center = component->m_ShadowCenter;
        m_CasterCounts[0]++;
        if (caster.m_Flag228) {
            m_CasterCounts[1]++;
        }
        // The light's view-projection and its inverse.
        float32x4x4_t viewProj = nn::util::neon::MatrixMultiply4x3(view._m, proj._m);
        f32 determinant;
        float32x4x4_t inverse = MatrixInverse4x4Local<true>(&determinant, viewProj);
        // The eight corners of the light's volume in the world, their box and the six sides: the
        // caster's view volume (what the camera tests the caster against).
        nn::util::Vector3fType corners[8];
        for (s32 i = 0; i < 8; i++) {
            float32x4_t corner = {VOLUME_CORNERS[i][0], VOLUME_CORNERS[i][1], VOLUME_CORNERS[i][2], 1.0f};
            float32x4_t p = nn::util::neon::Vector4Transform(corner, inverse);
            f32 invW = 1.0f / vgetq_lane_f32(p, 3);
            corners[i]._v = nn::util::neon::VectorSet(vgetq_lane_f32(p, 0) * invW, vgetq_lane_f32(p, 1) * invW,
                                                        vgetq_lane_f32(p, 2) * invW, 0.0f);
        }
        nn::g3d::Aabb box;
        box.min._v = vdupq_n_f32(FLT_MAX);
        box.max._v = vdupq_n_f32(-FLT_MAX);
        box.min._v = vsetq_lane_f32(0.0f, box.min._v, 3);
        box.max._v = vsetq_lane_f32(0.0f, box.max._v, 3);
        for (s32 i = 0; i < 8; i++) {
            box.max._v = vmaxq_f32(corners[i]._v, box.max._v);
            box.min._v = vminq_f32(corners[i]._v, box.min._v);
        }
        caster.m_View.SetPlaneCount(6);
        caster.m_View.SetBox(box);
        caster.m_View.SetPlanes(corners);

        // The slot's volume constants: the cube mesh placed on the light's view volume, and the
        // inverse. The world matrix takes the mesh through the projection's inverse and the
        // view's inverse.
        {
            f32 projectionDeterminant;
            float32x4x4_t viewInverse = MatrixInverse4x3Local<true>(view._m);
            float32x4x4_t projectionInverse = MatrixInverse4x4Local<false>(&projectionDeterminant, proj._m);
            nn::util::MatrixRowMajor4x3f world;
            world._m = nn::util::neon::MatrixMultiply4x3(
                nn::util::neon::MatrixMultiply4x4(VOLUME_MESH_TO_CLIP, projectionInverse), viewInverse);
            nn::util::MatrixRowMajor4x3f worldInverse;
            worldInverse._m = MatrixInverse4x3Local<false>(world._m);
            m_SlotConstants[caster.m_Slot]->update(world, worldInverse);
        }

        // FAKE: FAKE_VALUE on a pointer of an unknown type, as in Renderer::applyRenderParams: the members are
        // then reached through a cast, which CodeGenPrepare does not split into a base past 0xfff.
        FoundObj* found =
            reinterpret_cast<FoundObj*>(m_Manager->m_Renderer->find<ShadowReceiver>("ShadowReceiver"));
        FAKE_VALUE(found);
        ShadowReceiver* receiver = reinterpret_cast<ShadowReceiver*>(found);

        // The channel's darkness is the sun shadow's unless it has its own; the percentage the
        // sun shadow turns into occlusion is the receiver's scaled by the channel's.
        if (!m_Channels[caster.m_Channel].m_UsesDarkness) {
            m_Channels[caster.m_Channel].m_Darkness = receiver->m_SunShadowDarkness;
        }
        f32 receiverRate = static_cast<f32>(receiver->m_SunShadowToOcclusion);
        m_SunShadowToOcclusion = static_cast<s32>(m_Channels[caster.m_Channel].m_SunShadowToOcclusion * receiverRate);

        // The start of the darkness fade is kept under its end and above zero. The shader blends
        // the shadow's darkness (1 - darkness / 100 of the light is kept) and its blur between the
        // two rates of each fade; the rates are world distances from the blocker to the receiver.
        // The receive draw's constants: the view-projection and its inverse, the darkness (the
        // light kept) with its fade, the blur fade with the occlusion fraction, the light direction
        // and the channel's mapping values.
        nn::util::MatrixRowMajor4x4fType viewProjMatrix;
        viewProjMatrix._m = viewProj;
        nn::util::MatrixRowMajor4x4fType inverseMatrix;
        inverseMatrix._m = inverse;
        {
            UniformBuffer& buffer = m_ReceiveConstants[caster.m_Index];
            buffer.m_Current ^= 1;
            ReceiveConstants* constants = static_cast<ReceiveConstants*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
            nn::util::MatrixStore(&constants->m_ViewProj, viewProjMatrix);
            nn::util::MatrixStore(&constants->m_InverseViewProj, inverseMatrix);
            m_Channels[caster.m_Channel].m_DarknessMinRate =
                std::max(std::min(m_Channels[caster.m_Channel].m_DarknessMinRate,
                                  m_Channels[caster.m_Channel].m_DarknessMaxRate - 0.001f),
                         0.0f);
            f32 lightKept = 1.0f - static_cast<f32>(m_Channels[caster.m_Channel].m_Darkness) * 0.01f;
            f32 darknessMinRate = m_Channels[caster.m_Channel].m_DarknessMinRate;
            f32 darknessMaxRate = m_Channels[caster.m_Channel].m_DarknessMaxRate;
            f32 darknessFade = static_cast<f32>(m_Channels[caster.m_Channel].m_EnableDarknessFade);
            constants->m_LightKept = lightKept;
            constants->m_DarknessMinRate = darknessMinRate;
            constants->m_DarknessMaxRate = darknessMaxRate;
            constants->m_DarknessFade = darknessFade;
            f32 blurMinRate = m_Channels[caster.m_Channel].m_BlurMinRate;
            f32 blurMaxRate = m_Channels[caster.m_Channel].m_BlurMaxRate;
            f32 blurFade = static_cast<f32>(m_Channels[caster.m_Channel].m_EnableBlurFade);
            f32 toOcclusion =
                std::min(std::max(static_cast<f32>(m_SunShadowToOcclusion) * 0.01f, 0.0f), 1.0f);
            constants->m_BlurMinRate = blurMinRate;
            constants->m_BlurMaxRate = blurMaxRate;
            constants->m_BlurFade = blurFade;
            constants->m_ToOcclusion = toOcclusion;
            f32 dirX = vgetq_lane_f32(lightDir._v, 0);
            f32 dirY = vgetq_lane_f32(lightDir._v, 1);
            f32 dirZ = vgetq_lane_f32(lightDir._v, 2);
            constants->m_LightDir[0] = dirX;
            constants->m_LightDir[1] = dirY;
            constants->m_LightDir[2] = dirZ;
            constants->m_LightDir[3] = 0.0f;
            f32 map0 = m_Channels[caster.m_Channel].m_ShaderValue0;
            f32 map1 = m_Channels[caster.m_Channel].m_ShadowMappingNear;
            f32 map2 = m_Channels[caster.m_Channel].m_ShaderValue8;
            f32 map3 = m_Channels[caster.m_Channel].m_DarknessMappingMin;
            constants->m_Mapping[0] = map0;
            constants->m_Mapping[1] = map1;
            constants->m_Mapping[2] = map2;
            constants->m_Mapping[3] = map3;
            buffer.unmap();
        }
        // The casters' draw into the map: the view-projection, the channel's first three mapping
        // values, the light direction and the shadow camera's eye.
        {
            UniformBuffer& buffer = m_CasterConstants[caster.m_Index];
            buffer.m_Current ^= 1;
            CasterConstants* constants = static_cast<CasterConstants*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
            nn::util::MatrixStore(&constants->m_ViewProj, viewProjMatrix);
            f32 dirX = vgetq_lane_f32(lightDir._v, 0);
            f32 dirY = vgetq_lane_f32(lightDir._v, 1);
            f32 dirZ = vgetq_lane_f32(lightDir._v, 2);
            constants->m_LightDir[0] = dirX;
            constants->m_LightDir[1] = dirY;
            constants->m_LightDir[2] = dirZ;
            constants->m_LightDir[3] = 0.0f;
            f32 map0 = m_Channels[caster.m_Channel].m_ShaderValue0;
            f32 map1 = m_Channels[caster.m_Channel].m_ShadowMappingNear;
            f32 map2 = m_Channels[caster.m_Channel].m_ShaderValue8;
            constants->m_Mapping[0] = map0;
            constants->m_Mapping[1] = map1;
            constants->m_Mapping[2] = map2;
            constants->m_Mapping[3] = 0.0f;
            nn::util::VectorStore(&constants->m_Center, center);
            buffer.unmap();
        }

        // The map size: a field caster by its volume's area, the others the 256 map when a skinned
        // shape casts, else by the two NPC switches.
        s32 sizeIndex;
        if (caster.m_Kind == 2) {
            PeraShadowComponent* comp = FindComponent<PeraShadowComponent>(caster.m_Model);
            f32 area = comp->m_ShadowWidth * comp->m_ShadowHeight;
            sizeIndex = area > LARGE_VOLUME_AREA ? LARGE_TEXTURE_INDEX : 0;
            if (!(area > LARGE_VOLUME_AREA) && !(area < SMALL_VOLUME_AREA)) {
                sizeIndex = caster.m_HasSkinnedShape ? LARGE_TEXTURE_INDEX : MIDDLE_TEXTURE_INDEX;
            }
        } else {
            sizeIndex = (caster.m_IsMainKind || m_UsesHighQualityForNpc) ? static_cast<s32>(m_UsesSmallTexture)
                                                                         : SMALL_TEXTURE_INDEX;
            if (caster.m_HasSkinnedShape) {
                sizeIndex = MIDDLE_TEXTURE_INDEX;
            }
        }
        // The blur is scaled by the map's size over 128 and by sqrt(12 / (width * height)) of the
        // volume, so that it spans the same distance in the world whatever the size.
        s32 texSize = TEXTURE_SIZES[sizeIndex];
        PeraShadowComponent* blurComp = FindComponent<PeraShadowComponent>(caster.m_Model);
        f32 blurScale = static_cast<f32>(texSize) * (1.0f / 128.0f) *
                        std::sqrt(12.25f / (blurComp->m_ShadowWidth * blurComp->m_ShadowHeight));
        UniformBuffer& scaleBuffer = m_BlurScaleConstants[caster.m_Index];
        *scaleBuffer.map<f32>() = blurScale;
        scaleBuffer.unmap();
    }
}

bool PeraObjShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

// Draws the shadows of the paper characters and binds the result for the lighting.
void PeraObjShadow::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

// Draws the shadows of the paper characters, those before the reflection. Always returns true.
bool PeraObjShadow::drawMain(CommandBuffer& buffer, int taskIndex) {
    _drawCore(buffer, taskIndex, false);
    return true;
}

// Draws the elements with the no-sun-shadow flag into the depth buffer's stencil (inlined into
// _drawCore).
void PeraObjShadow::_createDisableSunShadowMask(CommandBuffer& buffer, bool afterReflection) {
    // 0x71009e97e4
    s32 picked = m_CasterScene->m_ElementManager->pickup(
        element::MakeFilter([afterReflection](const element::Element* elem) {
            if (afterReflection) {
                if (elem->m_CollectType != 0x100) {
                    return false;
                }
            } else if (elem->m_CollectType != 1) {
                return false;
            }
            return (elem->m_Flags & ELEMENT_FLAG_NO_SUN_SHADOW) != 0;
        }),
        0);
    if (picked > 0) {
        // Only the scene's depth-stencil: the elements mark the stencil.
        std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setDepthTarget(buffer);
        m_Manager->setScreenViewport(buffer);
        static_cast<Camera*>(m_Camera)->setConstantBuffer(buffer, true, true, false, false);
        buffer.current().SetDepthStencilState(&m_ReceiverDs);
        buffer.current().SetBlendState(&m_Blend);
        m_Manager->m_Renderer->clearDrawCache();
        m_CasterScene->m_ElementManager->drawPicked(buffer, 5, 1);
    }
}

// Gathers the elements of `manager` that `filter` accepts into `list`, in the manager's order, and returns
// their number (element::Manager::pickup(List*, ...) without the sort; only the copy inlined below exists).
static inline s32 PickToList(const element::Manager& manager, element::List* list, const element::Filter& filter) {
    list->m_Elements.clear();
    list->m_Manager = &manager;
    list->m_DrawStep = manager.m_DrawStep;
    list->m_IsDrawn = false;
    for (s32 i = 0; i < manager.m_ElementCount; i++) {
        const element::Element* element = &manager.m_Elements[i];
        if (filter(element)) {
            list->add(element);
        }
    }
    return static_cast<s32>(list->m_Elements.size());
}

// The last step of a caster: a full-screen triangle (3 vertices from the vertex id) through the stencil
// mask, darkening the scene where the shadow map holds a blocker.
void PeraObjShadow::_drawReceive(CommandBuffer& buffer, DepthBuffer* sceneDepth, s32 casterIndex, s32 sizeIndex,
                                 s32 channel, bool usesDarknessFade, bool afterReflection, bool isLast) {
    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
    nn::gfx::DescriptorSlot mapSlot = m_Levels[sizeIndex].m_BlurBuffer->m_Colors[0]->getSlot();
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot, m_ShadowSampler.m_Slot);
    {
        bool usesPoint = !m_Flag8a13;
        s32 current = buffer.m_Current;
        const nn::gfx::DescriptorSlot& mapSampler =
            usesPoint ? m_BorderPointSampler.m_Slot : m_BorderLinearSampler.m_Slot;
        buffer.m_Buffers[current].SetTextureAndSampler(3, nn::gfx::ShaderStage_Pixel, mapSlot, mapSampler);
    }
    // The last caster's draw also clears the receivers' bit.
    buffer.current().SetDepthStencilState(!isLast ? &m_ReceiveDs[afterReflection] : &m_LastReceiveDs[afterReflection]);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = m_ReceiveConstants[casterIndex].gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                    m_ReceiveConstants[casterIndex].m_Size);
    }
    // The four receive shaders: bit 0 fades the darkness, bit 1 keeps no minimum variance (with a wide blur only).
    s32 fadeVariant = usesDarknessFade ? 1 : 0;
    bool ignoresVariance = m_Channels[channel].m_IgnoreMinimumVariance;
    s32 blurVariant = (!ignoresVariance || m_BlurSamplingCount < 2) ? 0 : 2;
    m_Shaders[blurVariant | fadeVariant]->m_Program->Load(&buffer.current());

    const nn::gfx::DepthStencilView* depthTarget = m_Flag8a11 ? sceneDepth->m_Targets.get() : nullptr;
    const nn::gfx::ColorTargetView* colorTarget = static_cast<ColorBuffer*>(m_ShadowTexture)->m_Targets.get();
    buffer.current().SetBlendState(&m_MaskBlend);
    buffer.current().SetRenderTargets(1, &colorTarget, depthTarget);
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

// 0x71009e6f10
bool PeraObjShadow::_drawCore(CommandBuffer& buffer, s32 taskIndex, bool afterReflection) {
    s32 activeCount = m_CasterCounts[afterReflection];
    if (activeCount > 0) {
        // The cast is made even when nothing is found, as in main (find<ShadowReceiver> would skip it).
        ShadowReceiver* receiver =
            dynamic_cast<ShadowReceiver*>(m_Manager->m_Renderer->find<RenderObj>("ShadowReceiver"));
        if (receiver->m_UsesDisableSunShadowMask) {
            _createDisableSunShadowMask(buffer, afterReflection);
        }
        static_cast<Camera*>(m_Camera)->setConstantBuffer(buffer, true, true, false, false);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nn::gfx::DescriptorSlot normalSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(1);
        buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, normalSlot, m_ShadowSampler.m_Slot);
    }

    DepthBuffer* sceneDepth = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer();
    s32 drawnCount = 0;
    s32 drawTask = std::max(taskIndex, 0);
    for (std::map<std::string, Caster>::iterator it = m_Casters.begin(); it != m_Casters.end(); ++it) {
        Caster& caster = it->second;
        if (afterReflection && !caster.m_Flag228) {
            continue;
        }

        // The map size, chosen as calc does for the blur's scale.
        s32 sizeIndex;
        if (caster.m_Kind == 2) {
            PeraShadowComponent* component = FindComponent<PeraShadowComponent>(caster.m_Model);
            f32 area = component->m_ShadowWidth * component->m_ShadowHeight;
            sizeIndex = area > LARGE_VOLUME_AREA ? LARGE_TEXTURE_INDEX : 0;
            if (!(area > LARGE_VOLUME_AREA || area < SMALL_VOLUME_AREA)) {
                sizeIndex = caster.m_HasSkinnedShape ? LARGE_TEXTURE_INDEX : MIDDLE_TEXTURE_INDEX;
            }
        } else {
            sizeIndex = (caster.m_IsMainKind || m_UsesHighQualityForNpc) ? static_cast<s32>(m_UsesSmallTexture)
                                                                         : SMALL_TEXTURE_INDEX;
            if (caster.m_HasSkinnedShape) {
                sizeIndex = MIDDLE_TEXTURE_INDEX;
            }
        }
        if (!caster.m_Enable) {
            continue;
        }

        s32 casterIndex = caster.m_Index;
        m_Manager->m_Renderer->clearDrawCache();

        element::List picked;
        s32 pickedCount = PickToList(*m_ElementManager, &picked,
                                     element::MakeFilter([it](const element::Element* elem) {
                                         return std::string(elem->m_Name) == it->first;
                                     }));
        if (pickedCount != 0) {
            // 1. The stencil mask: the caster's volume cube (VOLUME_MESH_TO_CLIP, slot 7) drawn
            // with the mask program, no colour target and the scene's depth-stencil, marking the
            // screen pixels the full-screen receive draw below may write.
            {
                const nn::gfx::ColorTargetView* noColor = nullptr;
                const nn::gfx::DepthStencilView* depth = sceneDepth->m_Targets.get();
                buffer.current().SetRenderTargets(0, &noColor, depth);
            }
            m_Manager->setScreenViewport(buffer);
            buffer.current().SetDepthStencilState(&m_VolumeMaskDs[afterReflection]);
            {
                nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
                buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot,
                                                      m_ShadowSampler.m_Slot);
                m_Shaders[5]->m_Program->Load(&buffer.current());
                {
                    Mesh& mesh = *m_Mesh;
                    buffer.current().SetVertexState(&mesh.m_Layout.m_State);
                    nn::gfx::GpuAddress vertices;
                    mesh.m_VertexBuffer.GetGpuAddress(&vertices);
                    buffer.current().SetVertexBuffer(0, vertices, sizeof(nn::util::Float4), mesh.m_VertexBufferSize);
                }
                {
                    // The mesh is read before the slot's constants, as in main (one inlined call given both).
                    Mesh& mesh = *m_Mesh;
                    const UniformBuffer& constants = m_SlotConstants[caster.m_Slot]->m_Buffer;
                    {
                        const nn::gfx::GpuAddress& address = constants.gpuAddress();
                        size_t size = constants.m_Size;
                        buffer.current().SetConstantBuffer(7, nn::gfx::ShaderStage_Vertex, address, size);
                        buffer.current().SetConstantBuffer(7, nn::gfx::ShaderStage_Pixel, address, size);
                    }
                    nn::gfx::GpuAddress indices;
                    mesh.m_IndexBuffer.GetGpuAddress(&indices);
                    buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32,
                                                 indices, mesh.m_IndexCount.m_Value, 0);
                }
            }

            // 2. The caster's shadow map: cleared to 1 (lit), then the caster's elements drawn into
            // it with the light camera's constants at slot 11. (Main extends the index without its sign
            // here and in step 3, with it in _drawReceive.)
            u32 mapLevel = sizeIndex;
            FrameBuffer* map = m_Levels[mapLevel].m_BlurBuffer.get();
            buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(map->m_ColorTargets[0]), 1.0f, 1.0f,
                                        1.0f, 1.0f, nullptr);
            m_Levels[mapLevel].m_BlurBuffer->clearDepthStencil(buffer);
            if (pickedCount > 0) {
                m_CasterConstants[casterIndex].bindVertexPixel(buffer, 11, sizeof(CasterConstants));
                {
                    const FrameBuffer& target = *m_Levels[mapLevel].m_BlurBuffer;
                    f32 width = target.m_Width;
                    f32 height = target.m_Height;
                    m_Manager->setViewport(buffer, width, height);
                }
                m_Levels[mapLevel].m_BlurBuffer->setRenderTargets(buffer);
                picked.draw(buffer, drawTask, 0, 0x25);
            }

            // 3. The blur of the map (copy, two Gaussian phases, copy back).
            // The sampler is chosen again at each pass, as in main.
            if (m_Flag8a10) {
                // The value the map is cleared to around the blur (1, lit), captured by the clears.
                f32 lit = 1.0f;

                util::DrawFullScreen(
                    buffer, m_Levels[mapLevel].m_BlurBuffer->m_Colors[0].get(),
                    m_Levels[mapLevel].m_Maps[0].m_Texture.get(),
                    m_Flag8a14 ? m_BorderLinearSampler : m_BorderPointSampler,
                    [this, lit](CommandBuffer& buf, nn::gfx::ColorTargetView* view) {
                        buf.current().ClearColor(view, lit, lit, lit, lit, nullptr);
                        // Shader::load with the program read before the command buffer.
                        m_Shaders[4]->m_Program->Load(&buf.current());
                        buf.current().SetDepthStencilState(&m_ClearDs);
                    });

                {
                    s32 current = buffer.m_Current;
                    const nn::gfx::GpuAddress& address = m_BlurScaleConstants[casterIndex].gpuAddress();
                    buffer.m_Buffers[current].SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address,
                                                                m_BlurScaleConstants[casterIndex].m_Size);
                }

                util::DrawFullScreen(
                    buffer, m_Levels[mapLevel].m_Maps[0].m_Texture.get(), m_Levels[mapLevel].m_Maps[1].m_Texture.get(),
                    m_Flag8a14 ? m_BorderLinearSampler : m_BorderPointSampler,
                    [this, sizeIndex, lit](CommandBuffer& buf, nn::gfx::ColorTargetView* view) {
                        f32 value = lit;
                        buf.current().ClearColor(view, value, value, value, value, nullptr);
                        m_Levels[sizeIndex].m_Gaussian->loadProgram(buf, 4, 0, false, false, false);
                        GaussianFilter* filter = m_Levels[sizeIndex].m_Gaussian.get();
                        {
                            s32 current = buf.m_Current;
                            const nn::gfx::GpuAddress& address = filter->m_ParamBuffer.gpuAddress();
                            buf.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                                     filter->m_ParamBuffer.m_Size);
                        }
                        {
                            s32 current = buf.m_Current;
                            const nn::gfx::GpuAddress& address = filter->m_ParamBuffer.gpuAddress();
                            buf.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                                                     filter->m_ParamBuffer.m_Size);
                        }
                    });

                util::DrawFullScreen(
                    buffer, m_Levels[mapLevel].m_Maps[1].m_Texture.get(), m_Levels[mapLevel].m_Maps[0].m_Texture.get(),
                    m_Flag8a14 ? m_BorderLinearSampler : m_BorderPointSampler,
                    [this, sizeIndex](CommandBuffer& buf, nn::gfx::ColorTargetView*) {
                        // Main picks the program before it loads the filter for the buffer.
                        m_Levels[sizeIndex].m_Gaussian->loadProgram(buf, 4, 1, false, false, false);
                        GaussianFilter* filter = m_Levels[sizeIndex].m_Gaussian.get();
                        {
                            s32 current = buf.m_Current;
                            const nn::gfx::GpuAddress& address = filter->m_LateParamBuffer.gpuAddress();
                            buf.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                                     filter->m_LateParamBuffer.m_Size);
                        }
                        {
                            s32 current = buf.m_Current;
                            const nn::gfx::GpuAddress& address = filter->m_LateParamBuffer.gpuAddress();
                            buf.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                                                     filter->m_LateParamBuffer.m_Size);
                        }
                    });

                util::DrawFullScreen(
                    buffer, m_Levels[mapLevel].m_Maps[0].m_Texture.get(),
                    m_Levels[mapLevel].m_BlurBuffer->m_Colors[0].get(),
                    m_Flag8a14 ? m_BorderLinearSampler : m_BorderPointSampler,
                    [this, lit](CommandBuffer& buf, nn::gfx::ColorTargetView* view) {
                        // The captured value read before the command buffer's element address.
                        f32 value = lit;
                        buf.current().ClearColor(view, value, value, value, value, nullptr);
                        // Shader::load with the program read before the command buffer.
                        m_Shaders[4]->m_Program->Load(&buf.current());
                    });
            }

            // 4. The receive draw.
            drawnCount++;
            _drawReceive(buffer, sceneDepth, casterIndex, sizeIndex, caster.m_Channel,
                         m_Channels[caster.m_Channel].m_EnableDarknessFade && caster.m_UsesDarknessFade,
                         afterReflection, drawnCount == activeCount);
        }
    }
    return true;
}

// 0x71009e8dec (the identity fill; its lambda is $_2)
Volume::Volume(Manager& manager) {
    // Made before the buffer is initialized, as in main (its slot is written first).
    std::function<void(Data*)> setup = MakeFunction<void(Data*)>([](Data* data) {
        nn::util::MatrixStore(&data->m_World, nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::MatrixStore(&data->m_Inverse, nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    });
    m_Buffer.initialize(manager.m_BufferMemory, sizeof(Data));
    m_Buffer.fill<Data>(setup);
}

// 0x71009e8f30 (the lambda is $_3)
void Volume::update(const nn::util::MatrixRowMajor4x3f& world, const nn::util::MatrixRowMajor4x3f& inverse) {
    std::function<void(Data*)> setup = MakeFunction<void(Data*)>([world, inverse](Data* data) {
        nn::util::MatrixStore(&data->m_World, world);
        nn::util::MatrixStore(&data->m_Inverse, inverse);
    });
    setup(m_Buffer.map<Data>());
    m_Buffer.unmap();
}

// FAKE: the depth-stencil states reached by byte offset: with their members' names GVN shares the addresses the
// member constructors formed (kept in the frame over the whole constructor); main forms each again at its call.
static inline nn::gfx::DepthStencilState* GetState(PeraObjShadow* object, size_t offset, s32 index) {
    return reinterpret_cast<nn::gfx::DepthStencilState*>(reinterpret_cast<uintptr_t>(object) +
                                                           (offset + index * sizeof(nn::gfx::DepthStencilState)));
}

// FAKE: the same for the finalizer, with `index` (0 or 1, so the masked term is 0) in the address: main forms it after
// the first state is built, a plain address is moved out of the loop over the pairs.
static inline Finalizer* GetFinalizer(PeraObjShadow* object, size_t offset, s32 index) {
    return reinterpret_cast<Finalizer*>(reinterpret_cast<uintptr_t>(object) + (offset + (index & 2)));
}

// The states are built by the constructor in main (inlined there).
// Eight depth-stencil states over the stencil buffer's bits. Six come in pairs, for the passes
// before and after the reflection (the second of each pair also takes the bit 8): m_VolumeMaskDs
// marks the shadow volume's cube, m_ReceiveDs and m_LastReceiveDs are the two receive draws;
// m_ReceiverDs and m_ClearDs are the unpaired ones.
void PeraObjShadow::_initializeDepthStencilState() {
    static const u8 AFTER_REFLECTION_BIT[2] = {0, 8};
    for (s32 i = 0; i < 2; i++) {
        u8 receiverBit = 2;
        u8 shadowBit = 1;
        u8 maskBit = 0x40;
        u8 reflectionBit = AFTER_REFLECTION_BIT[i];
        // 0x71009ea424 (the volume's cube: written where it is in front of the depth)
        *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), i) += util::InitializeDepthStencilState(
            GetState(this, offsetof(PeraObjShadow, m_VolumeMaskDs), i),
            [receiverBit, shadowBit, maskBit, reflectionBit](nn::gfx::DepthStencilStateInfo& info) {
                u8 stencilRef = shadowBit | reflectionBit;
                info.SetDepthTestEnabled(true);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetStencilReadMask(receiverBit | maskBit | reflectionBit);
                info.SetStencilWriteMask(shadowBit);
                nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
                front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                front.SetStencilRef(stencilRef);
                nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
                back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
                back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                back.SetStencilRef(stencilRef);
            });
        // 0x71009ea564
        *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), i) += util::InitializeDepthStencilState(
            GetState(this, offsetof(PeraObjShadow, m_ReceiveDs), i),
            [shadowBit, reflectionBit](nn::gfx::DepthStencilStateInfo& info) {
                info.SetDepthTestEnabled(false);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(shadowBit);
                info.SetStencilWriteMask(shadowBit);
                nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
                front.SetStencilRef(shadowBit | reflectionBit);
                nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
                back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                back.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
                back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
                back.SetStencilRef(shadowBit | reflectionBit);
            });
        // 0x71009ea6b0
        *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), i) += util::InitializeDepthStencilState(
            GetState(this, offsetof(PeraObjShadow, m_LastReceiveDs), i),
            [shadowBit, receiverBit, reflectionBit](nn::gfx::DepthStencilStateInfo& info) {
                info.SetDepthTestEnabled(false);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(shadowBit);
                info.SetStencilWriteMask(shadowBit | receiverBit);
                nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
                front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
                front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                front.SetStencilRef(shadowBit | reflectionBit);
                nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
                back.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
                back.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
                back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
                back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                back.SetStencilRef(shadowBit | reflectionBit);
            });
    }
    // 0x71009ea7ec
    u8 receiverBit = 2;
    *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), 0) += util::InitializeDepthStencilState(
        GetState(this, offsetof(PeraObjShadow, m_ReceiverDs), 0),
        [receiverBit](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilReadMask(receiverBit);
            info.SetStencilWriteMask(receiverBit);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(receiverBit);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(receiverBit);
        });
    // 0x71009ea8fc
    *GetFinalizer(this, offsetof(PeraObjShadow, m_Finalizer), 0) += util::InitializeDepthStencilState(
        GetState(this, offsetof(PeraObjShadow, m_ClearDs), 0),
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        });
}

// 0x71009e806c
void PeraObjShadow::prepareDraw() {
    m_ElementManager->m_ElementCount = 0;
    std::vector<ModelObj*> models;
    models.reserve(1);
    Renderer* renderer = m_Manager->m_Renderer;
    renderer->m_Views[11] = m_Camera->m_RenderView;
    for (std::map<std::string, Caster>::iterator it = m_Casters.begin(); it != m_Casters.end(); ++it) {
        Caster& caster = it->second;
        if (!caster.m_Enable) {
            continue;
        }
        m_Manager->m_Renderer->m_Views[21] = caster.m_View;
        models.clear();
        models.emplace_back(caster.m_Model);
        util::Collect(models, m_ElementManager.get(), static_cast<CollectType>(0x15), false);
    }
}

// 0x71009e82a4
// Stays U: main computes the command buffer's address after the texture slot is read (4 bytes
// shorter); the same two calls in DecalRendererOnShadow::drawShadow do not match either.
void PeraObjShadow::drawPost(CommandBuffer& buffer) {
    {
        s32 current = buffer.m_Current;
        auto slot = m_ShadowTexture->getSlot();
        const auto& sampler = m_ShadowSampler.m_Slot;
        buffer.m_Buffers[current].SetTextureAndSampler(11, nn::gfx::ShaderStage_Pixel, slot, sampler);
    }
    {
        s32 current = buffer.m_Current;
        auto slot = m_ShadowTexture->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(11, nn::gfx::ShaderStage_Compute, slot, m_ShadowSampler.m_Slot);
    }
}

// 0x71009e8374
// Stays U (2528 bytes): x27 and x28 exchanged in the channel loop.
void PeraObjShadow::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("pera_shadow");
    bool visible = !isHiddenByParams();
    archive.exchange("visible", &visible, visible);
    if (archive.m_IsReading) {
        setHiddenByParams(!visible);
    }
    archive.exchange("maxChannelCount", &m_MaxChannelCount, m_MaxChannelCount);
    for (s32 i = 0; i < m_MaxChannelCount; i++) {
        Channel& channel = m_Channels[i];
        std::string suffix = i == 0 ? "" : std::to_string(i + 1);
        archive.exchange(("thresholdAngleDeg" + suffix).c_str(), &channel.m_ThresholdAngleDeg,
                         channel.m_ThresholdAngleDeg);
        archive.exchange(("useOffsetLightDir" + suffix).c_str(), &channel.m_UseOffsetLightDir,
                         channel.m_UseOffsetLightDir);
        archive.exchange(("enableDarknessFade" + suffix).c_str(), &channel.m_EnableDarknessFade,
                         channel.m_EnableDarknessFade);
        archive.exchange(("darknessMinRate" + suffix).c_str(), &channel.m_DarknessMinRate, channel.m_DarknessMinRate);
        archive.exchange(("darknessMaxRate" + suffix).c_str(), &channel.m_DarknessMaxRate, channel.m_DarknessMaxRate);
        archive.exchange(("enableBlurFade" + suffix).c_str(), &channel.m_EnableBlurFade, channel.m_EnableBlurFade);
        archive.exchange(("blurMinRate" + suffix).c_str(), &channel.m_BlurMinRate, channel.m_BlurMinRate);
        archive.exchange(("blurMaxRate" + suffix).c_str(), &channel.m_BlurMaxRate, channel.m_BlurMaxRate);
        archive.exchange(("usePeraShadowDarkness" + suffix).c_str(), &channel.m_UsesDarkness, channel.m_UsesDarkness);
        // Two copies of the call (merged again before the link): the reading test keeps the body ahead of
        // the join, the order main's registers come from.
        if (!archive.m_IsReading) {
            if (channel.m_UsesDarkness) {
                archive.exchange(("peraShadowDarkness" + suffix).c_str(), &channel.m_Darkness, channel.m_Darkness);
            }
        } else {
            archive.exchange(("peraShadowDarkness" + suffix).c_str(), &channel.m_Darkness, channel.m_Darkness);
        }
        archive.exchange(("usePeraShadowLightDir" + suffix).c_str(), &channel.m_UsesDir, channel.m_UsesDir);
        archive.exchange(("altitude" + suffix).c_str(), &channel.m_Altitude, channel.m_Altitude);
        archive.exchange(("azimuth" + suffix).c_str(), &channel.m_Azimuth, channel.m_Azimuth);
        archive.exchange(("darknessMappingMin" + suffix).c_str(), &channel.m_DarknessMappingMin,
                         channel.m_DarknessMappingMin);
        archive.exchange(("shadowMappingNear" + suffix).c_str(), &channel.m_ShadowMappingNear,
                         channel.m_ShadowMappingNear);
        archive.exchange(("enableCutY" + suffix).c_str(), &channel.m_EnableCutY, channel.m_EnableCutY);
        archive.exchange(("thresholdCutY" + suffix).c_str(), &channel.m_ThresholdCutY, channel.m_ThresholdCutY);
        archive.exchange(("ignoreMinimumVariance" + suffix).c_str(), &channel.m_IgnoreMinimumVariance,
                         channel.m_IgnoreMinimumVariance);
    }
    if (archive.m_IsReading) {
        archive.exchange("disableScaleOffsetVolumeForNPC", &m_DisableScaleOffsetVolumeForNpc, false);
        // FAKE: keeps the reading arm's call apart from the writing arm's (main does not join them).
        FAKE_BARRIER();
    } else if (m_DisableScaleOffsetVolumeForNpc) {
        archive.exchange("disableScaleOffsetVolumeForNPC", &m_DisableScaleOffsetVolumeForNpc,
                         m_DisableScaleOffsetVolumeForNpc);
    }
    archive.exchange("limitBreakMode", &m_LimitBreakMode, m_LimitBreakMode);
    archive.exchange("useHighLevelShadowTexForNPC", &m_UsesHighQualityForNpc, m_UsesHighQualityForNpc);
    archive.exchange("blurSamplingCount", &m_BlurSamplingCount, m_BlurSamplingCount);
    archive.exchange("blurIntensity", &m_BlurIntensity, m_BlurIntensity);
    archive.exchange("blurBias", &m_BlurBias, m_BlurBias);
    archive.popPrefix();
}

// 0x71009e8d54
bool PeraObjShadow::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        m_Casters.clear();
        m_Channels[0].m_SunShadowToOcclusion = 1.0f;
        m_Channels[1].m_SunShadowToOcclusion = 1.0f;
    }
    return event == 1;
}

}  // namespace gfx

namespace gfx {
namespace {

// FAKE: main keeps these resets out of line for the constructor and destructor (0x71009e1e9c,
// 0x71009e3b30); libc++ marks reset exclude_from_explicit_instantiation, so a used member pointer
// emits them instead.
__attribute__((used)) void (std::unique_ptr<PeraObjShadow::Mesh>::*const s_KeepMeshReset)(
    PeraObjShadow::Mesh*) noexcept = &std::unique_ptr<PeraObjShadow::Mesh>::reset;  // 0x71009e4240
__attribute__((used)) void (std::unique_ptr<FrameBuffer>::*const s_KeepFrameBufferReset)(
    FrameBuffer*) noexcept = &std::unique_ptr<FrameBuffer>::reset;  // 0x71009e9134

}  // namespace
}  // namespace gfx
