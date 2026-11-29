// gfx::TileBasedObj.

#include "gfx/tile_based_obj.h"

#include <cfloat>
#include <cmath>

#include "gfx/camera.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "nn/gfx/gfx_Nvn.h"
#include "scene/startup_data.h"

namespace gfx {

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
    m_Shaders[0].initialize("lighting", 8, "tile_based");
    m_Shaders[1].initialize("lighting", 8, "tile_based_after_reflection");
    m_Shaders[2].initialize("lighting", 8, "tile_based_darkflame");
    m_Shaders[3].initialize("lighting", 8, "tile_based_darkflame_after_reflection");

    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_LightBuffer.initialize(memory, 0xa0);
    m_LightBuffer.zero();
    m_ParamBuffer.initialize(memory, 0xf0);
    m_ParamBuffer.zero();
    // TODO: main fills m_ParamBuffer through lambda $_1 (0x710037f09c: four identity matrices,
    // the caustics direction (0, 1, 0)), zeroes the 0xe000-byte lamp list and fills the
    // 0xff0000-byte index lists with 0xff through $_2 (0x710037f1cc); the storage buffers' sizes
    // and flags here are stand-ins.
    m_LightListBuffer.initialize(memory, sizeof(LmtxCaustics), 0x40);
    m_LightListBuffer.fill<LmtxCaustics>([](LmtxCaustics* caustics) { *caustics = LmtxCaustics(); });
    m_LightIndexBuffer.initialize(memory, sizeof(OutLightIndices), 0x40);
    m_LightIndexBuffer.fill<OutLightIndices>([](OutLightIndices* indices) { *indices = OutLightIndices(); });

    m_CausticsSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
    });

    m_PrimitiveShader = std::make_shared<Shader>("lighting", "tile_primitive");
    m_PrimitiveShader->selectProgram();
    // TODO: the vertex and index buffers of the light primitive (0x710037b060-0x710037b3c0),
    // then its vertex layout, blend, depth-stencil and rasterizer states (_initializeLightPrimitive's
    // lambdas $_0 and $_4) and those of _initializeAfterReflection ($_5, $_6).
    m_TileTexture.initialize((m_Manager->m_Width + 15) / 16, (m_Manager->m_Height + 15) / 16,
                             nn::gfx::ImageFormat_R32_G32_Float, nullptr);
    m_VertexLayout.addAttribute(0, nn::gfx::AttributeFormat_32_32_32_Float);
    m_VertexLayout.initialize(sizeof(f32) * 3);
    util::InitializeBlendState(&m_PrimitiveBlend, 1, 1, 0xf, false, &m_Finalizer);
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint); },
        &m_Finalizer);
}

