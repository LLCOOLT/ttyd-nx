// gfx::shadow::Shadow.

#include "gfx/shadow/shadow.h"

#include "gfx/command_buffer.h"
#include "gfx/depth_shadow_obj.h"
#include "gfx/manager.h"
#include "gfx/shader.h"
#include "gfx/texture.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>
#include <vector>

namespace gfx {
namespace shadow {

static_assert(offsetof(Shadow, m_Index) == 0x200, "");
static_assert(offsetof(Shadow, m_Shader) == 0x348, "");
static_assert(offsetof(Shadow, m_RenderView) == 0x380, "");
static_assert(offsetof(Shadow, m_GetTextureSlot) == 0x4f0, "");
static_assert(sizeof(Shadow) == 0x530, "");

/** Sets the function that gives the slot of a cascade's texture. */
static inline void SetGetTextureSlot(Shadow& shadow, std::function<int(int)> getTextureSlot) {
    shadow.m_GetTextureSlot = getTextureSlot;
}

/**
 * Builds the shadow's `size` x `size` frame buffers (the second one with `second`), cleared to white, and
 * hands them to the finalizer.
 */
static inline void InitializeFrameBuffers(Shadow& shadow, int size, bool second) {
    FrameBuffer::Info info;
    info.m_Width = size;
    info.m_Height = size;
    std::memset(info.m_ColorFormats, 0, sizeof(info.m_ColorFormats));
    std::memset(info.m_MipCounts, 0, sizeof(info.m_MipCounts));
    info.m_ColorFormats[0] = nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm;
    info.m_DepthFormat = nn::gfx::ImageFormat_D24_Unorm_S8_Uint;
    info.m_HasColor = true;
    info.m_HasDepth = true;
    info.m_ColorCount = 1;
    info.m_ViewKind = 1;
    info.m_MipCounts[0] = 1;
    if (shadow.m_UsesAltFormat) {
        info.m_ColorFormats[0] = nn::gfx::ImageFormat_R32_G32_Float;
    } else {
        info.m_HasColor = false;
        info.m_DepthFormat = nn::gfx::ImageFormat_D24_Unorm_S8_Uint;
    }
    {
        Manager* manager = shadow.m_Manager;
        shadow.m_FrameBuffer0 = std::unique_ptr<FrameBuffer>(new FrameBuffer(manager));
    }
    shadow.m_FrameBuffer0->initialize(info, nullptr);
    {
        f32* color = shadow.m_FrameBuffer0->m_ClearColor;
        color[0] = 1.0f;
        color[1] = 1.0f;
        color[2] = 1.0f;
        color[3] = 1.0f;
    }
    shadow += shadow.m_FrameBuffer0.get();
    if (second) {
        {
            Manager* manager = shadow.m_Manager;
            shadow.m_FrameBuffer1 = std::unique_ptr<FrameBuffer>(new FrameBuffer(manager));
        }
        shadow.m_FrameBuffer1->initialize(info, nullptr);
        {
            f32* color = shadow.m_FrameBuffer1->m_ClearColor;
            color[0] = 1.0f;
            color[1] = 1.0f;
            color[2] = 1.0f;
            color[3] = 1.0f;
        }
        shadow += shadow.m_FrameBuffer1.get();
    }
}

/** Sets the shadow up as number `index` with a `size` x `size` map; `second` adds the second frame buffer. */
void Shadow::initialize(int index, int size, bool second, bool usesAltFormat, bool usesColor) {
    m_Index = index;
    m_UsesAltFormat = usesAltFormat;
    m_UsesColor = usesColor;
    SetGetTextureSlot(*this, [](int i) { return i + 8; });
    {
        nn::gfx::Device* device = &m_Manager->m_Device;
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
        m_Sampler.Initialize(device, info);
        *this += &m_Sampler;
    }
    InitializeFrameBuffers(*this, size, second);
    m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    util::InitializeBlendState(&m_BlendState, 0, 1, 0xf, false, this);
    util::InitializeBlendState(&m_SecondBlendState, 10, 1, 0xf, false, this);
    util::InitializeDepthStencilState(&m_DepthStencilState, nullptr, this);
    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_Params.initialize(memory, sizeof(Params));
    *this += &m_Params;
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        new (m_Params.m_Buffers[m_Params.m_Current].m_Buffer.Map()) Params();
        m_Params.unmap();
        m_Params.m_Current ^= 1;
    }
    m_SecondParams.initialize(memory, 0x10);
    *this += &m_SecondParams;
    m_SecondParams.zero();
    nn::util::MatrixIdentity(&m_View);
    nn::util::MatrixIdentity(&m_Projection);
    m_Shader = std::make_shared<Shader>("filter", "copy_depth");
    m_Shader->selectProgram();
    {
        nn::gfx::ViewportScissorStateInfo stateInfo = {};
        stateInfo.SetDefault();
        stateInfo.SetScissorEnabled(false);
        nn::gfx::ViewportStateInfo viewport = {};
        viewport.SetDefault();
        viewport.SetWidth(static_cast<f32>(size));
        viewport.SetHeight(static_cast<f32>(size));
        nn::gfx::ScissorStateInfo scissor = {};
        scissor.SetDefault();
        scissor.SetWidth(size);
        scissor.SetHeight(size);
        stateInfo.SetViewportStateInfoArray(&viewport, 1);
        stateInfo.SetScissorStateInfoArray(&scissor, 1);
        m_Viewport.Initialize(&m_Manager->m_Device, stateInfo);
        *this += &m_Viewport;
    }
    for (nn::util::Vector3fType& vector : m_Vectors) {
        vector = nn::util::Vector3f::ConstantZero;
    }
}

/**
 * Binds the depth map (of the second frame buffer with `second`) as texture m_GetTextureSlot(m_Index) of the
 * pixel and compute stages.
 */
void Shadow::bindMap(CommandBuffer& buffer, bool second) {
    if (!m_GetTextureSlot) {
        return;
    }
    std::unique_ptr<FrameBuffer>& frame = second ? m_FrameBuffer1 : m_FrameBuffer0;
    if (!frame) {
        return;
    }
    s32 slot = m_GetTextureSlot(m_Index);
    Texture* texture;
    if (m_UsesColor) {
        texture = frame->m_Colors[0].get();
    } else {
        texture = frame->getDepthBuffer();
    }
    nn::gfx::DescriptorSlot textureSlot = texture->getSlot();
    buffer.current().SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, textureSlot, m_SamplerSlot);
    buffer.current().SetTextureAndSampler(slot, nn::gfx::ShaderStage_Compute, textureSlot, m_SamplerSlot);
}

/** Sets the viewport and scissor to the size of `target`. */
void Shadow::setViewport(CommandBuffer& buffer, const FrameBuffer* target) {
    f32 width = target->m_Width;
    f32 height = target->m_Height;
    nn::gfx::ViewportScissorState& state = m_Viewport.Get();
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    data->viewport[0] = 0.0f;
    data->viewport[1] = 0.0f;
    data->viewport[2] = width;
    data->viewport[3] = height;
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = 0;
    data->scissor[1] = 0;
    data->scissor[2] = static_cast<s32>(width);
    data->scissor[3] = static_cast<s32>(height);
    buffer.current().SetViewportScissorState(&state);
}

