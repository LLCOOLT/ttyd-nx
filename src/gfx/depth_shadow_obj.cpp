// gfx::DepthShadowObj.
//
// Lambda numbers: main numbers the element filters of _drawCommon $_0-$_3 and the constructor's
// state lambdas $_4-$_7, so
// the constructor comes after _drawCommon here. _drawBlur's pass helper is $_8 and its three
// constant buffer set-ups $_9-$_11.

#include "gfx/depth_shadow_obj.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/gaussian_filter.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "math/matrix.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/os/os_Thread.h"

namespace gfx {

static_assert(offsetof(DepthShadowObj, m_Elements) == 0x5c0, "");
static_assert(offsetof(DepthShadowObj, m_PassMaps) == 0xf60, "");
static_assert(offsetof(DepthShadowObj, m_NoDepth) == 0x14b8, "");
static_assert(offsetof(DepthShadowObj, m_BorderPointSampler) == 0x1588, "");
static_assert(offsetof(DepthShadowObj, m_SkipsNegativeLayers) == 0x1639, "");
static_assert(offsetof(DepthShadowObj, m_Camera) == 0x5d8, "");
static_assert(offsetof(DepthShadowObj, m_ShadowColor) == 0x9e0, "");
static_assert(offsetof(DepthShadowObj, m_CascadeViewProj) == 0xa20, "");
static_assert(offsetof(DepthShadowObj, m_CasterVolume) == 0xaa0, "");
static_assert(offsetof(DepthShadowObj, m_CasterVolume.m_ExtrudeDist) == 0xb60, "");
static_assert(offsetof(DepthShadowObj, m_CascadeFlags) == 0xb78, "");
static_assert(offsetof(DepthShadowObj, m_ReceiverParam) == 0xea4, "");
static_assert(offsetof(DepthShadowObj, m_BlurMapSize) == 0x1608, "");
static_assert(offsetof(Renderer, m_SunShadowSplits) == 0x2248, "");
static_assert(offsetof(Renderer, m_SunShadowBias) == 0x2268, "");
static_assert(offsetof(Renderer, m_SunShadowBorderBlendBand) == 0x23f8, "");
static_assert(offsetof(Renderer, m_SunShadowInvViewProj0) == 0x2448, "");
static_assert(offsetof(Renderer, m_SunShadowDepthCorrection) == 0x24f4, "");

namespace {

// The depth map size of each cascade for each preset (0x7100d43968). It has 13 rows: the folded
// "< 1024" test in onEvent covers preset 12 (its bit masks 0x1fa0 and 9..12 have 13 entries).
const s32 s_PresetMapSizes[13][3] = {
    {2048, 2048, 1024}, {2048, 1536, 1024}, {2048, 1024, 1024}, {1536, 1024, 1024},
    {1536, 1024, 768},  {1536, 768, 768},   {1024, 1024, 1024}, {1024, 768, 768},
    {1024, 512, 512},   {512, 512, 512},    {512, 256, 256},    {256, 256, 256},
    {256, 128, 128},
};

// The cascade settings "flags" w picks (0x7100d43a1c); the first row stands for the archive's own.
const DepthShadowObj::CascadePreset s_CascadePresets[21] = {
    {"Manual", 2.5f, {1.0f, 100.0f}, 0.5f, true, true, false, false},
    {"1.BattleM", 2.5f, {5.0f, 400.0f}, 0.4f, false, true, false, false},
    {"2.FieldSS", 2.5f, {12.0f, 200.0f}, 0.5f, true, true, false, false},
    {"3.FieldS", 2.5f, {5.0f, 200.0f}, 0.25f, true, true, false, false},
    {"4.FieldM", 2.5f, {5.0f, 300.0f}, 0.25f, true, true, false, false},
    {"5.FieldL", 2.5f, {5.0f, 400.0f}, 0.25f, true, true, false, false},
    {"6.FieldLL", 2.5f, {5.0f, 500.0f}, 0.25f, true, true, false, false},
    {"7.FieldLLL", 2.5f, {5.0f, 630.0f}, 0.0f, true, true, false, false},
    {"8.FieldSS-", 2.5f, {12.0f, 200.0f}, 0.5f, false, true, false, false},
    {"9.FieldS-", 2.5f, {5.0f, 200.0f}, 0.25f, false, true, false, false},
    {"10.FieldSS--", 2.5f, {12.0f, 200.0f}, 0.5f, false, false, false, false},
    {"11.FieldLL+-", 40.0f, {5.0f, 500.0f}, 0.25f, true, false, false, false},
    {"12.FixedVolume", 2.5f, {12.0f, 200.0f}, 0.5f, false, true, false, true},
    {"13.DokuroIsland", 2.5f, {10.0f, 300.0f}, 0.25f, true, true, true, false},
    {"Event1", 2.5f, {5.0f, 100.0f}, 0.5f, false, true, false, false},
    {"Event2", 2.5f, {5.0f, 400.0f}, 1.0f, false, true, false, false},
    {"DesertDay", 40.0f, {5.0f, 630.0f}, 0.4f, true, true, false, false},
    {"W2G1Dokan", 64.0f, {5.0f, 400.0f}, 0.25f, true, true, false, false},
    {"W2G2DownRiver", 42.0f, {5.0f, 400.0f}, 0.25f, true, true, false, false},
    {"LastBtlSideView", 16.0f, {5.0f, 300.0f}, 0.7f, true, false, false, false},
    {"BattleMap(New)", 2.5f, {1.0f, 600.0f}, 0.25f, false, true, false, false},
};

// Binds `params` as constant buffer 4 of the pixel and compute stages (the blur passes).
void SetBlurParams(CommandBuffer& buffer, const UniformBuffer& params) {
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = params.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, params.m_Size);
    }
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = params.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address, params.m_Size);
    }
}

// The camera's position and direction, by value: calc copies them into its own local after the
// call, as main does.
struct EyeAndDir {
    nn::util::Vector3fType m_Eye;
    nn::util::Vector3fType m_Dir;
};

inline EyeAndDir GetEyeAndDir(const cam::View* view) {
    EyeAndDir result;
    view->getEyeAndDir(static_cast<math::Vec3*>(&result.m_Eye), static_cast<math::Vec3*>(&result.m_Dir));
    return result;
}

}  // namespace

