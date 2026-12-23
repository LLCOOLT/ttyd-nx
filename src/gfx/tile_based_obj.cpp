// gfx::TileBasedObj.

#include "gfx/tile_based_obj.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "gfx/camera.h"
#include "gfx/extra_materials.h"
#include "gfx/frame_buffer.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "math/quat.h"
#include "mem/manager.h"
#include "nn/gfx/gfx_Nvn.h"
#include "scene/startup_data.h"
#include "fake.h"

extern "C" {
extern void (*pfnc_nvnCommandBufferSetConservativeRasterEnable)(NVNcommandBuffer* commandBuffer,
                                                                 NVNboolean enable);  // 0x7102502158
extern void (*pfnc_nvnCommandBufferSetConservativeRasterDilate)(NVNcommandBuffer* commandBuffer,
                                                                 float dilate);       // 0x7102502160
}

// Inline wrappers, like those of nn/gfx/gfx_Nvn.h.
static inline void nvnCommandBufferSetConservativeRasterEnable(NVNcommandBuffer* commandBuffer, NVNboolean enable) {
    pfnc_nvnCommandBufferSetConservativeRasterEnable(commandBuffer, enable);
}
// Widens the triangles for conservative rasterization (the graphics library's function pointer).
static inline void nvnCommandBufferSetConservativeRasterDilate(NVNcommandBuffer* commandBuffer, float dilate) {
    pfnc_nvnCommandBufferSetConservativeRasterDilate(commandBuffer, dilate);
}

// math::Vec3's comparison with the zero vector, x and y tested for a difference first (Vec3::operator== gives
// other branches than main has in drawEx).
static inline bool IsZero(const math::Vec3& v) {
    const math::Vec3 zero(nn::util::Vector3f::ConstantZero);
    if (v.get_x() != zero.get_x() || v.get_y() != zero.get_y()) {
        return false;
    }
    return v.get_z() == zero.get_z();
}

namespace gfx {

// Not a function of its own in main (inlined at link time).
const Shader* ShaderSelector::find(const s32* values, size_t count) const {
    struct Combination {
        s32 m_Index = 0;
        s32 m_Stride = 1;
        s32 m_Depth = 0;
        s32 m_Values[32];
    } combination;
    const s32* end = values + count;
    size_t i = 0;
    while (true) {
        s32 value = *values++;
        s32 choices = m_OptionCounts[i++];
        combination.m_Index += combination.m_Stride * value;
        combination.m_Stride *= choices;
        combination.m_Values[combination.m_Depth++] = value;
        if (i >= m_OptionCounts.size() || values == end) {
            break;
        }
    }
    return m_Programs[combination.m_Index].get();
}


namespace {

// m_ParamBuffer ("LmtxCaustics", the type its fill lambda takes): the matrices of the lamps that
// carry their own (3x4, transposed; LightRecord::m_MatrixSlot 1-4), then the caustics.
struct CausticsParams {
    f32 m_SeaY;               // 0xc0
    f32 m_InvTenthLightDist;  // 0xc4
    f32 m_InvLodMaxDist;      // 0xc8
    f32 m_Intensity;          // 0xcc
    nn::util::Float3 m_Direction;  // 0xd0
    f32 m_LightDist;          // 0xdc
    f32 m_TimeScale;          // 0xe0
    f32 m_Reserved[3];        // 0xe4
};
struct LmtxCaustics {
    nn::util::Float4 m_LightMatrices[4][3];  // 0x00
    CausticsParams m_Caustics;               // 0xc0
};
static_assert(sizeof(LmtxCaustics) == 0xf0, "LmtxCaustics layout");
typedef LmtxCaustics TileParams;

// The per-tile light index lists (m_LightIndexBuffer, the type its fill lambda takes): the
// shader writes them, 0xff is empty.
struct OutLightIndices {
    u8 m_Data[0x10];
};
const size_t LIGHT_INDEX_BYTES = 0xff0000;  // the tiles' lists (m_LightIndexBuffer)

// The SDK's logic operation that ors the source into the target; the image format of one 32-bit
// unsigned integer per tile (the enums of gfx_Enum.h lack both).
const s32 LogicOperation_Or = 7;
const s32 GpuAccess_UnorderedAccessBuffer = 1 << 6;  // the storage buffers' access flag
const nn::gfx::ImageFormat ImageFormat_R32_Uint = static_cast<nn::gfx::ImageFormat>(0x1403);

// One lamp of m_LightListBuffer (0x70 bytes), as calcPost writes it.
struct LightRecord {
    // Position, and 1 / the inner radius (the one the shader's fall-off starts at; both radii are
    // times the radius scale when LightInfo::m_RadiusScale is set; the outer is clamped to 0.02-200
    // for points and 0.02-1000 for spots, the inner to at least 0.01 and at most outer - 0.01).
    nn::util::Float4 m_Position;      // 0x00
    // Spots: minus the direction, 1. Points: zero.
    nn::util::Float4 m_Direction;     // 0x10
    // Points: the inner radius and a 1 / (1 + (outer/inner)^2) style fall-off term; spots: the
    // cone terms from half the outer and inner cone angles (cos, sin), the radii.
    nn::util::Float4 m_Falloff;       // 0x20
    // Colour x m_Intensity x m_IntensitySubMul x the +0x5c factor x pi (x the probe header's
    // light scale / reference for lamps in scene units), zero when +0xd5 is set; w the outer
    // radius.
    nn::util::Float4 m_Color;         // 0x30
    // The same colour where the lamp lights back surfaces (m_ApplyBackSurface), else 0; w the
    // +0xd4 flag.
    nn::util::Float4 m_BackColor;     // 0x40
    // The shadow the lamp takes: LightInfo +0xc0 (m_BoneIndex in the header) + 1 for 0 and 1, else
    // 3 (including -1, no shadow); the shader reads 1 and 2 as shadow results, 3 as unshadowed.
    s32 m_ShadowType;    // 0x50
    s32 m_MatrixSlot;    // 0x54: 1-4 for a lamp with its own matrix (LmtxCaustics), else 0
    s32 m_ParamC8;       // 0x58: LightInfo +0xc8 (not traced)
    s32 m_ParamD6;       // 0x5c: LightInfo +0xd6 (not traced)
    nn::util::Float4 m_Extra;  // 0x60: LightInfo +0x68, +0x6c, the +0xd8 flag, 0
};
static_assert(sizeof(LightRecord) == 0x70, "LightRecord layout");

// m_LightListBuffer (0xe000 bytes, storage buffer 0).
struct LightList {
    LightRecord m_Lights[TileBasedObj::MAX_LIGHTS];
};

// m_PrimitiveBuffer (0x600 bytes): the 3x4 instance matrices of the spot cones.
struct PrimitiveMatrices {
    nn::util::Float4 m_Matrices[TileBasedObj::MAX_PRIMITIVES][3];
};
static_assert(sizeof(LightList) == 0xe000 && sizeof(PrimitiveMatrices) == 0x600, "buffer layouts");

// m_LightBuffer (0xa0 bytes, constant slot 4 of the tile pass).
struct TileConstants {
    s32 m_LightCount;           // 0x00
    u8 pad_04[0x0c - 0x04];
    s32 m_Reserved0c;           // 0x0c: 0
    // The dark flame (startup data "dark_flame"): its HSV and RGB.
    nn::util::Float4 m_DarkFlameHSV;  // 0x10
    nn::util::Float4 m_DarkFlameRGB;  // 0x20
    // Per channel H, S, V, R, G, B: "weight/org" and "weight/spc" over their sum (0.5 each when
    // the sum is below 1), the third weight over the same sum, 0.
    nn::util::Float4 m_Weights[6];    // 0x30
    // "bright" R, G, B and "intensity".
    nn::util::Float4 m_Bright;        // 0x90
};
static_assert(sizeof(TileConstants) == 0xa0, "TileConstants layout");

}  // namespace

// 0x710037a6a0
TileBasedObj::TileBasedObj(Manager& manager) : RenderObj(manager) {
    m_Shader.initialize("lighting", 8, "tile_based");
    m_AfterReflectionShader.initialize("lighting", 8, "tile_based_after_reflection");
    m_DarkFlameShader.initialize("lighting", 8, "tile_based_darkflame");
    m_DarkFlameAfterReflectionShader.initialize("lighting", 8, "tile_based_darkflame_after_reflection");

    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_LightBuffer.initialize(memory, sizeof(TileConstants));
    m_LightBuffer.clear<TileConstants>();
    m_ParamBuffer.initialize(memory, sizeof(LmtxCaustics));
    m_ParamBuffer.fill<LmtxCaustics>([](LmtxCaustics* params) {
        for (s32 i = 0; i < 4; i++) {
            nn::util::MatrixStore(reinterpret_cast<nn::util::FloatColumnMajor4x3*>(&params->m_LightMatrices[i]),
                                  nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        }
        params->m_Caustics.m_SeaY = 0.0f;
        params->m_Caustics.m_InvTenthLightDist = 0.0f;
        params->m_Caustics.m_InvLodMaxDist = 0.0f;
        params->m_Caustics.m_Intensity = 0.0f;
        params->m_Caustics.m_Direction.x = 0.0f;
        params->m_Caustics.m_Direction.y = 1.0f;
        params->m_Caustics.m_Direction.z = 0.0f;
        params->m_Caustics.m_LightDist = 0.0f;
    });
    m_LightListBuffer.initialize(memory, sizeof(LightList), GpuAccess_UnorderedAccessBuffer);
    m_LightListBuffer.clear<LightList>();
    m_LightIndexBuffer.initialize(memory, LIGHT_INDEX_BYTES, GpuAccess_UnorderedAccessBuffer);
    m_LightIndexBuffer.fill<OutLightIndices>(
        [](OutLightIndices* indices) { std::memset(indices, 0xff, LIGHT_INDEX_BYTES); });

    // The per-frame state, then the dark flame's defaults (no colour, no weights, full
    // brightness); the third weight of each channel is never read and stays unset.
    m_DrawsDepthFirst = false;
    m_UsesTextureBasedLight = false;
    m_HasReflection = false;
    m_HasReflectionLight = false;
    m_AppliesCaustics = false;
    m_SkipsDraw = false;
    m_HasAsymmetricFrustum = false;
    m_UsesLightPrimitive = true;
    for (s32 i = 0; i < 3; i++) {
        m_DarkFlameRGB[i] = 0.0f;
    }
    m_WeightH[0] = 0;
    m_WeightH[1] = 0;
    m_WeightS[0] = 0;
    m_WeightS[1] = 0;
    m_WeightV[0] = 0;
    m_WeightV[1] = 0;
    m_WeightR[0] = 0;
    m_WeightR[1] = 0;
    m_WeightG[0] = 0;
    m_WeightG[1] = 0;
    m_WeightB[0] = 0;
    m_WeightB[1] = 0;
    m_BrightRGB[0] = 1.0f;
    m_BrightRGB[1] = 1.0f;
    m_BrightRGB[2] = 1.0f;
    m_BrightIntensity = 1.0f;
    m_PrimitiveFlag0 = true;
    m_PrimitiveFlag1 = false;
    for (s32 i = 0; i < 3; i++) {
        m_DarkFlameHSV[i] = 0.0f;
    }

    m_CausticsSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
    });

