// gfx::DarknessFilter.
//
// Lambda numbers: main numbers the element filters of _writeStencilMask and _drawDarknessModel
// $_0-$_2, then three lambdas that left no code ($_3-$_5: here the constant buffers' fills and
// a spare one, FAKE), and the constructor's state lambdas $_6-$_14, so the constructor comes last here.

#include "gfx/darkness_filter.h"

#include <cstring>
#include <string>

#include "gfx/camera.h"
#include "gfx/darkness_event_component.h"
#include "gfx/frame_buffer.h"
#include "gfx/light_base.h"
#include "gfx/element.h"
#include "gfx/extra_materials.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "fs/file.h"
#include "fs/manager.h"
#include "gfx/util/state.h"
#include "math/matrix.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(DarknessFilter, m_Shaders) == 0x808, "");
static_assert(offsetof(DarknessFilter, m_ParamBuffer) == 0x938, "");
static_assert(offsetof(DarknessFilter, m_Scene) == 0xb78, "");
static_assert(offsetof(DarknessFilter, m_Blend) == 0xbd0, "");
static_assert(offsetof(DarknessFilter, m_Applied) == 0xc00, "");
static_assert(offsetof(DarknessFilter, m_LoadedFile) == 0xe48, "");
static_assert(offsetof(DarknessFilter, m_EventState) == 0xdd8, "");
static_assert(sizeof(DarknessFilter::EventState) == 0x48, "");
static_assert(offsetof(DarknessFilter::EventPlayer, m_SubRenderName) == 0x18, "");
static_assert(offsetof(DarknessFilter::EventPlayer, m_Unlocked) == 0x38, "");
static_assert(offsetof(DarknessFilter::EventPlayer, m_IsPlaying) == 0x4c, "");
static_assert(sizeof(DarknessFilter::EventPlayer) == 0x58, "");
static_assert(sizeof(DarknessFilter::Params) == 0x190, "");
static_assert(offsetof(DarknessFilter, m_Camera) == 0xb80, "");
static_assert(offsetof(DarknessFilter, m_TexAnimFrame) == 0xd90, "");
static_assert(offsetof(DarknessFilter, m_ChecksUnlocked) == 0xe51, "");
static_assert(offsetof(DarknessFilter, m_Lights) == 0xe60, "");
static_assert(offsetof(DarknessFilter, m_KeepsMode) == 0x1060, "");
static_assert(sizeof(DarknessFilter::Light) == 0x20, "");
static_assert(sizeof(DarknessFilter::ParamBlock) == 0x260, "");
static_assert(offsetof(DarknessFilter::ParamBlock, m_DecalHShadowViewProj) == 0xa0, "");
static_assert(offsetof(DarknessFilter::ParamBlock, m_FilterLayer2OffsetV) == 0x24c, "");
static_assert(sizeof(DarknessFilter::ModelBlock) == 0x124, "");

namespace {

// Lets `setup` write both buffers of `buffer` (inlined: main has no std::function here).
template <class Setup>
void FillBuffers(UniformBuffer& buffer, Setup setup) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map(), buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].m_Buffer.Unmap();
        buffer.m_Current ^= 1;
    }
}

// The draw element's shape mask type, if it has one.
const DarknessEventComponent::MaskType* GetMaskType(const element::Element* e) {
    return e->m_Owner.get<DarknessEventComponent::MaskType>();
}

// The two rows of the 2D rotation of a filter shadow's texture: half a turn for type 1, none
// otherwise (main builds them with its vectorised sine and cosine).
// The SDK's VectorSinCosEst with its coefficient vectors and polynomial steps in an order that gives
// main's operand order in the rotation (as Mtx43::SetRotate's copy in src/math/matrix.cpp).
inline void VectorSinCosEstLocal(float32x4_t* pOutSin, float32x4_t* pOutCos, float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(::nn::util::detail::FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-::nn::util::detail::FloatPi), x), x);
    float32x4_t cv1 = vdupq_n_f32(CosCoefficients[1]);
    float32x4_t cv4 = vdupq_n_f32(-CosCoefficients[4]);
    float32x4_t sv4 = vdupq_n_f32(-SinCoefficients[4]);
    float32x4_t sv0 = vdupq_n_f32(-SinCoefficients[0]);
    float32x4_t sv1 = vdupq_n_f32(SinCoefficients[1]);
    float32x4_t x2 = vmulq_f32(x, x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t sv2 = vdupq_n_f32(-SinCoefficients[2]);
    float32x4_t sv3 = vdupq_n_f32(SinCoefficients[3]);
    float32x4_t s = vfmaq_f32(sv1, sv0, x2);
    float32x4_t cv3 = vdupq_n_f32(CosCoefficients[3]);
    float32x4_t cv0 = vdupq_n_f32(-CosCoefficients[0]);
    float32x4_t cv2 = vdupq_n_f32(-CosCoefficients[2]);
    s = vfmaq_f32(sv2, s, x2);
    s = vfmaq_f32(sv3, s, x2);
    float32x4_t c = vfmaq_f32(cv1, cv0, x2);
    c = vfmaq_f32(cv2, c, x2);
    c = vfmaq_f32(cv3, c, x2);
    s = vfmaq_f32(sv4, s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    c = vfmaq_f32(cv4, c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    s = vmulq_f32(x, s);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    *pOutSin = s;
    *pOutCos = c;
}

// 0x71003b3fe0
inline void MatrixSetRotateXyz(math::Mtx43& mtx, const math::Vec3& v) {
    float32x4_t s, c;
    VectorSinCosEstLocal(&s, &c, v._v);
    f32 sx = vgetq_lane_f32(s, 0);
    f32 sy = vgetq_lane_f32(s, 1);
    f32 sz = vgetq_lane_f32(s, 2);
    f32 cx = vgetq_lane_f32(c, 0);
    f32 cy = vgetq_lane_f32(c, 1);
    f32 cz = vgetq_lane_f32(c, 2);
    float32x2_t sinZw = vget_high_f32(s);
    float32x2_t cosZw = vget_high_f32(c);
    float32x2_t czsz = vzip_f32(cosZw, sinZw).val[0];
    float32x4_t szcz = vcombine_f32(vzip_f32(sinZw, cosZw).val[0], vdup_n_f32(0.0f));
    float32x2_t sinY0 = {sy, 0.0f};
    float32x2_t cosYY = {cy, cy};
    float32x2_t cosY0 = {cy, 0.0f};
    float32x2_t sinYY = {sy, sy};
    float32x4_t q = vcombine_f32(vmul_f32(sinYY, czsz), vmul_f32(cosY0, float32x2_t{1.0f, 0.0f}));
    float32x4_t row1 = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, cx), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, sx));
    float32x4_t row2 = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, sx), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, cx));
    mtx._m.val[0] = vcombine_f32(vmul_f32(czsz, cosYY), vmul_f32(sinY0, float32x2_t{-1.0f, 0.0f}));
    mtx._m.val[1] = row1;
    mtx._m.val[2] = row2;
}

// The same rotation as calc() has it: the whole sine first, then the cosine, each step a value of its own
// (their order decides the order of main's constants and products).
inline void MatrixSetRotateXyzCalc(math::Mtx43& mtx, const math::Vec3& v) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(v._v, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x0 = vfmsq_f32(v._v, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x0, vdupq_n_f32(FloatPiDivided2));
    float32x4_t x1 = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(::nn::util::detail::FloatPi), x0), x0);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x1);
    float32x4_t x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-::nn::util::detail::FloatPi), x1), x1);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t sv0 = vdupq_n_f32(-SinCoefficients[0]);
    float32x4_t sv1 = vdupq_n_f32(SinCoefficients[1]);
    float32x4_t s1 = vfmaq_f32(sv1, sv0, x2);
    float32x4_t sv2 = vdupq_n_f32(-SinCoefficients[2]);
    float32x4_t s2 = vfmaq_f32(sv2, s1, x2);
    float32x4_t sv3 = vdupq_n_f32(SinCoefficients[3]);
    float32x4_t s3 = vfmaq_f32(sv3, s2, x2);
    float32x4_t sv4 = vdupq_n_f32(-SinCoefficients[4]);
    float32x4_t s4 = vfmaq_f32(sv4, s3, x2);
    float32x4_t s5 = vfmaq_f32(vdupq_n_f32(1.0f), s4, x2);
    float32x4_t s = vmulq_f32(x, s5);
    float32x4_t cv0 = vdupq_n_f32(-CosCoefficients[0]);
    float32x4_t cv1 = vdupq_n_f32(CosCoefficients[1]);
    float32x4_t c1 = vfmaq_f32(cv1, cv0, x2);
    f32 sy = vgetq_lane_f32(s, 1);
    float32x4_t cv2 = vdupq_n_f32(-CosCoefficients[2]);
    float32x4_t c2 = vfmaq_f32(cv2, c1, x2);
    float32x4_t cv3 = vdupq_n_f32(CosCoefficients[3]);
    float32x4_t c3 = vfmaq_f32(cv3, c2, x2);
    float32x4_t cv4 = vdupq_n_f32(-CosCoefficients[4]);
    float32x4_t c4 = vfmaq_f32(cv4, c3, x2);
    float32x4_t c5 = vfmaq_f32(vdupq_n_f32(1.0f), c4, x2);
    float32x4_t c = vbslq_f32(notReflected, c5, vnegq_f32(c5));
    f32 sx = vgetq_lane_f32(s, 0);
    float32x2_t sinYY = {sy, sy};
    float32x2_t cosZw = vget_high_f32(c);
    float32x2_t sinZw = vget_high_f32(s);
    float32x2_t czsz = vzip_f32(cosZw, sinZw).val[0];
    f32 cy = vgetq_lane_f32(c, 1);
    float32x2_t cosY0 = {cy, 0.0f};
    float32x2_t qLow = vmul_f32(czsz, sinYY);
    float32x2_t sinY0 = {sy, 0.0f};
    float32x2_t cosYY = {cy, cy};
    float32x2_t qHigh = vmul_f32(cosY0, float32x2_t{1.0f, 0.0f});
    float32x2_t high0 = vmul_f32(sinY0, float32x2_t{-1.0f, 0.0f});
    float32x2_t szcz2 = vzip_f32(sinZw, cosZw).val[0];
    float32x4_t q = vcombine_f32(qLow, qHigh);
    f32 cx = vgetq_lane_f32(c, 0);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x2_t low0 = vmul_f32(czsz, cosYY);
    float32x4_t a1 = vmulq_n_f32(szcz, cx);
    float32x4_t row0 = vcombine_f32(low0, high0);
    float32x4_t d1 = vmulq_n_f32(q, sx);
    float32x4_t b1 = vmulq_f32(float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}, a1);
    float32x4_t d2 = vmulq_n_f32(q, cx);
    float32x4_t a2 = vmulq_n_f32(szcz, sx);
    float32x4_t b2 = vmulq_f32(float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}, a2);
    float32x4_t row2 = vaddq_f32(b2, d2);
    float32x4_t row1 = vaddq_f32(b1, d1);
    mtx._m.val[0] = row0;
    mtx._m.val[1] = row1;
    mtx._m.val[2] = row2;
}