/**
 * Starts the drawing of a shadow map: sets the render target `target`, its viewport and states, clears it
 * when `clears`, and binds the shadow's constants.
 */
void Shadow::beginDraw(CommandBuffer& buffer, FrameBuffer* target, bool clears) {
    m_IsDone = false;
    m_Params.bindVertexPixel(buffer, 2, sizeof(Params));
    buffer.current().SetBlendState(&m_BlendState);
    nvnDepthStencilStateSetDepthTestEnable(m_DepthStencilState.GetNvnDepthStencilState(), true);
    nvnDepthStencilStateSetDepthWriteEnable(m_DepthStencilState.GetNvnDepthStencilState(), true);
    buffer.current().SetDepthStencilState(&m_DepthStencilState);
    if (!m_IsCleared && (clears || target == nullptr)) {
        bool clearsColor = m_UsesAltFormat;
        FrameBuffer* frame = m_FrameBuffer0.get();
        if (!clearsColor) {
            frame->clearDepthStencil(buffer);
        } else {
            s32 current = buffer.m_Current;
            nn::gfx::ColorTargetView* color = const_cast<nn::gfx::ColorTargetView*>(frame->m_ColorTargets[0]);
            buffer.m_Buffers[current].ClearColor(color, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);

        }
        m_IsCleared = true;
    }
    if (target != nullptr) {
        target->setDepthTarget(buffer);
        setViewport(buffer, target);
    } else {
        if (m_UsesAltFormat) {
            m_FrameBuffer0->setRenderTargets(buffer);
        } else {
            m_FrameBuffer0->setDepthTarget(buffer);
        }
    }
    buffer.current().SetViewportScissorState(&m_Viewport.Get());
}

/**
 * Sets up the second frame buffer's draw: the states, and as render target `target`'s depth (with its size as
 * the viewport) or the cleared second frame buffer.
 */
void Shadow::beginSecondDraw(CommandBuffer& buffer, FrameBuffer* target) {
    if (!m_FrameBuffer1) {
        return;
    }
    buffer.current().SetBlendState(&m_BlendState);
    nvnDepthStencilStateSetDepthTestEnable(m_DepthStencilState.GetNvnDepthStencilState(), true);
    nvnDepthStencilStateSetDepthWriteEnable(m_DepthStencilState.GetNvnDepthStencilState(), true);
    buffer.current().SetDepthStencilState(&m_DepthStencilState);
    if (target != nullptr) {
        target->setDepthTarget(buffer);
        setViewport(buffer, target);
    } else {
        m_FrameBuffer1->clearDepthStencil(buffer);
        if (m_UsesColor) {
            m_FrameBuffer1->setRenderTargets(buffer);
        } else {
            m_FrameBuffer1->setDepthTarget(buffer);
        }
    }
    buffer.current().SetViewportScissorState(&m_Viewport.Get());
}

namespace {

/** A convex body: its faces, each a polygon of points. */
typedef std::vector<std::vector<nn::util::Vector3fType>> Body;

/**
 * The corners of the cube from -1 to 1 the light's volume starts from, before UnprojectCorners takes them
 * into the world.
 */
const f32 VOLUME_CORNERS[8][3] = {
    {-1.0f, 1.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f},
    {-1.0f, 1.0f, 1.0f}, {-1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, 1.0f}, {1.0f, 1.0f, 1.0f},
};

}  // namespace

namespace {

/** Clip space with depth from 0 to 1 into the one with depth from -1 to 1 (z' = 2z - w). */
const float32x4x4_t DEPTH_TO_SYMMETRIC = {{
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 2.0f, 0.0f},
    {0.0f, 0.0f, -1.0f, 1.0f},
}};
/** The light's space into the one the warp works in, which looks along y: (x, y, z) to (x, -z, y). */
const float32x4x4_t NORMAL_TO_LIGHT_SPACE = {{
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
    {0.0f, -1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
}};
/** And back, with the depth from -1 to 1 taken to 0 to 1: (x, y, z) to (x, z, y / 2 + 1 / 2). */
const float32x4x4_t LIGHT_SPACE_TO_NORMAL = {{
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.5f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.5f, 1.0f},
}};
const float32x4x4_t IDENTITY = {{
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
}};

/** Corners closer than this on every axis are the same point. */
const f32 POINT_TOLERANCE = 0.001f;
/**
 * From this cosine between the camera's and the light's directions on, the warp's distance is stretched (up
 * to 21 times when they are parallel).
 */
const f32 PARALLEL_COSINE = 0.9f;

/** The scalar product of two vectors. */
inline f32 Dot(float32x4_t a, float32x4_t b) { return vget_lane_f32(nn::util::neon::VectorDot(a, b), 0); }

/** nn::util::neon's VectorTransform and Vector4Transform with each lane's splat taken first. */
inline float32x4_t TransformBy(float32x4_t v, const float32x4x4_t& m) {
    float32x4_t r = vmulq_f32(m.val[0], vdupq_laneq_f32(v, 0));
    r = vfmaq_f32(r, m.val[1], vdupq_laneq_f32(v, 1));
    r = vfmaq_f32(r, m.val[2], vdupq_laneq_f32(v, 2));
    return vaddq_f32(m.val[3], r);
}
/** `v` times the matrix `m`, with all four components. */
inline float32x4_t Transform4By(float32x4_t v, const float32x4x4_t& m) {
    float32x4_t r = vmulq_f32(m.val[0], vdupq_laneq_f32(v, 0));
    r = vfmaq_f32(r, m.val[1], vdupq_laneq_f32(v, 1));
    r = vfmaq_f32(r, m.val[2], vdupq_laneq_f32(v, 2));
    return vfmaq_f32(r, m.val[3], vdupq_laneq_f32(v, 3));
}

/** nn::util::neon::MatrixInverse4x4 with the rows scaled before the determinant is compared with 0. */
inline float32x4x4_t MatrixInverse(float* pOutDeterminant, const float32x4x4_t& matrix) {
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
    auto shuf1000 = [&](float32x4_t v) { return nn::util::neon::VectorSwizzle(v, SwizzleYX, SwizzleXX); };
    auto shuf2211 = [&](float32x4_t v) { return nn::util::neon::VectorSwizzle(v, SwizzleZZ, nn::util::neon::detail::SwizzleYY); };
    auto shuf3332 = [&](float32x4_t v) { return nn::util::neon::VectorSwizzle(v, nn::util::neon::detail::SwizzleWW, SwizzleWZ); };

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
    float32x4_t row0 = vmulq_f32(rcp, cof0);
    float32x4_t row1 = vmulq_f32(rcp, cof1);
    float32x4_t row2 = vmulq_f32(rcp, cof2);
    float32x4_t row3 = vmulq_f32(rcp, cof3);

    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    float32x4x4_t inv;
    inv.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inv.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inv.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inv.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    *pOutDeterminant = det;
    return inv;
}