    _initializeLightPrimitive();
    _initializeAfterReflection();
}

void TileBasedObj::_initializeLightPrimitive() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_PrimitiveCount = 0;
    m_Primitives.reset(new nn::gfx::util::ConeShape(nn::gfx::util::PrimitiveShapeFormat_Pos,
                                                    nn::gfx::PrimitiveTopology_TriangleList, 16));
    m_PrimitiveShader = std::make_shared<Shader>("lighting", "tile_primitive");
    m_PrimitiveShader->selectProgram();

    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_PrimitiveBuffer.initialize(memory, sizeof(PrimitiveMatrices));
    m_PrimitiveBuffer.clear<PrimitiveMatrices>();
    m_TileTexture.initialize(
        100, 57, ImageFormat_R32_Uint, nullptr,
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint); });

    {
        nn::gfx::BufferInfo bufferInfo = {};
        bufferInfo.SetDefault();
        u32 size = m_Primitives->GetVertexBufferSize();
        bufferInfo.SetSize(size);
        bufferInfo.SetGpuAccessFlags(nn::gfx::GpuAccess_VertexBuffer);
        size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, bufferInfo);
        ptrdiff_t offset = memory->allocate(alignment, size);
        m_VertexBuffer.Initialize(device, bufferInfo, &memory->m_Pool, offset, bufferInfo.GetSize());
    }
    {
        nn::gfx::BufferInfo bufferInfo = {};
        bufferInfo.SetDefault();
        u32 size = m_Primitives->GetIndexBufferSize();
        bufferInfo.SetSize(size);
        bufferInfo.SetGpuAccessFlags(nn::gfx::GpuAccess_IndexBuffer);
        size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, bufferInfo);
        ptrdiff_t offset = memory->allocate(alignment, size);
        m_IndexBuffer.Initialize(device, bufferInfo, &memory->m_Pool, offset, bufferInfo.GetSize());
    }
    void* vertices = m_VertexBuffer.Map();
    void* indices = m_IndexBuffer.Map();
    m_Primitives->Calculate(vertices, m_Primitives->GetVertexBufferSize(), indices, m_Primitives->GetIndexBufferSize());
    m_VertexBuffer.FlushMappedRange(0, m_Primitives->GetVertexBufferSize());
    m_IndexBuffer.FlushMappedRange(0, m_Primitives->GetIndexBufferSize());
    m_VertexBuffer.Unmap();
    m_IndexBuffer.Unmap();

    // The cones set the bits of the tiles they cover: a logic operation instead of blending.
    {
        nn::gfx::BlendStateInfo blendInfo = {};
        blendInfo.SetDefault();
        blendInfo.SetLogicOperation(LogicOperation_Or);
        blendInfo.SetLogicOperationEnabled(true);
        nn::gfx::BlendTargetStateInfo target = {};
        target.SetDefault();
        blendInfo.SetBlendTargetStateInfoArray(&target, 1);
        size_t blendSize = nn::gfx::BlendState::GetRequiredMemorySize(blendInfo);
        m_Blend.SetMemory(mem::g_Manager->Alloc(blendSize, 8, 3), blendSize);
        m_Blend.Initialize(device, blendInfo);
    }

    m_VertexLayout.addAttribute(0, nn::gfx::AttributeFormat_32_32_32_Float);
    m_VertexLayout.initialize(m_Primitives->GetVertexStride());

    util::InitializeDepthStencilState(&m_DepthStencil, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
    });
    {
        nn::gfx::RasterizerStateInfo rasterizerInfo = {};
        rasterizerInfo.SetDefault();
        rasterizerInfo.SetFillMode(nn::gfx::FillMode_Solid);
        rasterizerInfo.SetCullMode(nn::gfx::CullMode_Back);
        rasterizerInfo.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        rasterizerInfo.SetDepthClipEnabled(false);
        rasterizerInfo.SetScissorEnabled(true);
        m_Rasterizer.Initialize(&g_Manager->m_Device, rasterizerInfo);
    }
}