// Draws the element filters' picks and the extra casters of cascade `index`.
// 0x7100919248
void DepthShadowObj::_drawCommon(CommandBuffer& buffer, int index, bool skips, bool) {
    u64 drawFlags = m_UsesExtNewMethod ? 2 : 0x25;
    shadow::Shadow* cascade = m_Cascades[index].get();
    element::Manager* elements = m_Elements[index].get();
    FrameBuffer* target = m_CasterFrames[index].get();
    u32 mapFlags = m_MapFlags;
    bool usesColor = (~mapFlags & 5) == 0;
    cascade->m_UsesAltFormat = (mapFlags & 1) != 0;
    cascade->m_UsesColor = usesColor;
    if (!skips && target != nullptr) {
        nn::gfx::DepthStencilView* depth = target->getDepthTarget();
        if (depth != nullptr) {
            buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
        }
    }
    cascade->beginDraw(buffer, target, skips);
    bool includesHidden = m_IncludesHiddenShapes;
    bool hasLate = false;
    if (skips) {
        cascade->m_IsDone = true;
        m_IsDrawn[index] = false;
    } else {
        s32 baseCount = 0;
        bool isDrawn = false;
        bool drawsNonBase = false;
        if (!m_DisablesBase) {
            if (cascade->m_UsesFilter) {
                baseCount = elements->pickup(
                    [this, includesHidden, &hasLate](const element::Element* e) {
                        if (!includesHidden) {
                            Shape* shape = e->m_Owner.get<Shape>();
                            if (shape != nullptr && shape->m_HidesDepthShadow) {
                                return false;
                            }
                        }
                        bool skipsNegative = m_SkipsNegativeLayers;
                        Shape* shape = e->m_Owner.get<Shape>();
                        bool isLate = shape != nullptr && shape->m_CastsLateDepthShadow;
                        if (skipsNegative && e->m_Layer < 0) {
                            isLate = true;
                        }
                        if (isLate) {
                            hasLate = true;
                            return false;
                        }
                        return true;
                    },
                    0);
                m_DrawnElementCounts[index] += baseCount;
                s32 drawnCount = elements->drawPicked(buffer, 5, drawFlags);
                if (drawnCount > 0) {
                    cascade->m_IsCleared = false;
                }
                isDrawn = drawnCount != 0;
                for (s32 i = 0; i < EXTRA_CASTER_COUNT; i++) {
                    std::function<bool(CommandBuffer&)>& caster = extraCaster(index, i);
                    if (caster && caster(buffer)) {
                        isDrawn = true;
                    }
                }
                if (hasLate && isDrawn) {
                    s32 lateCount = elements->pickup(
                        [this, includesHidden](const element::Element* e) {
                            if (!includesHidden) {
                                Shape* shape = e->m_Owner.get<Shape>();
                                if (shape != nullptr && shape->m_HidesDepthShadow) {
                                    return false;
                                }
                            }
                            bool skipsNegative = m_SkipsNegativeLayers;
                            Shape* shape = e->m_Owner.get<Shape>();
                            bool isLate = shape != nullptr && shape->m_CastsLateDepthShadow;
                            if (skipsNegative && e->m_Layer < 0) {
                                isLate = true;
                            }
                            return isLate;
                        },
                        0);
                    if (lateCount > 0) {
                        m_DrawnElementCounts[index] += lateCount;
                        if (elements->drawPicked(buffer, 5, drawFlags) > 0) {
                            cascade->m_IsCleared = false;
                        }
                    }
                    isDrawn = true;
                }
            }
            m_IsBaseDrawn[index] = isDrawn;
            _drawBlur(buffer, index, isDrawn, false, false);
        }
        if (cascade->m_FrameBuffer1 != nullptr && !includesHidden && !m_DisablesNonBase) {
            s32 count = 0;
            if (cascade->m_UsesFilter) {
                count = elements->pickup(
                    [this, &hasLate](const element::Element* e) {
                        bool skipsNegative = m_SkipsNegativeLayers;
                        Shape* shape = e->m_Owner.get<Shape>();
                        bool isLate = shape != nullptr && shape->m_CastsLateDepthShadow;
                        if (skipsNegative && e->m_Layer < 0) {
                            isLate = true;
                        }
                        if (isLate) {
                            hasLate = true;
                            return false;
                        }
                        return true;
                    },
                    0);
                drawsNonBase = count != baseCount;
            }
            if (!drawsNonBase) {
                m_IsNonBaseDrawn[index] = false;
                cascade->m_IsDone = true;
                m_IsDrawn[index] = isDrawn;
            } else {
                if (target != nullptr) {
                    target->clearDepthStencil(buffer);
                }
                cascade->beginSecondDraw(buffer, target);
                m_DrawnElementCounts[index] += count;
                s32 drawnCount = elements->drawPicked(buffer, 5, drawFlags);
                if (drawnCount > 0) {
                    cascade->m_IsCleared = false;
                }
                // FAKE: an int rather than a bool: the flag stays a byte-wide value that is stored
                // and passed as it is and only tested against zero for the `||`, as in main.
                s32 isNonBaseDrawn = drawnCount != 0;
                for (s32 i = 0; i < EXTRA_CASTER_COUNT; i++) {
                    std::function<bool(CommandBuffer&)>& caster = extraCaster(index, i);
                    if (caster && caster(buffer)) {
                        isNonBaseDrawn = true;
                    }
                }
                if (hasLate && isNonBaseDrawn) {
                    s32 lateCount = elements->pickup(
                        [this](const element::Element* e) {
                            bool skipsNegative = m_SkipsNegativeLayers;
                            Shape* shape = e->m_Owner.get<Shape>();
                            bool isLate = shape != nullptr && shape->m_CastsLateDepthShadow;
                            if (skipsNegative && e->m_Layer < 0) {
                                isLate = true;
                            }
                            return isLate;
                        },
                        0);
                    if (lateCount > 0) {
                        m_DrawnElementCounts[index] += lateCount;
                        if (elements->drawPicked(buffer, 5, drawFlags) > 0) {
                            cascade->m_IsCleared = false;
                        }
                    }
                    isNonBaseDrawn = true;
                }
                m_IsNonBaseDrawn[index] = isNonBaseDrawn;
                isDrawn = isNonBaseDrawn || isDrawn;
                _drawBlur(buffer, index, isNonBaseDrawn, true, false);
                m_IsDrawn[index] = isDrawn;
            }
        } else {
            cascade->m_IsDone = true;
            m_IsDrawn[index] = isDrawn;
        }
        if (isDrawn) {
            cascade->m_IsCleared = false;
        }
    }
    cascade->bindMap(buffer, false);
}

inline bool DepthShadowObj::isCascadeDrawn(s32 index) const {
    return m_Renderer->m_EnablesDepthShadow && m_IsEnabled && m_UseCascadeCount > index;
}

// nn::util::neon::MatrixInverse4x4 with its steps in another order: the products of columns 0 and 1 come between those
// of columns 2 and 3 and the determinant. It is not main's order yet, but the nearest one found (name invented).
static inline float32x4x4_t MatrixInverse4x4Local(float* pOutDeterminant, const float32x4x4_t& matrix) {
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
    const uint8x8_t SwizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t SwizzleXX = {0, 1, 2, 3, 0, 1, 2, 3};
    const uint8x8_t SwizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    const uint8x8_t SwizzleWZ = {12, 13, 14, 15, 8, 9, 10, 11};
    auto shuf1000 = [&](float32x4_t v) { return VectorSwizzle(v, SwizzleYX, SwizzleXX); };
    auto shuf2211 = [&](float32x4_t v) { return VectorSwizzle(v, SwizzleZZ, detail::SwizzleYY); };
    auto shuf3332 = [&](float32x4_t v) { return VectorSwizzle(v, detail::SwizzleWW, SwizzleWZ); };
    const float32x4_t sign0 = {1.0f, -1.0f, 1.0f, -1.0f};
    const float32x4_t sign1 = {-1.0f, 1.0f, -1.0f, 1.0f};
    float32x4_t c0_1000 = shuf1000(c0);
    float32x4_t c0_2211 = shuf2211(c0);
    float32x4_t c1_1000 = shuf1000(c1);
    float32x4_t c1_2211 = shuf2211(c1);
    float32x4_t c1_3332 = shuf3332(c1);
    float32x4_t c0_3332 = shuf3332(c0);
    float32x4_t c2_1000 = shuf1000(c2);
    float32x4_t c2_2211 = shuf2211(c2);
    float32x4_t c2_3332 = shuf3332(c2);
    float32x4_t c3_2211 = shuf2211(c3);
    float32x4_t c3_1000 = shuf1000(c3);
    float32x4_t c3_3332 = shuf3332(c3);
    float32x4_t p23_1 = vsubq_f32(vmulq_f32(c2_2211, c3_3332), vmulq_f32(c3_2211, c2_3332));
    float32x4_t p23_2 = vsubq_f32(vmulq_f32(c2_1000, c3_3332), vmulq_f32(c3_1000, c2_3332));
    float32x4_t p01_1 = vsubq_f32(vmulq_f32(c0_2211, c1_3332), vmulq_f32(c1_2211, c0_3332));
    float32x4_t p23_3 = vsubq_f32(vmulq_f32(c2_1000, c3_2211), vmulq_f32(c3_1000, c2_2211));
    float32x4_t cof0 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c1_1000, p23_1), c1_2211, p23_2), c1_3332, p23_3), sign0);
    float32x4_t p01_3 = vsubq_f32(vmulq_f32(c0_1000, c1_2211), vmulq_f32(c1_1000, c0_2211));
    float32x4_t p01_2 = vsubq_f32(vmulq_f32(c0_1000, c1_3332), vmulq_f32(c1_1000, c0_3332));
    float32x4_t prod = vmulq_f32(c0, cof0);
    // High half first: the game adds the upper pair to the lower.
    float32x2_t sum = vadd_f32(vget_high_f32(prod), vget_low_f32(prod));
    float32x2_t detPair = vpadd_f32(sum, sum);
    float det = vget_lane_f32(detPair, 0);
    float32x4_t det4 = vcombine_f32(detPair, detPair);
    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    float32x4_t cof1 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c0_1000, p23_1), c0_2211, p23_2), c0_3332, p23_3), sign1);
    float32x4_t cof2 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c3_1000, p01_1), c3_2211, p01_2), c3_3332, p01_3), sign0);
    float32x4_t cof3 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c2_1000, p01_1), c2_2211, p01_2), c2_3332, p01_3), sign1);
    float32x4_t row0 = vmulq_f32(rcp, cof0);
    float32x4_t row1 = vmulq_f32(rcp, cof1);
    float32x4_t row2 = vmulq_f32(rcp, cof2);
    float32x4_t row3 = vmulq_f32(rcp, cof3);
    float32x4x4_t inv;
    inv.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inv.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inv.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inv.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    *pOutDeterminant = det;
    return inv;
}