// The SDK's MatrixLookAtRightHanded with the three dot products taken x, y, z.
inline void LookAtCalc(float32x4x4_t* pOut, float32x4_t eye, float32x4_t target, float32x4_t up) {
    using namespace ::nn::util::neon;
    float lengthSquared;
    float32x4_t axisZ = VectorNormalize(&lengthSquared, vsubq_f32(eye, target));
    float32x4_t axisX = VectorNormalize(&lengthSquared, VectorCross(up, axisZ));
    float32x4_t axisY = VectorCross(axisZ, axisX);
    axisX = vsetq_lane_f32(vget_lane_f32(VectorDot(axisX, vnegq_f32(eye)), 1), axisX, 3);
    axisY = vsetq_lane_f32(vget_lane_f32(VectorDot(axisY, vnegq_f32(eye)), 1), axisY, 3);
    axisZ = vsetq_lane_f32(vget_lane_f32(VectorDot(axisZ, vnegq_f32(eye)), 1), axisZ, 3);
    MatrixTranspose4x3(pOut, axisX, axisY, axisZ);
}

__attribute__((noinline)) void MakeShadowTexRotate(f32* row0, f32* row1, s32 type) {
    math::Mtx43 mtx;
    f32 angle = type == 1 ? nn::util::FloatPi : 0.0f;
    f32 offset = type == 1 ? 1.0f : 0.0f;
    MatrixSetRotateXyz(mtx, math::Vec3(0.0f, 0.0f, angle));
    mtx.SetTranslate(math::Vec3(0.0f, offset, 0.0f));
    mtx.Inverse();
    row0[0] = vgetq_lane_f32(mtx._m.val[0], 0);
    row0[1] = vgetq_lane_f32(mtx._m.val[1], 0);
    row0[2] = vgetq_lane_f32(mtx._m.val[2], 0);
    row0[3] = vgetq_lane_f32(mtx._m.val[3], 0);
    row1[0] = vgetq_lane_f32(mtx._m.val[0], 1);
    row1[1] = vgetq_lane_f32(mtx._m.val[1], 1);
    row1[2] = vgetq_lane_f32(mtx._m.val[2], 1);
    row1[3] = vgetq_lane_f32(mtx._m.val[3], 1);
}

}  // namespace

namespace {

nn::util::Vector3fType MakeColor(f32 r, f32 g, f32 b) {
    nn::util::Vector3fType color;
    color._v = nn::util::neon::VectorSet(r, g, b);
    return color;
}

}  // namespace

// The defaults of both copies of the parameters (the shadow colours, the layers and waves are the
// constructor's).
DarknessFilter::Params::Params()
    : m_Mode(0), m_EnableKeepTexAspect(true), m_MasksNearReceivers(true), m_NormalCorrectDarknessExp(4.0f),
      m_TexAnimCount(60), m_TexRegionU(0.8f), m_TexValueMin(0.18f),
      m_ShadowMulColorDefault(MakeColor(0.12f, 0.06f, 0.12f)),
      m_ShadowMulColorPeraChara(MakeColor(0.2f, 0.12f, 0.2f)),
      m_ShadowMulColorBackground(MakeColor(0.12f, 0.06f, 0.12f)), m_ShadowCascadeSplit(150.0f),
      m_CascadeEyePosition(nn::util::Vector3f::ConstantZero), m_EnableFixedEye(false), m_DecalHShadowAngleDeg(0.0f),
      m_DecalHShadowHeight(80.0f), m_DecalHShadowTexScaleX(28.0f), m_DecalHShadowTexScaleY(56.0f),
      m_DecalVShadowAngleDeg(0.0f), m_DecalVShadowTexScaleX(28.0f), m_DecalVShadowTexScaleY(56.0f),
      m_DecalShadowTexAnimFrameOffset(15), m_DecalYNoiseIntensity(0.0f), m_DecalShadowWaveParam{8.0f, 0.0f, 0.0f},
      m_FilterShadows{{0, 4.0f, 2.5f}, {0, 4.0f, 2.5f}}, m_FilterShadowTexAnimFrameOffset(15),
      m_FilterShadowWaveParam{8.0f, 0.0f, 0.0f}, m_FilterLayer{0.0f, 0.0f, false},
      m_FilterLayers{{0.0f, 0.0f, false}, {0.0f, 0.0f, false}, {0.0f, 0.0f, false}},
      m_DecalLayer{0.0f, 0.0f, false}, m_DecalLayers{{0.0f, 0.0f, false}, {0.0f, 0.0f, false}, {0.0f, 0.0f, false}},
      m_FilterLayerCount(0), m_DecalLayerCount(0), m_FilterYNoiseIntensity(0.0f),
      m_FilterWave{0.5f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, true}, m_DecalWave{0.5f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, true},
      m_FilterMulVelocity{1.0f, 1.0f}, m_DecalMulVelocity{1.0f, 1.0f}, m_ShadowCount(2) {}

// 0x71003b27fc (the deleting destructor is 0x71003b2dc4)
DarknessFilter::~DarknessFilter() {
    util::FinalizeBlendState(&m_Blend);
    m_DepthTest.Finalize(&g_Manager->m_Device);
    m_NoDepth.Finalize(&g_Manager->m_Device);
    m_LinearSampler.finalize();
    m_ClampSampler.finalize();
    m_Finalizer.finalize();
    m_ParamBuffer.finalize();
}

// Plays the events of the filter's "darkness_event" list one frame at a time. The five values an
// event animates are named in its m_Params; `state` receives the filter shadows' and the decal
// shadows' progress with the line each one follows, and the frame of the texture animation;
// `params` supplies the texture animation's length. Called with nulls to skip ahead
// (SetFillMode_DarknssFilter).
// TODO: main copies each event, looks the names up with the map's operator[] and builds the
// sub render params name through std::string insertions; this follows the draft's control flow,
// not its instruction sequence, so the function stays U.
static void applyEventTrack(DarknessFilter::Event& event, s32 frame, const char* name,
                            f32* progress, DarknessFilter::EventTrack* track) {
    DarknessFilter::EventParam param = event.m_Params[name];
    if (!param.m_UseLock) {
        f32 elapsed = static_cast<f32>(frame) - event.m_BeginTime;
        track->m_Start = param.m_Start;
        track->m_Elapsed = elapsed <= 0.0f ? 0.0f : elapsed;
        track->m_Slope = (param.m_End - param.m_Start) / (event.m_EndTime - event.m_BeginTime);
        *progress = param.m_Start;
    }
}

