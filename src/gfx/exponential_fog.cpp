// gfx::ExponentialFog and its parameter object.

#include "gfx/exponential_fog.h"

#include <cmath>

#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

namespace {

// The constant buffer slot the fog parameters are bound to, and the size bound there.
const s32 PARAMS_SLOT = 6;
const size_t PARAMS_BOUND_SIZE = 0x70;

// The fog's own constants and the camera's, as the fog's pixel shader reads them.
const s32 BLOCK_SLOT = 4;
const s32 CAMERA_SLOT = 2;
const size_t CAMERA_BLOCK_SIZE = 0x1f0;

// 1 / (end - start), or 1 for a range shorter than 1.
f32 InverseRange(f32 start, f32 end) {
    if (std::fabs(end - start) < 1.0f) {
        return 1.0f;
    }
    return 1.0f / (end - start);
}

// The row's four floats, to be stored one at a time.
f32* Lane(float32x4_t& row) {
    return reinterpret_cast<f32*>(&row);
}

// Copies a row as two 8-byte halves, the high half first, as the parameter object takes them.
void CopyRow(float32x4_t& to, const float32x4_t& from) {
    u64* destination = reinterpret_cast<u64*>(&to);
    const u64* source = reinterpret_cast<const u64*>(&from);
    destination[1] = source[1];
    destination[0] = source[0];
}

// The same with both halves loaded first.
void CopyRowLoadedFirst(float32x4_t& to, const float32x4_t& from) {
    u64* destination = reinterpret_cast<u64*>(&to);
    const u64* source = reinterpret_cast<const u64*>(&from);
    u64 low = source[0];
    u64 high = source[1];
    destination[1] = high;
    destination[0] = low;
}

// Four lanes picked by byte index (0-15 from `a`, 16-31 from `b`), two lanes per half.
float32x4_t Lookup(float32x4_t a, float32x4_t b, uint8x8_t low, uint8x8_t high) {
    uint8x16x2_t table = {{vreinterpretq_u8_f32(a), vreinterpretq_u8_f32(b)}};
    return vcombine_f32(vreinterpret_f32_u8(vqtbl2_u8(table, low)), vreinterpret_f32_u8(vqtbl2_u8(table, high)));
}

// The rotation matrix of a unit quaternion as three rows, built with whole-vector operations
// (the vectorised form of nn::util::neon::MatrixFromQuaternion that main's fog code has inlined).
void RotationRows(float32x4_t q, float32x4_t& row0, float32x4_t& row1, float32x4_t& row2) {
    using namespace nn::util::neon;
    const uint32x4_t xyzMask = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u};
    const uint8x8_t swizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t swizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    float32x4_t xyz = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(q), xyzMask));
    float32x4_t yxx = VectorSwizzle(xyz, swizzleYX, detail::SwizzleXW);
    float32x4_t zzy = VectorSwizzle(xyz, swizzleZZ, detail::SwizzleYW);
    float32x4_t yzx = VectorSwizzle(xyz, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t zxy = VectorSwizzle(xyz, detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t squaresA = vmulq_f32(yxx, yxx);
    float32x4_t squaresB = vmulq_f32(zzy, zzy);
    float32x4_t products = vmulq_f32(yzx, xyz);
    float32x4_t withW = vmulq_laneq_f32(zxy, q, 3);
    squaresA = vaddq_f32(squaresA, squaresA);
    squaresB = vaddq_f32(squaresB, squaresB);
    products = vaddq_f32(products, products);
    withW = vaddq_f32(withW, withW);
    const float32x4_t ones = {1.0f, 1.0f, 1.0f, 0.0f};
    float32x4_t diagonal = vsubq_f32(ones, vaddq_f32(squaresB, squaresA));
    float32x4_t sums = vaddq_f32(withW, products);
    float32x4_t differences = vsubq_f32(products, withW);
    const uint8x8_t lastLow = {8, 9, 10, 11, 20, 21, 22, 23};
    const uint8x8_t lastHigh = {28, 29, 30, 31, 28, 29, 30, 31};
    const uint8x8_t mixedLow = {0, 1, 2, 3, 24, 25, 26, 27};
    const uint8x8_t mixedHigh = {16, 17, 18, 19, 4, 5, 6, 7};
    float32x4_t last = Lookup(sums, differences, lastLow, lastHigh);
    float32x4_t mixed = Lookup(sums, differences, mixedLow, mixedHigh);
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

// QuaternionMakeVectorRotation as it is inlined here.
float32x4_t MakeVectorRotation(float32x4_t from, float32x4_t to) {
    using namespace nn::util::neon;
    float32x2_t dot = VectorDot(to, from);
    float32x4_t cross = VectorCross(from, to);
    float32x4_t onePlusDot = vaddq_f32(vcombine_f32(dot, dot), vdupq_n_f32(1.0f));
    float32x4_t s = vsqrtq_f32(vaddq_f32(onePlusDot, onePlusDot));
    float32x4_t q = vdivq_f32(cross, s);
    q = vcopyq_laneq_f32(q, 3, vmulq_f32(s, vdupq_n_f32(0.5f)), 3);
    uint32x4_t isOpposite = vcleq_f32(onePlusDot, vdupq_n_f32(::nn::util::detail::FloatUlp));
    const float32x4_t halfTurn = {1.0f, 0.0f, 0.0f, 0.0f};
    return vbslq_f32(isOpposite, halfTurn, q);
}

}  // namespace

// 0x710038719c
ExponentialFog::ExponentialFog(Manager& manager)
    : ScreenSpaceObj(manager, {2, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_Params.m_DistFogStart = 0.0f;
    m_Params.m_DistFogEnd = 100.0f;
    m_Params.m_HeightFogStart = 0.0f;
    m_Params.m_HeightFogEnd = 100.0f;
    m_Params.m_HeightFogFarZClip = -500.0f;
    m_Params.m_HeightFogStartType = 0;
    m_Params.m_Blend = 0;
    m_Params.m_Intensity = 1.0f;
    m_Params.m_DistFogExp = 2.0f;
    m_Params.m_DistFogW = 2.0f;
    m_Params.m_HeightFogExp = 2.0f;
    m_Params.m_HeightFogAzimuth = 0.0f;
    m_Params.m_HeightFogAltitude = -90.0f;
    m_Params.m_Color._v = float32x4_t{1.0f, 1.0f, 1.0f, 0.0f};
    m_DistFogEnable = false;
    m_HeightFogEnable = false;

    // One program per combination of the two switches (see draw).
    for (s32 i = 0; i < 4; i++) {
        m_Shaders[i] = std::make_shared<Shader>("posteft", "exponential_fog");
        m_Shaders[i]->addOption("apply_dist", i & 1);
        m_Shaders[i]->addOption("apply_height", i >> 1);
        m_Shaders[i]->selectProgram();
    }

    m_Uniform.initialize(m_Manager->m_BufferMemory, sizeof(Block));
    m_Uniform.clear<Block>();

    {
        std::function<void(nn::gfx::SamplerInfo&)> setup = [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        };
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        if (setup) {
            setup(info);
        }
        m_Sampler.Initialize(&g_Manager->m_Device, info);
        m_SamplerSlot = g_Manager->registerSampler(&m_Sampler);
    }

    util::InitializeBlendState(&m_BlendState, 1, 1, 0xf, false);
    m_DistFogEnable = false;
    m_HeightFogEnable = false;
}

// 0x71003887ec
ExponentialFog::~ExponentialFog() {
    util::FinalizeBlendState(&m_BlendState);
    m_Sampler.Finalize(&g_Manager->m_Device);
    m_Uniform.finalize();
}

// TODO: same size and same operations as main; only the scheduling of the quaternion's table lookups
// and mask loads differs (main loads each mask just before its lookup).
// 0x71003877dc
void ExponentialFog::calc() {
    ScreenSpaceObj::calc();

    float32x4_t dist, height, clip, color;
    Block* block = m_Uniform.map<Block>();
    const Params& params = m_Params;
    const f32 distEnd = params.m_DistFogEnd;
    f32 inverse = InverseRange(params.m_DistFogStart, distEnd);
    Lane(block->m_Dist)[0] = distEnd * inverse;
    Lane(block->m_Dist)[1] = -inverse;
    Lane(block->m_Dist)[2] = params.m_DistFogExp;
    Lane(block->m_Dist)[3] = params.m_DistFogW;
    const f32 heightEnd = params.m_HeightFogEnd;
    inverse = InverseRange(params.m_HeightFogStart, heightEnd);
    Lane(block->m_Height)[0] = heightEnd * inverse;
    Lane(block->m_Height)[1] = -inverse;
    Lane(block->m_Height)[2] = params.m_HeightFogExp;
    // Start type 0 measures the height from the eye.
    f32 base = 0.0f;
    if (params.m_HeightFogStartType == 0) {
        base = vgetq_lane_f32(m_Camera->m_View->m_Eye._v, 1);
    }
    Lane(block->m_Height)[3] = base;
    Lane(block->m_Clip)[0] = params.m_HeightFogFarZClip;
    Lane(block->m_Clip)[1] = 0.0f;
    Lane(block->m_Clip)[2] = 0.0f;
    Lane(block->m_Clip)[3] = 0.0f;

    // The rotation that takes +Y to the fog's direction, as three rows.
    nn::util::Vector3fType direction = CalcLightDirection(params.m_HeightFogAzimuth, params.m_HeightFogAltitude);
    const float32x4_t up = {0.0f, 1.0f, 0.0f, 0.0f};
    float32x4_t rotation = MakeVectorRotation(up, direction._v);
    float32x4_t row0, row1, row2;
    RotationRows(rotation, row0, row1, row2);
    float32x4x4_t transposed;
    nn::util::neon::MatrixTranspose4x3(&transposed, row0, row1, row2);
    for (s32 i = 0; i < 3; i++) {
        block->m_Rotation[i] = transposed.val[i];
    }

    const float32x4_t& base_color = params.m_Color._v;
    color = vcombine_f32(vget_low_f32(base_color), float32x2_t{vgetq_lane_f32(base_color, 2), params.m_Intensity});
    block->m_Color = color;
    dist = block->m_Dist;
    height = block->m_Height;
    clip = block->m_Clip;
    writeParams(dist, height, clip, color);
    m_Uniform.unmap();
}

// TODO: main copies the frame buffer's shared pointer twice (the target setup and the depth slot),
// duplicating the reference-count code for the null case; this version copies it once per use and
// the stack frame differs (0x50 against 0x60).
// 0x7100387b68
void ExponentialFog::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        nn::gfx::DepthStencilView* depthTarget = frame->getDepthTarget();
        const nn::gfx::ColorTargetView* target = frame->m_ColorTargets[0];
        buffer.current().SetRenderTargets(1, &target, depthTarget);
    }
    m_Manager->setScreenViewport(buffer);

    s32 program = m_DistFogEnable;
    if (m_HeightFogEnable) {
        program = m_DistFogEnable | 2;
    }
    m_Shaders[program]->load(buffer.current());

    nn::gfx::GpuAddress address;
    m_Camera->m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(CAMERA_SLOT, nn::gfx::ShaderStage_Vertex, address, CAMERA_BLOCK_SIZE);
    buffer.current().SetConstantBuffer(CAMERA_SLOT, nn::gfx::ShaderStage_Pixel, address, CAMERA_BLOCK_SIZE);
    m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(BLOCK_SLOT, nn::gfx::ShaderStage_Pixel, address, sizeof(Block));

    nn::gfx::DescriptorSlot depth;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        depth = frame->getDepthBuffer()->getSlot();
    }
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depth, m_SamplerSlot);

    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    if (m_Params.m_Blend != 0) {
        buffer.current().SetBlendState(&m_BlendState);
    }
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

