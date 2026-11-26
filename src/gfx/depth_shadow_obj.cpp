// gfx::DepthShadowObj.
//
// Lambda numbers: main numbers the element filters of _drawCommon $_0-$_3 and the constructor's
// state lambdas $_4-$_7, so
// the constructor comes after _drawCommon here. _drawBlur's pass helper is $_8 and its three
// constant buffer set-ups $_9-$_11.

#include "gfx/depth_shadow_obj.h"

#include <cstring>

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(DepthShadowObj, m_Elements) == 0x5c0, "");
static_assert(offsetof(DepthShadowObj, m_LightIdMap) == 0xff8, "");
static_assert(offsetof(DepthShadowObj, m_NoDepth) == 0x14b8, "");
static_assert(offsetof(DepthShadowObj, m_BorderPointSampler) == 0x1588, "");
static_assert(offsetof(DepthShadowObj, m_SkipsNegativeLayers) == 0x1639, "");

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

// Incomplete: only the element pickups and their draws are written; the cascade set-up, the
// extra casters, the blur passes and the statistics are not decompiled yet, so the function
// stays U.
void DepthShadowObj::_drawCommon(CommandBuffer& buffer, int index, bool skips, bool) {
    element::Manager* elements = m_Elements[index];
    bool includesHidden = m_IncludesHiddenShapes;
    bool hasLate = false;
    if (skips) {
        m_Cascades[index]->m_IsDone = true;
        m_IsDrawn[index] = false;
        return;
    }
    if (!m_DisablesBase) {
        elements->pickup(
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
        elements->drawPicked(buffer, 5, 2);
        if (hasLate) {
            elements->pickup(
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
            elements->drawPicked(buffer, 5, 2);
        }
    }
    if (!includesHidden && !m_DisablesNonBase) {
        elements->pickup(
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
        elements->drawPicked(buffer, 5, 2);
        if (hasLate) {
            elements->pickup(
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
            elements->drawPicked(buffer, 5, 2);
        }
    }
}

inline bool DepthShadowObj::isCascadeDrawn(s32 index) const {
    return m_Renderer->m_EnablesDepthShadow && m_IsEnabled && m_UseCascadeCount > index;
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
DepthShadowObj::DepthShadowObj(Manager& manager, int preset) : RenderObj(manager) {
    m_Preset = preset;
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
        m_Cascades[i]->initialize(i, s_PresetMapSizes[m_Preset][i], true, false, false);
    }
}

// Incomplete: only the passes' set-up is written; the choice of the blur targets and the
// statistics are not decompiled yet, so the function stays U (and so does the pass, 0x710091a87c).
void DepthShadowObj::_drawBlur(CommandBuffer& buffer, int index, bool drawn, bool late, bool) {
    if (!drawn) {
        return;
    }
    auto drawPass = [this](CommandBuffer& buffer, const std::function<void(CommandBuffer&)>& setup) {
        buffer.current().SetDepthStencilState(&m_NoDepth);
        buffer.current().SetRasterizerState(&m_BlurRasterizer);
        setup(buffer);
    };
    if (late) {
        drawPass(buffer, [this](CommandBuffer& buffer) {
            UniformBuffer& params = m_GaussianFilter->m_ParamBuffer;
            SetBlurParams(buffer, params);
        });
        return;
    }
    drawPass(buffer, [this](CommandBuffer& buffer) {
            UniformBuffer& params = m_GaussianFilter->m_ParamBuffer;
            SetBlurParams(buffer, params);
        });
    drawPass(buffer, [this](CommandBuffer& buffer) {
            UniformBuffer& params = m_GaussianFilter->m_LateParamBuffer;
            SetBlurParams(buffer, params);
        });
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
