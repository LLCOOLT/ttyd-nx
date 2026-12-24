// gfx::post::Tonemap: the tone mapping and vignette pass. At the end of the file are the cell lookups of
// CCollisionScene::FaceLists: they belong to the collision code (include/global/c_collision_scene.h), but the
// game has them in this place.

#include "gfx/post/tonemap.h"

#include <cmath>

#include "gfx/frame_buffer.h"
#include "global/c_collision_scene.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {
namespace post {

Tonemap::Tonemap(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    nn::gfx::Device* device = &m_Manager->m_Device;
    // One shader per vignette variant, without and with the exponent curve.
    // Kept (possibly original): the pragma keeps the loop from being unrolled.
    #pragma clang loop unroll(disable)
    for (s32 i = 0; i < VARIANT_COUNT; i++) {
        m_LinearShaders[i] = std::make_shared<Shader>("tonemap", "tonemap");
        m_LinearShaders[i]->addOption("apply_exp_curve", 0);
        m_LinearShaders[i]->addOption("vignette_type", i);
        m_LinearShaders[i]->selectProgram();
        m_CurveShaders[i] = std::make_shared<Shader>("tonemap", "tonemap");
        m_CurveShaders[i]->addOption("apply_exp_curve", 1);
        m_CurveShaders[i]->addOption("vignette_type", i);
        m_CurveShaders[i]->selectProgram();
    }
    m_ParamBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_ParamBuffer.clear<Params>();
    {
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipPoint);
        m_Sampler.Initialize(device, info);
        m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    }
    m_Vignette.m_IsVisible = false;
    m_Vignette.m_Type = 1;
    m_Vignette.m_Radius = 1.4f;
    m_Vignette.m_Falloff = 0.35f;
    m_Vignette.m_Softness = 0.8f;
    m_Vignette.m_IsEllipse = true;
}

Tonemap::~Tonemap() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_ParamBuffer.finalize();
    m_Sampler.Finalize(device);
}

/** Writes the constant buffer. */
void Tonemap::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_ParamBuffer.map<Params>();
    f32 maxBrightness = m_Curve.m_MaxBrightness;
    f32 contrast = m_Curve.m_Contrast;
    f32 linearStart = m_Curve.m_LinearSectionStart;
    f32 linearLength = m_Curve.m_LinearSectionLength;
    f32 blackTightness = m_Curve.m_BlackTightness;
    f32 blackPedestal = m_Curve.m_BlackPedestal;
    params->m_MaxBrightness = maxBrightness;
    params->m_Contrast = contrast;
    params->m_LinearStart = linearStart;
    params->m_BlackTightness = blackTightness;
    params->m_BlackPedestal = blackPedestal;
    f32 linearRange = (maxBrightness - linearStart) * linearLength / contrast;
    f32 linearEnd = linearStart + linearRange;
    f32 shoulderStart = linearStart + contrast * linearRange;
    params->m_LinearEnd = linearEnd;
    f32 shoulderRange = maxBrightness - shoulderStart;
    params->m_ShoulderRange = shoulderRange;
    params->m_ShoulderScale = -(contrast * maxBrightness / shoulderRange) / maxBrightness;
    params->m_Exponent = m_Curve.m_Exponent;
    params->m_VignetteRadius = m_Vignette.m_Type == 0 ? m_Vignette.m_Radius : m_Vignette.m_Falloff;
    params->m_VignetteSoftness = m_Vignette.m_Softness;
    params->m_VignetteAspect = m_Vignette.m_IsEllipse ? 1.0f : 0.5625f;
    params->m_DitherIntensity = m_Vignette.m_DitherIntensity;
    m_ParamBuffer.unmap();
}

/**
 * Turns the bright scene colours into those of the display and darkens the edges of the picture when the
 * vignette is on.
 */
void Tonemap::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address;
        m_ParamBuffer.getGpuAddress(&address);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, 0x34);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, 0x34);
    }
    m_Manager->setSharedFrameBufferView(buffer);
    s32 variant = m_Vignette.m_IsVisible ? (m_Vignette.m_Type != 0 ? 2 : 1) : 0;
    const std::shared_ptr<Shader>& shader =
        !(std::fabs(m_Curve.m_Exponent - 1.0f) < 0.001f) ? m_CurveShaders[variant] : m_LinearShaders[variant];
    shader->m_Program->Load(&buffer.current());
    nn::gfx::DescriptorSlot slot = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getColorSlot(0);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, slot, m_SamplerSlot);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

/**
 * Reads or writes the "tonemap" and "vignette" parameters of a render parameter file. Values the file leaves
 * out get their defaults.
 */
