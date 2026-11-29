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
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/os/os_Thread.h"

namespace gfx {

static_assert(offsetof(DepthShadowObj, m_Elements) == 0x5c0, "");
static_assert(offsetof(DepthShadowObj, m_LightIdMap) == 0xff8, "");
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
static_assert(offsetof(Renderer, m_SunShadowInvViewProj) == 0x2448, "");
static_assert(offsetof(Renderer, m_SunShadowDepthCorrection) == 0x24f4, "");

namespace {

// The depth map size of each cascade for each preset (0x7100d43968).
const s32 s_PresetMapSizes[12][3] = {
    {2048, 2048, 1024}, {2048, 1536, 1024}, {2048, 1024, 1024}, {1536, 1024, 1024},
    {1536, 1024, 768},  {1536, 768, 768},   {1024, 1024, 1024}, {1024, 768, 768},
    {1024, 512, 512},   {512, 512, 512},    {512, 256, 256},    {256, 256, 256},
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

}  // namespace

// Draws the element filters' picks and the extra casters of cascade `index`; written from the
// disassembly and not yet compared, so the function stays U.
// 0x7100919248
void DepthShadowObj::_drawCommon(CommandBuffer& buffer, int index, bool skips, bool) {
    shadow::Shadow* cascade = m_Cascades[index].get();
    element::Manager* elements = m_Elements[index];
    FrameBuffer* target = m_CasterFrames[index].get();
    u32 mapFlags = m_MapFlags;
    u64 drawFlags = m_UsesExtNewMethod ? 2 : 0x25;
    cascade->m_UsesAltFormat = (mapFlags & 1) != 0;
    cascade->m_UsesColor = (~mapFlags & 5) == 0;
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
        cascade->bindMap(buffer, false);
        return;
    }
    bool isDrawn = false;
    s32 baseCount = 0;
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
    if (cascade->m_FrameBuffers[1] != nullptr && !includesHidden && !m_DisablesNonBase) {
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
            bool isNonBaseDrawn = drawnCount != 0;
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
            isDrawn |= isNonBaseDrawn;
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
    cascade->bindMap(buffer, false);
}

inline bool DepthShadowObj::isCascadeDrawn(s32 index) const {
    return m_Renderer->m_EnablesDepthShadow && m_IsEnabled && m_UseCascadeCount > index;
}

// 0x7100917fd0
// Fits both cascades to the camera and the casters, and hands the receivers their constants
// through the renderer's constants. Written from the disassembly; main's two 4x4 inverses are
// inlined cofactor code and the element managers' sort flags are not mapped, so the function
// stays U.
void DepthShadowObj::calc() {
    // Each cascade's casters are drawn with depth clipping only when m_Params.m_SplitsManually is
    // set (clamped to the map's depth range otherwise), viewed with the cascade's matrices.
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        element::Manager* elements = m_Elements[i];
        for (s32 variant = 0; variant < element::Manager::VARIANT_COUNT; variant++) {
            u8& flags = elements->m_RasterizerStates[variant].GetFlags();
            flags = (flags & ~nn::gfx::RasterizerState::FLAG_DEPTH_CLIP) |
                    (m_Params.m_SplitsManually << nn::gfx::RasterizerState::FLAG_DEPTH_CLIP_SHIFT);
        }
        elements->m_ViewMode = 0;
    }

    // The box the cascades are fitted around: the map's (m_GetCastBox), the fixed one, or the
    // one the caster scene's visible models grow.
    CasterVolume& volume = m_CasterVolume;
    volume.m_HasBox = false;
    volume.m_ExtrudeDist = 0.0f;
    for (s32 i = 0; i < 6; i++) {
        volume.m_History[i][1] = volume.m_History[i][0];
    }
    volume.m_SkipsNegativeLayers = m_SkipsNegativeLayers;
    volume.m_Min._v = nn::util::neon::VectorSet(FLT_MAX, FLT_MAX, FLT_MAX, 0.0f);
    volume.m_IsActive = true;
    volume.m_Max._v = nn::util::neon::VectorSet(-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f);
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
        volume.m_HasBox = true;
        volume.m_Max._v = vaddq_f32(m_FixedShadowVolume.m_Center._v, half);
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
    nn::util::Vector4fType range;
    range._v = nn::util::neon::VectorSet(0.0f, m_CascadeFar._v[0], m_CascadeFar._v[1], m_CascadeFar._v[2]);
    if (m_Params.m_AutoSplitsCascade) {
        f32 nearDist = m_Params.m_CascadeAutoSplit.m_Near;
        f32 farDist = m_Params.m_CascadeAutoSplit.m_Far;
        f32 rate = m_Params.m_CascadeAutoSplitRate;
        f32 length = farDist - nearDist;
        f32 even = 1.0f - rate;
        range._v[0] = nearDist * rate + even * (nearDist + length * 0.0f);
        range._v[2] = farDist;
        f32 log = powf(farDist / nearDist, 0.5f);
        range._v[1] = even * (nearDist + length * 0.5f) + rate * (nearDist * log);
    }