// 0x71003b0990
void DarknessFilter::EventPlayer::play(Params* params, EventState* state) {
    for (bool& unlocked : m_Unlocked) {
        unlocked = false;
    }
    if (!m_IsPreviewing || !m_IsEnded) {
        if (m_IsPreviewing) {
            m_IsPreviewing = false;
            m_Frame = m_RestartFrame;
        }
        for (const Event& source : m_Events) {
        Event event = source;
        // A value an event leaves unlocked stays free for the events after it.
        m_Unlocked[0] |= !event.m_Params["filterShadow0_Progress"].m_UseLock;
        m_Unlocked[1] |= !event.m_Params["filterShadow1_Progress"].m_UseLock;
        m_Unlocked[2] |= !event.m_Params["decalHShadowProgress"].m_UseLock;
        m_Unlocked[3] |= !event.m_Params["decalVShadowProgress"].m_UseLock;

        s32 begin = static_cast<s32>(event.m_BeginTime);
        s32 end = static_cast<s32>(event.m_EndTime);
        if (m_Frame >= begin && m_Frame <= end) {
            if (state != nullptr) {
                // Each value a running event moves: its progress, and the track it follows (the
                // frames since the event began, the change per frame and the first value).
                applyEventTrack(event, m_Frame, "filterShadow0_Progress",
                                &state->m_FilterShadowProgress[0], &state->m_FilterShadowTracks[0]);
                applyEventTrack(event, m_Frame, "filterShadow1_Progress",
                                &state->m_FilterShadowProgress[1], &state->m_FilterShadowTracks[1]);
                applyEventTrack(event, m_Frame, "decalHShadowProgress",
                                &state->m_DecalHProgress, &state->m_DecalHTrack);
                applyEventTrack(event, m_Frame, "decalVShadowProgress",
                                &state->m_DecalVProgress, &state->m_DecalVTrack);
            }
            // The sub render params change: "default", or "C" and the id, blended from m_Start to m_End
            // over the event.
            EventParam change = event.m_Params["subRenderParamsChange"];
            if (!change.m_UseLock && !m_IsEnded) {
                std::string name = change.m_Id > 0 ? "C" + std::to_string(change.m_Id) : "default";
                const RenderParamsEntry* current = g_Manager->m_Renderer->m_SubParamsTo;
                std::string currentName = current != nullptr ? current->m_Category : "Undefined";
                if (name != currentName) {
                    f32 rate = static_cast<f32>(m_Frame - begin) / static_cast<f32>(end - begin);
                    f32 blended = (1.0f - rate) * change.m_Start + rate * change.m_End;
                    m_SubRenderName = name;
                    m_SubRenderValue = blended;
                    g_Manager->m_Renderer->changeSubRenderParamsDirect(std::move(name), blended, false);
                }
            }
        }
        }
    }
    finishFrame(params, state);
}

// The end of play: reports the frame, then steps it.
void DarknessFilter::EventPlayer::finishFrame(Params* params, EventState* state) {
    if (params != nullptr) {
        s32 count = params->m_TexAnimCount;
        state->m_TexFrame = count != 0 ? m_Frame % count : m_Frame;
        state->m_Frame = static_cast<f32>(m_Frame);
    }
    if (m_IsPlaying || m_IsPreviewing) {
        s32 frame = m_Frame++;
        if (m_EndFrame <= frame) {
            m_Frame = m_Loops || m_IsPreviewing ? m_StartFrame : m_EndFrame;
        }
    }
}

namespace {

f32 Flag(bool value) { return value ? 1.0f : 0.0f; }

// The orthographic projection the decal shadows use: a square one unit wide, from 0.1 to 100 in
// front of the view (the SDK's MatrixOrthographicOffCenterRightHanded of constant arguments).
math::Mtx44 DecalShadowProjection() {
    const f32 nearClip = 0.1f;
    const f32 farClip = 100.0f;
    return math::Mtx44(2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f / (farClip - nearClip), 0.0f,
                       -0.0f, -0.0f, -nearClip / (farClip - nearClip), 1.0f);
}

// Stores the matrix transposed, as the shaders read it (four columns of four).
void StoreTransposed(f32* out, const math::Mtx44& matrix) { vst4q_f32(out, matrix._m); }

}  // namespace