// Hands the receivers their constants through the renderer's constants. The inverses' single-use parts
// sit after the colour's branch in main: InstCombine sinks them into the block that ends with this
// function's return, before it is inlined into calc.
inline void DepthShadowObj::updateReceiverParams(f32 split0, f32 split1, f32 split2) {
    // One over each cascade's map side.
    const s32* sizes = s_PresetMapSizes[getMapSizePreset()];
    m_TexelSizes._v[0] = 1.0f / sizes[0];
    m_TexelSizes._v[1] = 1.0f / sizes[1];
    m_TexelSizes._v[2] = 1.0f / sizes[2];

    // The split distances the receivers see: with the automatic split its middle and far, the
    // third end and the fade-out band; else the "far" values as they are.
    nn::util::Vector4fType splits = m_CascadeFar;
    if (m_Params.m_AutoSplitsCascade) {
        splits._v = nn::util::neon::VectorSet(split0, split1, split2, m_CascadeFar._v[3]);
    }

    // The inverses of the cascades' view-projections.
    f32 determinant;
    nn::util::MatrixRowMajor4x4fType inverses[CASCADE_COUNT];
    inverses[0]._m = MatrixInverse4x4Local(&determinant, m_CascadeViewProj[0]._m);
    inverses[1]._m = MatrixInverse4x4Local(&determinant, m_CascadeViewProj[1]._m);

    // The shadow's colour: the event shadow light's (each channel 0 to 1), else m_ShadowColor.
    Renderer* target = m_Renderer;
    Renderer* renderer = m_Manager->m_Renderer;
    nn::util::Vector4fType color;
    if (renderer->m_EventShadowLightEnable) {
        const nn::util::Vector3fType& light = renderer->m_EventShadowLight.m_Handle.m_Light->m_Color;
        nn::util::VectorSet(&color, std::min(std::max(nn::util::VectorGetX(light), 0.0f), 1.0f),
                            std::min(std::max(nn::util::VectorGetY(light), 0.0f), 1.0f),
                            std::min(std::max(nn::util::VectorGetZ(light), 0.0f), 1.0f), 1.0f);
    } else {
        nn::util::VectorSet(&color, nn::util::VectorGetX(m_ShadowColor), nn::util::VectorGetY(m_ShadowColor),
                            nn::util::VectorGetZ(m_ShadowColor), 1.0f);
    }
    nn::util::VectorStore(&target->m_SunShadowColor, color);
    nn::util::MatrixStore(&target->m_SunShadowViewProj0, m_CascadeViewProj[0]);
    nn::util::MatrixStore(&target->m_SunShadowViewProj1, m_CascadeViewProj[1]);
    nn::util::VectorStore(&target->m_SunShadowSplits, splits);
    nn::util::MatrixStore(&target->m_SunShadowInvViewProj0, inverses[0]);
    nn::util::MatrixStore(&target->m_SunShadowInvViewProj1, inverses[1]);
    for (s32 i = 0; i < 3; i++) {
        target->m_SunShadowTexelSize[i] = m_TexelSizes._v[i];
    }
    for (s32 i = 0; i < 3; i++) {
        target->m_SunShadowBias[i] = m_Bias._v[i];
    }
    for (s32 i = 0; i < 3; i++) {
        target->m_SunShadowBorderBlendBand[i] = m_CascadeBorderBlendBand;
    }
    // The darkness thresholds: the minimum kept below the maximum, and not below 0.
    f32 below = m_DepthDiffDarknessThresholdMax + -0.001f;
    f32 thresholdMin = below < m_DepthDiffDarknessThresholdMin ? below : m_DepthDiffDarknessThresholdMin;
    thresholdMin = std::max(thresholdMin, 0.0f);
    m_DepthDiffDarknessThresholdMin = thresholdMin;
    target->m_SunShadowDarknessThresholdMin = thresholdMin;
    target->m_SunShadowDarknessThresholdMax = m_DepthDiffDarknessThresholdMax;
    target->m_SunShadowExtNewMethod = m_UsesExtNewMethod ? 1.0f : 0.0f;
    target->m_SunShadowExtBias = m_ExtShadowBias;
    target->m_SunShadowCloseReceiverOffset = m_ShadowCloseReceiverOffset * 0.0005f;
    target->m_SunShadowDepthCorrection = m_DepthDiffDarknessDepthCorrection;
}

