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

// Takes the function by value: its argument keeps a stack slot of its own in main.
static inline void SetGetTextureSlot(Shadow& shadow, std::function<int(int)> getTextureSlot) {
    shadow.m_GetTextureSlot = getTextureSlot;
}

// Builds the shadow's `size` x `size` frame buffers (the second one with `second`), cleared to white, and
// hands them to the finalizer.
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

// 0x71009201e8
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

// Not matched: in the colour clear, main sets up the command buffer's size (0xe0) after loading the
// colour target, in another register; the rest is identical. The uniform binding lives in
// UniformBuffer::bindVertexPixel (another file, inlined only by LTO) to keep the closing tail call.
// 0x7100920de0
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

// 0x71009210c4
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

// A convex body: its faces, each a polygon of points.
typedef std::vector<std::vector<nn::util::Vector3fType>> Body;

// The corners of the cube from -1 to 1 the light's volume starts from, before UnprojectCorners
// takes them into the world.
const f32 VOLUME_CORNERS[8][3] = {
    {-1.0f, 1.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f},
    {-1.0f, 1.0f, 1.0f}, {-1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, 1.0f}, {1.0f, 1.0f, 1.0f},
};

}  // namespace

namespace {

// Clip space with depth from 0 to 1 into the one with depth from -1 to 1 (z' = 2z - w).
const float32x4x4_t DEPTH_TO_SYMMETRIC = {{
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 2.0f, 0.0f},
    {0.0f, 0.0f, -1.0f, 1.0f},
}};
// The light's space into the one the warp works in, which looks along y: (x, y, z) to (x, -z, y).
const float32x4x4_t NORMAL_TO_LIGHT_SPACE = {{
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
    {0.0f, -1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
}};
// And back, with the depth from -1 to 1 taken to 0 to 1: (x, y, z) to (x, z, y / 2 + 1 / 2).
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

// Corners closer than this on every axis are the same point.
const f32 POINT_TOLERANCE = 0.001f;
// From this cosine between the camera's and the light's directions on, the warp's distance is
// stretched (up to 21 times when they are parallel).
const f32 PARALLEL_COSINE = 0.9f;

inline f32 Dot(float32x4_t a, float32x4_t b) { return vget_lane_f32(nn::util::neon::VectorDot(a, b), 0); }

// (x, y, z, 1) through all four rows, divided by its w (w becomes 0).
inline float32x4_t TransformPoint(float32x4_t v, const float32x4x4_t& m) {
    float32x4_t t = nn::util::neon::Vector4Transform(
        nn::util::neon::VectorSet(vgetq_lane_f32(v, 0), vgetq_lane_f32(v, 1), vgetq_lane_f32(v, 2), 1.0f), m);
    f32 invW = 1.0f / vgetq_lane_f32(t, 3);
    float32x4_t point = {vgetq_lane_f32(t, 0) * invW, vgetq_lane_f32(t, 1) * invW, vgetq_lane_f32(t, 2) * invW, 0.0f};
    return point;
}

// The outward plane of a box side: its unit normal and the distance that puts `point` on it.
inline nn::util::Vector4fType MakePlane(f32 x, f32 y, f32 z, float32x4_t point) {
    nn::util::Vector4fType plane;
    plane._v = nn::util::neon::VectorSet(x, y, z, -Dot(point, nn::util::neon::VectorSet(x, y, z, 0.0f)));
    return plane;
}

// The view depth of `point`: how far the camera's eye is ahead of it along the camera's direction.
inline f32 ViewDepth(const nn::util::Vector4fType* eye, float32x4_t point) {
    return Dot(eye[1]._v, vsubq_f32(eye[0]._v, point));
}

// The point of the edge from `nearCorner` to `farCorner` (whose view depths, the depths along the
// camera's direction, negative in front of it, are `nearDepth` and `farDepth`) at view depth
// `depth` clamped to the slice from `nearZ` to `farZ`.
inline float32x4_t PointInSlice(float32x4_t nearCorner, float32x4_t farCorner, f32 depth, f32 nearZ, f32 farZ,
                                f32 nearDepth, f32 farDepth) {
    if (depth < farZ) {
        depth = farZ;
    }
    if (depth > nearZ) {
        depth = nearZ;
    }
    f32 t = (depth - farDepth) / (nearDepth - farDepth);
    return vaddq_f32(vmulq_n_f32(nearCorner, t), vmulq_n_f32(farCorner, 1.0f - t));
}

// A polygon of the body (its storage is reserved for 16 points).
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
    body->push_back(face);
}