/** (x, y, z, 1) through all four rows, divided by its w (w becomes 0). */
inline float32x4_t TransformPoint(float32x4_t v, const float32x4x4_t& m) {
    float32x4_t t = Transform4By(
        nn::util::neon::VectorSet(vgetq_lane_f32(v, 0), vgetq_lane_f32(v, 1), vgetq_lane_f32(v, 2), 1.0f), m);
    f32 invW = 1.0f / vgetq_lane_f32(t, 3);
    float32x4_t point = {vgetq_lane_f32(t, 0) * invW, vgetq_lane_f32(t, 1) * invW, vgetq_lane_f32(t, 2) * invW, 0.0f};
    return point;
}

/** The outward plane of a box side: its unit normal and the distance that puts `point` on it. */
inline nn::util::Vector4fType MakePlane(f32 x, f32 y, f32 z, float32x4_t point) {
    nn::util::Vector4fType plane;
    plane._v = nn::util::neon::VectorSet(x, y, z, -Dot(point, nn::util::neon::VectorSet(x, y, z, 0.0f)));
    return plane;
}

/**
 * The view depth of `point`: how far the camera's eye (`position`) is ahead of it along the camera's
 * `direction`.
 */
inline f32 ViewDepth(float32x4_t position, float32x4_t direction, float32x4_t point) {
    return Dot(direction, vsubq_f32(position, point));
}

/**
 * The point of the edge from `nearCorner` to `farCorner` (whose view depths, the depths along the camera's
 * direction, negative in front of it, are `nearDepth` and `farDepth`) at view depth `depth` clamped to the
 * slice from `nearZ` to `farZ`.
 */
inline float32x4_t PointInSlice(float32x4_t nearCorner, float32x4_t farCorner, f32 depth, f32 nearZ, f32 farZ,
                                f32 nearDepth, f32 farDepth) {
    f32 length = nearDepth - farDepth;
    f32 clamped = depth < farZ ? farZ : depth;
    clamped = clamped > nearZ ? nearZ : clamped;
    f32 t = (clamped - farDepth) / length;
    f32 rest = 1.0f - t;
    float32x4_t farPart = vmulq_n_f32(farCorner, rest);
    return vaddq_f32(vmulq_n_f32(nearCorner, t), farPart);
}

}  // namespace

/** Adds a copy of `face` to `body`. */
void AddPolygon(Body* body, const std::vector<nn::util::Vector3fType>& face) {
    body->push_back(face);
}

namespace {

/** A polygon of the body (its storage is reserved for 16 points). */
inline void AddFace(Body* body, float32x4_t a, float32x4_t b, float32x4_t c, float32x4_t d) {
    std::vector<nn::util::Vector3fType> face;
    face.reserve(16);
    nn::util::Vector3fType point;
    point._v = a;
    face.push_back(point);
    point._v = b;
    face.push_back(point);
    point._v = c;
    face.push_back(point);
    point._v = d;
    face.push_back(point);
    AddPolygon(body, face);
}

/** The point of `points` with the greatest z in the space of `view` (the nearest to its eye). */
inline float32x4_t NearestPoint(const std::vector<nn::util::Vector3fType>& points, const float32x4x4_t& view) {
    float32x4_t nearest = points[0]._v;
    float32x4_t nearestInView = TransformBy(nearest, view);
    for (u32 i = 1; i < points.size(); i++) {
        float32x4_t inView = nn::util::neon::VectorTransform(points[i]._v, view);
        if (vgetq_lane_f32(inView, 2) > vgetq_lane_f32(nearestInView, 2)) {
            nearestInView = inView;
            nearest = points[i]._v;
        }
    }
    return nearest;
}

/** The box of `points` taken through `m` (each divided by its w). */
inline void CalcBox(float32x4_t* min, float32x4_t* max, const std::vector<nn::util::Vector3fType>& points,
                    const float32x4x4_t& m) {
    *min = nn::util::neon::VectorSet(FLT_MAX, FLT_MAX, FLT_MAX, 0.0f);
    *max = nn::util::neon::VectorSet(-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f);
    for (const nn::util::Vector3fType& point : points) {
        float32x4_t transformed = TransformPoint(point._v, m);
        *min = vminq_f32(transformed, *min);
        *max = vmaxq_f32(transformed, *max);
    }
}

}  // namespace

/** The distance of `point` from `plane`, positive on the side the normal points to. */
inline f32 PlaneSide(const nn::util::Vector4fType& plane, const nn::util::Vector3fType& point) {
    float32x4_t normal = nn::util::neon::VectorClearW(plane._v);
    f32 distance = vgetq_lane_f32(plane._v, 3);
    return Dot(point._v, normal) + distance;
}

namespace {

/** Where the ray from `origin` along `direction` meets `plane`, when it does in front of the origin. */
inline bool IntersectRay(nn::util::Vector3fType* hit, const nn::util::Vector3fType& origin, float32x4_t direction,
                         const nn::util::Vector4fType& plane) {
    f32 denominator = Dot(direction, nn::util::neon::VectorClearW(plane._v));
    if (std::fabs(denominator) < FLT_EPSILON) {
        return false;
    }
    f32 t = -PlaneSide(plane, origin) / denominator;
    if (t < 0.0f) {
        return false;
    }
    hit->_v = vaddq_f32(origin._v, vmulq_n_f32(direction, t));
    return true;
}

/**
 * Where the ray from `origin` along `direction` meets the plane of unit `normal` and `distance`, when it does
 * in front of the origin.
 */
inline bool IntersectRay(float32x4_t* hit, float32x4_t origin, float32x4_t direction, float32x4_t normal,
                         f32 distance) {
    f32 denominator = Dot(normal, direction);
    if (std::fabs(denominator) < FLT_EPSILON) {
        return false;
    }
    f32 t = -(Dot(origin, normal) + distance) / denominator;
    if (t < 0.0f) {
        return false;
    }
    *hit = vaddq_f32(origin, vmulq_n_f32(direction, t));
    return true;
}

/** Points closer than POINT_TOLERANCE on every axis (OGRE's positionEquals). */
inline bool IsSamePoint(float32x4_t a, float32x4_t b) {
    float32x4_t difference = vsubq_f32(a, b);
    return !(std::fabs(vgetq_lane_f32(difference, 0)) > POINT_TOLERANCE ||
             std::fabs(vgetq_lane_f32(difference, 1)) > POINT_TOLERANCE ||
             std::fabs(vgetq_lane_f32(difference, 2)) > POINT_TOLERANCE);
}

/** Takes the first edge with an end at `point` out of `edges`, its other end into `*next`. */
inline bool TakeEdgeFrom(nn::util::Vector3fType* next, const nn::util::Vector3fType& point, std::vector<Edge>* edges,
                         const char* scope = nullptr) {
    // FAKE: the loop below leaves by itself when there is no edge. A second way to `false` puts the block
    // behind `scope`'s end away from the count's test, which then is the original's `cmp #1; b.lt`. No code
    // of its own.
    if (scope != nullptr && edges->empty()) {
        return false;
    }
    s32 count = static_cast<s32>(edges->size());
    for (s32 i = 0; i < count; i++) {
        // FAKE: never entered, `at` below throws in that case: the one use of ClipBody's `scope`, which keeps
        // the object until the code generator and has no code.
        if (static_cast<size_t>(i) >= edges->size()) {
            __builtin_assume(((reinterpret_cast<uintptr_t>(scope) >> 6) & 1) == 0);
        }
        const Edge& edge = edges->at(i);
        if (IsSamePoint(edge.m_Points[0]._v, point._v)) {
            *next = edge.m_Points[1];
        } else if (IsSamePoint(edge.m_Points[1]._v, point._v)) {
            *next = edge.m_Points[0];
        } else {
            continue;
        }
        edges->erase(edges->begin() + i);
        return true;
    }
    return false;
}

}  // namespace