// 0x710037b764
TileBasedObj::~TileBasedObj() {
    m_LightBuffer.finalize();
    m_LightListBuffer.finalize();
    m_LightIndexBuffer.finalize();
    m_ParamBuffer.finalize();
    m_CausticsSampler.finalize();
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_Rasterizer.Finalize(device);
    m_DepthStencil.Finalize(device);
    m_VertexLayout.m_State.Finalize(device);
    util::FinalizeBlendState(&m_Blend);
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
    m_PrimitiveBuffer.m_Current ^= 1;
    m_UsesTextureBasedLight = false;
    m_HasReflection = false;
    m_LightListBuffer.m_Current ^= 1;
    m_LightIndexBuffer.m_Current ^= 1;

    m_ParamBuffer.m_Current ^= 1;
    // An off-centre projection needs the asymmetric frustum variation.
    const math::Mtx44& proj = m_Camera->m_ProjMtx;
    m_HasAsymmetricFrustum = !(std::fabs(proj._m.val[2][0]) < FLT_EPSILON && std::fabs(proj._m.val[2][1]) < FLT_EPSILON);
    Renderer* renderer = m_Manager->m_Renderer;
    bool depthFirst = (renderer->m_DepthPrepassFlags >> 2) & 1;
    m_DrawsDepthFirst = depthFirst;
    m_DrawsDepthFirst = renderer->m_EnablesDepthPrepass ? depthFirst : false;

    TileParams* params = static_cast<TileParams*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].Map());
    if (params == nullptr) {
        return;
    }
    CausticsParams* caustics = &params->m_Caustics;
    caustics->m_SeaY = m_SeaY;
    caustics->m_InvTenthLightDist = 1.0f / (m_TenthLightDist + 1e-05f);
    caustics->m_InvLodMaxDist = 1.0f / (m_CausticsLodMaxDist + 1e-05f);
    caustics->m_Intensity = m_CausticsIntensity;
    m_CausticsDirection = CalcLightDirection(m_CausticsAzimuth, m_CausticsAltitude);
    nn::util::VectorStore(&caustics->m_Direction, m_CausticsDirection);
    caustics->m_LightDist = m_CausticsLightDist;
    caustics->m_Reserved[0] = 0.0f;
    caustics->m_Reserved[1] = 0.0f;
    caustics->m_Reserved[2] = 0.0f;
    caustics->m_TimeScale = m_CausticsTimeScale;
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

    // Lamps in scene units are brought to the probes' brightness: x light scale / reference of
    // the probe header (1 / 160 without probes).
    f32 lightScale = 1.0f;
    f32 lightReference = 160.0f;
    bool hasProbes = false;
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        if (probes->m_Header != nullptr) {
            const GridLightProbe::Header* header = probes->getSunHeader();
            lightScale = header->m_LightScale;
            lightReference = header->m_LightReference;
            hasProbes = true;
        }
    }
    Renderer* renderer = m_Manager->m_Renderer;
    if (renderer->m_StartupSwitches[0]) {
        LightRecord* records = static_cast<LightRecord*>(
            m_LightListBuffer.m_Buffers[m_LightListBuffer.m_Current].Map());
        LmtxCaustics* matrices = static_cast<LmtxCaustics*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].Map());
        (void)matrices;
        // Point lamps first, then spot lamps, from every enabled light group, until the list is
        // full.
        for (s32 pass = 0; pass < 2; pass++) {
            s32 type = pass == 0 ? LightInfo::TYPE_POINT : LightInfo::TYPE_SPOT;
            for (const std::shared_ptr<LightGroup>& group : renderer->m_LightGroups) {
                if (!group->m_IsEnabled) {
                    continue;
                }
                for (const std::shared_ptr<LightInfo>& light : group->m_Lights) {
                    if (m_LightCount >= MAX_LIGHTS) {
                        break;
                    }
                    if (!light->m_Visible || light->m_Intensity <= 0.0f || light->m_AnimIntensity <= 0.0f ||
                        light->m_IntensitySubMul <= 0.0f || light->m_Type != type) {
                        continue;
                    }
                    LightRecord& record = records[m_LightCount];
                    if (light->m_UsesMatrix != 0) {
                        m_UsesTextureBasedLight = true;
                    }
                    if (type == LightInfo::TYPE_SPOT) {
                        m_HasSpotLights = true;
                        record.m_Direction = {-light->m_Direction._v[0], -light->m_Direction._v[1],
                                              -light->m_Direction._v[2], 1.0f};
                    } else {
                        record.m_Direction = {0.0f, 0.0f, 0.0f, 0.0f};
                    }
                    f32 scale = light->m_Intensity * light->m_AnimIntensity * light->m_IntensitySubMul * nn::util::FloatPi;
                    if ((hasProbes || light->m_ScaleWithoutProbes) && light->m_ScalesWithProbes) {
                        scale *= lightScale / lightReference;
                    }
                    f32 diffuse = light->m_DiffuseOff ? 0.0f : 1.0f;
                    record.m_Color = {light->m_Color._v[0] * scale * diffuse, light->m_Color._v[1] * scale * diffuse,
                                      light->m_Color._v[2] * scale * diffuse, light->m_OuterRadius};
                    f32 back = light->m_ApplyBackSurface ? 1.0f : 0.0f;
                    record.m_BackColor = {light->m_Color._v[0] * scale * back, light->m_Color._v[1] * scale * back,
                                          light->m_Color._v[2] * scale * back, light->m_BackFlag ? 1.0f : 0.0f};
                    if (light->m_ApplyBackSurface) {
                        m_BackShadingLightCount++;
                    }
                    record.m_Position = {light->m_Position._v[0], light->m_Position._v[1], light->m_Position._v[2],
                                         1.0f / light->m_InnerRadius};
                    record.m_ShadowType = static_cast<u32>(light->m_BoneIndex) < 2 ? light->m_BoneIndex + 1 : 3;
                    m_LightCount++;
                }
            }
        }
        m_ParamBuffer.unmap();
        m_LightListBuffer.unmap();
    }

    // The pass's constants: the lamp count and the dark flame's colour.
    TileConstants* constants = static_cast<TileConstants*>(m_LightBuffer.m_Buffers[m_LightBuffer.m_Current].Map());
    constants->m_LightCount = m_LightCount;
    constants->m_Reserved0c = 0;
    constants->m_DarkFlameHSV = {m_DarkFlameHSV[0], m_DarkFlameHSV[1], m_DarkFlameHSV[2], 0.0f};
    constants->m_DarkFlameRGB = {m_DarkFlameRGB[0], m_DarkFlameRGB[1], m_DarkFlameRGB[2], 0.0f};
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
    constants->m_Bright = {m_BrightRGB[0], m_BrightRGB[1], m_BrightRGB[2], m_BrightIntensity};
    m_LightBuffer.unmap();
}

// 0x710037d374
void TileBasedObj::draw(CommandBuffer& buffer) {
    drawEx(buffer, false);
}