// 0x7100917fd0
// Fits both cascades to the camera and the casters, and hands the receivers their constants
// (updateReceiverParams). Not matched yet: the schedule of the two inlined inverses.
void DepthShadowObj::calc() {
    // Each cascade's casters are drawn with depth clipping only when m_Params.m_SplitsManually is
    // set (clamped to the map's depth range otherwise), viewed with the cascade's matrices.
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        element::Manager* elements = m_Elements[i].get();
        u8 depthClipFlag = m_Params.m_SplitsManually << nn::gfx::RasterizerState::FLAG_DEPTH_CLIP_SHIFT;
        for (s32 variant = 0; variant < element::Manager::VARIANT_COUNT; variant++) {
            u8& flags = elements->m_RasterizerStates[variant].GetFlags();
            flags = (flags & ~nn::gfx::RasterizerState::FLAG_DEPTH_CLIP) | depthClipFlag;
        }
        m_Elements[i]->m_ViewMode = 0;
    }

    // The box the cascades are fitted around: the map's (m_GetCastBox), the fixed one, or the
    // one the caster scene's visible models grow.
    CasterVolume& volume = m_CasterVolume;
    volume.reset();
    volume.m_ExtrudeDist = 0.0f;
    volume.m_IsActive = true;
    volume.m_SkipsNegativeLayers = m_SkipsNegativeLayers;
    if (m_Params.m_UsesMapAabbForSceneAabb) {
        nn::util::Vector3f min;
        nn::util::Vector3f max;
        if (m_GetCastBox(min, max)) {
            volume.m_Min._v = vminq_f32(min._v, volume.m_Min._v);
            volume.m_Max._v = vmaxq_f32(max._v, volume.m_Max._v);
            volume.m_HasBox = true;
        }
    } else if (m_Params.m_UsesFixedSceneAabb) {
        float32x4_t half = vmulq_n_f32(m_FixedShadowVolume.m_Size._v, 0.5f);
        volume.m_Min._v = vsubq_f32(m_FixedShadowVolume.m_Center._v, half);
        volume.m_Max._v = vaddq_f32(m_FixedShadowVolume.m_Center._v, half);
        volume.m_HasBox = true;
    } else {
        SceneObj* scene = m_CasterScene;
        scene->waitUpdateTask();
        for (ModelObj* model : scene->m_Models) {
            if ((model->m_HideFlags & 7) == 0) {
                // Grows the volume's box by the model's.
                model->calcView(&volume);
            }
        }
    }
    volume.m_ExtrudeDist = m_Params.m_VolumeExtrudeDist;
    if (!m_Params.m_FitsSceneAabb) {
        volume.m_HasBox = false;
    }

    // The distances the cascades cover: cascade n from range[n] to range[n + 1] (calcMatrices
    // widens the inner ends by 0.5). The automatic split puts the middle between the even
    // split and the logarithmic one, by m_CascadeAutoSplitRate (0 even, 1 logarithmic).
    f32 range[4] = {0.0f, m_CascadeFar._v[0], m_CascadeFar._v[1], m_CascadeFar._v[2]};
    if (m_Params.m_AutoSplitsCascade) {
        f32 nearDist = m_Params.m_CascadeAutoSplit.m_Near;
        f32 farDist = m_Params.m_CascadeAutoSplit.m_Far;
        f32 rate = m_Params.m_CascadeAutoSplitRate;
        f32 length = farDist - nearDist;
        range[2] = farDist;
        for (s32 i = 0; i < 2; i++) {
            f32 t = i / 2.0f;
            f32 log = nearDist * powf(farDist / nearDist, t);
            f32 even = nearDist + length * t;
            range[i] = (1.0f - rate) * even + rate * log;
        }
    }

    // The camera's view, projection, eye and direction.
    const Camera* camera = m_Camera;
    nn::util::MatrixRowMajor4x3fType view = camera->m_ViewMtx;
    nn::util::MatrixRowMajor4x4fType projection = camera->m_ProjMtx;
    EyeAndDir eye = GetEyeAndDir(camera->m_View);

    // The light: the custom direction, or the event shadow light's, the manual sun's or the
    // baked sun's.
    Renderer* renderer = m_Manager->m_Renderer;
    const DirectionalLight* light;
    if (renderer->m_EventShadowLightEnable) {
        light = &renderer->m_EventShadowLight.m_Handle;
    } else {
        light = renderer->m_ManualSunEnable ? &renderer->m_GlobalLight.m_Handle : &renderer->m_BakeSunLight.m_Handle;
    }
    nn::util::Vector4fType lightDir;
    if (m_UsesCustomLightDir) {
        lightDir._v = CalcLightDirection(m_CustomLightAzimuth, m_CustomLightAltitude)._v;
    } else {
        lightDir._v = light->m_Light->m_Direction._v;
    }

    // Both cascades. TODO: main passes the matrices and the eye through the Vector3fType
    // parameters of calcMatrices' mangled name; the casts stand for that.
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        shadow::Shadow& cascade = *m_Cascades[i];
        cascade.m_IsUpdated = m_UsesExtNewMethod;
        m_Cascades[i]->m_SecondValue._v =
            nn::util::neon::VectorSet(m_ExtShadowBias, m_ShadowCloseReceiverOffset, m_ReceiverParam, 0.0f);
        m_Cascades[i]->calcMatrices(reinterpret_cast<const nn::util::Vector3fType&>(view),
                              reinterpret_cast<const nn::util::Vector3fType&>(projection),
                              reinterpret_cast<const nn::util::Vector3fType&>(eye), lightDir,
                              reinterpret_cast<const nn::util::Vector3fType&>(range[0]), &m_CascadeViewProj[i],
                              ((m_CascadeFlags >> i) & 1) != 0, &volume);
    }

    updateReceiverParams(range[1], range[2], range[3]);

    // With the blur of bit 1 of m_MapFlags: the Gaussian weights of m_BlurSamplingCount taps,
    // m_BlurIntensity * e^-(m_BlurBias * tap)^2 normalized over both sides of the centre, and
    // the filter's constants for the blur textures' side.
    if ((m_MapFlags & 2) != 0) {
        s32 count = m_BlurSamplingCount;
        f32 intensity = m_BlurIntensity;
        f32 bias = m_BlurBias;
        GaussianFilter* filter = m_GaussianFilter.get();
        for (f32& weight : filter->m_Weights) {
            weight = 0.0f;
        }
        filter->m_Spread = count;
        filter->m_Param3d0 = intensity;
        filter->m_Param3d4 = bias;
        if (count >= 1) {
            f32 total = 0.0f;
            for (s32 i = 0; i < count; i++) {
                f32 x = bias * i;
                f32 weight = intensity * expf(x * -x);
                filter->m_Weights[i] = weight;
                total += i == 0 ? weight : weight + weight;
            }
            f32 scale = 1.0f / total;
            for (s32 i = 0; i < count; i++) {
                filter->m_Weights[i] = scale * filter->m_Weights[i];
            }
        }
        m_GaussianFilter->updateParams(static_cast<f32>(m_BlurMapSize), static_cast<f32>(m_BlurMapSize));
    }

    // The casters' shape count, for the statistics.
    SceneObj* scene = m_CasterScene;
    scene->waitUpdateTask();
    s32 casterCount = 0;
    for (ModelObj* model : scene->m_Models) {
        casterCount += model->getShapeCount();
    }
    m_CasterCounts[0] = casterCount;
    m_CasterCounts[1] = casterCount;
    m_CasterCounts[2] = casterCount;
}

void DepthShadowObj::prepareDraw() {
    for (s32 i = 0; i < 3; i++) {
        m_DrawnNonBaseCounts[i] = 0;
        m_IsDrawn[i] = false;
        m_IsBaseDrawn[i] = false;
        m_IsNonBaseDrawn[i] = false;
    }
    m_DrawnElementCounts[0] = 0;
    m_DrawnElementCounts[1] = 0;
    m_DrawnElementCounts[2] = 0;
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        element::Manager* elements = m_Elements[i].get();
        if (!isCascadeDrawn(i)) {
            elements->m_ElementCount = 0;
            continue;
        }
        m_Renderer->m_Views[i] = m_Cascades[i]->m_RenderView;
        SceneObj* scene = m_CasterScene;
        scene->waitUpdateTask();
        util::Collect(scene->m_Models, elements, static_cast<CollectType>(i), true);
    }
}

inline void DepthShadowObj::drawCascade(CommandBuffer& buffer, s32 index) {
    bool skips = !isCascadeDrawn(index);
    m_Renderer->clearDrawCache();
    _drawCommon(buffer, index, skips, false);
}

bool DepthShadowObj::drawMain(CommandBuffer& buffer, int) {
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        drawCascade(buffer, i);
    }
    return true;
}

// 0x7100918b00
void DepthShadowObj::draw(CommandBuffer& buffer) {
    Renderer* renderer = m_Renderer;
    if (renderer->m_EnablesDepthShadow && m_IsEnabled && (m_Manager->m_UpdateFlags & 0x20) != 0) {
        renderer->m_UsesDrawCache[renderer->m_Manager->getDrawThreadIndex()] = false;
        for (s32 i = 0; i < CASCADE_COUNT; i++) {
            Renderer* target = m_Renderer;
            const cam::RenderView& view = m_Cascades[i]->m_RenderView;
            target->m_Views[i] = view;
        }
        nn::os::SignalLightEvent(&m_RecordStartEvents[0]);
        nn::os::SignalLightEvent(&m_RecordStartEvents[1]);
        nn::os::WaitLightEvent(&m_RecordDoneEvents[0]);
        nn::os::WaitLightEvent(&m_RecordDoneEvents[1]);
        for (s32 i = 0; i < CASCADE_COUNT; i++) {
            s32 current = buffer.m_Current;
            CommandBuffer* nested = m_CascadeBuffers[i];
            s32 nestedCurrent = nested->m_Current;
            buffer.m_Buffers[current].CallCommandBuffer(&nested->m_Buffers[nestedCurrent]);
        }
        renderer = m_Renderer;
        renderer->m_UsesDrawCache[renderer->m_Manager->getDrawThreadIndex()] = true;
    } else {
        drawCascades(buffer);
    }
    drawPost(buffer);
}

void DepthShadowObj::drawCascades(CommandBuffer& buffer) {
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        m_CascadeBuffers[i]->reset();
        m_CascadeBuffers[i]->current().Begin();
        drawCascade(*m_CascadeBuffers[i], i);
        m_CascadeBuffers[i]->current().End();
    }
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        s32 current = buffer.m_Current;
        CommandBuffer* nested = m_CascadeBuffers[i];
        s32 nestedCurrent = nested->m_Current;
        buffer.m_Buffers[current].CallCommandBuffer(&nested->m_Buffers[nestedCurrent]);
    }
}