void TileBasedObj::_initializeAfterReflection() {
    // FAKE: the state is built inside the right operand, so the finalizer's address is taken after it.
    m_Finalizer += (util::InitializeBlendState(&m_PrimitiveBlend, 0, 1, 0xf, false), &m_PrimitiveBlend);
    util::InitializeDepthStencilState(
        &m_PrimitiveDepthStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilReadMask(8);
            info.SetStencilWriteMask(8);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            front.SetStencilRef(8);
        },
        &m_Finalizer);
    {
        nn::gfx::RasterizerState* rasterizer = &m_PrimitiveRasterizer;
        nn::gfx::RasterizerStateInfo rasterizerInfo = {};
        rasterizerInfo.SetDefault();
        rasterizerInfo.SetFillMode(nn::gfx::FillMode_Solid);
        rasterizerInfo.SetCullMode(nn::gfx::CullMode_Back);
        rasterizerInfo.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        rasterizerInfo.SetDepthClipEnabled(false);
        rasterizerInfo.SetScissorEnabled(true);
        rasterizer->Initialize(&g_Manager->m_Device, rasterizerInfo);
        m_Finalizer += rasterizer;
    }
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
}

// 0x710037b764
TileBasedObj::~TileBasedObj() {
    m_LightBuffer.finalize();
    m_LightListBuffer.finalize();
    m_LightIndexBuffer.finalize();
    m_ParamBuffer.finalize();
    m_CausticsSampler.finalize();
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Rasterizer.Finalize(&g_Manager->m_Device);
    nn::gfx::Device* depthStencilDevice = &g_Manager->m_Device;
    m_DepthStencil.Finalize(depthStencilDevice);
    nn::gfx::Device* vertexDevice = &g_Manager->m_Device;
    void* vertexMemory = m_VertexLayout.m_State.GetMemory();
    m_VertexLayout.m_State.Finalize(vertexDevice);
    if (vertexMemory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(vertexMemory);
    }
    void* blendMemory = m_Blend.GetMemory();
    m_Blend.Finalize(device);
    if (blendMemory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(blendMemory);
    }
    m_IndexBuffer.Finalize(device);
    m_VertexBuffer.Finalize(device);
    m_PrimitiveBuffer.finalize();
    m_TileTexture.finalize();
    m_Finalizer.finalize();
}

bool TileBasedObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

// 0x710037bfdc
void TileBasedObj::calc() {
    if (!m_CausticsSlot.IsValid()) {
        TextureLibrary* library = m_Manager->m_TextureLibrary;
        nn::gfx::DescriptorSlot slot = library->findTexture(3, m_CausticsTexture.c_str());
        if (!slot.IsValid()) {
            slot = library->findTexture(3, "Caustics");
            m_CausticsTexture.assign("Caustics");
        }
        m_CausticsSlot = slot;
    }
    m_HasReflectionLight = false;
    m_SkipsDraw = false;
    m_LightBuffer.m_Current ^= 1;
    m_LightListBuffer.m_Current ^= 1;
    m_LightIndexBuffer.m_Current ^= 1;
    m_ParamBuffer.m_Current ^= 1;
    m_PrimitiveBuffer.m_Current ^= 1;
    m_UsesTextureBasedLight = false;
    m_HasReflection = false;
    // An off-centre projection needs the asymmetric frustum variation.
    const math::Mtx44& proj = m_Camera->m_ProjMtx;
    if (std::fabs(proj._m.val[2][0]) < FLT_EPSILON && std::fabs(proj._m.val[2][1]) < FLT_EPSILON) {
        m_HasAsymmetricFrustum = false;
    } else {
        m_HasAsymmetricFrustum = true;
    }
    m_DrawsDepthFirst = (m_Manager->m_Renderer->m_DepthPrepassFlags >> 2) & 1;
    if (!m_Manager->m_Renderer->m_EnablesDepthPrepass) {
        m_DrawsDepthFirst = false;
    }

    TileParams* params = static_cast<TileParams*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map());
    if (params == nullptr) {
        return;
    }
    CausticsParams* caustics = &params->m_Caustics;
    caustics->m_SeaY = m_SeaY;
    caustics->m_InvTenthLightDist = 1.0f / (m_TenthLightDist + 1e-05f);
    caustics->m_InvLodMaxDist = 1.0f / (m_CausticsLodMaxDist + 1e-05f);
    caustics->m_Intensity = m_CausticsIntensity;
    nn::util::Vector3fType dir = CalcLightDirection(m_CausticsAzimuth, m_CausticsAltitude);
    f32 lightDist = m_CausticsLightDist;
    m_CausticsDirection = dir;
    nn::util::VectorStore(&caustics->m_Direction, dir);
    caustics->m_LightDist = lightDist;
    caustics->m_TimeScale = m_CausticsTimeScale;
    caustics->m_Reserved[0] = 0.0f;
    caustics->m_Reserved[1] = 0.0f;
    caustics->m_Reserved[2] = 0.0f;
    m_ParamBuffer.unmap();
}

// Whether a lamp is lit at all.
static inline bool IsLit(const LightInfo& light) {
    return light.m_Visible && light.m_Intensity > 0.0f && light.m_AnimIntensity > 0.0f &&
           light.m_IntensitySubMul > 0.0f;
}

// A lamp's outer radius; one that follows its bone's scale is kept within a range.
static inline f32 GetOuterRadius(const LightInfo& light) {
    if (!light.m_RadiusScale) {
        return light.m_OuterRadius;
    }
    f32 limit = light.m_Type == LightInfo::TYPE_SPOT ? 1000.0f : 200.0f;
    f32 radius = std::max(light.m_OuterRadius * light.m_RadiusScaleFactor, 0.02f);
    return radius > limit ? limit : radius;
}

// A lamp's inner radius, kept inside the outer one in the same case.
static inline f32 GetInnerRadius(const LightInfo& light) {
    f32 radius = light.m_InnerRadius;
    if (!light.m_RadiusScale) {
        return radius;
    }
    radius = radius * light.m_RadiusScaleFactor;
    f32 limit = GetOuterRadius(light) - 0.01f;
    radius = std::max(radius, 0.01f);
    return radius > limit ? limit : radius;
}

// 1 / the inner radius, 1 for a radius of 0.
static inline f32 GetInverseRadius(f32 radius) {
    return radius > 0.0f ? 1.0f / radius : 1.0f;
}