// 0x710037d37c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void TileBasedObj::drawEx(CommandBuffer& buffer, bool afterReflection) {
    // TODO (4428 bytes, not written as code yet). What main does, in order:
    // - The main pass runs as a compute shader, the after-reflection pass as a full-screen pixel
    //   shader (the stage of every binding below).
    // - Not after reflection, with m_UsesLightPrimitive and m_PrimitiveCount > 0: clears
    //   m_TileTexture (R32G32 float, one texel per 16x16 tile) to (0, 0, 0, 1), renders the spot
    //   cones into it (m_PrimitiveShader "tile_primitive", camera constants at slot 2, the
    //   instances at slot 4, DrawIndexed with m_PrimitiveCount instances), and binds it at
    //   texture slot 26 with the point sampler.
    // - Program: m_Shaders[0] (tile_based), [1] after reflection; [2]/[3] with the dark flame
    //   (Renderer::m_EnablesDarkFlame) only when "darkflame_with_point_light" applies. Options:
    //   light_culling_check_depth (m_DrawsDepthFirst), use_gi_volumes_yoffset (the probes'
    //   GridLightProbe +0x110), use_texture_based_light, apply_caustics, use_asymmetric_frustum,
    //   use_light_primitive, point_light_type (0 no lamps, 1 with spots, 2 points only),
    //   sun_shading_type (0 when the sun colour in use is black, else 1, 2 after reflection),
    //   apply_diffuse_ambient (the "Diffuse Ambient Light" colour is not black),
    //   apply_back_shading (m_BackShadingLightCount > 0).
    // - Constants: slot 2 the camera (0x1f0 bytes), slot 4 TileConstants, slot 3 LmtxCaustics
    //   when a lamp has its own matrix or caustics are on; slot 0 is EnvObj's.
    // - Storage: 0 the lamp list, 1 the per-tile index lists, 3 ExtraMaterials' buffer.
    // - Textures (point sampler): 0 G-buffer albedo (RGBA8), 1 normal (RGB10A2), 2 material
    //   (RGBA8), 4 depth (D24S8); 24 the caustics texture; then event 13 (EnvObj binds the light
    //   cookie at the slot it names).
    // - Main pass: images 0 and 1 are the scene frame buffer's two colours (R11G11B10F lit HDR,
    //   RGB10A2); Dispatch((width + 15) / 16, (height + 15) / 16, 1) over Manager::m_Width/Height.
    //   After reflection: those two as render targets with the G-buffer depth, the
    //   after-reflection states, one full-screen triangle.
    (void)buffer;
    (void)afterReflection;
}

// 0x710037e4c8
bool TileBasedObj::onEvent(s32 event, const void* arg) {
    switch (event) {
    case 0: {
        s32 width = (m_Manager->m_Width + 15) / 16;
        s32 height = (m_Manager->m_Height + 15) / 16;
        m_TileTexture.m_Texture->resize(width, height);
        m_TileTexture.m_TextureSlot = m_TileTexture.m_Texture->getSlot();
        m_TileTexture.m_Width = width;
        m_TileTexture.m_Height = height;
        return true;
    }
    case 11:
        m_SkipsDraw = true;
        return false;
    case 12: {
        CommandBuffer& buffer = *static_cast<const SceneDrawEvent*>(arg)->m_Buffer;
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | 0x20);
        nn::gfx::GpuAddress address;
        m_LightListBuffer.getGpuAddress(&address);
        buffer.current().SetUnorderedAccessBuffer(0, nn::gfx::ShaderStage_Pixel, address, m_LightListBuffer.m_Size);
        m_LightIndexBuffer.getGpuAddress(&address);
        buffer.current().SetUnorderedAccessBuffer(1, nn::gfx::ShaderStage_Pixel, address, m_LightIndexBuffer.m_Size);
        return true;
    }
    case 15:
        m_HasReflection = true;
        if (*static_cast<const f32*>(arg) == 1.0f) {
            m_HasReflectionLight = true;
        }
        return true;
    }
    return false;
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
    scene::StartupData::PropertyRef ref = scene::g_StartupData->getProperty(7, "dark_flame", 10, true);
    ParamArchive flame;
    flame.m_Property = nullptr;
    flame.m_Table = nullptr;
    flame.m_IsReading = false;
    if (ref.m_Property != nullptr) {
        flame.m_Property = ref.m_Property;
        flame.m_IsReading = true;
    }
    if (ref.m_Property == nullptr) {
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
        flame.pushPrefix(GROUPS[i]);
        flame.exchange("H", &m_WeightH[i], m_WeightH[i]);
        flame.exchange("S", &m_WeightS[i], m_WeightS[i]);
        flame.exchange("V", &m_WeightV[i], m_WeightV[i]);
        flame.exchange("R", &m_WeightR[i], m_WeightR[i]);
        flame.exchange("G", &m_WeightG[i], m_WeightG[i]);
        flame.exchange("B", &m_WeightB[i], m_WeightB[i]);
        flame.popPrefix();
    }
    flame.popPrefix();
}

}  // namespace gfx