// 0x710091a0f0
void DepthShadowObj::recordThread(void* arg) {
    RecordThreadArg* thread = static_cast<RecordThreadArg*>(arg);
    DepthShadowObj* self = thread->m_Owner;
    s32 index = thread->m_Index;
    nn::os::SetTlsValue(self->m_CascadeSlot, index);
    while (self->m_IsRecording) {
        nn::os::WaitLightEvent(&self->m_RecordStartEvents[index]);
        if (self->m_IsRecording) {
            uintptr_t cascade = nn::os::GetTlsValue(self->m_CascadeSlot);
            bool skips = !self->m_Renderer->m_EnablesDepthShadow || !self->m_IsEnabled ||
                         cascade >= static_cast<uintptr_t>(self->m_UseCascadeCount);
            self->m_CascadeBuffers[cascade]->reset();
            CommandBuffer* buffer = self->m_CascadeBuffers[cascade];
            buffer->current().Begin();
            self->_drawCommon(*buffer, static_cast<s32>(cascade), skips, false);
            buffer->current().End();
        }
        nn::os::SignalLightEvent(&self->m_RecordDoneEvents[index]);
    }
}

static inline bool IsBoolTrue(bool value) { return value; }

// Something was drawn into a base map.
static inline bool HasBaseDrawn(const DepthShadowObj& obj) {
    return std::any_of(obj.m_IsBaseDrawn, obj.m_IsBaseDrawn + 3, IsBoolTrue);
}

// Something was drawn into a non-base map; as drawPost, the base casters of a done cascade count
// as non-base ones.
static inline bool HasNonBaseDrawn(const DepthShadowObj& obj) {
    bool hasNonBase = std::any_of(obj.m_IsNonBaseDrawn, obj.m_IsNonBaseDrawn + 3, IsBoolTrue);
    if (!hasNonBase) {
        for (s32 i = 0; i < DepthShadowObj::CASCADE_COUNT; i++) {
            if (obj.m_Cascades[i]->m_IsDone) {
                hasNonBase |= obj.m_IsBaseDrawn[i];
            }
        }
    }
    return hasNonBase;
}

// 0x710091adb8
bool DepthShadowObj::isFullyDrawn() const {
    if (!HasBaseDrawn(*this) && !HasNonBaseDrawn(*this)) {
        return true;
    }
    if (HasBaseDrawn(*this) != HasNonBaseDrawn(*this)) {
        return false;
    }
    return m_Cascades[0]->m_IsDone && m_Cascades[1]->m_IsDone;
}

inline s32 DepthShadowObj::getMapSizePreset() const {
    return std::max(m_Manager->getShadowMapSizeSet(), m_Preset);
}

inline s32 DepthShadowObj::getBlurMapSize() const {
    return std::max(s_PresetMapSizes[getMapSizePreset()][0] / 2, 0x100);
}

// The size of the cascade's map: its own size, or the blur map's (the map is then scaled up). The
// caller passes both sizes; the checks read the table again (the game folds the second read into a
// bit test on the preset). Every "keep the size" path ends at one shared return, as in the game.
inline s32 DepthShadowObj::getCascadeMapSize(s32 index, s32 size, s32 blurSize) const {
    // FAKE: weak branch weight (docs/FAKES.md) keeps the blur path out of line, as main.
    if (__builtin_expect_with_probability(m_BlurSamplingCount >= 2, 0, 0.6)) {
        if (s_PresetMapSizes[getMapSizePreset()][index] == getBlurMapSize()) {
            return blurSize;
        }
        if (m_UseUpScale < 0) {
            if (s_PresetMapSizes[getMapSizePreset()][index] < 1024) {
                // The automatic choice: maps smaller than 1024 keep their own size.
            } else {
                return blurSize;
            }
        } else if (m_UseUpScale == 0) {
            return blurSize;
        }
    }
    return size;
}

static inline __attribute__((always_inline)) void ResizeCascade(DepthShadowObj* self, const s32* sizes, s32 blurSize, s32 index) {
    s32 size = sizes[index];
    shadow::Shadow* cascade = self->m_Cascades[index].get();
    s32 mapSize = self->getCascadeMapSize(index, size, blurSize);
    cascade->m_FrameBuffer0->resize(mapSize, mapSize);
    if (cascade->m_FrameBuffer1) {
        cascade->m_FrameBuffer1->resize(mapSize, mapSize);
    }
    f32 side = size;
    nn::gfx::ViewportScissorState::Data* data = cascade->m_Viewport.Get().ToData();
    data->viewport[0] = 0.0f;
    data->viewport[1] = 0.0f;
    data->viewport[2] = side;
    data->viewport[3] = side;
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = 0;
    data->scissor[1] = 0;
    data->scissor[2] = static_cast<s32>(side);
    data->scissor[3] = static_cast<s32>(side);
    self->m_CasterFrames[index]->resize(size, size);
    self->rowMap(0, index).resize(size, 1);
    self->rowMap(1, index).resize(size, 1);
    self->rowMap(2, index).resize(blurSize, 1);
    self->rowMap(3, index).resize(blurSize, 1);
}

inline __attribute__((always_inline)) void DepthShadowObj::resizeCascade(s32 index) {
    ResizeCascade(this, s_PresetMapSizes[getMapSizePreset()], getBlurMapSize(), index);
}

// Main computes the blur map size once and resizes the first cascade's four row textures before the second's.
// 0x7100919898
bool DepthShadowObj::onEvent(s32 event, const void*) {
    if (event == 0) {
        s32 preset = getMapSizePreset();
        const s32* sizes = s_PresetMapSizes[preset];
        s32 blurSize = getBlurMapSize();
        ResizeCascade(this, sizes, blurSize, 0);
        ResizeCascade(this, sizes, blurSize, 1);
        m_PassMaps[0].resize(blurSize, blurSize);
        m_BlurMap.resize(blurSize, blurSize);
        // FAKE: an empty asm (docs/FAKES.md) adds one instruction to the store-pair suppression trace, so the
        // first cascade's viewport floats are stored one at a time and the second's paired, as in main.
        FAKE_BARRIER();
    }
    return event == 0;
}

// 0x71009197f0
void DepthShadowObj::drawPost(CommandBuffer&) {
    Renderer* renderer = m_Manager->m_Renderer;
    bool hasBase = false;
    for (s32 i = 0; i < 3 && !hasBase; i++) {
        hasBase = m_IsBaseDrawn[i];
    }
    bool hasNonBase = HasNonBaseDrawn(*this);
    renderer->m_HasDepthShadow = hasBase;
    renderer->m_HasDepthShadowNonBase = hasNonBase;
}

// Has a binding slot made for every view of `texture`.
static inline void EnableImageSlots(ColorBuffer* texture) {
    texture->m_HasImageSlots = true;
    if (texture->m_ImageSlots.empty() && texture->m_ViewCount != 0) {
        texture->m_ImageSlots.resize(texture->m_ViewCount);
        for (s32 i = 0; i < texture->m_ViewCount; i++) {
            texture->m_ImageSlots[i] = texture->m_Manager->registerImage(&texture->m_Views[i]);
        }
    }
}

// The caster frame buffers' description: a depth buffer only. Only the arrays are cleared (main leaves the
// padding after m_HasDepth untouched).
static inline void SetCasterFrameInfo(FrameBuffer::Info& info, s32 size) {
    info.m_Width = size;
    info.m_Height = size;
    std::memset(info.m_ColorFormats, 0, sizeof(info.m_ColorFormats));
    info.m_ColorFormats[0] = nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm;
    info.m_ColorCount = 1;
    info.m_ViewKind = 1;
    std::memset(info.m_MipCounts, 0, sizeof(info.m_MipCounts));
    info.m_MipCounts[0] = 1;
    info.m_HasColor = false;
    info.m_HasDepth = true;
    info.m_DepthFormat = static_cast<nn::gfx::ImageFormat>(0xa07);
}