// The point of `points` with the greatest z in the space of `view` (the nearest to its eye).
inline float32x4_t NearestPoint(const std::vector<nn::util::Vector3fType>& points, const float32x4x4_t& view) {
    float32x4_t nearest = points[0]._v;
    float32x4_t nearestInView = nn::util::neon::VectorTransform(nearest, view);
    for (u32 i = 1; i < points.size(); i++) {
        float32x4_t inView = nn::util::neon::VectorTransform(points[i]._v, view);
        if (vgetq_lane_f32(inView, 2) > vgetq_lane_f32(nearestInView, 2)) {
            nearestInView = inView;
            nearest = points[i]._v;
        }
    }
    return nearest;
}

// The box of `points` taken through `m` (each divided by its w).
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

// Where the ray from `origin` along `direction` meets the plane of unit `normal` and `distance`,
// when it does in front of the origin.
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

// Points closer than POINT_TOLERANCE on every axis (OGRE's positionEquals).
inline bool IsSamePoint(float32x4_t a, float32x4_t b) {
    float32x4_t difference = vsubq_f32(a, b);
    return !(std::fabs(vgetq_lane_f32(difference, 0)) > POINT_TOLERANCE ||
             std::fabs(vgetq_lane_f32(difference, 1)) > POINT_TOLERANCE ||
             std::fabs(vgetq_lane_f32(difference, 2)) > POINT_TOLERANCE);
}

// Takes the first edge with an end at `point` out of `edges`, its other end into `*next`.
inline bool TakeEdgeFrom(float32x4_t* next, float32x4_t point, std::vector<Edge>* edges) {
    for (std::vector<Edge>::iterator it = edges->begin(); it != edges->end(); ++it) {
        if (IsSamePoint(it->m_Points[0]._v, point)) {
            *next = it->m_Points[1]._v;
            edges->erase(it);
            return true;
        }
        if (IsSamePoint(it->m_Points[1]._v, point)) {
            *next = it->m_Points[0]._v;
            edges->erase(it);
            return true;
        }
    }
    return false;
}

}  // namespace

// nn::g3d::Aabb::Set (0x71001f2ad0) written out: main inlines it into Shadow::calcMatrices.
inline float32x4_t MakeVector3(f32 x, f32 y, f32 z) {
    float32x4_t v = nn::util::neon::VectorZero();
    v = vsetq_lane_f32(x, v, 0);
    v = vsetq_lane_f32(y, v, 1);
    v = vsetq_lane_f32(z, v, 2);
    return v;
}

inline void SetAabb(nn::g3d::Aabb* box, const nn::util::Vector3fType* points, int count) {
    float32x4_t min = points[0]._v;
    float32x4_t max = points[0]._v;
    // FAKE: FAKE_VALUE (docs/FAKES.md): base the loop on points + 1 so LSR uses index 0..0x70.
    const nn::util::Vector3fType* p = points + 1;
    FAKE_VALUE(p);
    // FAKE: unroll(disable) (docs/FAKES.md): nn::g3d::Aabb::Set is inlined at link time in main and stays rolled.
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
    // FAKE: FAKE_USE_FP_VOLATILE (docs/FAKES.md): extend zero's live range so RegAlloc gives it v1 and max v2.
    float32x4_t zero = vdupq_n_f32(0.0f);
    FAKE_USE_FP_VOLATILE(zero);
    box->min._v = min;
    box->max._v = max;
}