// 0x7100387ed8
bool ExponentialFog::onEvent(s32 event, const void* arg) {
    return false;
}

void ExponentialFog::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("expfog");
    if (exchangeVisible(archive)) {
        Params& params = m_Params;
        archive.exchange("color", &params.m_Color, nn::util::Vector3f::ConstantOne);
        archive.exchange("intensity", &params.m_Intensity, 1.0f);
        archive.exchange("blend", &params.m_Blend, 0);
        archive.exchange("distFogEnable", &m_DistFogEnable, false);
        archive.exchange("distFogStart", &params.m_DistFogStart, 0.0f);
        archive.exchange("distFogEnd", &params.m_DistFogEnd, 100.0f);
        archive.exchange("distFogExp", &params.m_DistFogExp, 2.0f);
        archive.exchange("heightEnable", &m_HeightFogEnable, false);
        archive.exchange("heightFogStartType", &params.m_HeightFogStartType, 0);
        archive.exchange("heightFogStart", &params.m_HeightFogStart, 0.0f);
        archive.exchange("heightFogEnd", &params.m_HeightFogEnd, 0.0f);
        archive.exchange("heightFogExp", &params.m_HeightFogExp, 2.0f);
        archive.exchange("heightFogFarZClip", &params.m_HeightFogFarZClip, -500.0f);
        archive.exchange("heightFogAzimuth", &params.m_HeightFogAzimuth, 0.0f);
        archive.exchange("heightFogAltitude", &params.m_HeightFogAltitude, -90.0f);
    }
    archive.popPrefix();
}