/** (x, y, z) as a vector. */
inline float32x4_t MakeVector3(f32 x, f32 y, f32 z) {
    float32x4_t v = nn::util::neon::VectorZero();
    v = vsetq_lane_f32(x, v, 0);
    v = vsetq_lane_f32(y, v, 1);
    v = vsetq_lane_f32(z, v, 2);
    return v;
}

/** The box around `count` points. */
inline void SetAabb(nn::g3d::Aabb* box, const nn::util::Vector3fType* points, int count) {
    float32x4_t min = points[0]._v;
    float32x4_t max = points[0]._v;
    // FAKE: FAKE_VALUE: base the loop on points + 1 so LSR uses index 0..0x70.
    const nn::util::Vector3fType* p = points + 1;
    FAKE_VALUE(p);
    // Kept (possibly original): unroll(disable): nn::g3d::Aabb::Set is inlined at link time in the original and stays rolled.
#pragma clang loop unroll(disable)
    for (int i = 0; i < count - 1; i++) {
        float32x4_t point = p[i]._v;
        min = MakeVector3(std::min(vgetq_lane_f32(min, 0), vgetq_lane_f32(point, 0)),
                          std::min(vgetq_lane_f32(min, 1), vgetq_lane_f32(point, 1)),
                          std::min(vgetq_lane_f32(min, 2), vgetq_lane_f32(point, 2)));
        max = MakeVector3(std::max(vgetq_lane_f32(max, 0), vgetq_lane_f32(point, 0)),
                          std::max(vgetq_lane_f32(max, 1), vgetq_lane_f32(point, 1)),
                          std::max(vgetq_lane_f32(max, 2), vgetq_lane_f32(point, 2)));
    }
    // FAKE: FAKE_USE_FP_VOLATILE: extend zero's live range so RegAlloc gives it v1 and max v2.
    float32x4_t zero = vdupq_n_f32(0.0f);
    FAKE_USE_FP_VOLATILE(zero);
    box->min._v = min;
    box->max._v = max;
}

/**
 * Takes the eight corners from clip space into the world: each through the inverse of `view` * `projection`,
 * divided by its w.
 */
// FAKE: noinline: the original calls it out of line from Shadow::calcMatrices.
__attribute__((noinline)) static void UnprojectCorners(nn::util::Vector3fType* corners, const nn::util::MatrixRowMajor4x3fType& view,
                             const nn::util::MatrixRowMajor4x4fType& projection) {
    float32x4x4_t viewProjection = nn::util::neon::MatrixMultiply4x3(view._m, projection._m);
    f32 determinant;
    float32x4x4_t inverse = nn::util::neon::MatrixInverse4x4(&determinant, viewProjection);
    for (s32 i = 0; i < 8; i++) {
        // (x, y, z, 1) through all four rows.
        float32x4_t c = corners[i]._v;
        float32x4_t t = nn::util::neon::Vector4Transform(
            nn::util::neon::VectorSet(vgetq_lane_f32(c, 0), vgetq_lane_f32(c, 1), vgetq_lane_f32(c, 2), 1.0f), inverse);
        f32 invW = 1.0f / vgetq_lane_f32(t, 3);
        float32x4_t point = {vgetq_lane_f32(t, 0) * invW, vgetq_lane_f32(t, 1) * invW,
                             vgetq_lane_f32(t, 2) * invW, 0.0f};
        corners[i]._v = point;
    }
}

namespace {

/** An empty vector with room for `count` elements. */
template <typename T>
inline std::vector<T> MakeReserved(size_t count) {
    std::vector<T> list;
    list.reserve(count);
    return list;
}

/**
 * Puts the part of `face` on the kept side of `plane` into `clipped`, and adds the points where its edges
 * cross the plane to `crossings`.
 */
inline void ClipFace(std::vector<nn::util::Vector3fType>& clipped, std::vector<nn::util::Vector3fType>& crossings,
                     const std::vector<nn::util::Vector3fType>& face, const nn::util::Vector4fType& plane) {
    using namespace nn::util::neon;
    clipped.clear();
    {
        // 1: the point is on the side cut away.
        std::vector<s32> outside;
        outside.reserve(face.size());
        for (const nn::util::Vector3fType& point : face) {
            outside.push_back(PlaneSide(plane, point) > 0.0f);
        }
        for (size_t i = 0; i < face.size(); i++) {
            size_t next = (i + 1) % face.size();
            if (!outside[i] && !outside[next]) {
                nn::util::Vector3fType following = face[next];
                clipped.push_back(following);
            } else if (!outside[i] && outside[next]) {
                // From the point outside towards the one inside.
                nn::util::Vector3fType current = face[i];
                nn::util::Vector3fType following = face[next];
                f32 lengthSquared;
                float32x4_t direction = VectorNormalize(&lengthSquared, vsubq_f32(current._v, following._v));
                nn::util::Vector3fType crossing;
                if (IntersectRay(&crossing, following, direction, plane)) {
                    clipped.push_back(crossing);
                    crossings.push_back(crossing);
                }
            } else if (outside[i] && !outside[next]) {
                nn::util::Vector3fType current = face[i];
                nn::util::Vector3fType following = face[next];
                f32 lengthSquared;
                float32x4_t direction = VectorNormalize(&lengthSquared, vsubq_f32(following._v, current._v));
                nn::util::Vector3fType crossing;
                if (IntersectRay(&crossing, current, direction, plane)) {
                    clipped.push_back(crossing);
                    crossings.push_back(crossing);
                }
                clipped.push_back(following);
            }
        }
    }
}

}  // namespace

/** Both are always false. Linked once, so that the early constant propagation leaves the calls alone. */
inline bool Never() {
    return false;
}

/** Clears a flag. */
inline void StoreFalse(bool* flag) {
    *flag = false;
}

/**
 * Cuts the convex `body` by `plane`, keeping the side the normal points away from (OGRE's ConvexBody::clip):
 * each face with at least three points keeps its points on that side (or on the plane) and gains the points
 * where its edges cross the plane; a face left with three points or more stays. The two crossings of a face
 * make one edge, and when three or more were made they are joined into the closing face, wound so that it
 * faces along the plane's normal.
 */