// 0x710091d500
// Takes the eight corners from clip space into the world: each through the inverse of
// `view` * `projection`, divided by its w.
// FAKE: noinline (docs/FAKES.md): main calls it out of line from Shadow::calcMatrices.
__attribute__((noinline)) static void UnprojectCorners(nn::util::Vector3fType* corners, const nn::util::MatrixRowMajor4x3fType& view,
                             const nn::util::MatrixRowMajor4x4fType& projection) {
    float32x4x4_t viewProjection = nn::util::neon::MatrixMultiply4x3(view._m, projection._m);
    f32 determinant;
    float32x4x4_t inverse = nn::util::neon::MatrixInverse4x4(&determinant, viewProjection);
    for (s32 i = 0; i < 8; i++) {
        // (x, y, z, 1) through all four rows (main's fmul/fmla over row 3 and its 8-wide
        // `mov v.s[0]` lane setup), not VectorTransform's vaddq of row 3.
        float32x4_t c = corners[i]._v;
        float32x4_t t = nn::util::neon::Vector4Transform(
            nn::util::neon::VectorSet(vgetq_lane_f32(c, 0), vgetq_lane_f32(c, 1), vgetq_lane_f32(c, 2), 1.0f), inverse);
        f32 invW = 1.0f / vgetq_lane_f32(t, 3);
        float32x4_t point = {vgetq_lane_f32(t, 0) * invW, vgetq_lane_f32(t, 1) * invW,
                             vgetq_lane_f32(t, 2) * invW, 0.0f};
        corners[i]._v = point;
    }
}

