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

extern "C" {
extern void (*pfnc_nvnCommandBufferSetConservativeRasterEnable)(NVNcommandBuffer* commandBuffer,
                                                                 NVNboolean enable);  // 0x7102502158
extern void (*pfnc_nvnCommandBufferSetConservativeRasterDilate)(NVNcommandBuffer* commandBuffer,
                                                                 float dilate);       // 0x7102502160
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

// 0x710037c1fc
// TODO (4472 bytes, not matched): the lamp records are only partly written. Main also fills
// LightRecord::m_Falloff (from the radii and, for spots, sinf/cosf of half the cone angles,
// 0x7100ac09e0 and 0x7100abffb0), the type, matrix slot and the +0xc8/+0xd6/+0xd8 values, copies
// the matrix of each lamp with m_UsesMatrix into LmtxCaustics (slots cycling 1-4), and after the
// constants writes one cone instance per visible spot (at most MAX_PRIMITIVES; scale from the
// outer radius and cone angle, rotated from -y to the spot's direction, at its position) into
// m_PrimitiveBuffer when m_UsesLightPrimitive and the renderer's first startup switch are set.
void TileBasedObj::calcPost() {
    m_LightCount = 0;
    m_BackShadingLightCount = 0;
    m_HasSpotLights = false;
    m_HasAltFalloffLights = false;
    m_HasPlainFalloffLights = false;

    f32 lightScale;
    f32 lightReference;
    bool hasProbes;
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        if (probes->m_Header != nullptr) {
            const GridLightProbe::Header* header = probes->getSunHeader();
            lightScale = header->m_LightScale;
            lightReference = header->m_LightReference;
            hasProbes = true;
        } else {
            lightScale = 1.0f;
            lightReference = 160.0f;
            hasProbes = false;
        }
    }
    Renderer* renderer = m_Manager->m_Renderer;
    if (renderer->m_StartupSwitches[0]) {
        LightRecord* records = static_cast<LightRecord*>(
            m_LightListBuffer.m_Buffers[m_LightListBuffer.m_Current].m_Buffer.Map());
        LmtxCaustics* matrices = static_cast<LmtxCaustics*>(
            m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map());
        s32 matrixSlot = 0;
        f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
        f32 invRef = 1.0f / lightReference;
        for (s32 pass = 0; pass < 2; pass++) {
            bool isSpotPass = (pass == 0);
            bool isPointPass = (pass == 1);
            for (const std::shared_ptr<LightGroup>& group : renderer->m_LightGroups) {
                if (!group->m_IsEnabled) {
                    continue;
                }
                size_t lightCount = group->m_Lights.size();
                for (size_t i = 0; i < lightCount; i++) {
                    const std::shared_ptr<LightInfo>& light = group->m_Lights[i];
                    if (!light->m_Visible || !(light->m_IntensitySubMul > 0.0f) || !(light->m_Intensity > 0.0f) ||
                        !(light->m_AnimIntensity > 0.0f)) {
                        continue;
                    }
                    LightRecord& record = records[m_LightCount];
                    record.m_ShadowType = static_cast<u32>(light->m_BoneIndex) < 2 ? light->m_BoneIndex + 1 : 3;
                    record.m_MatrixSlot = 0;
                    if (light->m_UsesMatrix != 0) {
                        m_UsesTextureBasedLight = true;
                        matrixSlot = matrixSlot > 3 ? ((matrixSlot + 1) & 3) + 1 : matrixSlot + 1;
                        record.m_MatrixSlot = matrixSlot;
                        nn::util::MatrixRowMajor4x3fType m = light->m_Matrix;
                        m._m.val[3] = nn::util::neon::VectorZero();
                        nn::util::MatrixStore(
                            reinterpret_cast<nn::util::FloatColumnMajor4x3*>(matrices->m_LightMatrices[matrixSlot - 1]),
                            m);
                    }
                    record.m_ParamC8 = light->m_Param5Tenths;
                    record.m_ParamD6 = light->m_ParamD6;
                    float32x4_t color = light->m_Color._v;
                    if ((hasProbes || light->m_ScaleWithoutProbes) && light->m_ScalesWithProbes) {
                        color = vmulq_n_f32(nn::util::neon::VectorMaskW(vmulq_n_f32(color, invRef)), lightScale);
                    }
                    f32 altMode;
                    if (light->m_ParamD8 != 0) {
                        m_HasAltFalloffLights = true;
                        altMode = 1.0f;
                    } else {
                        altMode = 0.0f;
                        m_HasPlainFalloffLights = true;
                    }
                    if (light->m_Type == LightInfo::TYPE_POINT) {
                        if (!isPointPass) {
                            continue;
                        }
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Direction), nn::util::Vector4f::ConstantZero._v);
                        f32 diffuse = light->m_DiffuseOff ? 0.0f : 1.0f;
                        f32 outerRadius;
                        if (light->m_RadiusScale) {
                            f32 maxOuter = (light->m_Type == LightInfo::TYPE_SPOT) ? 1000.0f : 200.0f;
                            f32 v = std::max(light->m_OuterRadius * light->m_RadiusScaleFactor, 0.02f);
                            outerRadius = v > maxOuter ? maxOuter : v;
                        } else {
                            outerRadius = light->m_OuterRadius;
                        }
                        f32 scale = light->m_IntensitySubMul * light->m_Intensity * light->m_AnimIntensity;
                        float32x4_t scaledColor = vmulq_n_f32(vmulq_n_f32(color, scale), nn::util::FloatPi);
                        float32x4_t diffColor = vmulq_n_f32(scaledColor, diffuse);
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Color),
                                  nn::util::neon::VectorSet(vgetq_lane_f32(diffColor, 0), vgetq_lane_f32(diffColor, 1),
                                                            vgetq_lane_f32(diffColor, 2), outerRadius));

                        f32 back = light->m_ApplyBackSurface ? 1.0f : 0.0f;
                        f32 backFlag = light->m_BackFlag ? 1.0f : 0.0f;
                        float32x4_t backColor = vmulq_n_f32(scaledColor, back);
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_BackColor),
                                  nn::util::neon::VectorSet(vgetq_lane_f32(backColor, 0), vgetq_lane_f32(backColor, 1),
                                                            vgetq_lane_f32(backColor, 2), backFlag));

                        if (light->m_ApplyBackSurface) {
                            m_BackShadingLightCount++;
                        }

                        f32 innerRadius = light->m_InnerRadius;
                        if (light->m_RadiusScale) {
                            f32 maxOuter = (light->m_Type == LightInfo::TYPE_SPOT) ? 1000.0f : 200.0f;
                            f32 vo = std::max(light->m_OuterRadius * light->m_RadiusScaleFactor, 0.02f);
                            f32 maxInner = (vo > maxOuter ? maxOuter : vo) - 0.01f;
                            f32 vi = std::max(innerRadius * light->m_RadiusScaleFactor, 0.01f);
                            innerRadius = vi > maxInner ? maxInner : vi;
                        }
                        f32 invInner = innerRadius > 0.0f ? 1.0f / innerRadius : 1.0f;
                        float32x4_t pos = light->m_Position._v;
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Position),
                                  nn::util::neon::VectorSet(vgetq_lane_f32(pos, 0), vgetq_lane_f32(pos, 1),
                                                            vgetq_lane_f32(pos, 2), invInner));

                        f32 outerR2 = light->m_OuterRadius;
                        if (light->m_RadiusScale) {
                            f32 maxOuter = (light->m_Type == LightInfo::TYPE_SPOT) ? 1000.0f : 200.0f;
                            f32 v = std::max(outerR2 * light->m_RadiusScaleFactor, 0.02f);
                            outerR2 = v > maxOuter ? maxOuter : v;
                        }
                        f32 innerR2 = light->m_InnerRadius;
                        if (light->m_RadiusScale) {
                            f32 maxOuter = (light->m_Type == LightInfo::TYPE_SPOT) ? 1000.0f : 200.0f;
                            f32 vo = std::max(light->m_OuterRadius * light->m_RadiusScaleFactor, 0.02f);
                            f32 maxInner = (vo > maxOuter ? maxOuter : vo) - 0.01f;
                            f32 vi = std::max(innerR2 * light->m_RadiusScaleFactor, 0.01f);
                            innerR2 = vi > maxInner ? maxInner : vi;
                        }
                        f32 falloff = 1.0f / ((invInner * invInner) * (outerR2 * outerR2) + 1.0f);
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Falloff),
                                  nn::util::neon::VectorSetLanes(innerR2, falloff, 0.0f));
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Extra),
                                  nn::util::neon::VectorSetLanes(light->m_ShaderParams[0], light->m_ShaderParams[1],
                                                                 altMode));
                    } else if (light->m_Type == LightInfo::TYPE_SPOT) {
                        if (!isSpotPass) {
                            continue;
                        }
                        m_HasSpotLights = true;
                        f32 halfOuter = degToRad * light->m_OuterConeAngle * 0.5f;
                        f32 outerCos = std::cos(halfOuter);
                        f32 halfInner = degToRad * light->m_InnerConeAngle * 0.5f;
                        f32 innerCos = std::cos(halfInner);
                        float32x4_t dir = nn::util::neon::VectorNegate(light->m_Direction._v);
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Direction),
                                  nn::util::neon::VectorSet(vgetq_lane_f32(dir, 0), vgetq_lane_f32(dir, 1),
                                                            vgetq_lane_f32(dir, 2), 1.0f));
                        f32 outerRadius;
                        if (light->m_RadiusScale) {
                            f32 maxOuter = (light->m_Type == LightInfo::TYPE_SPOT) ? 1000.0f : 200.0f;
                            f32 v = std::max(light->m_OuterRadius * light->m_RadiusScaleFactor, 0.02f);
                            outerRadius = v > maxOuter ? maxOuter : v;
                        } else {
                            outerRadius = light->m_OuterRadius;
                        }
                        f32 coneDiam = outerRadius * std::tan(halfOuter) * 2.0f;
                        f32 spotCone = (coneDiam / std::sin(degToRad * light->m_OuterConeAngle)) * 0.5f;

                        f32 scale = light->m_IntensitySubMul * light->m_Intensity * light->m_AnimIntensity;
                        float32x4_t scaledColor = vmulq_n_f32(vmulq_n_f32(color, scale), nn::util::FloatPi);
                        f32 diffuse = light->m_DiffuseOff ? 0.0f : 1.0f;
                        float32x4_t diffColor = vmulq_n_f32(scaledColor, diffuse);
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Color),
                                  nn::util::neon::VectorSet(vgetq_lane_f32(diffColor, 0), vgetq_lane_f32(diffColor, 1),
                                                            vgetq_lane_f32(diffColor, 2), spotCone));

                        f32 back = light->m_ApplyBackSurface ? 1.0f : 0.0f;
                        f32 backFlag = light->m_BackFlag ? 1.0f : 0.0f;
                        float32x4_t backColor = vmulq_n_f32(scaledColor, back);
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_BackColor),
                                  nn::util::neon::VectorSet(vgetq_lane_f32(backColor, 0), vgetq_lane_f32(backColor, 1),
                                                            vgetq_lane_f32(backColor, 2), backFlag));

                        if (light->m_ApplyBackSurface) {
                            m_BackShadingLightCount++;
                        }

                        f32 innerRadius = light->m_InnerRadius;
                        if (light->m_RadiusScale) {
                            f32 maxOuter = (light->m_Type == LightInfo::TYPE_SPOT) ? 1000.0f : 200.0f;
                            f32 vo = std::max(light->m_OuterRadius * light->m_RadiusScaleFactor, 0.02f);
                            f32 maxInner = (vo > maxOuter ? maxOuter : vo) - 0.01f;
                            f32 vi = std::max(innerRadius * light->m_RadiusScaleFactor, 0.01f);
                            innerRadius = vi > maxInner ? maxInner : vi;
                        }
                        f32 invInner = innerRadius > 0.0f ? 1.0f / innerRadius : 1.0f;
                        float32x4_t pos = light->m_Position._v;
                        vst1q_f32(reinterpret_cast<f32*>(&record.m_Position),
                                  nn::util::neon::VectorSet(vgetq_lane_f32(pos, 0), vgetq_lane_f32(pos, 1),
                                                            vgetq_lane_f32(pos, 2), invInner));

                        f32 innerR2 = light->m_InnerRadius;
                        f32 outerR2;
                        f32 invInner2;
                        if (light->m_RadiusScale) {
                            f32 maxOuter = (light->m_Type == LightInfo::TYPE_SPOT) ? 1000.0f : 200.0f;
                            f32 vo = std::max(light->m_OuterRadius * light->m_RadiusScaleFactor, 0.02f);
                            outerR2 = vo > maxOuter ? maxOuter : vo;
                            f32 vi = std::max(innerR2 * light->m_RadiusScaleFactor, 0.01f);
                            f32 maxInner = outerR2 - 0.01f;
                            innerR2 = vi > maxInner ? maxInner : vi;
                            invInner2 = innerR2 > 0.0f ? 1.0f / innerR2 : 1.0f;
                        } else {
                            invInner2 = innerR2 > 0.0f ? 1.0f / innerR2 : 1.0f;
                            outerR2 = light->m_OuterRadius;
                        }
                        f32 falloff = 1.0f / ((invInner2 * invInner2) * (outerR2 * outerR2) + 1.0f);
                        record.m_Falloff = {innerR2, falloff, innerCos, outerCos};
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
        m_LightListBuffer.unmap();
    }

    // The pass's constants: the lamp count and the dark flame's colour.
    TileConstants* constants = static_cast<TileConstants*>(m_LightBuffer.m_Buffers[m_LightBuffer.m_Current].m_Buffer.Map());
    constants->m_LightCount = m_LightCount;
    constants->m_Reserved0c = 0;
    constants->m_DarkFlameHSV = *reinterpret_cast<const nn::util::Float4*>(m_DarkFlameHSV);
    constants->m_DarkFlameRGB = *reinterpret_cast<const nn::util::Float4*>(m_DarkFlameRGB);
    const s32* weights[6] = {m_WeightH, m_WeightS, m_WeightV, m_WeightR, m_WeightG, m_WeightB};
    for (s32 i = 0; i < 6; i++) {
        const s32* weight = weights[i];
        s32 sum = weight[0] + weight[1];
        nn::util::Float4& out = constants->m_Weights[i];
        if (sum >= 1) {
            f32 inv = 1.0f / sum;
            out = {inv * weight[0], inv * weight[1], inv * weight[2], 0.0f};
        } else {
            out = {0.5f, 0.5f, 0.0f, 0.0f};
        }
    }
    constants->m_Bright = *reinterpret_cast<const nn::util::Float4*>(m_BrightRGB);
    m_LightBuffer.unmap();

    if (m_UsesLightPrimitive) {
        m_PrimitiveCount = 0;
        if (renderer->m_StartupSwitches[0]) {
            PrimitiveMatrices* prims = static_cast<PrimitiveMatrices*>(
                m_PrimitiveBuffer.m_Buffers[m_PrimitiveBuffer.m_Current].m_Buffer.Map());
            f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
            for (const std::shared_ptr<LightGroup>& group : renderer->m_LightGroups) {
                if (!group->m_IsEnabled) {
                    continue;
                }
                size_t lightCount = group->m_Lights.size();
                for (size_t i = 0; i < lightCount; i++) {
                    const std::shared_ptr<LightInfo>& light = group->m_Lights[i];
                    if (!light->m_Visible || !(light->m_IntensitySubMul > 0.0f) || !(light->m_Intensity > 0.0f) ||
                        !(light->m_AnimIntensity > 0.0f) || light->m_Type != LightInfo::TYPE_SPOT) {
                        continue;
                    }
                    f32 outerRadius = light->m_OuterRadius;
                    if (light->m_RadiusScale) {
                        outerRadius = std::min(std::max(outerRadius * light->m_RadiusScaleFactor, 0.02f), 1000.0f);
                    }
                    f32 coneRadius = outerRadius * std::tan(degToRad * light->m_OuterConeAngle * 0.5f);
                    if (m_PrimitiveCount <= MAX_PRIMITIVES - 1) {
                        math::Mtx43 scale = math::Mtx43::MakeScale(math::Vec3(coneRadius, outerRadius, coneRadius));
                        math::Quat q(nn::util::neon::QuaternionMakeVectorRotation(
                            nn::util::neon::VectorSet(0.0f, -1.0f, 0.0f, 0.0f), light->m_Direction._v));
                        math::Mtx43 rot;
                        rot.SetRotate(q);
                        math::Mtx43 mtx = scale * rot;
                        mtx._m.val[3] = vaddq_f32(vmulq_n_f32(light->m_Direction._v, outerRadius), light->m_Position._v);
                        nn::util::MatrixStore(
                            reinterpret_cast<nn::util::FloatColumnMajor4x3*>(prims->m_Matrices[m_PrimitiveCount]), mtx);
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

// 0x710037d374
void TileBasedObj::draw(CommandBuffer& buffer) {
    drawEx(buffer, false);
}

// 0x710037d37c
__attribute__((noinline)) void TileBasedObj::drawEx(CommandBuffer& buffer, bool afterReflection) {
    nn::gfx::ShaderStage stage = afterReflection ? nn::gfx::ShaderStage_Pixel : nn::gfx::ShaderStage_Compute;
    Renderer* renderer = m_Manager->m_Renderer;

    if (!afterReflection && m_UsesLightPrimitive && m_PrimitiveCount > 0) {
        buffer.current().ClearColor(m_TileTexture.m_Texture->m_Targets.get(), 0.0f, 0.0f, 0.0f, 1.0f,
                                    nullptr);
        nvnCommandBufferBarrier(buffer.currentNvn(),
                                NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT |
                                    NVN_BARRIER_INVALIDATE_SHADER_BIT);
        m_TileTexture.setRenderTarget(buffer, true);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetVertexState(&m_VertexLayout.m_State);

        nn::gfx::GpuAddress camAddr;
        m_Camera->m_Uniform.getGpuAddress(&camAddr);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, 0x1f0);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, 0x1f0);

        nn::gfx::GpuAddress primAddr;
        m_PrimitiveBuffer.getGpuAddress(&primAddr);
        buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, primAddr, 0x600);
        buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, primAddr, 0x600);

        if (m_PrimitiveCount > 0) {
            m_PrimitiveShader->load(buffer.current());
            nn::gfx::GpuAddress vtxAddr;
            m_VertexBuffer.GetGpuAddress(&vtxAddr);
            buffer.current().SetVertexBuffer(0, vtxAddr, m_Primitives->GetVertexStride(),
                                             m_Primitives->GetVertexBufferSize());
            nn::gfx::GpuAddress idxAddr;
            m_IndexBuffer.GetGpuAddress(&idxAddr);

            if (m_PrimitiveFlag0) {
                pfnc_nvnCommandBufferSetConservativeRasterEnable(buffer.currentNvn(), 1);
                if (!m_PrimitiveFlag1) {
                    pfnc_nvnCommandBufferSetConservativeRasterDilate(buffer.currentNvn(), 0.1f);
                    m_PrimitiveFlag1 = true;
                }
            }
            buffer.current().DrawIndexed(m_Primitives->GetPrimitiveTopology(), m_Primitives->GetIndexFormat(),
                                         idxAddr, m_Primitives->GetIndexCount(), 0, m_PrimitiveCount, 0);
            if (m_PrimitiveFlag0) {
                pfnc_nvnCommandBufferSetConservativeRasterEnable(buffer.currentNvn(), 0);
            }
        }
        nvnCommandBufferBarrier(buffer.currentNvn(),
                                NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_ORDER_FRAGMENTS_BIT |
                                    NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        buffer.current().SetTextureAndSampler(26, nn::gfx::ShaderStage_Compute, m_TileTexture.m_TextureSlot,
                                              m_TileTexture.m_SamplerSlot);
    }

    nn::gfx::DescriptorSlot albedoSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Colors[0]->getSlot();
    nn::gfx::DescriptorSlot normalSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Colors[1]->getSlot();
    nn::gfx::DescriptorSlot materialSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Colors[2]->getSlot();
    nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthBuffer()->getSlot();
    ColorBuffer* sceneColor0 = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->m_Colors[0].get();
    nn::gfx::DescriptorSlot sceneColor0Slot = sceneColor0->getImageSlot(0);
    ColorBuffer* sceneColor1 = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->m_Colors[1].get();
    nn::gfx::DescriptorSlot sceneColor1Slot = sceneColor1->getImageSlot(0);

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT |
                                NVN_BARRIER_INVALIDATE_SHADER_BIT);

    bool useDarkFlame = renderer->m_EnablesDarkFlame;
    bool useBakedSun = !renderer->m_ManualSunEnable;
    u32 useGiYOffset = *reinterpret_cast<const u8*>(
        reinterpret_cast<const u8*>(std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes).get()) + 0x110);

    s32 pointLightType = m_HasSpotLights ? 1 : 2;
    if (m_LightCount < 1) {
        pointLightType = 0;
    }

    bool darkflameWithPoint = m_HasPlainFalloffLights;
    if (afterReflection) {
        useDarkFlame = useDarkFlame && darkflameWithPoint;
        if (useDarkFlame && !darkflameWithPoint) {
            pointLightType = 0;
        }
    }

    const LightInfo* sun = useBakedSun ? renderer->m_BakeSunLight.m_Handle.m_Light : renderer->m_GlobalLight.m_Handle.m_Light;
    f32 sunScaleX = useBakedSun ? vgetq_lane_f32(renderer->m_SunColorScale._v, 0) : 1.0f;
    f32 sunScaleY = useBakedSun ? vgetq_lane_f32(renderer->m_SunColorScale._v, 1) : 1.0f;
    f32 sunScaleZ = useBakedSun ? vgetq_lane_f32(renderer->m_SunColorScale._v, 2) : 1.0f;
    s32 sunShadingType = 0;
    if (vgetq_lane_f32(sun->m_Color._v, 0) * sunScaleX != vgetq_lane_f32(nn::util::Vector3f::ConstantZero._v, 0) ||
        vgetq_lane_f32(sun->m_Color._v, 1) * sunScaleY != vgetq_lane_f32(nn::util::Vector3f::ConstantZero._v, 1) ||
        vgetq_lane_f32(sun->m_Color._v, 2) * sunScaleZ != vgetq_lane_f32(nn::util::Vector3f::ConstantZero._v, 2)) {
        sunShadingType = afterReflection ? 2 : 1;
    }

    const LightInfo* diffuse = renderer->m_DiffuseAmbientLight.m_Handle.m_Light;
    s32 applyDiffuseAmbient =
        (vgetq_lane_f32(diffuse->m_Color._v, 0) != vgetq_lane_f32(nn::util::Vector3f::ConstantZero._v, 0) ||
         vgetq_lane_f32(diffuse->m_Color._v, 1) != vgetq_lane_f32(nn::util::Vector3f::ConstantZero._v, 1) ||
         vgetq_lane_f32(diffuse->m_Color._v, 2) != vgetq_lane_f32(nn::util::Vector3f::ConstantZero._v, 2))
            ? 1
            : 0;
    s32 applyBackShading = m_BackShadingLightCount > 0 ? 1 : 0;

    const std::shared_ptr<Shader>* shader;
    if (!afterReflection) {
        s32 useLightPrim = (m_UsesLightPrimitive && m_PrimitiveCount > 0) ? 1 : 0;
        if (!useDarkFlame) {
            const ShaderSelector::OptionValue options[11] = {
                {"light_culling_check_depth", 25, static_cast<s32>(m_DrawsDepthFirst)},
                {"use_gi_volumes_yoffset", 22, static_cast<s32>(useGiYOffset)},
                {"use_texture_based_light", 23, static_cast<s32>(m_UsesTextureBasedLight)},
                {"apply_caustics", 14, static_cast<s32>(m_AppliesCaustics)},
                {"use_asymmetric_frustum", 22, static_cast<s32>(m_HasAsymmetricFrustum)},
                {"use_light_primitive", 19, useLightPrim},
                {"point_light_type", 16, pointLightType},
                {"sun_shading_type", 16, sunShadingType},
                {"apply_diffuse_ambient", 21, applyDiffuseAmbient},
                {"apply_back_shading", 18, applyBackShading},
                {"", 0, 0},
            };
            shader = &m_Shader.select(options, 11);
        } else {
            const ShaderSelector::OptionValue options[6] = {
                {"use_light_primitive", 19, useLightPrim},
                {"point_light_type", 16, pointLightType},
                {"sun_shading_type", 16, sunShadingType},
                {"apply_diffuse_ambient", 21, applyDiffuseAmbient},
                {"apply_back_shading", 18, applyBackShading},
                {"darkflame_with_point_light", 26, static_cast<s32>(darkflameWithPoint)},
            };
            shader = &m_DarkFlameShader.select(options, 6);
        }
    } else {
        if (!useDarkFlame) {
            const ShaderSelector::OptionValue options[6] = {
                {"use_gi_volumes_yoffset", 22, static_cast<s32>(useGiYOffset)},
                {"use_texture_based_light", 23, static_cast<s32>(m_UsesTextureBasedLight)},
                {"point_light_type", 16, pointLightType},
                {"sun_shading_type", 16, sunShadingType},
                {"apply_diffuse_ambient", 21, applyDiffuseAmbient},
                {"apply_back_shading", 18, applyBackShading},
            };
            shader = &m_AfterReflectionShader.select(options, 6);
        } else {
            const ShaderSelector::OptionValue options[5] = {
                {"point_light_type", 16, pointLightType},
                {"sun_shading_type", 16, sunShadingType},
                {"apply_diffuse_ambient", 21, applyDiffuseAmbient},
                {"apply_back_shading", 18, applyBackShading},
                {"darkflame_with_point_light", 26, static_cast<s32>(darkflameWithPoint)},
            };
            shader = &m_DarkFlameAfterReflectionShader.select(options, 5);
        }
    }

    (*shader)->load(buffer.current());

    nn::gfx::GpuAddress camAddr;
    m_Camera->m_Uniform.getGpuAddress(&camAddr);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Compute, camAddr, 0x1f0);

    nn::gfx::GpuAddress lightAddr;
    m_LightBuffer.getGpuAddress(&lightAddr);
    buffer.current().SetConstantBuffer(4, stage, lightAddr, m_LightBuffer.m_Size);

    if (m_UsesTextureBasedLight || m_AppliesCaustics) {
        nn::gfx::GpuAddress paramAddr;
        m_ParamBuffer.getGpuAddress(&paramAddr);
        buffer.current().SetConstantBuffer(3, stage, paramAddr, m_ParamBuffer.m_Size);
    }

    nn::gfx::GpuAddress listAddr;
    m_LightListBuffer.getGpuAddress(&listAddr);
    buffer.current().SetUnorderedAccessBuffer(0, stage, listAddr, m_LightListBuffer.m_Size);

    ExtraMaterials* extraMaterials = m_Manager->m_Renderer->m_ExtraMaterials.get();
    nn::gfx::GpuAddress extraAddr;
    extraMaterials->m_Buffer.getGpuAddress(&extraAddr);
    buffer.current().SetUnorderedAccessBuffer(3, stage, extraAddr, extraMaterials->getSize());

    buffer.current().SetTexture(0, nn::gfx::ShaderStage_Compute, albedoSlot);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, albedoSlot, m_PointSampler.m_Slot);
    buffer.current().SetTexture(1, nn::gfx::ShaderStage_Compute, normalSlot);
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, normalSlot, m_PointSampler.m_Slot);
    buffer.current().SetTexture(2, nn::gfx::ShaderStage_Compute, materialSlot);
    buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, materialSlot, m_PointSampler.m_Slot);
    buffer.current().SetTexture(4, nn::gfx::ShaderStage_Compute, depthSlot);
    buffer.current().SetTextureAndSampler(4, nn::gfx::ShaderStage_Pixel, depthSlot, m_PointSampler.m_Slot);
    if (m_CausticsSlot.IsValid()) {
        buffer.current().SetTextureAndSampler(24, stage, m_CausticsSlot, m_CausticsSampler.m_Slot);
    }

    {
        SceneDrawEvent ev;
        ev.m_Width = 12.0f;
        ev.m_Arg = 1;
        ev.m_Buffer = &buffer;
        m_Manager->m_Renderer->sendEvent(13, &ev);
    }

    nn::gfx::GpuAddress indexAddr;
    m_LightIndexBuffer.getGpuAddress(&indexAddr);
    buffer.current().SetUnorderedAccessBuffer(1, stage, indexAddr, m_LightIndexBuffer.m_Size);

    if (!afterReflection) {
        buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute, sceneColor0Slot);
        buffer.current().SetImage(1, nn::gfx::ShaderStage_Compute, sceneColor1Slot);
        buffer.current().Dispatch((m_Manager->m_Width + 15) / 16, (m_Manager->m_Height + 15) / 16, 1);
    } else {
        const nn::gfx::ColorTargetView* targets[2] = {sceneColor0->m_Targets.get(), sceneColor1->m_Targets.get()};
        nn::gfx::DepthStencilView* depthTarget = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthTarget();
        buffer.current().SetRenderTargets(2, targets, depthTarget);
        m_Manager->setScreenViewport(buffer);
        buffer.current().SetRasterizerState(&m_PrimitiveRasterizer);
        buffer.current().SetBlendState(&m_PrimitiveBlend);
        buffer.current().SetDepthStencilState(&m_PrimitiveDepthStencil);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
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

// FAKE: the dark flame's archive made in a helper (no symbol, docs/FAKES.md): its three members are
// stored one by one, then the property and the name's 32 bytes as one block (main's order; an `{}`
// initialiser zeroes the archive's padding with them in one run).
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
