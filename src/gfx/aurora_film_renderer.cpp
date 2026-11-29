// gfx::AuroraFilmRenderer.

#include "gfx/aurora_film_renderer.h"

#include "gfx/aurora_film_component.h"
#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "sys/time/manager.h"

namespace gfx {

// 0x71009d544c
AuroraFilmRenderer::AuroraFilmRenderer(Manager& manager) : RenderObj(manager) {
    // The parameters' defaults; the constructor's stores interleave them with the members'.
    m_Params.m_DiffuseColor = {{0.0f, 0.0f, 0.0f, 0.0f}};
    m_Params.m_DirLightColor = {{1.0f, 1.0f, 1.0f, 0.0f}};
    m_Params.m_Altitude = 0.0f;
    m_Params.m_Azimuth = 45.0f;
    m_Params.m_SpecularIblIntensity = 1.0f;
    m_Params.m_Time = 0.0f;
    m_Params.m_WaterFallDetailParams[0] = 1.0f;
    m_Params.m_WaterFallDetailParams[1] = 1.0f;
    m_Params.m_BubbleBlowerWaterFallAnmScale = 1.0f;
    m_Params.m_BubbleBlowerEnablesShaderScroll = false;
    m_Params.m_PondDetailParams[0] = 1.0f;
    m_Params.m_PondDetailParams[1] = 1.0f;
    m_Params.m_PondAnmScale = 1.0f;
    m_Params.m_AuroraRepeat = 1.0f;
    m_Params.m_BubbleBlowerPondStartScrollOffset = 0.0f;
    m_Params.m_BubbleBlowerColorNoise[0] = 1.0f;
    m_Params.m_BubbleBlowerColorNoise[1] = 1.0f;
    m_Params.m_BubbleBlowerShapeNoise[0] = 0.0f;
    m_Params.m_BubbleBlowerShapeNoise[1] = 0.0f;
    m_Params.m_BubbleBlowerShapeNoise[2] = 1.0f;
    m_Params.m_ExtraParam = 0.0f;
    m_Params.m_BubbleBlowerAnmScale = 1.0f;
    m_Params.m_BubbleBlowerRepeat = 1.0f;
    m_Params.m_ExtraFlag = false;
    m_Params.m_ExtraFlag2 = false;
    m_Params.m_ExtraValues[0] = 1.0f;
    m_Params.m_ExtraValues[1] = 0.5f;
    m_Params.m_ExtraValues[2] = 0.04f;
    m_Params.m_DirLightDirection = {{0.0f, 0.0f, 0.0f, 0.0f}};
    m_Params.m_WaterFallUsesUniqueDirLight = false;
    m_Params.m_PondUsesUniqueDirLight = false;
    m_Params.m_BubbleBlowerUsesUniqueDirLight = false;

    element::Manager::InitArg arg;
    arg.m_Flag = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x400;
    arg.m_Name = "AuroraFilmRenderer";
    m_ElementManager.reset(new element::Manager(arg));
    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.clear<Constants>();
    m_Finalizer += &m_Constants;
    util::InitializeBlendState(&m_Blend, 1, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    m_IsVisible = false;
    m_Params.m_BubbleBlowerAnmScale = 0.02f;
    m_Params.m_BubbleBlowerRepeat = 0.3f;
    m_Params.m_BubbleBlowerColorNoise[0] = 1.7f;
    m_Params.m_BubbleBlowerColorNoise[1] = 0.4f;
}

// 0x71009d5850
AuroraFilmRenderer::~AuroraFilmRenderer() {
    m_Finalizer.finalize();
}

// 0x71009d5a00
void AuroraFilmRenderer::calc() {
    m_Models.clear();
    if (!m_IsPaused) {
        // FIXME: main reads the rate at 0xa0 of the object the GOT slot 0x7100f0bea0 points to;
        // which timer that is has not been checked.
        m_Params.m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * 0.0167f;
    }
    m_Constants.m_Current ^= 1;
    Constants* constants = static_cast<Constants*>(m_Constants.m_Buffers[m_Constants.m_Current].Map());
    const Params& params = m_Params;
    constants->m_DiffuseColor[0] = params.m_DiffuseColor._v[0];
    constants->m_DiffuseColor[1] = params.m_DiffuseColor._v[1];
    constants->m_DiffuseColor[2] = params.m_DiffuseColor._v[2];
    constants->m_SpecularIblIntensity = params.m_SpecularIblIntensity;
    constants->m_DirLightDirection[0] = params.m_DirLightDirection._v[0];
    constants->m_DirLightDirection[1] = params.m_DirLightDirection._v[1];
    constants->m_DirLightDirection[2] = params.m_DirLightDirection._v[2];
    constants->m_DirLightDirection[3] = 0.0f;
    constants->m_DirLightColor[0] = params.m_DirLightColor._v[0];
    constants->m_DirLightColor[1] = params.m_DirLightColor._v[1];
    constants->m_DirLightColor[2] = params.m_DirLightColor._v[2];
    constants->m_DirLightColor[3] = 0.0f;
    constants->m_UsesUniqueDirLight[0] = params.m_WaterFallUsesUniqueDirLight ? 1.0f : 0.0f;
    constants->m_UsesUniqueDirLight[1] = params.m_PondUsesUniqueDirLight ? 1.0f : 0.0f;
    constants->m_UsesUniqueDirLight[2] = params.m_BubbleBlowerUsesUniqueDirLight ? 1.0f : 0.0f;
    constants->m_UsesUniqueDirLight[3] = 0.0f;
    constants->m_Time = params.m_Time;
    constants->m_ExtraFlag = params.m_ExtraFlag ? 1.0f : 0.0f;
    constants->pad_48[0] = 0.0f;
    constants->pad_48[1] = 0.0f;
    constants->m_WaterFallDetailParams[0] = params.m_WaterFallDetailParams[0];
    constants->m_WaterFallDetailParams[1] = params.m_WaterFallDetailParams[1];
    constants->m_EnablesShaderScroll = params.m_BubbleBlowerEnablesShaderScroll ? 1.0f : 0.0f;
    constants->m_WaterFallAnmScale = params.m_BubbleBlowerWaterFallAnmScale;
    constants->m_PondAnmScale = params.m_PondAnmScale;
    constants->m_AuroraRepeat = params.m_AuroraRepeat;
    constants->m_PondDetailParams[0] = params.m_PondDetailParams[0];
    constants->m_PondDetailParams[1] = params.m_PondDetailParams[1];
    constants->m_PondStartScrollOffset = params.m_BubbleBlowerPondStartScrollOffset;
    constants->pad_74[0] = 0.0f;
    constants->pad_74[1] = 0.0f;
    constants->pad_74[2] = 0.0f;
    constants->m_ColorNoise[0] = params.m_BubbleBlowerColorNoise[0];
    constants->m_ColorNoise[1] = params.m_BubbleBlowerColorNoise[1];
    constants->m_BubbleBlowerRepeat = params.m_BubbleBlowerRepeat;
    constants->m_BubbleBlowerAnmScale = params.m_BubbleBlowerAnmScale;
    constants->m_ShapeNoise[0] = params.m_BubbleBlowerShapeNoise[0];
    constants->m_ShapeNoise[1] = params.m_BubbleBlowerShapeNoise[1];
    constants->m_ShapeNoise[2] = params.m_BubbleBlowerShapeNoise[2];
    constants->m_ExtraParam = params.m_ExtraParam;
    constants->m_ExtraFlag2 = params.m_ExtraFlag2 ? 1.0f : 0.0f;
    constants->m_ExtraValues[0] = params.m_ExtraValues[0];
    constants->m_ExtraValues[1] = params.m_ExtraValues[2];
    constants->m_ExtraValues[2] = params.m_ExtraValues[1];
    m_Constants.m_Buffers[m_Constants.m_Current].FlushMappedRange(0, m_Constants.m_Size);
    m_Constants.m_Buffers[m_Constants.m_Current].Unmap();

    SceneObj* scene = m_Scene;
    scene->waitUpdateTask();
    for (ModelObj* model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        AuroraFilmComponent* component = FindComponent<AuroraFilmComponent>(model);
        if (component != nullptr) {
            component->m_Constants = &m_Constants;
            m_Models.push_back(model);
        }
    }

    m_ElementManager->m_ViewMode = 0;
    if (m_Camera != nullptr) {
        nn::util::MatrixRowMajor4x4fType viewProj;
        viewProj._m = nn::util::neon::MatrixMultiply4x3(m_Camera->m_ViewMtx._m, m_Camera->m_ProjMtx._m);
        nn::util::MatrixStore(&m_ElementManager->m_ViewProjMtx, viewProj);
    }
    m_ElementManager->m_ViewMode = 2;
}

// 0x71009d5dd0
void AuroraFilmRenderer::draw(CommandBuffer& buffer) {
    if (m_Models.empty()) {
        return;
    }
    util::Collect(m_Models, m_ElementManager.get(), static_cast<CollectType>(9), true);
    s32 count = m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_ShaderType == 0x23; },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    if (count == 0) {
        return;
    }
    buffer.current().SetBlendState(&m_Blend);
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        const nn::gfx::ColorTargetView* target = frame->m_ColorTargets[0];
        buffer.current().SetRenderTargets(1, &target, frame->getDepthTarget());
    }
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        frame->setViewport(buffer);
    }
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    m_ElementManager->drawPicked(buffer, 1, 0x25);
}