// `v` with its w set to `w`, stored.
static inline void StoreWithW(nn::util::Float4* out, float32x4_t v, f32 w) {
    nn::util::Vector4fType value;
    value._v = nn::util::neon::VectorSet(vgetq_lane_f32(v, 0), vgetq_lane_f32(v, 1), vgetq_lane_f32(v, 2), w);
    nn::util::VectorStore(out, value);
}

// What of the lamp's colour lights back surfaces, with the +0xd4 flag in w.
static inline void StoreBackColor(nn::util::Float4* out, const std::shared_ptr<LightInfo>& light,
                                  float32x4_t scaled) {
    f32 back = light->m_ApplyBackSurface ? 1.0f : 0.0f;
    StoreWithW(out, vmulq_n_f32(scaled, back), light->m_BackFlag ? 1.0f : 0.0f);
}

// The first two of `weights` over their sum (half each without one) and the third over the same sum.
static inline nn::util::Float4 NormalizeWeights(const s32* weights) {
    f32 original = 0.5f;
    f32 rest = 0.0f;
    f32 special = 0.5f;
    s32 sum = weights[0] + weights[1];
    if (sum > 0) {
        f32 inverse = 1.0f / sum;
        original = inverse * weights[0];
        special = inverse * weights[1];
        rest = inverse * weights[2];
    }
    return {original, special, rest, 0.0f};
}

// Four lanes picked by byte index (0-15 from `a`, 16-31 from `b`), two lanes per half.
static inline float32x4_t Lookup(float32x4_t a, float32x4_t b, uint8x8_t low, uint8x8_t high) {
    uint8x16x2_t table = {{vreinterpretq_u8_f32(a), vreinterpretq_u8_f32(b)}};
    return vcombine_f32(vreinterpret_f32_u8(vqtbl2_u8(table, low)), vreinterpret_f32_u8(vqtbl2_u8(table, high)));
}

// The rotation matrix of a unit quaternion as three rows, built with whole-vector operations
// (the vectorised form of nn::util::neon::MatrixFromQuaternion that main has inlined here). The
// same as ExponentialFog::calc's and BatchObj's, whose statement orders differ: no order gives all three.
static inline void RotationRows(float32x4_t q, float32x4_t& row0, float32x4_t& row1, float32x4_t& row2) {
    using namespace nn::util::neon;
    const uint32x4_t xyzMask = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u};
    const uint8x8_t swizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t swizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    float32x4_t xyz = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(q), xyzMask));
    float32x2_t yxxHigh = VectorSwizzle2(xyz, detail::SwizzleXW);
    float32x2_t yxxLow = VectorSwizzle2(xyz, swizzleYX);
    float32x4_t yxx = vcombine_f32(yxxLow, yxxHigh);
    float32x4_t zzy = VectorSwizzle(xyz, swizzleZZ, detail::SwizzleYW);
    float32x4_t squaresA = vmulq_f32(yxx, yxx);
    float32x4_t squaresB = vmulq_f32(zzy, zzy);
    squaresA = vaddq_f32(squaresA, squaresA);
    squaresB = vaddq_f32(squaresB, squaresB);
    const float32x4_t ones = {1.0f, 1.0f, 1.0f, 0.0f};
    float32x4_t diagonal = vsubq_f32(ones, vaddq_f32(squaresB, squaresA));
    FAKE_VALUE_FP(diagonal);  // FAKE: keeps the diagonal's subtraction before the products
    float32x4_t yzx = VectorSwizzle(xyz, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t products = vmulq_f32(yzx, xyz);
    float32x4_t zxy = VectorSwizzle(xyz, detail::SwizzleZX, detail::SwizzleYW);
    products = vaddq_f32(products, products);
    float32x4_t withW = vmulq_laneq_f32(zxy, q, 3);
    withW = vaddq_f32(withW, withW);
    float32x4_t sums = vaddq_f32(withW, products);
    float32x4_t differences = vsubq_f32(products, withW);
    const uint8x8_t lastLow = {8, 9, 10, 11, 20, 21, 22, 23};
    const uint8x8_t lastHigh = {28, 29, 30, 31, 28, 29, 30, 31};
    const uint8x8_t mixedLow = {0, 1, 2, 3, 24, 25, 26, 27};
    const uint8x8_t mixedHigh = {16, 17, 18, 19, 4, 5, 6, 7};
    float32x4_t mixed = Lookup(sums, differences, mixedLow, mixedHigh);
    float32x4_t last = Lookup(sums, differences, lastLow, lastHigh);
    const uint8x8_t row0Low = {0, 1, 2, 3, 16, 17, 18, 19};
    const uint8x8_t row0High = {20, 21, 22, 23, 12, 13, 14, 15};
    const uint8x8_t row1Low = {24, 25, 26, 27, 4, 5, 6, 7};
    const uint8x8_t row1High = {28, 29, 30, 31, 12, 13, 14, 15};
    const uint8x8_t row2Low = {16, 17, 18, 19, 20, 21, 22, 23};
    const uint8x8_t row2High = {8, 9, 10, 11, 12, 13, 14, 15};
    row0 = Lookup(diagonal, mixed, row0Low, row0High);
    row1 = Lookup(diagonal, mixed, row1Low, row1High);
    row2 = Lookup(diagonal, last, row2Low, row2High);
}