// Once a frame: reads the textures of the loaded file when it is ready, steps the events, follows
// the camera and the screen, and fills the two constant buffers the darkness shaders read: the
// parameters (with the two decal shadows' view and projection matrices) and the lit circles.
// 0x71003b2e08
void DarknessFilter::calc() {
    LoadedFile* loaded = m_LoadedFile.get();
    if (!loaded->m_IsSetUp && loaded->m_File != nullptr && loaded->m_File->isFlag(fs::File::FLAG_READY)) {
        loaded->m_Contents.clear();
        nn::gfx::ResTextureFile* textures = nn::gfx::ResTextureFile::ResCast(loaded->m_File->getData());
        for (s32 i = 0; i < textures->GetTextureCount(); i++) {
            s32 index = textures->FindTextureIndex(textures->GetTextureName(i));
            nn::gfx::DescriptorSlot slot = textures->GetResTexture(index)->GetUserDescriptorSlot();
            loaded->m_Contents.push_back(slot);
        }
        loaded->m_IsSetUp = true;
    }

    // While the events are paused the values the parameters hold are what is drawn.
    if (m_EventPlayer != nullptr) {
        m_EventPlayer->play(&m_Applied, &m_EventState);
        if (m_EventPlayer->m_IsPaused) {
            memcpy(&m_EventState, &m_TexAnimFrame, sizeof(m_EventState));
        }
    }
    if (!m_Applied.m_EnableFixedEye) {
        m_Applied.m_CascadeEyePosition = m_Camera->m_View->m_Eye;
    }
    ScreenSpaceObj::calc();

    ParamBlock* params = m_ParamBuffer.map<ParamBlock>();
    if (params != nullptr) {
        const Params& applied = m_Applied;
        vst1q_f32(params->m_ShadowMulColorDefault,
                  nn::util::neon::VectorSet(vgetq_lane_f32(applied.m_ShadowMulColorDefault._v, 0),
                                            vgetq_lane_f32(applied.m_ShadowMulColorDefault._v, 1),
                                            vgetq_lane_f32(applied.m_ShadowMulColorDefault._v, 2), 1.0f));
        vst1q_f32(params->m_ShadowMulColorPeraChara,
                  nn::util::neon::VectorSet(vgetq_lane_f32(applied.m_ShadowMulColorPeraChara._v, 0),
                                            vgetq_lane_f32(applied.m_ShadowMulColorPeraChara._v, 1),
                                            vgetq_lane_f32(applied.m_ShadowMulColorPeraChara._v, 2), 1.0f));
        vst1q_f32(params->m_ShadowMulColorBackground,
                  nn::util::neon::VectorSet(vgetq_lane_f32(applied.m_ShadowMulColorBackground._v, 0),
                                            vgetq_lane_f32(applied.m_ShadowMulColorBackground._v, 1),
                                            vgetq_lane_f32(applied.m_ShadowMulColorBackground._v, 2), 1.0f));
        vst1q_f32(params->m_CascadeEyePosition,
                  nn::util::neon::VectorSet(vgetq_lane_f32(applied.m_CascadeEyePosition._v, 0),
                                            vgetq_lane_f32(applied.m_CascadeEyePosition._v, 1),
                                            vgetq_lane_f32(applied.m_CascadeEyePosition._v, 2), 1.0f));
        params->m_ShadowCascadeSplitSquared = applied.m_ShadowCascadeSplit * applied.m_ShadowCascadeSplit;
        params->m_FilterShadow0Progress = m_EventState.m_FilterShadowProgress[0];
        params->m_FilterShadow1Progress = m_EventState.m_FilterShadowProgress[1];
        params->m_Frame = m_EventState.m_Frame;
        params->m_FilterShadow0TexScale[0] = applied.m_FilterShadows[0].m_TexScaleX;
        params->m_FilterShadow0TexScale[1] = applied.m_FilterShadows[0].m_TexScaleY;
        params->m_FilterShadow1TexScale[0] = applied.m_FilterShadows[1].m_TexScaleX;
        params->m_FilterShadow1TexScale[1] = applied.m_FilterShadows[1].m_TexScaleY;
        MakeShadowTexRotate(params->m_FilterShadow0TexRotate.m_Row0, params->m_FilterShadow0TexRotate.m_Row1,
                            applied.m_FilterShadows[0].m_Type);
        MakeShadowTexRotate(params->m_FilterShadow1TexRotate.m_Row0, params->m_FilterShadow1TexRotate.m_Row1,
                            applied.m_FilterShadows[1].m_Type);

        // Each decal shadow is a view from a point the event slides along a line, through the same
        // small orthographic projection. The horizontal one looks straight down, with its up turned by
        // its angle about y; the vertical one looks along -z, with its up turned about z.
        const math::Mtx44 projection = DecalShadowProjection();
        const math::Vec3 up(0.0f, 1.0f, 0.0f);
        const math::Vec3 forward(0.0f, 0.0f, -1.0f);
        {
            const f32 deg = applied.m_DecalHShadowAngleDeg;
            const f32 pitch = -nn::util::FloatPi * 0.5f;
            f32 angle = nn::util::DegreeToRadian(deg);
            math::Mtx43 turn;
            MatrixSetRotateXyzCalc(turn, math::Vec3(0.0f, angle, 0.0f));
            math::Mtx43 lookDown;
            MatrixSetRotateXyzCalc(lookDown, math::Vec3(pitch, angle, 0.0f));
            math::Vec3 eye = turn.TransformNormal(forward) * m_EventState.m_DecalHProgress;
            math::Vec3 direction = lookDown.TransformNormal(forward);
            math::Vec3 target = eye + direction;
            math::Mtx43 view;
            LookAtCalc(&view._m, eye._v, target._v, lookDown.TransformNormal(up)._v);
            math::Mtx44 viewProj = view * projection;
            StoreTransposed(params->m_DecalHShadowViewProj, viewProj);
        }
        {
            f32 angle = nn::util::DegreeToRadian(applied.m_DecalVShadowAngleDeg);
            math::Mtx43 turn;
            MatrixSetRotateXyzCalc(turn, math::Vec3(0.0f, 0.0f, angle));
            math::Vec3 eye = turn.TransformNormal(up) * m_EventState.m_DecalVProgress;
            math::Vec3 target = eye + forward;
            math::Mtx43 view;
            LookAtCalc(&view._m, eye._v, target._v, turn.TransformNormal(up)._v);
            StoreTransposed(params->m_DecalVShadowViewProj, view * projection);
        }

        params->m_DecalHShadowHeight = applied.m_DecalHShadowHeight;
        params->m_DecalShadowWaveParam[0] = applied.m_DecalShadowWaveParam[0];
        params->m_DecalShadowWaveParam[1] = applied.m_DecalShadowWaveParam[1];
        params->m_DecalShadowWaveParam[2] = applied.m_DecalShadowWaveParam[2];
        params->m_DecalHShadowInvTexScaleX = 1.0f / applied.m_DecalHShadowTexScaleX;
        params->m_DecalHShadowInvTexScaleY = 1.0f / applied.m_DecalHShadowTexScaleY;
        params->m_DecalVShadowInvTexScaleX = 1.0f / applied.m_DecalVShadowTexScaleX;
        params->m_DecalVShadowInvTexScaleY = 1.0f / applied.m_DecalVShadowTexScaleY;
        params->m_TexFrame = static_cast<f32>(m_EventState.m_TexFrame % applied.m_TexAnimCount);
        params->m_DecalShadowTexAnimFrameOffset = static_cast<f32>(applied.m_DecalShadowTexAnimFrameOffset);
        params->m_FilterShadowTexAnimFrameOffset = static_cast<f32>(applied.m_FilterShadowTexAnimFrameOffset);
        params->m_TexAnimCount = static_cast<f32>(applied.m_TexAnimCount);
        params->m_TexRegionU = applied.m_TexRegionU;
        params->m_DecalYNoiseIntensity = applied.m_DecalYNoiseIntensity;
        params->m_TexValueMin = applied.m_TexValueMin;
        params->m_NormalCorrectDarknessExp = applied.m_NormalCorrectDarknessExp;
        params->m_FilterShadowWaveParam[0] = applied.m_FilterShadowWaveParam[0];
        params->m_FilterShadowWaveParam[1] = applied.m_FilterShadowWaveParam[1];
        params->m_FilterShadowWaveParam[2] = applied.m_FilterShadowWaveParam[2];
        params->pad_16c = 0.0f;
        params->m_FilterLayer0Offset = applied.m_FilterLayers[0].m_Offset;
        params->m_FilterLayer0UseMirror = Flag(applied.m_FilterLayers[0].m_UseMirror);
        params->m_FilterLayer1Offset = applied.m_FilterLayers[1].m_Offset;
        params->m_FilterLayer1UseMirror = Flag(applied.m_FilterLayers[1].m_UseMirror);
        params->m_FilterLayerCount = static_cast<f32>(applied.m_FilterLayerCount);
        params->m_ShadowCount = static_cast<f32>(applied.m_ShadowCount);
        params->m_FilterYNoiseIntensity = applied.m_FilterYNoiseIntensity;
        params->m_FilterWaveGradation = applied.m_FilterWave.m_Gradation;
        params->m_FilterWaveOffset = applied.m_FilterWave.m_Offset;
        params->m_FilterWaveFrequency = applied.m_FilterWave.m_Frequency;
        params->m_FilterWaveAmplitude = applied.m_FilterWave.m_Amplitude;
        params->m_FilterWaveSpeed = applied.m_FilterWave.m_Speed;
        params->m_FilterWaveGradationExp = applied.m_FilterWave.m_GradationExp;
        params->m_DecalLayer0Offset = applied.m_DecalLayers[0].m_Offset;
        params->m_DecalLayer0UseMirror = Flag(applied.m_DecalLayers[0].m_UseMirror);
        params->m_DecalLayer1Offset = applied.m_DecalLayers[1].m_Offset;
        params->m_DecalLayer1UseMirror = Flag(applied.m_DecalLayers[1].m_UseMirror);
        params->m_DecalLayerCount = static_cast<f32>(applied.m_DecalLayerCount);
        params->m_DecalWaveOffset = applied.m_DecalWave.m_Offset;
        params->m_DecalWaveFrequency = applied.m_DecalWave.m_Frequency;
        params->m_DecalWaveAmplitude = applied.m_DecalWave.m_Amplitude;
        params->m_DecalWaveSpeed = applied.m_DecalWave.m_Speed;
        params->m_DecalWaveGradation = applied.m_DecalWave.m_Gradation;
        params->m_DecalWaveGradationExp = applied.m_DecalWave.m_GradationExp;
        params->m_FilterLayerOffset = applied.m_FilterLayer.m_Offset;
        params->m_FilterLayerUseMirror = Flag(applied.m_FilterLayer.m_UseMirror);
        params->m_DecalLayerOffset = applied.m_DecalLayer.m_Offset;
        params->m_DecalLayerUseMirror = Flag(applied.m_DecalLayer.m_UseMirror);
        // The event tracks, each followed by the velocity range of the filter or of the decal.
        params->m_FilterShadow0Elapsed = m_EventState.m_FilterShadowTracks[0].m_Elapsed;
        params->m_FilterShadow0Slope = m_EventState.m_FilterShadowTracks[0].m_Slope;
        params->m_FilterMaxMulVelocity = applied.m_FilterMulVelocity.m_Max;
        params->m_FilterMinMulVelocity = applied.m_FilterMulVelocity.m_Min;
        params->m_FilterShadow1Elapsed = m_EventState.m_FilterShadowTracks[1].m_Elapsed;
        params->m_FilterShadow1Slope = m_EventState.m_FilterShadowTracks[1].m_Slope;
        params->m_FilterMaxMulVelocity2 = applied.m_FilterMulVelocity.m_Max;
        params->m_FilterMinMulVelocity2 = applied.m_FilterMulVelocity.m_Min;
        params->m_DecalHShadowElapsed = m_EventState.m_DecalHTrack.m_Elapsed;
        params->m_DecalHShadowSlope = m_EventState.m_DecalHTrack.m_Slope;
        params->m_DecalMaxMulVelocity = applied.m_DecalMulVelocity.m_Max;
        params->m_DecalMinMulVelocity = applied.m_DecalMulVelocity.m_Min;
        params->m_DecalVShadowElapsed = m_EventState.m_DecalVTrack.m_Elapsed;
        params->m_DecalVShadowSlope = m_EventState.m_DecalVTrack.m_Slope;
        params->m_DecalMaxMulVelocity2 = applied.m_DecalMulVelocity.m_Max;
        params->m_DecalMinMulVelocity2 = applied.m_DecalMulVelocity.m_Min;
        params->m_FilterWaveEnable = Flag(applied.m_FilterWave.m_Enable);
        params->m_DecalWaveEnable = Flag(applied.m_DecalWave.m_Enable);
        params->m_EnableKeepTexAspect = Flag(applied.m_EnableKeepTexAspect);
        params->m_FilterLayer2Offset = applied.m_FilterLayers[2].m_Offset;
        params->m_FilterLayer2UseMirror = Flag(applied.m_FilterLayers[2].m_UseMirror);
        params->m_DecalLayer2Offset = applied.m_DecalLayers[2].m_Offset;
        params->m_DecalLayer2UseMirror = Flag(applied.m_DecalLayers[2].m_UseMirror);
        params->m_FilterLayerOffsetV = applied.m_FilterLayer.m_OffsetV;
        params->m_FilterLayer0OffsetV = applied.m_FilterLayers[0].m_OffsetV;
        params->m_FilterLayer1OffsetV = applied.m_FilterLayers[1].m_OffsetV;
        params->m_FilterLayer2OffsetV = applied.m_FilterLayers[2].m_OffsetV;
        params->m_DecalLayerOffsetV = applied.m_DecalLayer.m_OffsetV;
        params->m_DecalLayer0OffsetV = applied.m_DecalLayers[0].m_OffsetV;
        params->m_DecalLayer1OffsetV = applied.m_DecalLayers[1].m_OffsetV;
        params->m_DecalLayer2OffsetV = applied.m_DecalLayers[2].m_OffsetV;
        m_ParamBuffer.unmap();
    }

    // The lit circles are the dark flames: the point lights of the enabled light groups that have
    // the alternative falloff (ParamD8).
    const std::vector<std::shared_ptr<LightGroup>>& groups = m_Manager->m_Renderer->m_LightGroups;
    for (s32 i = 0; i < LIGHT_COUNT; i++) {
        m_Lights[i].m_Position._v = nn::util::Vector3f::ConstantZero._v;
        m_Lights[i].m_Radius = 0.0f;
    }
    s32 lightCount = 0;
    for (const std::shared_ptr<LightGroup>& groupPtr : groups) {
        if (static_cast<u32>(lightCount) >= LIGHT_COUNT) {
            break;
        }
        LightGroup* group = groupPtr.get();
        if (!group->m_IsEnabled) {
            continue;
        }
        size_t count = group->m_Lights.size();
        for (size_t j = 0; j < count; j++) {
            const std::shared_ptr<LightInfo>& light = group->m_Lights[j];
            bool lit = light->m_Visible && light->m_Intensity > 0.0f && light->m_AnimIntensity > 0.0f &&
                       light->m_IntensitySubMul > 0.0f;
            if (!lit && light->m_ParamD8 != 0) {
                continue;
            }
            if (light->m_Type != LightInfo::TYPE_POINT || light->m_ParamD8 == 0) {
                continue;
            }
            m_Lights[lightCount].m_Position = light->m_Position;
            f32 radius;
            if (light->m_RadiusScale) {
                // Scaled by its bone, but kept within a range.
                f32 maxRadius = light->m_Type == LightInfo::TYPE_SPOT ? 1000.0f : 200.0f;
                radius = std::max(light->m_OuterRadius * light->m_RadiusScaleFactor, 0.02f);
                if (radius > maxRadius) {
                    radius = maxRadius;
                }
            } else {
                radius = light->m_OuterRadius;
            }
            m_Lights[lightCount].m_Radius = radius;
            lightCount++;
        }
    }

    ModelBlock* model = m_ModelBuffer.map<ModelBlock>();
    if (model == nullptr) {
        return;
    }
    for (s32 i = 0; i < LIGHT_COUNT; i++) {
        vst1q_f32(model->m_Lights[i],
                  nn::util::neon::VectorSet(vgetq_lane_f32(m_Lights[i].m_Position._v, 0),
                                            vgetq_lane_f32(m_Lights[i].m_Position._v, 1),
                                            vgetq_lane_f32(m_Lights[i].m_Position._v, 2), m_Lights[i].m_Radius));
    }
    // Both groups are read whole before they are stored.
    f32 fadeEnable = Flag(m_CustomFadeEnable);
    f32 fadeWidth = m_FadeWidth;
    f32 fadeExp = m_FadeExp;
    f32 lightIntensity = m_LightIntensity;
    model->m_CustomFadeEnable = fadeEnable;
    model->m_FadeWidth = fadeWidth;
    model->m_FadeExp = fadeExp;
    model->m_LightIntensity = lightIntensity;
    f32 specialEnable = Flag(m_EnableSpecialLightIntensity);
    f32 specialMaterialId = static_cast<f32>(m_SpecialMaterialId);
    f32 specialIntensity = m_SpecialLightIntensity;
    model->m_EnableSpecialLightIntensity = specialEnable;
    model->m_SpecialMaterialId = specialMaterialId;
    model->m_SpecialLightIntensity = specialIntensity;
    model->pad_11c = 0.0f;
    model->m_LightCount = lightCount;
    m_ModelBuffer.unmap();
}