// Writes the four rows into the parameter object's first set, with the clip row's three switches.
// 0x7100388218
void ExponentialFog::writeParams(const float32x4_t& dist, const float32x4_t& height, const float32x4_t& clip,
                                 const float32x4_t& color) {
    ExponentialFogParamsObj* obj = m_ParamsObj;
    const bool distEnable = m_DistFogEnable;
    const bool heightEnable = m_HeightFogEnable;
    const s32 blend = m_Params.m_Blend;
    obj->m_Pulse0 = true;
    CopyRow(obj->m_Params[0], dist);
    CopyRow(obj->m_Params[1], height);
    CopyRow(obj->m_Params[2], clip);
    obj->m_Params[2][1] = distEnable ? 1.0f : 0.0f;
    obj->m_Params[2][2] = heightEnable ? 1.0f : 0.0f;
    obj->m_Params[2][3] = blend == 1 ? 1.0f : 0.0f;
    CopyRowLoadedFirst(obj->m_Params[3], color);
}

EventFog::~EventFog() {}

// 0x71003882a4
bool EventFog::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        m_HideFlags |= HIDE_BY_SCRIPT;
    }
    return event == 1;
}

void EventFog::exchangeParams(ParamArchive& archive) {}

// 0x71003882c8
void EventFog::writeParams(const float32x4_t& dist, const float32x4_t& height, const float32x4_t& clip,
                           const float32x4_t& color) {
    ExponentialFogParamsObj* obj = m_ParamsObj;
    const bool distEnable = m_DistFogEnable;
    const bool heightEnable = m_HeightFogEnable;
    const s32 blend = m_Params.m_Blend;
    obj->m_Pulse1 = true;
    CopyRow(obj->m_Params[4], dist);
    CopyRow(obj->m_Params[5], height);
    CopyRow(obj->m_Params[6], clip);
    obj->m_Params[6][1] = distEnable ? 1.0f : 0.0f;
    obj->m_Params[6][2] = heightEnable ? 1.0f : 0.0f;
    obj->m_Params[6][3] = blend == 1 ? 1.0f : 0.0f;
    CopyRowLoadedFirst(obj->m_Params[7], color);
}

// 0x7100388354
ExponentialFogParamsObj::ExponentialFogParamsObj(Manager& manager) : RenderObj(manager) {
    m_Uniform.initialize(m_Manager->m_BufferMemory, sizeof(Block));
    m_Uniform.clear<Block>();
}

ExponentialFogParamsObj::~ExponentialFogParamsObj() {}

bool ExponentialFogParamsObj::destroy() {
    m_Uniform.finalize();
    return true;
}

void ExponentialFogParamsObj::calc() {
    Block* block = m_Uniform.map<Block>();
    for (s32 i = 0; i < PARAM_COUNT; i++) {
        block->m_Params[i] = m_Params[i];
    }
    block->m_Pulses = float32x4_t{m_Pulse0 ? 1.0f : 0.0f, m_Pulse1 ? 1.0f : 0.0f, 0.0f, 0.0f};
    m_Uniform.unmap();
    m_Pulse0 = false;
    m_Pulse1 = false;
}

void ExponentialFogParamsObj::draw(CommandBuffer& buffer) {
    nn::gfx::GpuAddress address;
    m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(PARAMS_SLOT, nn::gfx::ShaderStage_Pixel, address, PARAMS_BOUND_SIZE);
}

}  // namespace gfx