// 0x710037c40c
void TileBasedObj::calcPost() {
    m_LightCount = 0;
    m_BackShadingLightCount = 0;
    m_HasSpotLights = false;
    m_HasAltFalloffLights = false;
    m_HasPlainFalloffLights = false;

    f32 lightScale = 1.0f;
    f32 lightReference = 160.0f;
    // One out-of-line call (inlined at link time): main has its body once per case of the null control block.
    bool hasProbes =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->getLightScale(lightScale, lightReference);

    if (m_Manager->m_Renderer->m_StartupSwitches[0]) {
        LightRecord* records = static_cast<LightRecord*>(
            m_LightListBuffer.m_Buffers[m_LightListBuffer.m_Current].m_Buffer.Map());
        LmtxCaustics* matrices = static_cast<LmtxCaustics*>(
            m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map());
        Renderer* renderer = m_Manager->m_Renderer;
        s32 matrixSlot = 0;
        f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
        f32 invReference = 1.0f / lightReference;
        // The spot lamps first, then the point lamps.
        for (s32 pass = 0; pass < 2; pass++) {
            for (const std::shared_ptr<LightGroup>& entry : renderer->m_LightGroups) {
                LightGroup* group = entry.get();
                if (!group->m_IsEnabled) {
                    continue;
                }
                size_t lightCount = group->m_Lights.size();
                for (size_t i = 0; i < lightCount; i++) {
                    const std::shared_ptr<LightInfo>& light = group->m_Lights[i];
                    if (!IsLit(*light)) {
                        continue;
                    }
                    LightRecord& record = records[m_LightCount];
                    record.m_ShadowType = static_cast<u32>(light->m_BoneIndex) < 2 ? light->m_BoneIndex + 1 : 3;
                    record.m_MatrixSlot = 0;
                    if (light->m_UsesMatrix != 0) {
                        m_UsesTextureBasedLight = true;
                        matrixSlot++;
                        if (matrixSlot > 4) {
                            matrixSlot = matrixSlot % 4 + 1;
                        }
                        record.m_MatrixSlot = matrixSlot;
                        // The transpose, whose columns MatrixStore writes: the rows go out as they are.
                        nn::util::MatrixRowMajor4x3fType matrix;
                        nn::util::neon::MatrixTranspose4x3(&matrix._m, light->m_Matrix._m.val[0],
                                                           light->m_Matrix._m.val[1], light->m_Matrix._m.val[2]);
                        nn::util::MatrixStore(
                            reinterpret_cast<nn::util::FloatColumnMajor4x3*>(matrices->m_LightMatrices[matrixSlot - 1]),
                            matrix);
                    }
                    record.m_ParamC8 = light->m_Param5Tenths;
                    record.m_ParamD6 = light->m_ParamD6;
                    float32x4_t color = light->m_Color._v;
                    if ((hasProbes || light->m_ScaleWithoutProbes) && light->m_ScalesWithProbes) {
                        color = vmulq_n_f32(nn::util::neon::VectorMaskW(vmulq_n_f32(color, invReference)), lightScale);
                    }
                    f32 altMode;
                    if (light->m_ParamD8 != 0) {
                        m_HasAltFalloffLights = true;
                        altMode = 1.0f;
                    } else {
                        altMode = 0.0f;
                        m_HasPlainFalloffLights = true;
                    }
                    if (light->m_Type == LightInfo::TYPE_POINT && pass == 1) {
                        nn::util::VectorStore(&record.m_Direction, nn::util::Vector4f::ConstantZero);
                        f32 diffuse = light->m_DiffuseOff ? 0.0f : 1.0f;
                        nn::util::Float4* colorOut = &record.m_Color;
                        f32 radius = GetOuterRadius(*light);
                        f32 scale = light->m_Intensity * light->m_AnimIntensity * light->m_IntensitySubMul;
                        float32x4_t scaled = vmulq_n_f32(vmulq_n_f32(color, scale), nn::util::FloatPi);
                        StoreWithW(colorOut, vmulq_n_f32(scaled, diffuse), radius);
                        StoreBackColor(&record.m_BackColor, light, scaled);
                        if (light->m_ApplyBackSurface) {
                            m_BackShadingLightCount++;
                        }
                        f32 inverse = GetInverseRadius(GetInnerRadius(*light));
                        StoreWithW(&record.m_Position, light->m_Position._v, inverse);
                        f32 outerRadius = GetOuterRadius(*light);
                        f32 falloff = 1.0f / ((inverse * inverse) * (outerRadius * outerRadius) + 1.0f);
                        f32* falloffOut = reinterpret_cast<f32*>(&record.m_Falloff);
                        vst1q_f32(falloffOut,
                                  nn::util::neon::VectorSetLanes(GetInnerRadius(*light), falloff, 0.0f));
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Extra),
                                  nn::util::neon::VectorSetLanes(light->m_ShaderParams[0], light->m_ShaderParams[1],
                                                                 altMode));
                    } else if (light->m_Type == LightInfo::TYPE_SPOT && pass == 0) {
                        m_HasSpotLights = true;
                        f32 halfAngle = degToRad * light->m_OuterConeAngle * 0.5f;
                        f32 outerCos = std::cos(halfAngle);
                        f32 innerCos = std::cos(degToRad * light->m_InnerConeAngle * 0.5f);
                        StoreWithW(&record.m_Direction, nn::util::neon::VectorNegate(light->m_Direction._v), 1.0f);
                        // The radius of the circle around the cone's section through its axis.
                        f32 outerRadius = GetOuterRadius(*light);
                        f32 width = outerRadius * std::tan(halfAngle) * 2.0f;
                        f32 circle = width / std::sin(degToRad * light->m_OuterConeAngle) * 0.5f;
                        f32 scale = light->m_Intensity * light->m_AnimIntensity * light->m_IntensitySubMul;
                        float32x4_t scaled = vmulq_n_f32(vmulq_n_f32(color, scale), nn::util::FloatPi);
                        f32 diffuse = light->m_DiffuseOff ? 0.0f : 1.0f;
                        StoreWithW(&record.m_Color, vmulq_n_f32(scaled, diffuse), circle);
                        StoreBackColor(&record.m_BackColor, light, scaled);
                        if (light->m_ApplyBackSurface) {
                            m_BackShadingLightCount++;
                        }
                        f32 inverse = GetInverseRadius(GetInnerRadius(*light));
                        StoreWithW(&record.m_Position, light->m_Position._v, inverse);
                        f32 innerRadius = GetInnerRadius(*light);
                        inverse = GetInverseRadius(innerRadius);
                        f32 inverseSquared = inverse * inverse;
                        f32 range = GetOuterRadius(*light);
                        f32 falloff = 1.0f / (inverseSquared * (range * range) + 1.0f);
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Falloff),
                                  nn::util::neon::VectorSet(innerRadius, falloff, innerCos, outerCos));
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Extra),
                                  nn::util::neon::VectorSetLanes(light->m_ShaderParams[0], light->m_ShaderParams[1],
                                                                 0.0f));
                    } else {
                        continue;
                    }
                    m_LightCount++;
                    if (m_LightCount == MAX_LIGHTS) {
                        break;
                    }
                }
            }
        }
        m_ParamBuffer.unmap();
        {
            // UniformBuffer::unmap, with the index read before the size as main has it here.
            s32 current = m_LightListBuffer.m_Current;
            size_t size = m_LightListBuffer.m_Size;
            nn::gfx::Buffer& buffer = m_LightListBuffer.m_Buffers[current].m_Buffer;
            buffer.FlushMappedRange(0, size);
            buffer.Unmap();
        }
    }

    // The pass's constants: the lamp count and the dark flame's colour.
    TileConstants* constants = static_cast<TileConstants*>(m_LightBuffer.m_Buffers[m_LightBuffer.m_Current].m_Buffer.Map());
    constants->m_LightCount = m_LightCount;
    constants->m_Reserved0c = 0;
    constants->m_DarkFlameHSV = *reinterpret_cast<const nn::util::Float4*>(m_DarkFlameHSV);
    constants->m_DarkFlameRGB = *reinterpret_cast<const nn::util::Float4*>(m_DarkFlameRGB);
    constants->m_Weights[0] = NormalizeWeights(m_WeightH);
    constants->m_Weights[1] = NormalizeWeights(m_WeightS);
    constants->m_Weights[2] = NormalizeWeights(m_WeightV);
    constants->m_Weights[3] = NormalizeWeights(m_WeightR);
    constants->m_Weights[4] = NormalizeWeights(m_WeightG);
    constants->m_Weights[5] = NormalizeWeights(m_WeightB);
    constants->m_Bright = *reinterpret_cast<const nn::util::Float4*>(m_BrightRGB);
    m_LightBuffer.unmap();

    if (m_UsesLightPrimitive) {
        m_PrimitiveCount = 0;
        if (m_Manager->m_Renderer->m_StartupSwitches[0]) {
            PrimitiveMatrices* primitives = static_cast<PrimitiveMatrices*>(
                m_PrimitiveBuffer.m_Buffers[m_PrimitiveBuffer.m_Current].m_Buffer.Map());
            f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
            for (const std::shared_ptr<LightGroup>& entry : m_Manager->m_Renderer->m_LightGroups) {
                LightGroup* group = entry.get();
                if (!group->m_IsEnabled) {
                    continue;
                }
                size_t lightCount = group->m_Lights.size();
                for (size_t i = 0; i < lightCount; i++) {
                    const std::shared_ptr<LightInfo>& light = group->m_Lights[i];
                    if (!IsLit(*light) || light->m_Type != LightInfo::TYPE_SPOT) {
                        continue;
                    }
                    f32 length = GetOuterRadius(*light);
                    f32 radius = length * std::tan(degToRad * light->m_OuterConeAngle * 0.5f);
                    // The spots past the last cone are still counted.
                    if (m_PrimitiveCount < MAX_PRIMITIVES) {
                        math::Mtx43 scale =
                            math::Mtx43::MakeScale(math::Vec3(nn::util::neon::VectorSetLanes(radius, length, radius)));
                        float32x4_t q = nn::util::neon::QuaternionMakeVectorRotation(
                            nn::util::neon::VectorSet(0.0f, -1.0f, 0.0f), light->m_Direction._v);
                        math::Mtx43 rotation;
                        RotationRows(q, rotation._m.val[0], rotation._m.val[1], rotation._m.val[2]);
                        rotation._m.val[3] = nn::util::neon::VectorZero();
                        math::Mtx43 matrix = scale * rotation;
                        matrix._m.val[3] =
                            vaddq_f32(vmulq_n_f32(light->m_Direction._v, length), light->m_Position._v);
                        nn::util::MatrixStore(reinterpret_cast<nn::util::FloatColumnMajor4x3*>(
                                                  primitives->m_Matrices[m_PrimitiveCount]),
                                              matrix);
                    }
                    m_PrimitiveCount++;
                }
            }
            m_PrimitiveBuffer.unmap();
            if (m_PrimitiveCount > MAX_PRIMITIVES) {
                m_PrimitiveCount = 0;
            }
        }
    }
}