bool DarknessFilter::destroy() {
    LoadedFile* loaded = m_LoadedFile.get();
    if (loaded->m_File != nullptr) {
        loaded->m_File->m_Manager->release(loaded->m_File);
        loaded->m_File = nullptr;
    }
    m_Manager->delayDelete(this);
    return false;
}

bool DarknessFilter::onEvent(s32 event, const void* arg) {
    if (event == 1 || event == 9) {
        _resetEvents();
        return true;
    }
    return false;
}

void DarknessFilter::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("darkness_filter");
    if (!exchangeVisible(archive)) {
        archive.popPrefix();
        return;
    }
    {
        if (!archive.m_IsReading) {
            if (!m_KeepsMode) {
                archive.exchange("mode", &m_Applied.m_Mode, m_Applied.m_Mode);
            }
        } else {
            m_Applied.m_Mode = 5;
            archive.exchange("mode", &m_Applied.m_Mode, m_Applied.m_Mode);
        }
        archive.exchange("normalCorrectDarknessExp", &m_Applied.m_NormalCorrectDarknessExp, m_Applied.m_NormalCorrectDarknessExp);
        archive.exchange("enableKeepTexAspect", &m_Applied.m_EnableKeepTexAspect, m_Applied.m_EnableKeepTexAspect);
        archive.exchange("texAnimFrame", &m_TexAnimFrame, m_TexAnimFrame);
        archive.exchange("texAnimCount", &m_Applied.m_TexAnimCount, m_Applied.m_TexAnimCount);
        archive.exchange("texRegionU", &m_Applied.m_TexRegionU, m_Applied.m_TexRegionU);
        archive.exchange("texValueMin", &m_Applied.m_TexValueMin, m_Applied.m_TexValueMin);
        archive.exchange("shadowMulColor_Default", &m_Applied.m_ShadowMulColorDefault, m_Applied.m_ShadowMulColorDefault);
        archive.exchange("shadowMulColor_PeraChara", &m_Applied.m_ShadowMulColorPeraChara, m_Applied.m_ShadowMulColorPeraChara);
        archive.exchange("shadowMulColor_Background", &m_Applied.m_ShadowMulColorBackground,
                         m_Applied.m_ShadowMulColorBackground);
        archive.exchange("shadowCascadeSplit", &m_Applied.m_ShadowCascadeSplit, m_Applied.m_ShadowCascadeSplit);
        archive.exchange("cascadeEyePosition", &m_Applied.m_CascadeEyePosition, nn::util::Vector3f::ConstantZero);
        archive.exchange("enableFixedEye", &m_Applied.m_EnableFixedEye, false);
        archive.exchange("decalHShadowAngleDeg", &m_Applied.m_DecalHShadowAngleDeg, m_Applied.m_DecalHShadowAngleDeg);
        archive.exchange("decalHShadowHeight", &m_Applied.m_DecalHShadowHeight, m_Applied.m_DecalHShadowHeight);
        archive.exchange("decalHShadowTexScaleX", &m_Applied.m_DecalHShadowTexScaleX, m_Applied.m_DecalHShadowTexScaleX);
        archive.exchange("decalHShadowTexScaleY", &m_Applied.m_DecalHShadowTexScaleY, m_Applied.m_DecalHShadowTexScaleY);
        archive.exchange("decalHShadowProgress", &m_DecalHShadowProgress, m_DecalHShadowProgress);
        archive.exchange("decalVShadowTexScaleX", &m_Applied.m_DecalVShadowTexScaleX, m_Applied.m_DecalVShadowTexScaleX);
        archive.exchange("decalVShadowTexScaleY", &m_Applied.m_DecalVShadowTexScaleY, m_Applied.m_DecalVShadowTexScaleY);
        archive.exchange("decalVShadowProgress", &m_DecalVShadowProgress, m_DecalVShadowProgress);
        archive.exchange("filterShadow0_Type", &m_Applied.m_FilterShadows[0].m_Type, m_Applied.m_FilterShadows[0].m_Type);
        archive.exchange("filterShadow0_TexScaleX", &m_Applied.m_FilterShadows[0].m_TexScaleX,
                         m_Applied.m_FilterShadows[0].m_TexScaleX);
        archive.exchange("filterShadow0_TexScaleY", &m_Applied.m_FilterShadows[0].m_TexScaleY,
                         m_Applied.m_FilterShadows[0].m_TexScaleY);
        archive.exchange("filterShadow0_Progress", &m_FilterShadowProgress[0], m_FilterShadowProgress[0]);
        archive.exchange("filterShadow1_Type", &m_Applied.m_FilterShadows[1].m_Type, m_Applied.m_FilterShadows[1].m_Type);
        archive.exchange("filterShadow1_TexScaleX", &m_Applied.m_FilterShadows[1].m_TexScaleX,
                         m_Applied.m_FilterShadows[1].m_TexScaleX);
        archive.exchange("filterShadow1_TexScaleY", &m_Applied.m_FilterShadows[1].m_TexScaleY,
                         m_Applied.m_FilterShadows[1].m_TexScaleY);
        archive.exchange("filterShadow1_Progress", &m_FilterShadowProgress[1], m_FilterShadowProgress[1]);
        archive.exchange("shadowCascadeSplit", &m_Applied.m_ShadowCascadeSplit, m_Applied.m_ShadowCascadeSplit);
        archive.exchange("filterShadowTexAnimFrameOffset", &m_Applied.m_FilterShadowTexAnimFrameOffset,
                         m_Applied.m_FilterShadowTexAnimFrameOffset);
        archive.exchange("filterShadowWaveParamX", &m_Applied.m_FilterShadowWaveParam[0], m_Applied.m_FilterShadowWaveParam[0]);
        archive.exchange("filterShadowWaveParamY", &m_Applied.m_FilterShadowWaveParam[1], m_Applied.m_FilterShadowWaveParam[1]);
        archive.exchange("filterShadowWaveParamZ", &m_Applied.m_FilterShadowWaveParam[2], m_Applied.m_FilterShadowWaveParam[2]);
        archive.exchange("decalShadowWaveParamX", &m_Applied.m_DecalShadowWaveParam[0], m_Applied.m_DecalShadowWaveParam[0]);
        archive.exchange("decalShadowWaveParamY", &m_Applied.m_DecalShadowWaveParam[1], m_Applied.m_DecalShadowWaveParam[1]);
        archive.exchange("decalShadowWaveParamZ", &m_Applied.m_DecalShadowWaveParam[2], m_Applied.m_DecalShadowWaveParam[2]);
        archive.exchange("filterYNoiseIntensity", &m_Applied.m_FilterYNoiseIntensity, m_Applied.m_FilterYNoiseIntensity);
        archive.exchange("filterLayer_Offset", &m_Applied.m_FilterLayer.m_Offset, m_Applied.m_FilterLayer.m_Offset);
        archive.exchange("filterLayer_OffsetV", &m_Applied.m_FilterLayer.m_OffsetV, m_Applied.m_FilterLayer.m_OffsetV);
        archive.exchange("filterLayer_UseMirror", &m_Applied.m_FilterLayer.m_UseMirror, m_Applied.m_FilterLayer.m_UseMirror);
        archive.exchange("filterLayer0_Offset", &m_Applied.m_FilterLayers[0].m_Offset, m_Applied.m_FilterLayers[0].m_Offset);
        archive.exchange("filterLayer0_OffsetV", &m_Applied.m_FilterLayers[0].m_OffsetV, m_Applied.m_FilterLayers[0].m_OffsetV);
        archive.exchange("filterLayer0_UseMirror", &m_Applied.m_FilterLayers[0].m_UseMirror,
                         m_Applied.m_FilterLayers[0].m_UseMirror);
        archive.exchange("filterLayer1_Offset", &m_Applied.m_FilterLayers[1].m_Offset, m_Applied.m_FilterLayers[1].m_Offset);
        archive.exchange("filterLayer1_OffsetV", &m_Applied.m_FilterLayers[1].m_OffsetV, m_Applied.m_FilterLayers[1].m_OffsetV);
        archive.exchange("filterLayer1_UseMirror", &m_Applied.m_FilterLayers[1].m_UseMirror,
                         m_Applied.m_FilterLayers[1].m_UseMirror);
        archive.exchange("filterLayer2_Offset", &m_Applied.m_FilterLayers[2].m_Offset, m_Applied.m_FilterLayers[2].m_Offset);
        archive.exchange("filterLayer2_OffsetV", &m_Applied.m_FilterLayers[2].m_OffsetV, m_Applied.m_FilterLayers[2].m_OffsetV);
        archive.exchange("filterLayer2_UseMirror", &m_Applied.m_FilterLayers[2].m_UseMirror,
                         m_Applied.m_FilterLayers[2].m_UseMirror);
        archive.exchange("filterLayerCount", &m_Applied.m_FilterLayerCount, m_Applied.m_FilterLayerCount);
        archive.exchange("filterWave_Enable", &m_Applied.m_FilterWave.m_Enable, m_Applied.m_FilterWave.m_Enable);
        archive.exchange("filterWave_Offset", &m_Applied.m_FilterWave.m_Offset, m_Applied.m_FilterWave.m_Offset);
        archive.exchange("filterWave_Frequency", &m_Applied.m_FilterWave.m_Frequency, m_Applied.m_FilterWave.m_Frequency);
        archive.exchange("filterWave_Amplitude", &m_Applied.m_FilterWave.m_Amplitude, m_Applied.m_FilterWave.m_Amplitude);
        archive.exchange("filterWave_Speed", &m_Applied.m_FilterWave.m_Speed, m_Applied.m_FilterWave.m_Speed);
        archive.exchange("filterWave_Gradation", &m_Applied.m_FilterWave.m_Gradation, m_Applied.m_FilterWave.m_Gradation);
        archive.exchange("filterWave_GradationExp", &m_Applied.m_FilterWave.m_GradationExp,
                         m_Applied.m_FilterWave.m_GradationExp);
        archive.exchange("decalLayer_Offset", &m_Applied.m_DecalLayer.m_Offset, m_Applied.m_DecalLayer.m_Offset);
        archive.exchange("decalLayer_OffsetV", &m_Applied.m_DecalLayer.m_OffsetV, m_Applied.m_DecalLayer.m_OffsetV);
        archive.exchange("decalLayer_UseMirror", &m_Applied.m_DecalLayer.m_UseMirror, m_Applied.m_DecalLayer.m_UseMirror);
        archive.exchange("decalLayer0_Offset", &m_Applied.m_DecalLayers[0].m_Offset, m_Applied.m_DecalLayers[0].m_Offset);
        archive.exchange("decalLayer0_OffsetV", &m_Applied.m_DecalLayers[0].m_OffsetV, m_Applied.m_DecalLayers[0].m_OffsetV);
        archive.exchange("decalLayer0_UseMirror", &m_Applied.m_DecalLayers[0].m_UseMirror,
                         m_Applied.m_DecalLayers[0].m_UseMirror);
        archive.exchange("decalLayer1_Offset", &m_Applied.m_DecalLayers[1].m_Offset, m_Applied.m_DecalLayers[1].m_Offset);
        archive.exchange("decalLayer1_OffsetV", &m_Applied.m_DecalLayers[1].m_OffsetV, m_Applied.m_DecalLayers[1].m_OffsetV);
        archive.exchange("decalLayer1_UseMirror", &m_Applied.m_DecalLayers[1].m_UseMirror,
                         m_Applied.m_DecalLayers[1].m_UseMirror);
        archive.exchange("decalLayer2_Offset", &m_Applied.m_DecalLayers[2].m_Offset, m_Applied.m_DecalLayers[2].m_Offset);
        archive.exchange("decalLayer2_OffsetV", &m_Applied.m_DecalLayers[2].m_OffsetV, m_Applied.m_DecalLayers[2].m_OffsetV);
        archive.exchange("decalLayer2_UseMirror", &m_Applied.m_DecalLayers[2].m_UseMirror,
                         m_Applied.m_DecalLayers[2].m_UseMirror);
        archive.exchange("decalLayerCount", &m_Applied.m_DecalLayerCount, m_Applied.m_DecalLayerCount);
        archive.exchange("decalWave_Enable", &m_Applied.m_DecalWave.m_Enable, m_Applied.m_DecalWave.m_Enable);
        archive.exchange("decalWave_Offset", &m_Applied.m_DecalWave.m_Offset, m_Applied.m_DecalWave.m_Offset);
        archive.exchange("decalWave_Frequency", &m_Applied.m_DecalWave.m_Frequency, m_Applied.m_DecalWave.m_Frequency);
        archive.exchange("decalWave_Amplitude", &m_Applied.m_DecalWave.m_Amplitude, m_Applied.m_DecalWave.m_Amplitude);
        archive.exchange("decalWave_Speed", &m_Applied.m_DecalWave.m_Speed, m_Applied.m_DecalWave.m_Speed);
        archive.exchange("decalWave_Gradation", &m_Applied.m_DecalWave.m_Gradation, m_Applied.m_DecalWave.m_Gradation);
        archive.exchange("decalWave_GradationExp", &m_Applied.m_DecalWave.m_GradationExp, m_Applied.m_DecalWave.m_GradationExp);
        archive.exchange("filterMinMulVelocity", &m_Applied.m_FilterMulVelocity.m_Min, m_Applied.m_FilterMulVelocity.m_Min);
        archive.exchange("filterMaxMulVelocity", &m_Applied.m_FilterMulVelocity.m_Max, m_Applied.m_FilterMulVelocity.m_Max);
        archive.exchange("decalMinMulVelocity", &m_Applied.m_DecalMulVelocity.m_Min, m_Applied.m_DecalMulVelocity.m_Min);
        archive.exchange("decalMaxMulVelocity", &m_Applied.m_DecalMulVelocity.m_Max, m_Applied.m_DecalMulVelocity.m_Max);
        archive.exchange("customFadeEnable", &m_CustomFadeEnable, m_CustomFadeEnable);
        archive.exchange("fadeWidth", &m_FadeWidth, m_FadeWidth);
        archive.exchange("fadeExp", &m_FadeExp, m_FadeExp);
        archive.exchange("enableSpecialLightIntensity", &m_EnableSpecialLightIntensity, m_EnableSpecialLightIntensity);
        archive.exchange("specialMaterialId", &m_SpecialMaterialId, m_SpecialMaterialId);
        archive.exchange("specialLightIntensity", &m_SpecialLightIntensity, m_SpecialLightIntensity);

        archive.pushPrefix("darkness_event");
        if (!archive.m_IsReading) {
            std::vector<Event>& events = m_EventPlayer->m_Events;
            s32 count = events.size();
            archive.exchange("eventCount", &count, count);
            s32 index = 0;
            for (Event& event : events) {
                archive.pushItemPrefix((std::string("eventData") + std::to_string(index)).c_str());
                f32 beginTime = event.m_BeginTime;
                f32 endTime = event.m_EndTime;
                archive.exchange("beginTime", &beginTime, beginTime);
                archive.exchange("endTime", &endTime, endTime);
                {
                    EventParam& param = event.m_Params["filterShadow0_Progress"];
                    archive.exchange("filterShadow0_Progress_useLock", &param.m_UseLock, param.m_UseLock);
                }
                {
                    EventParam& param = event.m_Params["filterShadow0_Progress"];
                    archive.exchange("filterShadow0_Progress_s", &param.m_Start, param.m_Start);
                }
                {
                    EventParam& param = event.m_Params["filterShadow0_Progress"];
                    archive.exchange("filterShadow0_Progress_e", &param.m_End, param.m_End);
                }
                {
                    EventParam& param = event.m_Params["filterShadow1_Progress"];
                    archive.exchange("filterShadow1_Progress_useLock", &param.m_UseLock, param.m_UseLock);
                }
                {
                    EventParam& param = event.m_Params["filterShadow1_Progress"];
                    archive.exchange("filterShadow1_Progress_s", &param.m_Start, param.m_Start);
                }
                {
                    EventParam& param = event.m_Params["filterShadow1_Progress"];
                    archive.exchange("filterShadow1_Progress_e", &param.m_End, param.m_End);
                }
                {
                    EventParam& param = event.m_Params["decalVShadowProgress"];
                    archive.exchange("decalVShadowProgress_useLock", &param.m_UseLock, param.m_UseLock);
                }
                {
                    EventParam& param = event.m_Params["decalVShadowProgress"];
                    archive.exchange("decalVShadowProgress_s", &param.m_Start, param.m_Start);
                }
                {
                    EventParam& param = event.m_Params["decalVShadowProgress"];
                    archive.exchange("decalVShadowProgress_e", &param.m_End, param.m_End);
                }
                {
                    EventParam& param = event.m_Params["decalHShadowProgress"];
                    archive.exchange("decalHShadowProgress_useLock", &param.m_UseLock, param.m_UseLock);
                }
                {
                    EventParam& param = event.m_Params["decalHShadowProgress"];
                    archive.exchange("decalHShadowProgress_s", &param.m_Start, param.m_Start);
                }
                {
                    EventParam& param = event.m_Params["decalHShadowProgress"];
                    archive.exchange("decalHShadowProgress_e", &param.m_End, param.m_End);
                }
                {
                    EventParam& param = event.m_Params["subRenderParamsChange"];
                    archive.exchange("subRenderParamsChange_useLock", &param.m_UseLock, param.m_UseLock);
                }
                {
                    EventParam& param = event.m_Params["subRenderParamsChange"];
                    archive.exchange("subRenderParamsChange_id", &param.m_Id, param.m_Id);
                }
                {
                    EventParam& param = event.m_Params["subRenderParamsChange"];
                    archive.exchange("subRenderParamsChange_s", &param.m_Start, param.m_Start);
                }
                {
                    EventParam& param = event.m_Params["subRenderParamsChange"];
                    archive.exchange("subRenderParamsChange_e", &param.m_End, param.m_End);
                }
                archive.popPrefix();
                index++;
            }
        } else {
            s32 count = 0;
            archive.exchange("eventCount", &count, count);
            _resetEvents();
            for (s32 i = 0; i < count; i++) {
                archive.pushItemPrefix((std::string("eventData") + std::to_string(i)).c_str());
                Event event;
                archive.exchange("beginTime", &event.m_BeginTime, event.m_BeginTime);
                archive.exchange("endTime", &event.m_EndTime, event.m_EndTime);
                {
                    EventParam param;
                    archive.exchange("filterShadow0_Progress_useLock", &param.m_UseLock, param.m_UseLock);
                    archive.exchange("filterShadow0_Progress_s", &param.m_Start, param.m_Start);
                    archive.exchange("filterShadow0_Progress_e", &param.m_End, param.m_End);
                    event.m_Params["filterShadow0_Progress"] = param;
                }
                {
                    EventParam param;
                    archive.exchange("filterShadow1_Progress_useLock", &param.m_UseLock, param.m_UseLock);
                    archive.exchange("filterShadow1_Progress_s", &param.m_Start, param.m_Start);
                    archive.exchange("filterShadow1_Progress_e", &param.m_End, param.m_End);
                    event.m_Params["filterShadow1_Progress"] = param;
                }
                {
                    EventParam param;
                    archive.exchange("decalVShadowProgress_useLock", &param.m_UseLock, param.m_UseLock);
                    archive.exchange("decalVShadowProgress_s", &param.m_Start, param.m_Start);
                    archive.exchange("decalVShadowProgress_e", &param.m_End, param.m_End);
                    event.m_Params["decalVShadowProgress"] = param;
                }
                {
                    EventParam param;
                    archive.exchange("decalHShadowProgress_useLock", &param.m_UseLock, param.m_UseLock);
                    archive.exchange("decalHShadowProgress_s", &param.m_Start, param.m_Start);
                    archive.exchange("decalHShadowProgress_e", &param.m_End, param.m_End);
                    event.m_Params["decalHShadowProgress"] = param;
                }
                {
                    EventParam param;
                    archive.exchange("subRenderParamsChange_useLock", &param.m_UseLock, param.m_UseLock);
                    archive.exchange("subRenderParamsChange_id", &param.m_Id, param.m_Id);
                    archive.exchange("subRenderParamsChange_s", &param.m_Start, param.m_Start);
                    archive.exchange("subRenderParamsChange_e", &param.m_End, param.m_End);
                    event.m_Params["subRenderParamsChange"] = param;
                }
                m_EventPlayer->m_Events.push_back(event);
                archive.popPrefix();
            }
        }
        archive.popPrefix();
    }
    archive.popPrefix();
}