// 0x710091cf10
// Cuts the convex `body` by `plane`, keeping the side the normal points away from (OGRE's
// ConvexBody::clip): each face with at least three points keeps its points on that side (or on
// the plane) and gains the points where its edges cross the plane; a face left with three
// points or more (after its repeated points are dropped) stays. The crossings of each face make
// one edge, and when three or more were made they are joined into the closing face, wound so
// that it faces along the plane's normal.
// Still U: written in full; main's register allocation is not reproduced.
// FAKE: noinline (docs/FAKES.md): main calls it out of line from CalcLiSPSMMatrices.
__attribute__((noinline)) static void ClipBody(Body* body, const nn::util::Vector4fType& plane) {
    using namespace nn::util::neon;
    if (body->empty()) {
        return;
    }
    Body source;
    source.swap(*body);
    float32x4_t normal = plane._v;
    f32 distance = vgetq_lane_f32(plane._v, 3);
    std::vector<Edge> edges;
    for (const std::vector<nn::util::Vector3fType>& face : source) {
        size_t count = face.size();
        if (count < 3) {
            continue;
        }
        std::vector<nn::util::Vector3fType> clipped;
        std::vector<nn::util::Vector3fType> crossings;
        // 1: the point is on the side cut away.
        std::vector<s32> outside;
        for (const nn::util::Vector3fType& point : face) {
            outside.push_back(Dot(VectorSet(vgetq_lane_f32(point._v, 0), vgetq_lane_f32(point._v, 1),
                                            vgetq_lane_f32(point._v, 2), 1.0f),
                                  normal) > 0.0f);
        }
        for (size_t i = 0; i < count; i++) {
            size_t next = (i + 1) % count;
            const nn::util::Vector3fType& current = face[i];
            const nn::util::Vector3fType& following = face[next];
            if (!outside[i] && !outside[next]) {
                clipped.push_back(following);
            } else if (!outside[i] && outside[next]) {
                // From the point outside towards the one inside.
                f32 lengthSquared;
                float32x4_t direction = VectorNormalize(&lengthSquared, vsubq_f32(current._v, following._v));
                nn::util::Vector3fType crossing;
                if (IntersectRay(&crossing._v, following._v, direction, VectorClearW(normal), distance)) {
                    clipped.push_back(crossing);
                    crossings.push_back(crossing);
                }
            } else if (outside[i] && !outside[next]) {
                f32 lengthSquared;
                float32x4_t direction = VectorNormalize(&lengthSquared, vsubq_f32(following._v, current._v));
                nn::util::Vector3fType crossing;
                if (IntersectRay(&crossing._v, current._v, direction, VectorClearW(normal), distance)) {
                    clipped.push_back(crossing);
                    crossings.push_back(crossing);
                }
                clipped.push_back(following);
            }
        }
        if (clipped.size() >= 3) {
            // Drops each point equal to the one after it.
            for (size_t i = 0; i < clipped.size(); i++) {
                if (IsSamePoint(clipped[i]._v, clipped[(i + 1) % clipped.size()]._v)) {
                    clipped.erase(clipped.begin() + i);
                    i--;
                }
            }
            if (clipped.size() >= 3) {
                body->push_back(clipped);
            }
        }
        if (crossings.size() == 2) {
            Edge edge;
            edge.m_Points[0] = crossings[0];
            edge.m_Points[1] = crossings[1];
            edges.push_back(edge);
        }
    }
    if (edges.size() < 3) {
        return;
    }

    // The closing face: the edges chained by their shared points.
    float32x4_t first = edges[0].m_Points[0]._v;
    float32x4_t second = edges[0].m_Points[1]._v;
    edges.erase(edges.begin());
    float32x4_t next;
    if (!TakeEdgeFrom(&next, second, &edges)) {
        return;
    }
    std::vector<nn::util::Vector3fType> closing;
    closing.reserve(16);
    // Wound with the plane's normal when the first corner turns along it (within a degree).
    float32x4_t cross = VectorCross(vsubq_f32(first, second), vsubq_f32(next, second));
    bool facesNormal = std::fabs(acosf(Dot(VectorClearW(normal), cross))) <=
                       nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    float32x4_t current;
    nn::util::Vector3fType point;
    if (facesNormal) {
        point._v = next;
        closing.push_back(point);
        point._v = second;
        closing.push_back(point);
        point._v = first;
        closing.push_back(point);
        current = first;
    } else {
        point._v = first;
        closing.push_back(point);
        point._v = second;
        closing.push_back(point);
        point._v = next;
        closing.push_back(point);
        current = next;
    }
    while (!edges.empty()) {
        if (!TakeEdgeFrom(&next, current, &edges)) {
            break;
        }
        // The last edge leads back to the first point.
        if (!edges.empty()) {
            current = next;
            point._v = next;
            closing.push_back(point);
        }
    }
    body->push_back(closing);
}

// What CalcLiSPSMMatrices is told and what it leaves behind; Shadow::calcMatrices keeps one on
// the stack (names invented).
struct LiSPSMState {
    // Warp the light's projection by the light space perspective; false (DepthShadowObj's
    // "extNewMethod") fits the light's box only.
    bool m_UsesPerspective;                   // 0x00
    u8 pad_01[0x10 - 0x01];
    // The point of the slice nearest the light, written and never read.
    nn::util::Vector3fType m_NearLightPoint;  // 0x10
};