// Lights the main scene.
// 0x710037d374
void TileBasedObj::draw(CommandBuffer& buffer) {
    drawEx(buffer, false);
}

// 0x710037d58c
// FAKE: noinline, so that it stays a call, as in main.
__attribute__((noinline)) void TileBasedObj::drawEx(CommandBuffer& buffer, bool afterReflection) {
    nn::gfx::ShaderStage stage = afterReflection ? nn::gfx::ShaderStage_Pixel : nn::gfx::ShaderStage_Compute;
    Renderer* renderer = m_Manager->m_Renderer;

    if (!afterReflection && m_UsesLightPrimitive && m_PrimitiveCount > 0) {
        {
            s32 current = buffer.m_Current;
            nn::gfx::ColorTargetView* target = m_TileTexture.m_Texture->m_Targets.get();
            buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 1.0f, nullptr);
        }
        nvnCommandBufferBarrier(buffer.currentNvn(),
                                NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT |
                                    NVN_BARRIER_INVALIDATE_SHADER_BIT);
        m_TileTexture.setRenderTarget(buffer, true);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetVertexState(&m_VertexLayout.m_State);

        {
            nn::gfx::GpuAddress address;
            m_Camera->m_Uniform.getGpuAddress(&address);
            nn::gfx::CommandBuffer& commands = buffer.current();
            commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
            commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
        }
        {
            s32 current = buffer.m_Current;
            nn::gfx::GpuAddress address;
            m_PrimitiveBuffer.getGpuAddress(&address);
            nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
            commands.SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, sizeof(PrimitiveMatrices));
            commands.SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, sizeof(PrimitiveMatrices));
        }

        if (m_PrimitiveCount > 0) {
            m_PrimitiveShader->m_Program->Load(&buffer.current());
            // One address for both buffers: main clears it only once.
            nn::gfx::GpuAddress address;
            m_VertexBuffer.GetGpuAddress(&address);
            {
                s32 current = buffer.m_Current;
                auto stride = m_Primitives->GetVertexStride();
                auto size = m_Primitives->GetVertexBufferSize();
                buffer.m_Buffers[current].SetVertexBuffer(0, address, stride, size);
            }
            m_IndexBuffer.GetGpuAddress(&address);

            if (m_PrimitiveFlag0) {
                nvnCommandBufferSetConservativeRasterEnable(buffer.currentNvn(), 1);
                if (!m_PrimitiveFlag1) {
                    nvnCommandBufferSetConservativeRasterDilate(buffer.currentNvn(), 0.1f);
                    m_PrimitiveFlag1 = true;
                }
            }
            {
                s32 current = buffer.m_Current;
                nn::gfx::PrimitiveTopology topology = m_Primitives->GetPrimitiveTopology();
                nn::gfx::IndexFormat format = m_Primitives->GetIndexFormat();
                s32 indexCount = m_Primitives->GetIndexCount();
                buffer.m_Buffers[current].DrawIndexed(topology, format, address, indexCount, 0, m_PrimitiveCount, 0);
            }
            if (m_PrimitiveFlag0) {
                nvnCommandBufferSetConservativeRasterEnable(buffer.currentNvn(), 0);
            }
        }
        nvnCommandBufferBarrier(buffer.currentNvn(),
                                NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_ORDER_FRAGMENTS_BIT |
                                    NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        buffer.current().SetTextureAndSampler(26, nn::gfx::ShaderStage_Compute, m_TileTexture.m_TextureSlot,
                                              m_TileTexture.m_SamplerSlot);
    }

    // The albedo, the normal and the material.
    nn::gfx::DescriptorSlot gBufferSlots[3];
    for (s32 i = 0; i < 3; i++) {
        gBufferSlots[i] = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorTextureSlot(i);
    }
    nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
    nn::gfx::DescriptorSlot imageSlot0 = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getColorImageSlot(0);
    nn::gfx::DescriptorSlot imageSlot1 = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getColorImageSlot(1);

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT |
                                NVN_BARRIER_INVALIDATE_SHADER_BIT);

    bool useDarkFlame = renderer->m_EnablesDarkFlame;
    bool checksDepth = m_DrawsDepthFirst;
    bool usesYOffset = std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->m_UsesGiVolumeYOffset;
    bool useLightPrimitive = m_UsesLightPrimitive && m_PrimitiveCount > 0;

    s32 lightCount = m_LightCount;
    bool darkflameWithPoint = m_HasPlainFalloffLights;
    s32 pointLightType = m_HasSpotLights ? 1 : 2;
    if (lightCount <= 0) {
        pointLightType = 0;
    }
    // After the reflection the dark flame is only drawn with its lamps; without them, the normal shader
    // without point lamps.
    if (afterReflection) {
        bool keeps = !useDarkFlame || darkflameWithPoint;
        useDarkFlame = useDarkFlame && keeps;
        if (!keeps) {
            pointLightType = 0;
        }
    }

    s32 sunShadingType = 0;
    {
        const LightInfo* sun =
            (renderer->m_ManualSunEnable ? renderer->m_GlobalLight.m_Handle : renderer->m_BakeSunLight.m_Handle).m_Light;
        float32x4_t one = vdupq_n_f32(1.0f);
        float32x4_t bakeScale = renderer->m_SunColorScale._v;
        float32x4_t scale = renderer->m_ManualSunEnable ? one : bakeScale;
        math::Vec3 color(vmulq_f32(sun->m_Color._v, scale));
        if (!IsZero(color)) {
            sunShadingType = afterReflection ? 2 : 1;
        }
    }
    s32 applyDiffuseAmbient = 0;
    {
        const LightInfo* ambient = renderer->m_DiffuseAmbientLight.m_Handle.m_Light;
        math::Vec3 color(ambient->m_Color._v);
        if (!IsZero(color)) {
            applyDiffuseAmbient = 1;
        }
    }
    s32 applyBackShading = m_BackShadingLightCount > 0;
    bool usesTextureBasedLight = m_UsesTextureBasedLight;

    if (afterReflection) {
        if (useDarkFlame) {
            const ShaderSelector& selector = m_DarkFlameAfterReflectionShader;
            const ShaderSelector::OptionValue options[] = {
                {"point_light_type", 16, pointLightType},
                {"sun_shading_type", 16, sunShadingType},
                {"apply_diffuse_ambient", 21, applyDiffuseAmbient},
                {"apply_back_shading", 18, applyBackShading},
                {"darkflame_with_point_light", 26, darkflameWithPoint},
            };
            selector.select(options, 5)->m_Program->Load(&buffer.current());
        } else {
            const ShaderSelector& selector = m_AfterReflectionShader;
            const ShaderSelector::OptionValue options[] = {
                {"use_gi_volumes_yoffset", 22, usesYOffset},
                {"use_texture_based_light", 23, usesTextureBasedLight},
                {"point_light_type", 16, pointLightType},
                {"sun_shading_type", 16, sunShadingType},
                {"apply_diffuse_ambient", 21, applyDiffuseAmbient},
                {"apply_back_shading", 18, applyBackShading},
            };
            selector.select(options, 6)->m_Program->Load(&buffer.current());
        }
    } else {
        if (useDarkFlame) {
            const ShaderSelector& selector = m_DarkFlameShader;
            const ShaderSelector::OptionValue options[] = {
                {"use_light_primitive", 19, useLightPrimitive},
                {"point_light_type", 16, pointLightType},
                {"sun_shading_type", 16, sunShadingType},
                {"apply_diffuse_ambient", 21, applyDiffuseAmbient},
                {"apply_back_shading", 18, applyBackShading},
                {"darkflame_with_point_light", 26, darkflameWithPoint},
            };
            selector.select(options, 6)->m_Program->Load(&buffer.current());
        } else {
            bool appliesCaustics = m_AppliesCaustics;
            bool asymmetric = m_HasAsymmetricFrustum;
            const ShaderSelector& selector = m_Shader;
            const ShaderSelector::OptionValue options[] = {
                {"light_culling_check_depth", 25, checksDepth},
                {"use_gi_volumes_yoffset", 22, usesYOffset},
                {"use_texture_based_light", 23, usesTextureBasedLight},
                {"apply_caustics", 14, appliesCaustics},
                {"use_asymmetric_frustum", 22, asymmetric},
                {"use_light_primitive", 19, useLightPrimitive},
                {"point_light_type", 16, pointLightType},
                {"sun_shading_type", 16, sunShadingType},
                {"apply_diffuse_ambient", 21, applyDiffuseAmbient},
                {"apply_back_shading", 18, applyBackShading},
                {"", 0, 0},
            };
            selector.select(options, 11)->m_Program->Load(&buffer.current());
        }
    }

    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Compute, address, 0x1f0);
    }
    // The index of the command buffer is read before each address (gpuAddress, returned by value).
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address = m_LightBuffer.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, stage, address, m_LightBuffer.m_Size);
    }
    bool hasParams = m_UsesTextureBasedLight || m_AppliesCaustics;
    if (hasParams) {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address = m_ParamBuffer.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(3, stage, address, m_ParamBuffer.m_Size);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address = m_LightListBuffer.gpuAddress();
        buffer.m_Buffers[current].SetUnorderedAccessBuffer(0, stage, address, m_LightListBuffer.m_Size);
    }
    {
        ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
        nn::gfx::GpuAddress address;
        materials->m_Buffer.getGpuAddress(&address);
        s32 current = buffer.m_Current;
        size_t size = materials->getSize();
        buffer.m_Buffers[current].SetUnorderedAccessBuffer(3, stage, address, size);
    }

    for (s32 i = 0; i < 3; i++) {
        buffer.current().SetTexture(i, nn::gfx::ShaderStage_Compute, gBufferSlots[i]);
        buffer.current().SetTextureAndSampler(i, nn::gfx::ShaderStage_Pixel, gBufferSlots[i], m_PointSampler.m_Slot);
    }
    buffer.current().SetTexture(4, nn::gfx::ShaderStage_Compute, depthSlot);
    buffer.current().SetTextureAndSampler(4, nn::gfx::ShaderStage_Pixel, depthSlot, m_PointSampler.m_Slot);
    if (m_CausticsSlot.IsValid()) {
        buffer.current().SetTextureAndSampler(24, stage, m_CausticsSlot, m_CausticsSampler.m_Slot);
    }

    {
        Renderer* target = m_Manager->m_Renderer;
        SceneDrawEvent ev = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, 0, &buffer};
        ev.m_Arg = 1;
        ev.m_Width = 12.0f;
        target->sendEvent(13, &ev);
    }

    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address = m_LightIndexBuffer.gpuAddress();
        buffer.m_Buffers[current].SetUnorderedAccessBuffer(1, stage, address, m_LightIndexBuffer.m_Size);
    }

    if (afterReflection) {
        const nn::gfx::ColorTargetView* targets[2];
        targets[0] = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->m_Colors[0]->m_Targets.get();
        targets[1] = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->m_Colors[1]->m_Targets.get();
        nn::gfx::DepthStencilView* depthTarget =
            std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthBuffer()->m_Targets.get();
        buffer.current().SetRenderTargets(2, targets, depthTarget);
        m_Manager->setScreenViewport(buffer);
        buffer.current().SetRasterizerState(&m_PrimitiveRasterizer);
        buffer.current().SetBlendState(&m_PrimitiveBlend);
        buffer.current().SetDepthStencilState(&m_PrimitiveDepthStencil);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    } else {
        buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute, imageSlot0);
        buffer.current().SetImage(1, nn::gfx::ShaderStage_Compute, imageSlot1);
        s32 tileCountX = (m_Manager->m_Width + TILE_SIZE - 1) / TILE_SIZE;
        s32 tileCountY = (m_Manager->m_Height + TILE_SIZE - 1) / TILE_SIZE;
        buffer.current().Dispatch(tileCountX, tileCountY, 1);
    }
}