namespace {

// The renderer's view of the pass the filter's masks and models are culled against.
const s32 DARKNESS_VIEW_PASS = 11;
// The constant buffer slots of the camera and of the filter's parameters.
const s32 CAMERA_SLOT = 2;
const s32 PARAM_SLOT = 4;
const s32 MODEL_SLOT = 0xb;

// Draws the full-screen triangle.
void DrawTriangle(CommandBuffer& buffer) {
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

}  // namespace

// Writes the stencil marks the darkness passes test: 1 for the shapes that ForceFar marks and, when
// the parameters ask for it, 2 for the near filter receivers. A full-screen pass with the first
// shader (the sphere cut out of the mask) runs first, into a depth-only target. Inlined into
// draw.
void DarknessFilter::_writeStencilMask(CommandBuffer& buffer) {
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        frame->setDepthTarget(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);

    m_Shaders[0]->load(buffer.current());
    nn::gfx::GpuAddress address;
    m_Camera->m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(CAMERA_SLOT, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
    m_ParamBuffer.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(PARAM_SLOT, nn::gfx::ShaderStage_Pixel, address, m_ParamBuffer.m_Size);
    nn::gfx::DescriptorSlot depth;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        depth = frame->getDepthBuffer()->getSlot();
    }
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depth, m_LinearSampler.m_Slot);
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    buffer.current().SetDepthStencilState(&m_ForceFarMask);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    DrawTriangle(buffer);