    // The camera's view, projection, eye and direction.
    const Camera* camera = m_Camera;
    nn::util::MatrixRowMajor4x3fType view = camera->m_ViewMtx;
    nn::util::MatrixRowMajor4x4fType projection = camera->m_ProjMtx;
    // The eye followed by the direction (an unnamed struct here would shift the lambda numbers).
    math::Vec3 eye[2];
    camera->m_View->getEyeAndDir(&eye[0], &eye[1]);

    // The light: the custom direction, or the event shadow light's, the manual sun's or the
    // baked sun's.
    Renderer* renderer = m_Manager->m_Renderer;
    const OwnedLight<DirectionalLight>* light;
    if (renderer->m_EventShadowLightEnable) {
        light = &renderer->m_EventShadowLight;
    } else {
        light = renderer->m_ManualSunEnable ? &renderer->m_GlobalLight : &renderer->m_BakeSunLight;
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
        shadow::Shadow* cascade = m_Cascades[i].get();
        cascade->m_IsUpdated = m_UsesExtNewMethod;
        cascade->m_SecondValue._v =
            nn::util::neon::VectorSet(m_ExtShadowBias, m_ShadowCloseReceiverOffset, m_ReceiverParam, 0.0f);
        cascade->calcMatrices(reinterpret_cast<const nn::util::Vector3fType&>(view),
                              reinterpret_cast<const nn::util::Vector3fType&>(projection),
                              reinterpret_cast<const nn::util::Vector3fType&>(eye), lightDir,
                              reinterpret_cast<const nn::util::Vector3fType&>(range), &m_CascadeViewProj[i],
                              ((m_CascadeFlags >> i) & 1) != 0, &volume);
    }

    // One over each cascade's map side.
    const s32* sizes = s_PresetMapSizes[getMapSizePreset()];
    m_TexelSizes._v[0] = 1.0f / sizes[0];
    m_TexelSizes._v[1] = 1.0f / sizes[1];
    m_TexelSizes._v[2] = 1.0f / sizes[2];

    // The split distances the receivers see: with the automatic split its middle and far, the
    // third end and the fade-out band; else the "far" values as they are.
    nn::util::Vector4fType splits = m_CascadeFar;
    if (m_Params.m_AutoSplitsCascade) {
        splits._v = nn::util::neon::VectorSet(range._v[1], range._v[2], range._v[3], m_CascadeFar._v[3]);
    }

    // The shadow's colour: the event shadow light's (each channel 0 to 1), else m_ShadowColor.
    Renderer* target = m_Renderer;
    if (renderer->m_EventShadowLightEnable) {
        const nn::util::Vector3fType& color = renderer->m_EventShadowLight.m_Light->m_Color;
        target->m_SunShadowColor = {std::min(std::max(color._v[0], 0.0f), 1.0f),
                                    std::min(std::max(color._v[1], 0.0f), 1.0f),
                                    std::min(std::max(color._v[2], 0.0f), 1.0f), 1.0f};
    } else {
        target->m_SunShadowColor = {m_ShadowColor._v[0], m_ShadowColor._v[1], m_ShadowColor._v[2], 1.0f};
    }
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        nn::util::MatrixStore(&target->m_SunShadowViewProj[i], m_CascadeViewProj[i]);
    }
    target->m_SunShadowSplits = {splits._v[0], splits._v[1], splits._v[2], splits._v[3]};
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        f32 determinant;
        nn::util::MatrixRowMajor4x4fType inverse;
        inverse._m = nn::util::neon::MatrixInverse4x4(&determinant, m_CascadeViewProj[i]._m);
        nn::util::MatrixStore(&target->m_SunShadowInvViewProj[i], inverse);
    }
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
        filter->updateParams(static_cast<f32>(m_BlurMapSize), static_cast<f32>(m_BlurMapSize));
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
        element::Manager* elements = m_Elements[i];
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
            cam::RenderView& view = m_Renderer->m_Views[i];
            view = m_Cascades[i]->m_RenderView;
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
            s32 cascade = nn::os::GetTlsValue(self->m_CascadeSlot);
            bool skips = !self->isCascadeDrawn(cascade);
            CommandBuffer* buffer = self->m_CascadeBuffers[cascade];
            buffer->reset();
            buffer->current().Begin();
            self->_drawCommon(*buffer, cascade, skips, false);
            buffer->current().End();
        }
        nn::os::SignalLightEvent(&self->m_RecordDoneEvents[index]);
    }
}

