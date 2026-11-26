// gfx::DarknessFilter.
//
// Lambda numbers: main numbers the element filters of _writeStencilMask and _drawDarknessModel
// $_0-$_2, then three lambdas that left no code ($_3-$_5: here the constant buffers' fills and
// a spare one, FAKE), and the constructor's state lambdas $_6-$_14, so the constructor comes last here.

#include "gfx/darkness_filter.h"

#include <cstring>
#include <string>

#include "gfx/darkness_event_component.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "fs/file.h"
#include "fs/manager.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(DarknessFilter, m_Shaders) == 0x808, "");
static_assert(offsetof(DarknessFilter, m_ParamBuffer) == 0x938, "");
static_assert(offsetof(DarknessFilter, m_Scene) == 0xb78, "");
static_assert(offsetof(DarknessFilter, m_Blend) == 0xbd0, "");
static_assert(offsetof(DarknessFilter, m_Applied) == 0xc00, "");
static_assert(offsetof(DarknessFilter, m_LoadedFile) == 0xe48, "");

namespace {

// Lets `setup` write both buffers of `buffer`.
void FillBuffers(UniformBuffer& buffer, const std::function<void(void*, size_t)>& setup) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(buffer.m_Buffers[buffer.m_Current].Map(), buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].Unmap();
        buffer.m_Current ^= 1;
    }
}

// The draw element's shape mask type, if it has one.
const DarknessEventComponent::MaskType* GetMaskType(const element::Element* e) {
    return e->m_Owner.get<DarknessEventComponent::MaskType>();
}

}  // namespace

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

// Incomplete: only the pickups and the draws of the picked elements are written; the states set
// around them are not decompiled yet (the function is inlined into draw, which stays U).
void DarknessFilter::_writeStencilMask(CommandBuffer& buffer) {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    s32 count = elements->pickup(
        [](const element::Element* e) {
            const DarknessEventComponent::MaskType* type = GetMaskType(e);
            return type != nullptr && *type == DarknessEventComponent::MASK_TYPE_FORCE_FAR;
        },
        0);
    if (count >= 1) {
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 1);
    }
    if (m_Applied.m_MasksNearReceivers) {
        count = m_Scene->m_ElementManager->pickup(
            [](const element::Element* e) {
                const DarknessEventComponent::MaskType* type = GetMaskType(e);
                return type != nullptr && *type == DarknessEventComponent::MASK_TYPE_NEAR_FILTER_RECEIVER;
            },
            0);
        if (count >= 1) {
            m_Scene->m_ElementManager->drawPicked(buffer, 5, 1);
        }
    }
}

// Incomplete: only the pickup and the draw of the picked elements are written (inlined into draw,
// which stays U).
void DarknessFilter::_drawDarknessModel(CommandBuffer& buffer) {
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_ShaderType == 0x2c; }, 0);
    if (count >= 1) {
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x25);
    }
}

// Incomplete: only the mask passes are written; the darkness passes are not decompiled yet, so
// the function stays U.
void DarknessFilter::draw(CommandBuffer& buffer) {
    _writeStencilMask(buffer);
    _drawDarknessModel(buffer);
}

// Incomplete: the parameters, the shaders and the darkness models are not written yet, only the
// constant buffers, samplers and states, so the function stays U.
DarknessFilter::DarknessFilter(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    // FAKE: main numbers one more lambda before the samplers' and none of its code is left; this
    // one, called in place, takes its number ($_3).
    [] {}();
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