// 0x710037e4c8
bool TileBasedObj::onEvent(s32 event, const void* arg) {
    bool ret = false;
    switch (event) {
    case 11:
        m_SkipsDraw = true;
        break;
    case 12: {
        CommandBuffer& buffer = *static_cast<const SceneDrawEvent*>(arg)->m_Buffer;
        s32 current = buffer.m_Current;
        nvnCommandBufferBarrier(buffer.m_NvnBuffers[current], NVN_BARRIER_ORDER_PRIMITIVES_BIT | 0x20);
        nn::gfx::CommandBuffer* cmd;
        {
            const nn::gfx::GpuAddress& addr = m_LightListBuffer.gpuAddress();
            cmd = &buffer.m_Buffers[current];
            cmd->SetUnorderedAccessBuffer(0, nn::gfx::ShaderStage_Pixel, addr, m_LightListBuffer.m_Size);
        }
        cmd->SetUnorderedAccessBuffer(1, nn::gfx::ShaderStage_Pixel, m_LightIndexBuffer.gpuAddress(),
                                      m_LightIndexBuffer.m_Size);
        ret = true;
        break;
    }
    case 15:
        m_HasReflection = true;
        if (*static_cast<const f32*>(arg) == 1.0f) {
            m_HasReflectionLight = true;
        }
        ret = true;
        break;
    case 0: {
        s32 width = (m_Manager->m_Width + 15) / 16;
        s32 height = (m_Manager->m_Height + 15) / 16;
        m_TileTexture.m_Texture->resize(width, height);
        ret = true;
        m_TileTexture.m_TextureSlot = m_TileTexture.m_Texture->getSlot();
        m_TileTexture.m_Width = width;
        m_TileTexture.m_Height = height;
        break;
    }
    }
    return ret;
}