// Something was drawn into a base map.
static inline bool HasBaseDrawn(const DepthShadowObj& obj) {
    bool hasBase = false;
    for (s32 i = 0; i < 3 && !hasBase; i++) {
        hasBase = obj.m_IsBaseDrawn[i];
    }
    return hasBase;
}

// Something was drawn into a non-base map; as drawPost, the base casters of a done cascade count
// as non-base ones.
static inline bool HasNonBaseDrawn(const DepthShadowObj& obj) {
    bool hasNonBase = false;
    for (s32 i = 0; i < 3 && !hasNonBase; i++) {
        hasNonBase = obj.m_IsNonBaseDrawn[i];
    }
    for (s32 i = 0; i < DepthShadowObj::CASCADE_COUNT && !hasNonBase; i++) {
        if (obj.m_Cascades[i]->m_IsDone) {
            hasNonBase |= obj.m_IsBaseDrawn[i];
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
    const Manager* manager = m_Manager;
    const s32& managerPreset = manager->m_IsDocked ? manager->m_ShadowMapSizeSet : manager->m_ShadowMapSizeSetMobile;
    return std::max(m_Preset, managerPreset);
}

inline s32 DepthShadowObj::getBlurMapSize() const {
    return std::max(s_PresetMapSizes[getMapSizePreset()][0] / 2, 0x100);
}

inline s32 DepthShadowObj::getCascadeMapSize(s32 index) const {
    s32 preset = getMapSizePreset();
    s32 size = s_PresetMapSizes[preset][index];
    if (m_BlurSamplingCount < 2) {
        return size;
    }
    s32 blurSize = getBlurMapSize();
    if (size == blurSize) {
        return blurSize;
    }
    if (m_UseUpScale < 0) {
        // The automatic choice: the small presets keep their own size.
        if (index == 0) {
            switch (preset) {
            case 9:
            case 10:
            case 11:
            case 12:
                return size;
            }
        } else {
            switch (preset) {
            case 5:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                return size;
            }
        }
        return blurSize;
    }
    return m_UseUpScale != 0 ? size : blurSize;
}

inline void DepthShadowObj::resizeCascade(s32 index) {
    s32 size = s_PresetMapSizes[getMapSizePreset()][index];
    s32 blurSize = getBlurMapSize();
    shadow::Shadow* cascade = m_Cascades[index].get();
    s32 mapSize = getCascadeMapSize(index);
    cascade->m_FrameBuffers[0]->resize(mapSize, mapSize);
    if (cascade->m_FrameBuffers[1]) {
        cascade->m_FrameBuffers[1]->resize(mapSize, mapSize);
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
    m_CasterFrames[index]->resize(size, size);
    rowMap(0, index).resize(size, 1);
    rowMap(1, index).resize(size, 1);
    rowMap(2, index).resize(blurSize, 1);
    rowMap(3, index).resize(blurSize, 1);
}

// Written from the disassembly and not yet compared, so the function stays U. Main computes the
// blur map size once and resizes the first cascade's four row textures before the second's.
// 0x7100919898
bool DepthShadowObj::onEvent(s32 event, const void*) {
    if (event == 0) {
        s32 blurSize = getBlurMapSize();
        resizeCascade(0);
        resizeCascade(1);
        m_BlurMaps[1].resize(blurSize, blurSize);
        m_BlurMaps[0].resize(blurSize, blurSize);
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
    bool hasNonBase = false;
    for (s32 i = 0; i < 3 && !hasNonBase; i++) {
        hasNonBase = m_IsNonBaseDrawn[i];
    }
    for (s32 i = 0; i < CASCADE_COUNT && !hasNonBase; i++) {
        if (m_Cascades[i]->m_IsDone) {
            hasNonBase |= m_IsBaseDrawn[i];
        }
    }
    renderer->m_HasDepthShadow = hasBase;
    renderer->m_HasDepthShadowNonBase = hasNonBase;
}

// Incomplete: only the light id map, the border samplers and the no-depth state are written; the
// cascades, shaders and element managers are not decompiled yet, so the function stays U.
// 0x7100915f00
DepthShadowObj::DepthShadowObj(Manager& manager, int mapFlags) : RenderObj(manager) {
    m_MapFlags = mapFlags;
    m_Preset = 6;
    m_LightIdMap.initialize(s_PresetMapSizes[m_Preset][0], 1, nn::gfx::ImageFormat_R32_Float, nullptr, nullptr,
                            [](nn::gfx::SamplerInfo& info) {
                                info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
                                info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
                                info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
                                info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
                            });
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
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        m_Cascades[i].reset(new shadow::Shadow(m_Manager));
        m_Cascades[i]->initialize(i, s_PresetMapSizes[m_Preset][i], true, (m_MapFlags & 1) != 0, false);
    }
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
        m_CasterFrames[i]->finalize();
    }
    m_NoDepth.Finalize(&g_Manager->m_Device);
    m_BlurRasterizer.Finalize(&g_Manager->m_Device);
    m_BorderLinearSampler.finalize();
    m_BorderPointSampler.finalize();
    for (s32 i = 0; i < CASCADE_COUNT; i++) {
        rowMap(1, i).finalize();
        rowMap(0, i).finalize();
        rowMap(3, i).finalize();
        rowMap(2, i).finalize();
    }
    m_BlurMaps[1].finalize();
    m_BlurMaps[0].finalize();
}

// 0x710091a280
// Filters the depth map of cascade `index` into the shadow map: in one pass for the simple maps,
// else through the blur maps (optionally pre-filtered into m_BlurMaps[0]) and back, up-scaled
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
    bool simple = (m_MapFlags & 2) == 0 || index > 1;
    bool done = (m_MapFlags & 4) == 0 || cascade->m_IsDone;
    if (late) {
        simple |= done;
    }
    nn::gfx::DescriptorSlot depthSlot = m_CasterFrames[index]->getDepthBuffer()->getSlot();
    FrameBuffer* frame = cascade->m_FrameBuffers[late ? 1 : 0].get();
    if (!drawn) {
        buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(frame->m_ColorTargets[0]), 1.0f, 1.0f,
                                    1.0f, 1.0f, nullptr);
        return;
    }
    ColorBuffer* map = frame->m_Colors[0].get();

    // 0x710091a87c
    // Draws one full-screen pass from `source` into `target` with `shader`, or with the Gaussian
    // filter's program for `phase` and `option` when it is empty.
    auto drawPass = [this, cascade](CommandBuffer& buffer, nn::gfx::DescriptorSlot source, ColorBuffer* target,
                                    const std::shared_ptr<Shader>& shader, s32 phase,
                                    const std::function<void(CommandBuffer&)>& setup, bool option) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        const nn::gfx::ColorTargetView* view = target->m_Targets.get();
        const Shader* program = shader.get();
        if (program == nullptr) {
            // TODO: main looks the program up in m_GaussianFilter->m_Selector inline, from the
            // option key {phase, option}.
            program = m_GaussianFilter->m_Passes[phase].m_Shaders[option ? 1 : 0].get();
        }
        program->load(buffer.current());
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
        data->scissor[2] = static_cast<s32>(width);
        data->scissor[3] = static_cast<s32>(height);
        buffer.current().SetViewportScissorState(&state);
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, source, m_BorderLinearSampler.m_Slot);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    };

    if (simple) {
        drawPass(buffer, depthSlot, map, std::shared_ptr<Shader>(), 2,
                 [this](CommandBuffer& buffer) { SetBlurParams(buffer, m_GaussianFilter->m_ParamBuffer); },
                 m_BlurOption);
        return;
    }
    if (m_PreFilters) {
        if (m_BlurOption) {
            drawPass(buffer, depthSlot, m_BlurMaps[0].m_Texture.get(), m_BlurShader, 2,
                     std::function<void(CommandBuffer&)>(), false);
        } else {
            SetBlurParams(buffer, m_GaussianFilter->m_ParamBuffer);
            s32 size = s_PresetMapSizes[getMapSizePreset()][index];
            s32 phase = size == getBlurMapSize() ? 4 : 3;
            drawPass(buffer, depthSlot, m_BlurMaps[0].m_Texture.get(), std::shared_ptr<Shader>(), phase,
                     std::function<void(CommandBuffer&)>(), false);
        }
    }
    if (samplingCount >= 2) {
        nn::gfx::DescriptorSlot source = m_PreFilters ? m_BlurMaps[0].m_TextureSlot : depthSlot;
        drawPass(buffer, source, m_BlurMaps[1].m_Texture.get(), std::shared_ptr<Shader>(), 0,
                 [this](CommandBuffer& buffer) { SetBlurParams(buffer, m_GaussianFilter->m_ParamBuffer); },
                 m_BlurOption);
        ColorBuffer* target = upScales ? m_BlurMaps[0].m_Texture.get() : map;
        drawPass(buffer, m_BlurMaps[1].m_TextureSlot, target, std::shared_ptr<Shader>(), 1,
                 [this](CommandBuffer& buffer) { SetBlurParams(buffer, m_GaussianFilter->m_LateParamBuffer); },
                 m_BlurOption);
    }
    if (upScales) {
        drawPass(buffer, m_BlurMaps[0].m_TextureSlot, map, m_BlurShader, 2, std::function<void(CommandBuffer&)>(),
                 false);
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