// 0x7100915f00
DepthShadowObj::DepthShadowObj(Manager& manager, int mapFlags)
    : RenderObj(manager), m_Renderer(m_Manager->m_Renderer), m_CasterFrames{nullptr, nullptr},
      m_Elements{nullptr, nullptr}, m_MapFlags(mapFlags) {
    {
        CommandBuffer::InitArg arg;
        arg.m_Type = 1;
        arg.m_CommandSize = 0x100000;
        arg.m_ControlSize = 0x2000;
        arg.m_Name = m_Name;
        Manager* gfxManager = m_Manager;
        CommandBuffer* buffer = new CommandBuffer(gfxManager, arg);
        gfxManager->addCommandBuffer(buffer);
        m_CommandBuffer = buffer;
    }

    m_Preset = 6;
    u32 flags = m_MapFlags;
    for (s32 i = 0; i < 3; i++) {
        m_DrawnElementCounts[i] = 0;
        m_CasterCounts[i] = 0;
        m_DrawnNonBaseCounts[i] = 0;
        m_IsDrawn[i] = false;
        m_IsBaseDrawn[i] = false;
        m_IsNonBaseDrawn[i] = false;
    }
    m_ShadowColor = {1.0f, 1.0f, 1.0f, 0.0f};
    m_CascadeFar = {100.0f, 250.0f, 500.0f, 10.0f};
    m_Bias = {-0.002f, -0.002f, -0.002f, 1.0f};
    m_TexelSizes = {1.0f / 1024.0f, 1.0f / 1024.0f, 1.0f / 1024.0f, 1.0f};
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        nn::util::MatrixIdentity(&m_CascadeViewProj[i]);
    }

    {
        CommandBuffer::InitArg arg;
        arg.m_Name = nullptr;
        arg.m_Type = 1;
        arg.m_CommandSize = 0x80000;
        arg.m_ControlSize = 0x400;
        for (s32 i = 0; i < CASCADE_COUNT; i++) {
            char name[32];
            std::sprintf(name, "shadow_%d", i);
            arg.m_Name = name;
            Manager* gfxManager = m_Manager;
            CommandBuffer* buffer = new CommandBuffer(gfxManager, arg);
            gfxManager->addCommandBuffer(buffer);
            m_CascadeBuffers[i] = buffer;
        }
    }

    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        s32 size = s_PresetMapSizes[m_Preset][i];
        Manager* gfxManager = m_Manager;
        m_Cascades[i].reset(new shadow::Shadow(gfxManager));
        m_Cascades[i]->initialize(i, size, true, (flags & 1) != 0, false);

        FrameBuffer::Info info;
        SetCasterFrameInfo(info, size);
        gfxManager = m_Manager;
        m_CasterFrames[i] = std::unique_ptr<FrameBuffer>(new FrameBuffer(gfxManager));
        m_CasterFrames[i]->initialize(info, nullptr);
    }

    m_IsRecording = true;
    nn::os::AllocateTlsSlot(&m_CascadeSlot, nullptr);
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        m_RecordThreadArgs[i].m_Index = i;
        m_RecordThreadArgs[i].m_Owner = this;
        nn::os::ThreadType* thread = &m_RecordThreads[i];
        m_RecordThreadStacks[i].reset(static_cast<u8*>(mem::g_Manager->Alloc(0x100000, 0x1000, 0)));
        nn::os::CreateThread(thread, recordThread, &m_RecordThreadArgs[i],
                             m_RecordThreadStacks[i].get(), 0x100000, 0x10);
        nn::os::SetThreadCoreMask(thread, i, 1 << i);
        char name[32];
        std::sprintf(name, "shadow_%d", i);
        nn::os::SetThreadName(thread, name);
    }
    nn::os::SetThreadCoreMask(nn::os::GetCurrentThread(), 0, 1);
    nn::os::SetTlsValue(m_CascadeSlot, 0);
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        nn::os::InitializeLightEvent(&m_RecordStartEvents[i], false, nn::os::EventClearMode_AutoClear);
        nn::os::InitializeLightEvent(&m_RecordDoneEvents[i], false, nn::os::EventClearMode_AutoClear);
    }
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        nn::os::StartThread(&m_RecordThreads[i]);
    }

    element::Manager::InitArg elemArg;
    elemArg.m_Capacity = 10000;
    elemArg.m_Flag = false;
    elemArg.m_FrontFace = 0;
    elemArg.m_DisablesDepthClip = m_Params.m_SplitsManually;
    elemArg.m_Name = nullptr;
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        m_Elements[i].reset(new element::Manager(elemArg));
    }

    m_CasterVolume.m_Boxes.reserve(10000);
    m_CasterVolume.m_Kind = 1;
    m_CascadeFlags |= 3;

    Manager* gfxManager = m_Manager;
    m_GaussianFilter.reset(new GaussianFilter(*gfxManager));
    m_BlurShader = std::make_shared<Shader>("filter", "copy_depth2ch");
    m_BlurShader->selectProgram();

    s32 firstSize = s_PresetMapSizes[m_Preset][0];
    m_BlurMapSize = static_cast<s32>(static_cast<f32>(firstSize) * 0.5f);
    m_PassMaps[0].initialize(m_BlurMapSize, m_BlurMapSize, nn::gfx::ImageFormat_R32_G32_Float, nullptr, nullptr);
    EnableImageSlots(m_PassMaps[0].m_Texture.get());
    m_BlurMap.initialize(m_BlurMapSize, m_BlurMapSize, nn::gfx::ImageFormat_R32_G32_Float, nullptr,
                             nullptr);

    auto initRowSampler = [](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
        info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
    };
#pragma unroll
    for (s32 c = 0; c < CASCADE_COUNT; c++) {
        rowMap(0, c).initialize(firstSize, 1, nn::gfx::ImageFormat_R16_G16_Float, nullptr, initRowSampler);
        EnableImageSlots(rowMap(0, c).m_Texture.get());
        rowMap(1, c).initialize(firstSize, 1, nn::gfx::ImageFormat_R16_G16_Float, nullptr, initRowSampler);
        EnableImageSlots(rowMap(1, c).m_Texture.get());
        rowMap(2, c).initialize(m_BlurMapSize, 1, nn::gfx::ImageFormat_R16_G16_Float, nullptr, initRowSampler);
        EnableImageSlots(rowMap(2, c).m_Texture.get());
        rowMap(3, c).initialize(m_BlurMapSize, 1, nn::gfx::ImageFormat_R16_G16_Float, nullptr, initRowSampler);
        EnableImageSlots(rowMap(3, c).m_Texture.get());
    }

    m_BorderLinearSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
    });
    m_BorderPointSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
        info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
    });
    util::InitializeDepthStencilState(&m_NoDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
    });
    util::InitializeRasterizerState(&m_BlurRasterizer, nullptr);
}

// 0x71009174d4
DepthShadowObj::~DepthShadowObj() {
    // Lets the recording threads run out and ends them.
    m_IsRecording = false;
    nn::os::SignalLightEvent(&m_RecordStartEvents[0]);
    nn::os::SignalLightEvent(&m_RecordStartEvents[1]);
    nn::os::WaitLightEvent(&m_RecordDoneEvents[0]);
    nn::os::WaitLightEvent(&m_RecordDoneEvents[1]);
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        nn::os::FinalizeLightEvent(&m_RecordStartEvents[i]);
        nn::os::FinalizeLightEvent(&m_RecordDoneEvents[i]);
    }
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        nn::os::DestroyThread(&m_RecordThreads[i]);
    }
    nn::os::FreeTlsSlot(m_CascadeSlot);

    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        m_Cascades[i]->finalize();
    }
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        m_CascadeBuffers[i]->destroy();
    }
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        // FAKE: the first frame read as a raw word through its slot's own address, so the address of
        // m_CasterFrames[0] stays a value of its own that the member destructor's reset reuses; register
        // allocation then keeps it in x20 from the m_Elements resets on, as main does.
        FrameBuffer* frame = i == 0 ? reinterpret_cast<FrameBuffer*>(*reinterpret_cast<const uintptr_t*>(&m_CasterFrames[i]))
                                    : m_CasterFrames[i].get();
        frame->finalize();
    }
    Manager* manager = g_Manager;
    m_NoDepth.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_BlurRasterizer.Finalize(&manager->m_Device);
    m_BorderLinearSampler.finalize();
    m_BorderPointSampler.finalize();
    rowMap(1, 0).finalize();
    rowMap(0, 0).finalize();
    rowMap(3, 0).finalize();
    rowMap(2, 0).finalize();
    rowMap(1, 1).finalize();
    rowMap(0, 1).finalize();
    rowMap(3, 1).finalize();
    rowMap(2, 1).finalize();
    m_PassMaps[0].finalize();
    m_BlurMap.finalize();
}