// 0x710091e2a8
// The light's view and projection of cascade `index`: a light space perspective shadow map (the
// LiSPSM of Wimmer et al., in the form of OGRE's LiSPSMShadowCameraSetup).
// 1. The light's view `view` looks from the camera's eye along the light, its up the camera's
//    direction (an axis when the two are within 5 degrees).
// 2. The body: the slice of the camera's view volume the cascade covers (cascade 0 from range[0]
//    to range[1] + 0.5, cascade 1 from range[1] - 0.5 to range[2] + 0.5, a third from
//    range[2] - 0.5 to range[3]), clipped to the volume's box when it has one. Its corners, each
//    also moved the extrude distance towards the light, are what the map has to cover; the
//    corners alone (each once) are the slice's.
// 3. `projection` turns the light space so that the camera's direction, projected, is its depth.
// 4. With m_UsesPerspective, the perspective warp along it: its centre lies n_opt behind the
//    slice's point nearest the camera, n_opt = near + sqrt(z0 z1) (stretched when the camera
//    looks along the light), z0 and z1 being the camera depths where the camera's plane through
//    that point meets the far and near sides of the body's box. No warp when they lie on both
//    sides of the camera.
// 5. The body's box fitted to the unit cube, with depth from 0 to 1.
// False when the slice is empty.
// Still U: written in full; main's register allocation and its inlined 4x4 inverse are not
// reproduced.
// FAKE: noinline (docs/FAKES.md): main calls it out of line from Shadow::calcMatrices.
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
        f32 components[3];
        vst1_f32(components, vget_low_f32(dir));
        vst1q_lane_f32(&components[2], dir, 2);
        f32 axis[3] = {0.0f, 0.0f, 0.0f};
        size_t least = std::fabs(vgetq_lane_f32(dir, 0)) > std::fabs(vgetq_lane_f32(dir, 1)) ? 1 : 0;
        if (std::fabs(components[least]) > std::fabs(vgetq_lane_f32(dir, 2))) {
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
    // The camera volume's corners in the world, and on each of its four edges the points at the
    // slice's ends (the edges at x, y = (1, 1), (-1, 1), (-1, -1), (1, -1)).
    float32x4x4_t clipFromWorld =
        MatrixMultiply4x4(MatrixMultiply4x3(cameraView->_m, cameraProjection->_m), DEPTH_TO_SYMMETRIC);
    f32 determinant;
    float32x4x4_t worldFromClip = MatrixInverse4x4(&determinant, clipFromWorld);
    float32x4_t near0 = TransformPoint(VectorSet(1.0f, 1.0f, -1.0f, 0.0f), worldFromClip);
    float32x4_t near1 = TransformPoint(VectorSet(-1.0f, 1.0f, -1.0f, 0.0f), worldFromClip);
    float32x4_t near2 = TransformPoint(VectorSet(-1.0f, -1.0f, -1.0f, 0.0f), worldFromClip);
    float32x4_t near3 = TransformPoint(VectorSet(1.0f, -1.0f, -1.0f, 0.0f), worldFromClip);
    float32x4_t far0 = TransformPoint(VectorSet(1.0f, 1.0f, 1.0f, 0.0f), worldFromClip);
    float32x4_t far1 = TransformPoint(VectorSet(-1.0f, 1.0f, 1.0f, 0.0f), worldFromClip);
    float32x4_t far2 = TransformPoint(VectorSet(-1.0f, -1.0f, 1.0f, 0.0f), worldFromClip);
    float32x4_t far3 = TransformPoint(VectorSet(1.0f, -1.0f, 1.0f, 0.0f), worldFromClip);
    // The view depths of the volume's near and far sides, taken at the first edge.
    f32 nearDepth = ViewDepth(eye, near0);
    f32 farDepth = ViewDepth(eye, far0);
    float32x4_t sliceNear0 = PointInSlice(near0, far0, ViewDepth(eye, near0), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceNear1 = PointInSlice(near1, far1, ViewDepth(eye, near1), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceNear2 = PointInSlice(near2, far2, ViewDepth(eye, near2), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceNear3 = PointInSlice(near3, far3, ViewDepth(eye, near3), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceFar0 = PointInSlice(near0, far0, ViewDepth(eye, far0), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceFar1 = PointInSlice(near1, far1, ViewDepth(eye, far1), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceFar2 = PointInSlice(near2, far2, ViewDepth(eye, far2), nearZ, farZ, nearDepth, farDepth);
    float32x4_t sliceFar3 = PointInSlice(near3, far3, ViewDepth(eye, far3), nearZ, farZ, nearDepth, farDepth);
    nn::util::Vector4fType front;
    nn::util::Vector4fType back;
    nn::util::Vector4fType left;
    nn::util::Vector4fType right;
    nn::util::Vector4fType bottom;
    nn::util::Vector4fType top;
    Body body;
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
    std::vector<nn::util::Vector3fType> slicePoints;
    f32 extrudeDist = casterVolume->m_ExtrudeDist;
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
                extruded._v = vsubq_f32(point._v, vmulq_n_f32(lightDir->_v, extrudeDist));
                bodyPoints.push_back(extruded);
            }
        }
    }
    if (bodyPoints.size() == 0 || slicePoints.size() == 0) {
        return false;
    }
    float32x4_t nearCamera = NearestPoint(slicePoints, cameraView->_m);
    state->m_NearLightPoint._v = NearestPoint(slicePoints, view->_m);

    // 3. The warp looks along y; the light space is turned about it so that the camera's
    // direction, projected from the point nearest the camera, runs along -z.
    projection->_m = MatrixMultiply4x4(projection->_m, NORMAL_TO_LIGHT_SPACE);
    {
        float32x4x4_t lightSpace = MatrixMultiply4x3(view->_m, projection->_m);
        float32x4_t nearInLight = TransformPoint(nearCamera, lightSpace);
        float32x4_t aheadInLight = TransformPoint(vaddq_f32(nearCamera, eye[1]._v), lightSpace);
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
        // The camera's plane through the point nearest it, in light space (through the inverse
        // transpose).
        float32x4x4_t worldFromLight = MatrixInverse4x4(&determinant, lightSpace);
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
            float32x4_t nearInLight = TransformPoint(nearCamera, lightSpace);
            // z0: where the line along y through the near point, at the box's far side, meets
            // the plane (upwards first); z1: the same point at the box's near side.
            float32x4_t start = VectorSet(vgetq_lane_f32(nearInLight, 0), 0.0f, vgetq_lane_f32(boxMax, 2), 0.0f);
            float32x4_t z0;
            if (!IntersectRay(&z0, start, VectorSet(0.0f, 1.0f, 0.0f, 0.0f), planeNormal, planeDistance) &&
                !IntersectRay(&z0, start, VectorSet(0.0f, -1.0f, 0.0f, 0.0f), planeNormal, planeDistance)) {
                z0 = VectorZero();
            }
            float32x4_t z1 = vsetq_lane_f32(vgetq_lane_f32(boxMin, 2), z0, 2);
            float32x4_t inView0 = VectorTransform(TransformPoint(z0, worldFromLight), cameraView->_m);
            float32x4_t inView1 = VectorTransform(TransformPoint(z1, worldFromLight), cameraView->_m);
            f32 depthProduct = vgetq_lane_f32(inView0, 2) * vgetq_lane_f32(inView1, 2);
            if (!(depthProduct < 0.0f)) {
                f32 nOpt = adjust * std::sqrt(depthProduct) - nearZ;
                if (nOpt > 0.0f) {
                    // A frustum from -1 to 1 whose near side is at nOpt plus the box's depth
                    // and far side at nOpt, centred nOpt behind the near point.
                    f32 boxDepth = std::fabs(vgetq_lane_f32(boxMax, 2) - vgetq_lane_f32(boxMin, 2));
                    f32 nearDist = boxDepth + nOpt;
                    f32 farDist = nOpt;
                    f32 rcpDepth = -1.0f / (farDist - nearDist);
                    f32 scale = (nearDist + nearDist) * 0.5f;
                    float32x4x4_t frustum;
                    frustum.val[0] = VectorSet(scale, 0.0f, 0.0f, 0.0f);
                    frustum.val[1] = VectorSet(0.0f, scale, 0.0f, 0.0f);
                    frustum.val[2] = VectorSet(0.0f, 0.0f, (farDist + nearDist) * rcpDepth, -1.0f);
                    frustum.val[3] = VectorSet(0.0f, 0.0f, (farDist + farDist) * nearDist * rcpDepth, 0.0f);
                    float32x4_t center =
                        vaddq_f32(VectorSet(vgetq_lane_f32(nearInLight, 0), vgetq_lane_f32(nearInLight, 1),
                                            vgetq_lane_f32(boxMax, 2), 0.0f),
                                  vmulq_n_f32(VectorSet(0.0f, 0.0f, 1.0f, 0.0f), nOpt));
                    float32x4x4_t translation = IDENTITY;
                    translation.val[3] = vsetq_lane_f32(1.0f, VectorNegate(center), 3);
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
    float32x4_t sum = vaddq_f32(boxMin, boxMax);
    float32x4_t size = vsubq_f32(boxMax, boxMin);
    float32x4x4_t fit = IDENTITY;
    fit.val[0] = VectorSet(2.0f / vgetq_lane_f32(size, 0), 0.0f, 0.0f, 0.0f);
    fit.val[1] = VectorSet(0.0f, 2.0f / vgetq_lane_f32(size, 1), 0.0f, 0.0f);
    fit.val[2] = VectorSet(0.0f, 0.0f, 2.0f / vgetq_lane_f32(size, 2), 0.0f);
    fit.val[3] = VectorSet(-vgetq_lane_f32(sum, 0) / vgetq_lane_f32(size, 0),
                           -vgetq_lane_f32(sum, 1) / vgetq_lane_f32(size, 1),
                           -vgetq_lane_f32(sum, 2) / vgetq_lane_f32(size, 2), 1.0f);
    projection->_m = MatrixMultiply4x4(MatrixMultiply4x4(projection->_m, fit), LIGHT_SPACE_TO_NORMAL);
    return true;
}

// 0x7100920ac4
void Shadow::calcMatrices(const nn::util::Vector3fType& cameraView, const nn::util::Vector3fType& cameraProjection,
                          const nn::util::Vector3fType& eye, const nn::util::Vector4fType& lightDir,
                          const nn::util::Vector3fType& range, nn::util::MatrixRowMajor4x4fType* viewProj,
                          bool flag, const void* volume) {
    m_Params.m_Current ^= 1;
    m_SecondParams.m_Current ^= 1;
    m_UsesFilter = true;
    if (m_Index != 3) {
        LiSPSMState state;
        state.m_UsesPerspective = !m_IsUpdated;
        m_UsesFilter = CalcLiSPSMMatrices(&state, m_Index, &m_View, &m_Projection, &lightDir,
                                          reinterpret_cast<const nn::util::Vector4fType*>(&range),
                                          reinterpret_cast<const nn::util::MatrixRowMajor4x3fType*>(&cameraView),
                                          reinterpret_cast<const nn::util::MatrixRowMajor4x4fType*>(&cameraProjection),
                                          reinterpret_cast<const nn::util::Vector4fType*>(&eye), volume);
    }
    viewProj->_m = nn::util::neon::MatrixMultiply4x3(m_View._m, m_Projection._m);

    // The light's volume: the cube's corners in the world, their box and the six sides.
    // Still U: main's box loop runs over corners 1-7 (the first corner's pass dropped) and loads
    // the stack argument `volume` inside the branch; ours runs all eight and loads it up front.
    for (s32 i = 0; i < 8; i++) {
        m_Vectors[i]._v = nn::util::neon::VectorSet(VOLUME_CORNERS[i][0], VOLUME_CORNERS[i][1], VOLUME_CORNERS[i][2], 0.0f);
    }
    UnprojectCorners(m_Vectors, m_View, m_Projection);
    nn::g3d::Aabb box;
    SetAabb(&box, m_Vectors, 8);
    // FAKE: FAKE_VALUE (docs/FAKES.md): keep m_Vectors rematerialized after SetAabb instead of live in x21.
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
    // FAKE: FAKE_BARRIER_VOLATILE() (docs/FAKES.md): prevents tail-call elimination of m_SecondParams.unmap().
    FAKE_BARRIER_VOLATILE();
}

}  // namespace shadow
}  // namespace gfx