    element::Manager* elements = m_Scene->m_ElementManager.get();
    s32 count = elements->pickup(
        [](const element::Element* e) {
            const DarknessEventComponent::MaskType* type = GetMaskType(e);
            return type != nullptr && *type == DarknessEventComponent::MASK_TYPE_FORCE_FAR;
        },
        0);
    if (count >= 1) {
        Renderer* renderer = m_Manager->m_Renderer;
        renderer->m_Views[DARKNESS_VIEW_PASS] = m_Camera->m_RenderView;
        renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 1);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    }
    if (m_Applied.m_MasksNearReceivers) {
        buffer.current().SetDepthStencilState(&m_NearReceiverMask);
        count = m_Scene->m_ElementManager->pickup(
            [](const element::Element* e) {
                const DarknessEventComponent::MaskType* type = GetMaskType(e);
                return type != nullptr && *type == DarknessEventComponent::MASK_TYPE_NEAR_FILTER_RECEIVER;
            },
            0);
        if (count >= 1) {
            Renderer* renderer = m_Manager->m_Renderer;
            renderer->m_Views[DARKNESS_VIEW_PASS] = m_Camera->m_RenderView;
            renderer->clearDrawCache();
            m_Scene->m_ElementManager->drawPicked(buffer, 5, 1);
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        }
    }
}

// Draws the shapes of shader type 0x2c (the darkness models: the hands and what the events place)
// into the colour buffer, with their alpha left alone. Inlined into draw.
void DarknessFilter::_drawDarknessModel(CommandBuffer& buffer) {
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_ShaderType == 0x2c; }, 0);
    if (count < 1) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_Camera->m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(CAMERA_SLOT, nn::gfx::ShaderStage_Vertex, address, sizeof(Camera::Uniform));
    buffer.current().SetConstantBuffer(CAMERA_SLOT, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthTest);
    NVNchannelMaskState mask;
    nvnChannelMaskStateSetDefaults(&mask);
    nvnChannelMaskStateSetChannelMask(&mask, 0, true, true, true, false);
    nvnCommandBufferBindChannelMaskState(buffer.currentNvn(), &mask);
    ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
    materials->m_Buffer.getGpuAddress(&address);
    buffer.current().SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, materials->getSize());
    m_Manager->m_Renderer->clearDrawCache();
    m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x25);
    nvnChannelMaskStateSetDefaults(&mask);
    nvnCommandBufferBindChannelMaskState(buffer.currentNvn(), &mask);
}