// FAKE: the pass's shader and set-up are taken by value here (`always_inline`) and handed on by
// reference to `drawPass` (marked `noinline` so it stays out of line with its `const&` mangling),
// so each call site keeps its own temporaries' stack slots (by-value arguments get no lifetime
// markers), as in main, whose frame holds one slot per pass.
template <class Pass>
__attribute__((always_inline)) static inline void DrawBlurPass(const Pass& pass, CommandBuffer& buffer,
                                                               nn::gfx::DescriptorSlot source, ColorBuffer* target,
                                                               std::shared_ptr<Shader> shader, s32 phase,
                                                               std::function<void(CommandBuffer&)> setup, bool option) {
    pass(buffer, source, target, shader, phase, setup, option);
}

// 0x710091a280
// Filters the depth map of cascade `index` into the shadow map: in one pass for the simple maps,
// else through the blur maps (optionally pre-filtered into m_BlurMap) and back, up-scaled
// when the blur maps are smaller. Not compared yet.
void DepthShadowObj::_drawBlur(CommandBuffer& buffer, int index, bool drawn, bool late, bool) {
    s32 samplingCount = m_BlurSamplingCount;
    shadow::Shadow* cascade = m_Cascades[index].get();
    bool upScales;
    if (samplingCount < 2) {
        upScales = true;
    } else {
        s32 size = s_PresetMapSizes[getMapSizePreset()][index];
        if (size == getBlurMapSize()) {
            upScales = false;
        } else if (m_UseUpScale < 0) {
            upScales = size < 1024;
        } else {
            upScales = m_UseUpScale != 0;
        }
    }
    bool noBlur = (m_MapFlags & 2) == 0;
    bool simple = index > 1 || noBlur;
    bool lateSimple = (m_MapFlags & 4) == 0 || cascade->m_IsDone;
    if (late && lateSimple) {
        simple = true;
    }
    // FAKE: select FrameBuffer* const* directly so CGP folds the load into `ldr x8, [x8, x10]`
    // after `getSlot()` instead of stopping at unique_ptr's zero-index GEP or a post-select bitcast.
    FrameBuffer* const* framePtr = late ? reinterpret_cast<FrameBuffer* const*>(&cascade->m_FrameBuffer1)
                                        : reinterpret_cast<FrameBuffer* const*>(&cascade->m_FrameBuffer0);
    Texture* depthBuffer = m_CasterFrames[index]->getDepthBuffer();
    // 0x710091a87c
    // Draws one full-screen pass from `source` into `target` with `shader`, or with the Gaussian
    // filter's program for `phase` and `option` when it is empty.
    auto drawPass = [this, cascade](CommandBuffer& buffer, nn::gfx::DescriptorSlot source, ColorBuffer* target,
                                    const std::shared_ptr<Shader>& shader, s32 phase,
                                    const std::function<void(CommandBuffer&)>& setup, bool option) __attribute__((noinline)) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        const nn::gfx::ColorTargetView* view = target->m_Targets.get();
        if (shader == nullptr) {
            m_GaussianFilter->loadProgram(buffer, 1, phase, false, false, option);
        } else {
            shader->m_Program->Load(&buffer.current());
        }
        buffer.current().SetDepthStencilState(&m_NoDepth);
        buffer.current().SetRasterizerState(&m_BlurRasterizer);
        if (setup) {
            setup(buffer);
        }
        buffer.current().SetRenderTargets(1, &view, nullptr);
        f32 width = target->m_Info->GetWidth();
        f32 height = target->m_Info->GetHeight();
        nn::gfx::ViewportScissorState& state = cascade->m_Viewport.Get();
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
        // FAKE: AArch64StorePairSuppress splits viewport[2]/[3] without a barrier after SetViewportScissorState.
        FAKE_BARRIER();
        nn::gfx::DescriptorSlot sampler = m_BorderLinearSampler.m_Slot;
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, source, sampler);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    };
    nn::gfx::DescriptorSlot depthSlot = depthBuffer->getSlot();
    FrameBuffer* frame = *framePtr;

    if (!drawn) {
        buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(frame->m_ColorTargets[0]), 1.0f, 1.0f,
                                    1.0f, 1.0f, nullptr);
        return;
    }
    ColorBuffer* map = frame->m_Colors[0].get();

    if (simple) {
        nvnCommandBufferBarrier(buffer.currentNvn(),
                                NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        DrawBlurPass(drawPass, buffer, depthBuffer->getSlot(), map, std::shared_ptr<Shader>(), 2,
                     [this](CommandBuffer& buffer) { SetBlurParams(buffer, m_GaussianFilter->m_ParamBuffer); },
                     m_BlurOption);
        return;
    }
    if (m_PreFilters) {
        if (m_BlurOption) {
            DrawBlurPass(drawPass, buffer, depthSlot, m_BlurMap.m_Texture.get(), std::shared_ptr<Shader>(m_BlurShader), 2,
                         std::function<void(CommandBuffer&)>(), false);
        } else {
            SetBlurParams(buffer, m_GaussianFilter->m_ParamBuffer);
            s32 size = s_PresetMapSizes[getMapSizePreset()][index];
            s32 phase = size == getBlurMapSize() ? 4 : 3;
            DrawBlurPass(drawPass, buffer, depthSlot, m_BlurMap.m_Texture.get(), std::shared_ptr<Shader>(), phase,
                         std::function<void(CommandBuffer&)>(), false);
        }
    }
    if (samplingCount >= 2) {
        nn::gfx::DescriptorSlot source = m_PreFilters ? m_BlurMap.m_TextureSlot : depthSlot;
        DrawBlurPass(drawPass, buffer, source, m_PassMaps[0].m_Texture.get(), std::shared_ptr<Shader>(), 0,
                     [this](CommandBuffer& buffer) { SetBlurParams(buffer, m_GaussianFilter->m_ParamBuffer); },
                     m_BlurOption);
        ColorBuffer* target = upScales ? m_BlurMap.m_Texture.get() : map;
        DrawBlurPass(drawPass, buffer, m_PassMaps[0].m_TextureSlot, target, std::shared_ptr<Shader>(), 1,
                     [this](CommandBuffer& buffer) { SetBlurParams(buffer, m_GaussianFilter->m_LateParamBuffer); },
                     m_BlurOption);
    }
    if (upScales) {
        DrawBlurPass(drawPass, buffer, m_BlurMap.m_TextureSlot, map, std::shared_ptr<Shader>(m_BlurShader), 2,
                     std::function<void(CommandBuffer&)>(), false);
    }
}

bool DepthShadowObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

inline void DepthShadowObj::applyCascadePreset() {
    const CascadePreset& preset = s_CascadePresets[m_Params.m_CascadePreset];
    m_Params.m_SplitsManually = false;
    m_Params.m_AutoSplitsCascade = true;
    m_Params.m_VolumeExtrudeDist = preset.m_VolumeExtrudeDist;
    m_Params.m_CascadeAutoSplit = preset.m_CascadeAutoSplit;
    m_Params.m_CascadeAutoSplitRate = preset.m_CascadeAutoSplitRate;
    m_Params.m_UsesReceiverBias = preset.m_UsesReceiverBias;
    m_Params.m_FitsSceneAabb = preset.m_FitsSceneAabb;
    m_Params.m_FitsCasterAabb = preset.m_FitsCasterAabb;
    m_Params.m_UsesMapAabbForSceneAabb = preset.m_UsesMapAabbForSceneAabb;
}

// 0x710091aae8
void DepthShadowObj::changePreset(const char* name) {
    if (std::strcmp(name, "Default") == 0) {
        m_Params = m_AppliedParams;
        m_UsesChangedPreset = false;
        return;
    }
    for (s32 i = 20; i > 0; i--) {
        if (std::strcmp(name, s_CascadePresets[i].m_Name) == 0) {
            m_Params.m_CascadePreset = i;
            applyCascadePreset();
            m_UsesChangedPreset = true;
            return;
        }
    }
}