void ClipBody(Body* body, const nn::util::Vector4fType& plane) {
    using namespace nn::util::neon;
    Body source;
    source.swap(*body);
    body->reserve(source.size());
    std::vector<Edge> edges;
    edges.reserve(32);
    std::vector<nn::util::Vector3fType> clipped = MakeReserved<nn::util::Vector3fType>(16);
    std::vector<nn::util::Vector3fType> crossings = MakeReserved<nn::util::Vector3fType>(16);
    // FAKE: the read through a choice that is always `crossings`: SROA then puts crossings' end before its
    // begin and capacity in mem2reg's list, which gives the loops' phis the original's order. No code is left
    // of it.
    bool pickClipped;
    StoreFalse(&pickClipped);
    if (Never() && (pickClipped ? clipped : crossings).capacity() == 0) {
        return;
    }
    for (const std::vector<nn::util::Vector3fType>& face : source) {
        if (face.size() < 3) {
            continue;
        }
        ClipFace(clipped, crossings, face, plane);
        if (!(clipped.size() < 3)) {
            AddPolygon(body, clipped);
        }
        if (crossings.size() == 2) {
            Edge edge;
            edge.m_Points[0] = crossings[0];
            edge.m_Points[1] = crossings[1];
            edges.push_back(edge);
        }
        crossings.clear();
    }

    // The closing face: the edges chained by their shared points.
    nn::util::Vector3fType first;
    nn::util::Vector3fType second;
    nn::util::Vector3fType next;
    {
        // FAKE: an object nothing is stored in: the end of its life gives each return below a block of its
        // own while registers are assigned. No code and no stack slot is left of it.
        char scope;
        // FAKE: the odds make `edges` weigh more than `source` in the register allocator.
        if (__builtin_expect_with_probability(edges.size() < 3, 1, .3)) {
            return;
        }
        first = edges[0].m_Points[0];
        second = edges[0].m_Points[1];
        edges.erase(edges.begin());
        if (!TakeEdgeFrom(&next, second, &edges, &scope)) {
            return;
        }
    }
    std::vector<nn::util::Vector3fType> closing;
    closing.reserve(16);
    // Wound with the plane's normal when the first corner turns along it (within a degree).
    float32x4_t cross = VectorCross(vsubq_f32(first._v, second._v), vsubq_f32(next._v, second._v));
    float32x4_t normal = VectorClearW(plane._v);
    f32 limit = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    nn::util::Vector3fType current;
    if (std::fabs(acosf(Dot(cross, normal))) <= limit) {
        closing.push_back(next);
        closing.push_back(second);
        closing.push_back(first);
        current = first;
    } else {
        closing.push_back(first);
        closing.push_back(second);
        closing.push_back(next);
        current = next;
    }
    while (edges.size() > 0) {
        if (!TakeEdgeFrom(&next, current, &edges)) {
            break;
        }
        // The last edge leads back to the first point.
        if (edges.size() > 0) {
            closing.push_back(next);
            current = next;
        }
    }
    AddPolygon(body, closing);
}

// FAKE: orders nothing and emits nothing: 64 fences the alias walks have to step over, so that
// CalcLiSPSMMatrices' cleanup reads the body's faces again as the original's does.
#define ALIAS_FENCE_4() \
    __atomic_signal_fence(__ATOMIC_SEQ_CST); __atomic_signal_fence(__ATOMIC_SEQ_CST); \
    __atomic_signal_fence(__ATOMIC_SEQ_CST); __atomic_signal_fence(__ATOMIC_SEQ_CST)
#define ALIAS_FENCE_16() ALIAS_FENCE_4(); ALIAS_FENCE_4(); ALIAS_FENCE_4(); ALIAS_FENCE_4()
#define ALIAS_FENCE_64() ALIAS_FENCE_16(); ALIAS_FENCE_16(); ALIAS_FENCE_16(); ALIAS_FENCE_16()

/** What CalcLiSPSMMatrices is told and what it leaves behind; Shadow::calcMatrices keeps one on the stack. */
struct LiSPSMState {
    // Warp the light's projection by the light space perspective; false (DepthShadowObj's
    // "extNewMethod") fits the light's box only.
    bool m_UsesPerspective;                   // 0x00
    u8 pad_01[0x10 - 0x01];
    // The point of the slice nearest the light, written and never read.
    nn::util::Vector3fType m_NearLightPoint;  // 0x10
};

/**
 * The body's corners, each also moved by `extrudeDist` towards the light (what the map has to cover), into
 * `*bodyPointsOut`; returns the slice's corners, each once.
 */
static std::vector<nn::util::Vector3fType> CollectPoints(std::vector<nn::util::Vector3fType>* bodyPointsOut,
                                                         const Body& body,
                                                         const nn::util::Vector4fType* lightDir, f32 extrudeDist) {
    using namespace nn::util::neon;
    std::vector<nn::util::Vector3fType>& bodyPoints = *bodyPointsOut;
    std::vector<nn::util::Vector3fType> slicePoints;
    for (const std::vector<nn::util::Vector3fType>& face : body) {
        for (const nn::util::Vector3fType& point : face) {
            bodyPoints.push_back(point);
            if (std::find_if(slicePoints.begin(), slicePoints.end(), [&point](const nn::util::Vector3fType& other) {
                    return IsSamePoint(point._v, other._v);
                }) == slicePoints.end()) {
                slicePoints.push_back(point);
            }
            if (extrudeDist > 0.0f) {
                nn::util::Vector3fType extruded;
                float32x4_t offset = vmulq_n_f32(lightDir->_v, extrudeDist);
                extruded._v = vsubq_f32(point._v, offset);
                bodyPoints.push_back(extruded);
            }
        }
    }
    return slicePoints;
}

/**
 * The slice's points nearest the camera (into `*nearCamera`) and the light (into `*state`), and the turn of
 * the light's space about y; false when the slice has no `points`.
 */