// FAKE: the dark flame's archive made in a helper (no symbol): its three members are stored one by
// one, then the property and the name's 32 bytes as one block (main's order; an `{}` initialiser
// zeroes the archive's padding with them in one run).
static inline StartupParamArchive MakeArchive() {
    StartupParamArchive archive;
    archive.m_Property = nullptr;
    archive.m_Table = nullptr;
    archive.m_IsReading = false;
    return archive;
}

// 0x710037e6c0
void TileBasedObj::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_AppliesCaustics = false;
        m_SeaY = 200.0f;
        m_TenthLightDist = 1000.0f;
        m_CausticsLodMaxDist = 1000.0f;
        m_CausticsIntensity = 1.0f;
        m_CausticsAzimuth = 0.0f;
        m_CausticsAltitude = 90.0f;
        m_CausticsLightDist = 200.0f;
        m_CausticsTimeScale = 5.0f;
    }
    archive.pushPrefix("caustics");
    archive.exchange("applyCaustics", &m_AppliesCaustics, m_AppliesCaustics);
    if (m_AppliesCaustics) {
        archive.exchange("seaY", &m_SeaY, m_SeaY);
        archive.exchange("tenthLightDist", &m_TenthLightDist, m_TenthLightDist);
        archive.exchange("causticsLodMaxDist", &m_CausticsLodMaxDist, m_CausticsLodMaxDist);
        archive.exchange("causticsIntencity", &m_CausticsIntensity, m_CausticsIntensity);
        archive.exchange("causticsTimeScale", &m_CausticsTimeScale, m_CausticsTimeScale);
        archive.exchange("causticsAzimuth", &m_CausticsAzimuth, m_CausticsAzimuth);
        archive.exchange("causticsAltitude", &m_CausticsAltitude, m_CausticsAltitude);
        archive.exchange("causticsLightDist", &m_CausticsLightDist, m_CausticsLightDist);
    }
    archive.popPrefix();
    if (!archive.m_IsReading) {
        return;
    }

    // The dark flame comes from the start-up data, read through an archive of its own.
    struct {
        s32 kind;
        StartupParamArchive archive;
        fs::ArchiveProperties::Property* property;
        std::string name;
    } scope = {scene::StartupData::KIND_OTHER, MakeArchive(), nullptr, std::string()};
    StartupParamArchive& flame = scope.archive;
    // The look-up in a lambda of its own: main keeps its result above the scope on the stack.
    [&] {
        scene::StartupData::PropertyRef ref = scene::g_StartupData->getProperty(scope.kind, "dark_flame", 10, true);
        scope.property = ref.m_Property;
        scope.name = ref.m_Name;
        if (ref.m_Property != nullptr) {
            flame.m_Property = ref.m_Property;
            flame.m_Table = nullptr;
            flame.m_IsReading = true;
        }
    }();
    if (scope.property == nullptr) {
        return;
    }
    flame.exchange("H", &m_DarkFlameHSV[0], m_DarkFlameHSV[0]);
    flame.exchange("S", &m_DarkFlameHSV[1], m_DarkFlameHSV[1]);
    flame.exchange("V", &m_DarkFlameHSV[2], m_DarkFlameHSV[2]);
    flame.exchange("R", &m_DarkFlameRGB[0], m_DarkFlameRGB[0]);
    flame.exchange("G", &m_DarkFlameRGB[1], m_DarkFlameRGB[1]);
    flame.exchange("B", &m_DarkFlameRGB[2], m_DarkFlameRGB[2]);
    flame.pushPrefix("bright");
    flame.exchange("R", &m_BrightRGB[0], m_BrightRGB[0]);
    flame.exchange("G", &m_BrightRGB[1], m_BrightRGB[1]);
    flame.exchange("B", &m_BrightRGB[2], m_BrightRGB[2]);
    flame.exchange("intensity", &m_BrightIntensity, m_BrightIntensity);
    flame.popPrefix();
    flame.pushPrefix("weight");
    static const char* const GROUPS[2] = {"org", "spc"};
    for (s32 i = 0; i < 2; i++) {
        // The groups' push and pop, and the last pop, written out with plain reads of the table (main
        // skips the next push or pop after a pop that found no table; StartupParamArchive's reread it).
        if (fs::ArchiveProperties::Property* property = flame.m_Property) {
            property->pushPrefix(GROUPS[i]);
        } else if (ParamTable* table = flame.m_Table) {
            table->m_Prefix.append(GROUPS[i]);
            table->m_Prefix.append("/");
        }
        flame.exchange("H", &m_WeightH[i], m_WeightH[i]);
        flame.exchange("S", &m_WeightS[i], m_WeightS[i]);
        flame.exchange("V", &m_WeightV[i], m_WeightV[i]);
        flame.exchange("R", &m_WeightR[i], m_WeightR[i]);
        flame.exchange("G", &m_WeightG[i], m_WeightG[i]);
        flame.exchange("B", &m_WeightB[i], m_WeightB[i]);
        if (fs::ArchiveProperties::Property* property = flame.m_Property) {
            std::string& prefix = property->m_Prefix;
            size_t pos = prefix.find_last_of("/", prefix.size() - 2);
            if (pos != std::string::npos) {
                prefix.erase(pos + 1);
            }
        } else if (ParamTable* table = flame.m_Table) {
            std::string& prefix = table->m_Prefix;
            size_t pos = prefix.find_last_of("/", prefix.size() - 2);
            if (pos != std::string::npos) {
                prefix.erase(pos + 1);
            }
        }
    }
    if (fs::ArchiveProperties::Property* property = flame.m_Property) {
        std::string& prefix = property->m_Prefix;
        size_t pos = prefix.find_last_of("/", prefix.size() - 2);
        if (pos != std::string::npos) {
            prefix.erase(pos + 1);
        }
    } else if (ParamTable* table = flame.m_Table) {
        std::string& prefix = table->m_Prefix;
        size_t pos = prefix.find_last_of("/", prefix.size() - 2);
        if (pos != std::string::npos) {
            prefix.erase(pos + 1);
        }
    }
}

}  // namespace gfx