bool AuroraFilmRenderer::destroy() {
    return true;
}

// 0x71009d6054
bool AuroraFilmRenderer::onEvent(s32 event, const void* arg) {
    return false;
}

void AuroraFilmRenderer::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("aurora_film");
    if (exchangeVisible(archive)) {
        Params& params = m_Params;
        archive.exchange("diffuseColor", &params.m_DiffuseColor, params.m_DiffuseColor);
        archive.exchange("specularIblIntensity", &params.m_SpecularIblIntensity, params.m_SpecularIblIntensity);
        archive.exchange("altitude", &params.m_Altitude, params.m_Altitude);
        archive.exchange("azimuth", &params.m_Azimuth, params.m_Azimuth);
        if (archive.m_IsReading) {
            params.m_DirLightDirection = CalcLightDirection(params.m_Azimuth, params.m_Altitude);
        }
        archive.exchange("dirLightColor", &params.m_DirLightColor, params.m_DirLightColor);
        archive.exchange("waterFall_UseUniqueDirLight", &params.m_WaterFallUsesUniqueDirLight,
                         params.m_WaterFallUsesUniqueDirLight);
        archive.exchange("waterFallDetailParamsX", &params.m_WaterFallDetailParams[0],
                         params.m_WaterFallDetailParams[0]);
        archive.exchange("waterFallDetailParamsY", &params.m_WaterFallDetailParams[1],
                         params.m_WaterFallDetailParams[1]);
        archive.exchange("pond_UseUniqueDirLight", &params.m_PondUsesUniqueDirLight, params.m_PondUsesUniqueDirLight);
        archive.exchange("pondAnmScale", &params.m_PondAnmScale, params.m_PondAnmScale);
        archive.exchange("auroraRepeat", &params.m_AuroraRepeat, params.m_AuroraRepeat);
        archive.exchange("pondDetailParamsX", &params.m_PondDetailParams[0], params.m_PondDetailParams[0]);
        archive.exchange("pondDetailParamsY", &params.m_PondDetailParams[1], params.m_PondDetailParams[1]);
        archive.exchange("bubbleBlower_UseUniqueDirLight", &params.m_BubbleBlowerUsesUniqueDirLight,
                         params.m_BubbleBlowerUsesUniqueDirLight);
        archive.exchange("bubbleBlowerAnmScale", &params.m_BubbleBlowerAnmScale, params.m_BubbleBlowerAnmScale);
        archive.exchange("bubbleBlowerRepeat", &params.m_BubbleBlowerRepeat, params.m_BubbleBlowerRepeat);
        archive.exchange("bubbleBlowerColorNoiseX", &params.m_BubbleBlowerColorNoise[0],
                         params.m_BubbleBlowerColorNoise[0]);
        archive.exchange("bubbleBlowerColorNoiseY", &params.m_BubbleBlowerColorNoise[1],
                         params.m_BubbleBlowerColorNoise[1]);
        archive.exchange("bubbleBlowerShapeNoiseX", &params.m_BubbleBlowerShapeNoise[0],
                         params.m_BubbleBlowerShapeNoise[0]);
        archive.exchange("bubbleBlowerShapeNoiseY", &params.m_BubbleBlowerShapeNoise[1],
                         params.m_BubbleBlowerShapeNoise[1]);
        archive.exchange("bubbleBlowerShapeNoiseZ", &params.m_BubbleBlowerShapeNoise[2],
                         params.m_BubbleBlowerShapeNoise[2]);
        archive.exchange("bubbleBlowerEnableShaderScroll", &params.m_BubbleBlowerEnablesShaderScroll,
                         params.m_BubbleBlowerEnablesShaderScroll);
        archive.exchange("bubbleBlowerPondStartScrollOffset", &params.m_BubbleBlowerPondStartScrollOffset,
                         params.m_BubbleBlowerPondStartScrollOffset);
        archive.exchange("bubbleBlowerWaterFallAnmScale", &params.m_BubbleBlowerWaterFallAnmScale,
                         params.m_BubbleBlowerWaterFallAnmScale);
    }
    archive.popPrefix();
}

}  // namespace gfx