inline bool TurnLightSpace(LiSPSMState* state, nn::util::Vector3fType* nearCamera,
                           nn::util::MatrixRowMajor4x4fType* projection,
                           const std::vector<nn::util::Vector3fType>& points,
                           const nn::util::MatrixRowMajor4x3fType* view,
                           const nn::util::MatrixRowMajor4x3fType* cameraView,
                           const nn::util::Vector4fType* eye) {
    using namespace nn::util::neon;
    if (points.size() == 0) {
        return false;
    }
    nearCamera->_v = NearestPoint(points, cameraView->_m);
    state->m_NearLightPoint._v = NearestPoint(points, view->_m);
    // The warp looks along y; the light space is turned about it so that the camera's
    // direction, projected from the point nearest the camera, runs along -z.
    projection->_m = MatrixMultiply4x4(projection->_m, NORMAL_TO_LIGHT_SPACE);
    {
        float32x4_t near = nearCamera->_v;
        float32x4x4_t lightSpace = MatrixMultiply4x3(view->_m, projection->_m);
        float32x4_t ahead = vaddq_f32(near, eye[1]._v);
        float32x4_t nearInLight = TransformPoint(near, lightSpace);
        float32x4_t aheadInLight = TransformPoint(ahead, lightSpace);
        float32x4_t projectedDir = VectorZero();
        projectedDir = vsetq_lane_f32(vgetq_lane_f32(aheadInLight, 0) - vgetq_lane_f32(nearInLight, 0), projectedDir, 0);
        projectedDir = vsetq_lane_f32(vgetq_lane_f32(aheadInLight, 2) - vgetq_lane_f32(nearInLight, 2), projectedDir, 2);
        if (std::fabs(VectorLength(projectedDir)) < 0.001f) {
            projectedDir = VectorSet(0.0f, 0.0f, -1.0f, 0.0f);
        } else {
            f32 lengthSquared;
            projectedDir = VectorNormalize(&lengthSquared, projectedDir);
        }
        float32x4x4_t turn;
        MatrixLookAtRightHanded(&turn, VectorZero(), projectedDir, VectorSet(0.0f, 1.0f, 0.0f, 0.0f));
        const float32x4_t rowW = {0.0f, 0.0f, 0.0f, 1.0f};
        turn.val[3] = vreinterpretq_f32_u32(
            vorrq_u32(vreinterpretq_u32_f32(VectorMaskW(turn.val[3])), vreinterpretq_u32_f32(rowW)));
        projection->_m = MatrixMultiply4x4(projection->_m, turn);
    }
    return true;
}

/**
 * The light's view and projection of cascade `index`: a light space perspective shadow map (the
 * LiSPSM of Wimmer et al., in the form of OGRE's LiSPSMShadowCameraSetup).
 * 1. The light's view `view` looks from the camera's eye along the light, its up the camera's
 *    direction (an axis when the two are within 5 degrees).
 * 2. The body: the slice of the camera's view volume the cascade covers (cascade 0 from range[0]
 *    to range[1] + 0.5, cascade 1 from range[1] - 0.5 to range[2] + 0.5, a third from
 *    range[2] - 0.5 to range[3]), clipped to the volume's box when it has one. Its corners, each
 *    also moved the extrude distance towards the light, are what the map has to cover; the
 *    corners alone (each once) are the slice's.
 * 3. `projection` turns the light space so that the camera's direction, projected, is its depth.
 * 4. With m_UsesPerspective, the perspective warp along it: its centre lies n_opt behind the
 *    slice's point nearest the camera, n_opt = near + sqrt(z0 z1) (stretched when the camera
 *    looks along the light), z0 and z1 being the camera depths where the camera's plane through
 *    that point meets the far and near sides of the body's box. No warp when they lie on both
 *    sides of the camera.
 * 5. The body's box fitted to the unit cube, with depth from 0 to 1.
 * False when the slice is empty.
 */