// The darkness passes. Every pass is a full-screen triangle with one of the ten shaders ("darkness"
// with "mode" 0 to 9) and a stencil state that picks the pixels: the shapes marked ForceFar (stencil
// 1) and the near receivers (stencil 2). First the masks are written; then
// - with mode 7 (SetFillMode) the picture is painted straight onto the frame buffer: shader 8 where
//   the stencil is 1, shader 7 elsewhere (the lit circles);
// - otherwise the darkness models are drawn into the "full_r8g8b8a8" buffer, which is copied to
//   "full_r10g10b10a2", the animated shadow layers are drawn over the pixels the events leave
//   unlocked (shaders 1 to 6, the filter shadows, the decal shadows and the near receivers), and
//   shader 9 composites the buffer onto the frame buffer.
// 0x71003b4324
void DarknessFilter::draw(CommandBuffer& buffer) {
    s32 mode = m_Applied.m_Mode;
    _writeStencilMask(buffer);

    if (mode == 7) {
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            frame->setRenderTargets(buffer);
        }
        m_Manager->setScreenViewport(buffer);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        nn::gfx::GpuAddress address;
        m_ParamBuffer.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(PARAM_SLOT, nn::gfx::ShaderStage_Pixel, address, m_ParamBuffer.m_Size);
        m_ModelBuffer.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(MODEL_SLOT, nn::gfx::ShaderStage_Pixel, address, m_ModelBuffer.m_Size);
        // The material ids of the G-buffer, and the depth.
        nn::gfx::DescriptorSlot ids = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(2);
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, ids, m_LinearSampler.m_Slot);
        nn::gfx::DescriptorSlot depth = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthSlot();
        buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depth, m_LinearSampler.m_Slot);
        buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
        buffer.current().SetDepthStencilState(&this->ScreenSpaceObj::m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        m_Shaders[8]->load(buffer.current());
        buffer.current().SetDepthStencilState(&m_ForceFarClear);
        DrawTriangle(buffer);
        m_Shaders[7]->load(buffer.current());
        buffer.current().SetDepthStencilState(&m_ForceFarTest);
        DrawTriangle(buffer);
        return;
    }

    // Draw the darkness models into the colour buffer, cleared to white, under the scene's depth.
    {
        nn::gfx::DepthStencilView* depthTarget;
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            depthTarget = frame->getDepthTarget();
        }
        const nn::gfx::ColorTargetView* target = m_LdrBuffer->m_Targets.get();
        buffer.current().ClearColor(m_LdrBuffer->m_Targets.get(), 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
        buffer.current().SetRenderTargets(1, &target, depthTarget);
    }
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    _drawDarknessModel(buffer);

    // When the file's textures are ready the layers are drawn over a copy of that colour buffer.
    bool hasTextures = false;
    for (nn::gfx::DescriptorSlot slot : m_LoadedFile->m_Contents) {
        if (slot.IsValid()) {
            hasTextures = true;
            break;
        }
    }
    if (hasTextures) {
        nn::gfx::TextureSubresource subresource;
        subresource.SetDefault();
        nn::gfx::TextureCopyRegion region;
        region.SetDefault();
        region.SetWidth(std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Width);
        region.SetHeight(std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Height);
        buffer.current().CopyImage(m_R10G10B10A2Buffer->m_Texture.get(), subresource, 0, 0, 0,
                                   m_LdrBuffer->m_Texture.get(), region);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetRasterizerState(&m_Rasterizer);

        nn::gfx::DescriptorSlot depth = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthSlot();
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depth, m_LinearSampler.m_Slot);
        nn::gfx::DescriptorSlot color = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(1);
        buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, color, m_LinearSampler.m_Slot);
        // The textures of the file, from slot 2, clamped vertically.
        for (size_t i = 0; i < m_LoadedFile->m_Contents.size(); i++) {
            if (m_LoadedFile->m_Contents[i].IsValid()) {
                buffer.current().SetTextureAndSampler(static_cast<s32>(i) + 2, nn::gfx::ShaderStage_Pixel,
                                                      m_LoadedFile->m_Contents[i], m_ClampSampler.m_Slot);
            }
        }

        if (m_Applied.m_MasksNearReceivers) {
            nn::gfx::DescriptorSlot copy = m_R10G10B10A2Buffer->getSlot();
            buffer.current().SetTextureAndSampler(4, nn::gfx::ShaderStage_Pixel, copy, m_LinearSampler.m_Slot);
            nn::gfx::GpuAddress address;
            m_Camera->m_Uniform.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(CAMERA_SLOT, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
            m_ParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(PARAM_SLOT, nn::gfx::ShaderStage_Pixel, address, m_ParamBuffer.m_Size);

            // The filter shadows under the shapes ForceFar marks (shader 6, shader 1 where the
            // near receivers are), the decal shadows where the stencil is not 1 (shader 4 for
            // both, shader 2 for one).
            EventPlayer* player = m_EventPlayer.get();
            if (!m_ChecksUnlocked || player->m_Unlocked[1]) {
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
                m_Shaders[6]->load(buffer.current());
                buffer.current().SetDepthStencilState(&m_ForceFarClear);
                DrawTriangle(buffer);
            }
            if (!m_ChecksUnlocked || player->m_Unlocked[0]) {
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
                m_Shaders[1]->load(buffer.current());
                buffer.current().SetDepthStencilState(&m_NearReceiverClear);
                DrawTriangle(buffer);
            }
            bool decalH = !m_ChecksUnlocked || player->m_Unlocked[2];
            bool decalV = !m_ChecksUnlocked || player->m_Unlocked[3];
            if (decalH || decalV) {
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
                m_Shaders[decalH && decalV ? 4 : 2]->load(buffer.current());
                buffer.current().SetDepthStencilState(&m_ForceFarTest);
                DrawTriangle(buffer);
            }
        } else {
            nn::gfx::GpuAddress address;
            m_Camera->m_Uniform.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(CAMERA_SLOT, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
            m_ParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(PARAM_SLOT, nn::gfx::ShaderStage_Pixel, address, m_ParamBuffer.m_Size);
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
            m_Shaders[6]->load(buffer.current());
            buffer.current().SetDepthStencilState(&m_ForceFarClear);
            DrawTriangle(buffer);
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
            m_Shaders[5]->load(buffer.current());
            buffer.current().SetDepthStencilState(&m_ForceFarTest);
            DrawTriangle(buffer);
        }
    }

    // Composite onto the frame buffer.
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        frame->setRenderTargets(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    m_Shaders[9]->load(buffer.current());
    nn::gfx::GpuAddress address;
    m_ParamBuffer.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(PARAM_SLOT, nn::gfx::ShaderStage_Pixel, address, m_ParamBuffer.m_Size);
    nn::gfx::DescriptorSlot ids = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(2);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, ids, m_LinearSampler.m_Slot);
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, m_LdrBuffer->getSlot(), m_LinearSampler.m_Slot);
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    buffer.current().SetDepthStencilState(&this->ScreenSpaceObj::m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    DrawTriangle(buffer);
}

// Makes the filter with its parameters at their defaults, the ten "darkness" shaders, an event player
// that waits paused and the file of darkness textures (loaded later), then the constant buffers,
// samplers, depth-stencil and blend states and the two colour buffers the passes use. It starts
// hidden.
// TODO: main builds the state objects and the samplers in another order than the members' and
// its member initialisation differs, so it stays U.
// 0x71003b1884
DarknessFilter::DarknessFilter(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(3)),
      m_Params(), m_Applied(), m_TexAnimFrame(0), m_DecalVShadowProgress(0.0f), m_DecalHShadowProgress(0.0f),
      m_FilterShadowProgress{0.0f, 0.0f}, m_CustomFadeEnable(false), m_FadeWidth(0.0f), m_FadeExp(1.0f),
      m_LightIntensity(1.0f), m_EnableSpecialLightIntensity(false), m_SpecialMaterialId(-1),
      m_SpecialLightIntensity(1.0f), m_IsStarted(false) {
    // FAKE: main numbers one more lambda before the samplers' and none of its code is left; this
    // one, called in place, takes its number ($_3).
    [] {}();
    EventPlayer* player = new EventPlayer;
    m_EventPlayer.reset(player);
    player->m_EndFrame = 1000;
    player->m_IsPaused = true;
    m_IsEventReady = true;
    m_ChecksUnlocked = true;
    for (s32 i = 0; i < LIGHT_COUNT; i++) {
        m_Lights[i].m_Position = nn::util::Vector3f::ConstantZero;
        m_Lights[i].m_Radius = 0.0f;
    }
    m_KeepsMode = false;
    // TODO: main forwards the null old pointer of this reset; ours stops at GVN's memory
    // dependence scan limit after the unrolled lights loop and keeps the delete (two Free calls).
    m_LoadedFile.reset(new LoadedFile);
    for (s32 mode = 0; mode < static_cast<s32>(m_Shaders.size()); mode++) {
        m_Shaders[mode] = std::make_shared<Shader>("filter", "darkness");
        m_Shaders[mode]->addOption("mode", mode);
        m_Shaders[mode]->selectProgram();
    }
    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_ParamBuffer.initialize(memory, 0x260);
    FillBuffers(m_ParamBuffer, [](void* data, size_t size) { std::memset(data, 0, size); });
    m_ModelBuffer.initialize(memory, 0x124);
    FillBuffers(m_ModelBuffer, [](void* data, size_t size) { std::memset(data, 0, size); });
    m_Finalizer += &m_ModelBuffer;

    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); });
    m_ClampSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
    });

    util::InitializeDepthStencilState(&m_DepthTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
    });
    util::InitializeDepthStencilState(&m_NoDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
    });
    util::InitializeDepthStencilState(
        &m_ForceFarMask,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_ForceFarClear,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_ForceFarTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(3);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            back.SetStencilRef(3);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_NearReceiverMask,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(2);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(2);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_NearReceiverClear,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(2);
            info.SetStencilWriteMask(2);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(2);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_Blend, 10, 1, 0xf, false);
    m_LdrBuffer = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_R10G10B10A2Buffer = m_Manager->findColorBuffer("full_r10g10b10a2");
    m_IsVisible = false;
}

}  // namespace gfx