void Tonemap::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Curve.m_MaxBrightness = 1.0f;
        m_Curve.m_Contrast = 1.0f;
        m_Curve.m_LinearSectionStart = 0.22f;
        m_Curve.m_LinearSectionLength = 0.4f;
        m_Curve.m_BlackTightness = 1.33f;
        m_Curve.m_BlackPedestal = 0.0f;
        m_Curve.m_Exponent = 1.0f;
        m_Vignette = Vignette();
    }
    archive.pushPrefix("tonemap");
    archive.pushPrefix("triple");
    Curve& curve = m_Curve;
    archive.exchange("maxBrightness", &curve.m_MaxBrightness, curve.m_MaxBrightness);
    archive.exchange("contrast", &curve.m_Contrast, curve.m_Contrast);
    archive.exchange("linearSectionStart", &curve.m_LinearSectionStart, curve.m_LinearSectionStart);
    archive.exchange("linearSectionLength", &curve.m_LinearSectionLength, curve.m_LinearSectionLength);
    archive.exchange("blackTightness", &curve.m_BlackTightness, curve.m_BlackTightness);
    archive.exchange("blackPedestal", &curve.m_BlackPedestal, curve.m_BlackPedestal);
    archive.exchange("exponent", &curve.m_Exponent, curve.m_Exponent);
    archive.popPrefix();
    archive.popPrefix();
    archive.pushPrefix("vignette");
    Vignette& vignette = m_Vignette;
    archive.exchange("visible", &vignette.m_IsVisible, vignette.m_IsVisible);
    archive.exchange("type", &vignette.m_Type, vignette.m_Type);
    archive.exchange("ellipse", &vignette.m_IsEllipse, vignette.m_IsEllipse);
    archive.exchange("radius", &vignette.m_Radius, vignette.m_Radius);
    archive.exchange("softness", &vignette.m_Softness, vignette.m_Softness);
    archive.exchange("falloff", &vignette.m_Falloff, vignette.m_Falloff);
    archive.exchange("ditherIntensity", &vignette.m_DitherIntensity, vignette.m_DitherIntensity);
    archive.popPrefix();
}

}  // namespace post
}  // namespace gfx

// The cell lookups of CCollisionScene's face grid. They belong to the collision code; the game has them after
// Tonemap's functions.
namespace {

/** Spreads the bits of `v` to the even bits of the result. */
inline u32 SpreadBits(u8 v) {
    u32 x = (v | (v << 4)) & 0x0f0f;
    x = (x | (x << 2)) & 0x3333;
    return (x | (x << 1)) & 0x5555;
}

/** The Morton code of the cell (`a`, `b`). */
inline u32 MortonCode(u8 a, u8 b) {
    return SpreadBits(a) | (SpreadBits(b) << 1);
}

/** The number of leading zero bits of `x`, by successive halving. */
inline u32 LeadingZeros(u32 x) {
    u32 n = 0;
    if (x <= 0xffff) {
        n += 16;
        x <<= 16;
    }
    if (x <= 0xffffff) {
        n += 8;
        x <<= 8;
    }
    if (x <= 0xfffffff) {
        n += 4;
        x <<= 4;
    }
    if (x <= 0x3fffffff) {
        n += 2;
        x <<= 2;
    }
    if (x <= 0x7fffffff) {
        n += 1;
    }
    return n;
}

}  // namespace

/** The number of the cell that holds both corners of the box `code` (two corners in Morton order). */
s32 CCollisionScene::FaceLists::GetCellIndex(const u8* code) const {
    u32 low = MortonCode(code[0], code[2]);
    u32 high = MortonCode(code[1], code[3]);
    // Twice the deepest level whose cells hold both corners, from the bits their codes differ
    // in (m_Depth is read after the count, as in GetCell).
    u32 diff = low ^ high;
    s32 bits = diff == 0 ? 0 : static_cast<s32>(LeadingZeros(diff)) - 32;
    s32 sum = (bits + static_cast<s32>(m_Depth) * 2) / 2 * 2;
    u32 mask = ~(~0u << sum);
    s32 level = sum / 2;
    s32 shift = static_cast<s32>(m_Depth) - level;
    u8 coordMask = mask & 0xff;
    u32 index = MortonCode((code[1] >> shift) & coordMask, (code[3] >> shift) & coordMask);
    // The cells of the shallower levels come first: (4^level - 1) / 3 of them.
    return index + static_cast<s32>(mask) / 3;
}

/**
 * The cell of the collision grid's tree that holds a box: the smallest one that contains both corners in
 * `code`.
 */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) CCollisionScene::FaceLists::Cell CCollisionScene::FaceLists::GetCell(const u8* code) const {
    u32 low = MortonCode(code[0], code[2]);
    u32 high = MortonCode(code[1], code[3]);
    Cell cell;
    u32 diff = low ^ high;
    s32 bits = diff == 0 ? 0 : static_cast<s32>(LeadingZeros(diff)) - 32;
    cell.m_Level = (bits + static_cast<s32>(m_Depth) * 2) / 2;
    cell.m_Index = (high >> ((static_cast<s32>(m_Depth) - cell.m_Level) * 2)) & 0xffff;
    return cell;
}