void DepthShadowObj::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_UseCascadeCount = 2;
        m_UseUpScale = -1;
    }
    archive.pushPrefix("depthShadow");
    Params& params = m_Params;
    if (archive.m_IsReading) {
        archive.exchange("bias3", &m_Bias, {{-0.002f, -0.002f, -0.002f, 1.0f}});
        nn::util::Vector4fType bias = m_Bias;
        nn::util::Vector4fType flags = {nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f, 0.0f)};
        archive.exchange("flags", &flags, {{0.0f, 1.0f, 0.0f, 0.0f}});
        params.m_UsesMapAabbForSceneAabb = false;
        params.m_SplitsManually = flags._v[1] > 0.0f;
        params.m_AutoSplitsCascade = flags._v[2] > 0.0f;
        params.m_CascadePreset = flags._v[0] == 0.0f ? 3 : static_cast<s32>(flags._v[3]);
        params.m_FitsSceneAabb = true;
        params.m_FitsCasterAabb = false;
        if (params.m_CascadePreset != 0) {
            applyCascadePreset();
        } else {
            bool usesReceiverBias = bias._v[3] > 0.0f;
            nn::util::Vector4fType split = {nn::util::neon::VectorSet(5.0f, 200.0f, 0.5f, 0.0f)};
            archive.exchange("params", &split, {{5.0f, 200.0f, 0.5f, 0.0f}});
            params.m_CascadeAutoSplit.m_Near = split._v[0];
            params.m_CascadeAutoSplit.m_Far = split._v[1];
            params.m_CascadeAutoSplitRate = split._v[2];
            params.m_VolumeExtrudeDist = split._v[3];
            params.m_UsesReceiverBias = usesReceiverBias;
        }
        nn::util::Vector3fType blur = {nn::util::neon::VectorSet(4.0f, 1.5f, 0.6f)};
        archive.exchange("vsmBlurParams", &blur, {{4.0f, 1.5f, 0.6f, 0.0f}});
        m_BlurSamplingCount = static_cast<s32>(blur._v[0]);
        m_BlurIntensity = blur._v[1];
        m_BlurBias = blur._v[2];
        s32 sizeSet = 11;
        archive.exchange("shadowMapSizeSet", &sizeSet, 11);
        s32 sizeSetMobile = 11;
        archive.exchange("shadowMapSizeSetMobile", &sizeSetMobile, 11);
        m_Manager->setShadowMapSizeSet(sizeSet);
        m_Manager->setShadowMapSizeSetMobile(sizeSetMobile);
        archive.exchange("useFixedSceneAabb", &params.m_UsesFixedSceneAabb, false);
        archive.exchange("fixedSceneAabbPreset", &params.m_FixedSceneAabbPreset, params.m_FixedSceneAabbPreset);
        m_FixedShadowVolume = s_FixedSceneAabbs[params.m_FixedSceneAabbPreset].m_Aabb;
        if (params.m_FixedSceneAabbPreset == 0) {
            archive.exchange("fixedShadowVolume_Center", &m_FixedShadowVolume.m_Center, m_FixedShadowVolume.m_Center);
            archive.exchange("fixedShadowVolume_Size", &m_FixedShadowVolume.m_Size, m_FixedShadowVolume.m_Size);
        }
    }
    if (!archive.m_IsReading) {
        nn::util::Vector4fType bias = m_Bias;
        bias._v[3] = params.m_UsesReceiverBias ? 1.0f : 0.0f;
        archive.exchange("bias3", &bias, bias);
        nn::util::Vector4fType flags = {nn::util::neon::VectorSet(1.0f, params.m_SplitsManually ? 1.0f : 0.0f,
                                                                  params.m_AutoSplitsCascade ? 1.0f : 0.0f,
                                                                  static_cast<f32>(params.m_CascadePreset))};
        archive.exchange("flags", &flags, flags);
        nn::util::Vector4fType split = {nn::util::neon::VectorSet(params.m_CascadeAutoSplit.m_Near, params.m_CascadeAutoSplit.m_Far,
                                                                  params.m_CascadeAutoSplitRate, params.m_VolumeExtrudeDist)};
        archive.exchange("params", &split, split);
        nn::util::Vector3fType blur = {
            nn::util::neon::VectorSet(static_cast<f32>(m_BlurSamplingCount), m_BlurIntensity, m_BlurBias)};
        archive.exchange("vsmBlurParams", &blur, blur);
        s32 sizeSet = m_Manager->m_ShadowMapSizeSet;
        s32 sizeSetMobile = m_Manager->m_ShadowMapSizeSetMobile;
        archive.exchange("shadowMapSizeSet", &sizeSet, sizeSet);
        archive.exchange("shadowMapSizeSetMobile", &sizeSetMobile, sizeSetMobile);
        archive.exchange("useFixedSceneAabb", &params.m_UsesFixedSceneAabb, false);
        archive.exchange("fixedSceneAabbPreset", &params.m_FixedSceneAabbPreset, params.m_FixedSceneAabbPreset);
        if (params.m_FixedSceneAabbPreset == 0) {
            archive.exchange("fixedShadowVolume_Center", &m_FixedShadowVolume.m_Center, m_FixedShadowVolume.m_Center);
            archive.exchange("fixedShadowVolume_Size", &m_FixedShadowVolume.m_Size, m_FixedShadowVolume.m_Size);
        }
    }
    archive.exchange("far", &m_CascadeFar, {{100.0f, 250.0f, 500.0f, 10.0f}});
    archive.exchange("useCascadeCount", &m_UseCascadeCount, m_UseCascadeCount);
    archive.exchange("ignoreNonBase", &m_IncludesHiddenShapes, m_IncludesHiddenShapes);
    archive.exchange("disableBase", &m_DisablesBase, m_DisablesBase);
    archive.exchange("disableNonBase", &m_DisablesNonBase, m_DisablesNonBase);
    archive.exchange("baseMeshIsReceiver", &m_SkipsNegativeLayers, m_SkipsNegativeLayers);
    archive.exchange("useUpScale", &m_UseUpScale, m_UseUpScale);
    archive.exchange("cascadeBorderBlendBand", &m_CascadeBorderBlendBand, m_CascadeBorderBlendBand);
    archive.exchange("depthDiffDarknessThresholdMin", &m_DepthDiffDarknessThresholdMin, 0.0f);
    archive.exchange("depthDiffDarknessThresholdMax", &m_DepthDiffDarknessThresholdMax, 0.0f);
    archive.exchange("depthDiffDarknessDepthCorrection", &m_DepthDiffDarknessDepthCorrection, 0.0f);
    archive.exchange("lightBlindingAmount", &m_LightBlindingAmount, 0.0f);
    archive.exchange("enableCustomLightDir", &m_UsesCustomLightDir, false);
    archive.exchange("azimuth", &m_CustomLightAzimuth, 170.0f);
    archive.exchange("altitude", &m_CustomLightAltitude, 40.0f);
    archive.exchange("extShadowBias", &m_ExtShadowBias, 0.0f);
    archive.exchange("extNewMethod", &m_UsesExtNewMethod, false);
    archive.exchange("shadowCloseReceiverOffset", &m_ShadowCloseReceiverOffset, 0.0f);
    archive.exchange("useMapAabbForSceneAabb", &params.m_UsesMapAabbForSceneAabb, params.m_UsesMapAabbForSceneAabb);
    archive.popPrefix();
    if (archive.m_IsReading) {
        m_AppliedParams = m_Params;
    }
}

// 0x7102603560, built by the static initialiser 0x710091c970.
std::vector<DepthShadowObj::FixedSceneAabb> DepthShadowObj::s_FixedSceneAabbs = {
    {"Manual", {{{0.0f, 0.0f, 0.0f, 0.0f}}, {{50.0f, 50.0f, 50.0f, 0.0f}}}},
    {"Battle", {{{0.0f, 16.0f, -10.0f, 0.0f}}, {{71.0f, 40.8f, 40.0f, 0.0f}}}},
};

}  // namespace gfx