// FAKE: noinline: the original calls it out of line from Shadow::calcMatrices.
__attribute__((noinline)) static bool CalcLiSPSMMatrices(LiSPSMState* state, s32 index, nn::util::MatrixRowMajor4x3fType* view,
                               nn::util::MatrixRowMajor4x4fType* projection, const nn::util::Vector4fType* lightDir,
                               const nn::util::Vector4fType* range, const nn::util::MatrixRowMajor4x3fType* cameraView,
                               const nn::util::MatrixRowMajor4x4fType* cameraProjection,
                               const nn::util::Vector4fType* eye, const void* volume) {
    using namespace nn::util::neon;
    const DepthShadowObj::CasterVolume* casterVolume = static_cast<const DepthShadowObj::CasterVolume*>(volume);
    // 1. The light's view: up is the camera's direction, or the axis the light is least along
    // when the two are within 5 degrees. The light and the camera are read through their pointers
    // each time.
    float32x4_t up = eye[1]._v;
    f32 limit = cosf(nn::util::detail::FloatPi / nn::util::detail::FloatDegree180 * 5.0f);
    if (std::fabs(Dot(eye[1]._v, lightDir->_v)) > limit) {
        float32x4_t dir = lightDir->_v;
        f32 y = vgetq_lane_f32(dir, 1);
        f32 z = vgetq_lane_f32(dir, 2);
        f32 axis[3] = {0.0f, 0.0f, 0.0f};
        f32 components[3];
        vst1_f32(components, vget_low_f32(dir));
        vst1q_lane_f32(&components[2], dir, 2);
        size_t least = std::fabs(vgetq_lane_f32(dir, 0)) > std::fabs(y) ? 1 : 0;
        if (std::fabs(components[least]) > std::fabs(z)) {
            least = 2;
        }
        axis[least] = 1.0f;
        u32 last;
        std::memcpy(&last, &axis[2], sizeof(last));
        up = vcombine_f32(vld1_f32(axis), vcreate_f32(last));
    }
    MatrixLookAtRightHanded(&view->_m, eye[0]._v, vaddq_f32(lightDir->_v, eye[0]._v), up);
    nn::util::MatrixIdentity(projection);

    // 2. The slice of the camera's volume, as view depths (negative in front of the camera).
    f32 nearZ;
    f32 farZ;
    const f32* splits = reinterpret_cast<const f32*>(range);
    f32 sliceStart;
    f32 sliceEnd;
    switch (index) {
        case 0:
            sliceStart = splits[0];
            sliceEnd = splits[1];
            nearZ = -sliceStart;
            farZ = -0.5f - sliceEnd;
            break;
        case 1:
            sliceStart = splits[1];
            sliceEnd = splits[2];
            nearZ = 0.5f - sliceStart;
            farZ = -0.5f - sliceEnd;
            break;
        default:
            sliceEnd = splits[3];
            sliceStart = splits[2];
            nearZ = 0.5f - sliceStart;
            farZ = -sliceEnd;
            break;
    }
    nn::util::Vector4fType front;
    nn::util::Vector4fType back;
    nn::util::Vector4fType left;
    nn::util::Vector4fType right;
    nn::util::Vector4fType bottom;
    nn::util::Vector4fType top;
    Body body;
    // The camera volume's corners in the world, and on each of its four edges the points at the
    // slice's ends (the edges at x, y = (1, 1), (-1, 1), (-1, -1), (1, -1)).
    float32x4x4_t clipFromWorld =
        MatrixMultiply4x4(MatrixMultiply4x3(cameraView->_m, cameraProjection->_m), DEPTH_TO_SYMMETRIC);
    f32 determinant;
    float32x4x4_t worldFromClip = MatrixInverse(&determinant, clipFromWorld);
    float32x4_t near0 = TransformPoint(VectorSet(1.0f, 1.0f, -1.0f, 0.0f), worldFromClip);
    float32x4_t near1 = TransformPoint(VectorSet(-1.0f, 1.0f, -1.0f, 0.0f), worldFromClip);
    float32x4_t near2 = TransformPoint(VectorSet(-1.0f, -1.0f, -1.0f, 0.0f), worldFromClip);
    float32x4_t near3 = TransformPoint(VectorSet(1.0f, -1.0f, -1.0f, 0.0f), worldFromClip);
    float32x4_t far0 = TransformPoint(VectorSet(1.0f, 1.0f, 1.0f, 0.0f), worldFromClip);
    float32x4_t far1 = TransformPoint(VectorSet(-1.0f, 1.0f, 1.0f, 0.0f), worldFromClip);
    float32x4_t far2 = TransformPoint(VectorSet(-1.0f, -1.0f, 1.0f, 0.0f), worldFromClip);
    float32x4_t far3 = TransformPoint(VectorSet(1.0f, -1.0f, 1.0f, 0.0f), worldFromClip);
    float32x4_t eyePosition = eye[0]._v;
    // FAKE: FAKE_BARRIER: one place more between the two loads, for the original's registers.
    FAKE_BARRIER();
    float32x4_t eyeDirection = eye[1]._v;
    // The view depths of the volume's near and far sides, taken at the first edge.
    f32 nearDepth = ViewDepth(eyePosition, eyeDirection, near0);
    f32 farDepth = ViewDepth(eyePosition, eyeDirection, far0);
    float32x4_t sliceNear0 = PointInSlice(near0, far0, ViewDepth(eyePosition, eyeDirection, near0), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceNear1 = PointInSlice(near1, far1, ViewDepth(eyePosition, eyeDirection, near1), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceNear2 = PointInSlice(near2, far2, ViewDepth(eyePosition, eyeDirection, near2), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceNear3 = PointInSlice(near3, far3, ViewDepth(eyePosition, eyeDirection, near3), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceFar0 = PointInSlice(near0, far0, ViewDepth(eyePosition, eyeDirection, far0), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceFar1 = PointInSlice(near1, far1, ViewDepth(eyePosition, eyeDirection, far1), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceFar2 = PointInSlice(near2, far2, ViewDepth(eyePosition, eyeDirection, far2), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceFar3 = PointInSlice(near3, far3, ViewDepth(eyePosition, eyeDirection, far3), nearZ, farZ, nearDepth, farDepth);
    AddFace(&body, sliceNear0, sliceNear1, sliceNear2, sliceNear3);
    AddFace(&body, sliceFar1, sliceFar0, sliceFar2, sliceFar3);
    AddFace(&body, sliceFar1, sliceFar2, sliceNear2, sliceNear1);
    AddFace(&body, sliceFar0, sliceNear0, sliceNear3, sliceFar3);
    AddFace(&body, sliceFar2, sliceFar3, sliceNear3, sliceNear2);
    AddFace(&body, sliceFar0, sliceFar1, sliceNear1, sliceNear0);
    // Clipped by the six sides of the box (+z, -z, -x, +x, -y, +y).
    if (casterVolume->m_HasBox) {
        float32x4_t min = casterVolume->m_Min._v;
        float32x4_t max = casterVolume->m_Max._v;
        front = MakePlane(0.0f, 0.0f, 1.0f, max);
        ClipBody(&body, front);
        back = MakePlane(0.0f, 0.0f, -1.0f, min);
        ClipBody(&body, back);
        left = MakePlane(-1.0f, 0.0f, 0.0f, min);
        ClipBody(&body, left);
        right = MakePlane(1.0f, 0.0f, 0.0f, max);
        ClipBody(&body, right);
        bottom = MakePlane(0.0f, -1.0f, 0.0f, min);
        ClipBody(&body, bottom);
        top = MakePlane(0.0f, 1.0f, 0.0f, max);
        ClipBody(&body, top);
    }

    // The body's corners and each moved towards the light (what the map covers), and the
    // slice's corners each once.
    std::vector<nn::util::Vector3fType> bodyPoints;
    std::vector<nn::util::Vector3fType> slicePoints =
        CollectPoints(&bodyPoints, body, lightDir, casterVolume->m_ExtrudeDist);
    // 3. The points nearest the camera and the light, and the light space turned to the camera's direction.
    nn::util::Vector3fType nearPoint;
    if (bodyPoints.size() == 0 || !TurnLightSpace(state, &nearPoint, projection, slicePoints, view, cameraView, eye)) {
        return false;
    }
    float32x4_t nearCamera = nearPoint._v;

    // 4. The perspective warp.
    if (state->m_UsesPerspective) {
        float32x4x4_t lightSpace = MatrixMultiply4x3(view->_m, projection->_m);
        float32x4_t boxMin;
        float32x4_t boxMax;
        CalcBox(&boxMin, &boxMax, bodyPoints, lightSpace);
        // n_opt's stretch: 1 below PARALLEL_COSINE, then up to 21 when parallel.
        f32 cosine = std::fabs(Dot(eye[1]._v, lightDir->_v));
        f32 adjust = 1.0f;
        if (cosine >= PARALLEL_COSINE) {
            adjust = (cosine - PARALLEL_COSINE) / (1.0f - PARALLEL_COSINE) * 20.0f + 1.0f;
        }
        float32x4x4_t warp = IDENTITY;
        float32x4_t nearInLight = TransformPoint(nearCamera, lightSpace);
        f32 boxFar = vgetq_lane_f32(boxMax, 2);
        f32 boxNear = vgetq_lane_f32(boxMin, 2);
        // The camera's plane through the point nearest it, in light space (through the inverse
        // transpose).
        float32x4x4_t worldFromLight = MatrixInverse(&determinant, lightSpace);
        float32x4_t eyeDir = eye[1]._v;
        float32x4_t cameraPlane = VectorSet(vgetq_lane_f32(eyeDir, 0), vgetq_lane_f32(eyeDir, 1), vgetq_lane_f32(eyeDir, 2),
                                            -Dot(nearCamera, eyeDir));
        float32x4x4_t planeFromWorld;
        MatrixTranspose4x4(&planeFromWorld, worldFromLight);
        float32x4_t plane = Vector4Transform(cameraPlane, planeFromWorld);
        float32x4_t planeNormal = vsetq_lane_f32(0.0f, plane, 3);
        f32 normalLength = VectorLength(planeNormal);
        if (!(normalLength < FLT_EPSILON)) {
            f32 lengthSquared;
            planeNormal = VectorNormalize(&lengthSquared, planeNormal);
            f32 planeDistance = vgetq_lane_f32(plane, 3) / normalLength;
            // z0: where the line along y through the near point, at the box's far side, meets
            // the plane (upwards first); z1: the same point at the box's near side.
            float32x4_t start = VectorSet(vgetq_lane_f32(nearInLight, 0), 0.0f, boxFar, 0.0f);
            float32x4_t z0;
            if (!IntersectRay(&z0, start, VectorSet(0.0f, 1.0f, 0.0f, 0.0f), planeNormal, planeDistance) &&
                !IntersectRay(&z0, start, VectorSet(0.0f, -1.0f, 0.0f, 0.0f), planeNormal, planeDistance)) {
                z0 = VectorZero();
            }
            float32x4_t world0 = TransformPoint(z0, worldFromLight);
            float32x4_t z1 = vsetq_lane_f32(boxNear, z0, 2);
            float32x4_t world1 = TransformPoint(z1, worldFromLight);
            float32x4_t inView0 = VectorTransform(world0, cameraView->_m);
            float32x4_t inView1 = VectorTransform(world1, cameraView->_m);
            f32 depthProduct = vgetq_lane_f32(inView0, 2) * vgetq_lane_f32(inView1, 2);
            if (!(depthProduct < 0.0f)) {
                f32 nOpt = adjust * std::sqrt(depthProduct) - nearZ;
                if (nOpt > 0.0f) {
                    // A frustum from -1 to 1 whose near side is at nOpt plus the box's depth
                    // and far side at nOpt, centred nOpt behind the near point.
                    float32x4_t center =
                        vaddq_f32(vcombine_f32(vget_low_f32(nearInLight), vget_high_f32(boxMax)),
                                  vmulq_n_f32(VectorSet(0.0f, 0.0f, 1.0f, 0.0f), nOpt));
                    center = VectorNegate(center);
                    f32 boxDepth = std::fabs(boxFar - boxNear);
                    f32 nearDist = boxDepth + nOpt;
                    f32 farDist = nOpt;
                    f32 rcpDepth = -1.0f / (farDist - nearDist);
                    f32 scale = (nearDist + nearDist) * 0.5f;
                    float32x4x4_t translation = IDENTITY;
                    translation.val[3] =
                        VectorSet(vgetq_lane_f32(center, 0), vgetq_lane_f32(center, 1), vgetq_lane_f32(center, 2), 1.0f);
                    float32x4x4_t frustum;
                    frustum.val[0] = VectorSet(scale, 0.0f, 0.0f, 0.0f);
                    frustum.val[1] = VectorSet(0.0f, scale, 0.0f, 0.0f);
                    frustum.val[2] = VectorSet(0.0f, 0.0f, (farDist + nearDist) * rcpDepth, -1.0f);
                    frustum.val[3] = VectorSet(0.0f, 0.0f, (farDist + farDist) * nearDist * rcpDepth, 0.0f);
                    warp = MatrixMultiply4x4(translation, frustum);
                }
            }
        }
        projection->_m = MatrixMultiply4x4(projection->_m, warp);
    }

    // 5. The body's box onto the unit cube, then back to the light's space with depth 0 to 1.
    float32x4x4_t lightSpace = MatrixMultiply4x3(view->_m, projection->_m);
    float32x4_t boxMin;
    float32x4_t boxMax;
    CalcBox(&boxMin, &boxMax, bodyPoints, lightSpace);
    f32 minX = vgetq_lane_f32(boxMin, 0);
    f32 maxX = vgetq_lane_f32(boxMax, 0);
    f32 sumX = minX + maxX;
    f32 maxZ = vgetq_lane_f32(boxMax, 2);
    f32 maxY = vgetq_lane_f32(boxMax, 1);
    f32 minZ = vgetq_lane_f32(boxMin, 2);
    f32 minY = vgetq_lane_f32(boxMin, 1);
    f32 sizeX = maxX - minX;
    f32 sumY = minY + maxY;
    f32 sizeY = maxY - minY;
    f32 sumZ = minZ + maxZ;
    f32 sizeZ = maxZ - minZ;
    float32x4x4_t fit = IDENTITY;
    fit.val[0] = VectorSet(2.0f / sizeX, 0.0f, 0.0f, 0.0f);
    fit.val[1] = VectorSet(0.0f, 2.0f / sizeY, 0.0f, 0.0f);
    fit.val[2] = VectorSet(0.0f, 0.0f, 2.0f / sizeZ, 0.0f);
    fit.val[3] = VectorSet(-sumX / sizeX, -sumY / sizeY, -sumZ / sizeZ, 1.0f);
    projection->_m = MatrixMultiply4x4(MatrixMultiply4x4(projection->_m, fit), LIGHT_SPACE_TO_NORMAL);
    ALIAS_FENCE_64();
    return true;
}

/**
 * Works out the light's view and projection for this frame (a light space perspective shadow map unless the
 * shadow is number 3), the view-projection into `viewProj`, the corners and planes of the light's volume
 * (m_Vectors, m_RenderView), and writes the matrices to m_Params. What DepthShadowObj::calc passes: the
 * camera's view and projection matrices, its eye followed by its direction, the light's direction, the
 * distances the cascades cover (see DepthShadowObj::calc), and its CasterVolume. The label is the older,
 * invented name of the row in data/functions.csv.
 */
void Shadow::calcMatrices(const nn::util::MatrixRowMajor4x3fType& cameraView,
                          const nn::util::MatrixRowMajor4x4fType& cameraProjection, const nn::util::Vector3fType& eye,
                          const nn::util::Vector4fType& lightDir, const f32* range,
                          nn::util::MatrixRowMajor4x4fType* viewProj, bool flag, const void* volume) {
    m_Params.m_Current ^= 1;
    m_SecondParams.m_Current ^= 1;
    m_UsesFilter = true;
    if (m_Index != 3) {
        LiSPSMState state;
        state.m_UsesPerspective = !m_IsUpdated;
        m_UsesFilter = CalcLiSPSMMatrices(&state, m_Index, &m_View, &m_Projection, &lightDir,
                                          reinterpret_cast<const nn::util::Vector4fType*>(range),
                                          &cameraView, &cameraProjection,
                                          reinterpret_cast<const nn::util::Vector4fType*>(&eye), volume);
    }
    viewProj->_m = nn::util::neon::MatrixMultiply4x3(m_View._m, m_Projection._m);

    // The light's volume: the cube's corners in the world, their box and the six sides.
    for (s32 i = 0; i < 8; i++) {
        m_Vectors[i]._v = nn::util::neon::VectorSet(VOLUME_CORNERS[i][0], VOLUME_CORNERS[i][1], VOLUME_CORNERS[i][2], 0.0f);
    }
    UnprojectCorners(m_Vectors, m_View, m_Projection);
    nn::g3d::Aabb box;
    SetAabb(&box, m_Vectors, 8);
    // FAKE: FAKE_VALUE: keep m_Vectors rematerialized after SetAabb instead of live in x21.
    Shadow* self = this;
    FAKE_VALUE(self);
    self->m_RenderView.SetBoxAndPlanes(box, self->m_Vectors);

    Params* params = static_cast<Params*>(self->m_Params.m_Buffers[self->m_Params.m_Current].m_Buffer.Map());
    nn::util::MatrixStore(&params->m_ViewProjections[0], *viewProj);
    self->m_Params.unmap();
    nn::util::Vector4fType* second = static_cast<nn::util::Vector4fType*>(
        self->m_SecondParams.m_Buffers[self->m_SecondParams.m_Current].m_Buffer.Map());
    second->_v = self->m_SecondValue._v;
    self->m_SecondParams.unmap();
    // FAKE: FAKE_BARRIER_VOLATILE(): prevents tail-call elimination of m_SecondParams.unmap().
    FAKE_BARRIER_VOLATILE();
}

}  // namespace shadow
}  // namespace gfx
