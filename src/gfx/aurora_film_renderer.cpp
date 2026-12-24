// gfx::AuroraFilmRenderer: the aurora film, waterfall, pond and bubble blower surfaces.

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

AuroraFilmRenderer::AuroraFilmRenderer(Manager& manager) : RenderObj(manager) {
    element::Manager::InitArg arg;
    arg.m_IsParallel = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x400;
    arg.m_Name = "AuroraFilmRenderer";
    m_ElementManager.reset(new element::Manager(arg));
    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.clear<Constants>();
    m_Finalizer += &m_Constants;
    util::InitializeBlendState(&m_Blend, util::BLEND_MODE_ALPHA, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    m_IsVisible = false;
    m_Params.m_BubbleBlowerAnmScale = 0.02f;
    m_Params.m_BubbleBlowerRepeat = 0.3f;
    m_Params.m_BubbleBlowerColorNoise[0] = 1.7f;
    m_Params.m_BubbleBlowerColorNoise[1] = 0.4f;
}

AuroraFilmRenderer::~AuroraFilmRenderer() {
    m_Finalizer.finalize();
}

/** Refills the constants and gives them to the aurora film component of every shown model of m_Scene. */
void AuroraFilmRenderer::calc() {
    m_Models.erase(m_Models.begin(), m_Models.end());
    if (!m_IsPaused) {
        m_Params.m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * 0.0167f;
    }
    Constants* constants = m_Constants.map<Constants>();
    const Params& params = m_Params;
    constants->m_DiffuseColor = {params.m_DiffuseColor._v[0], params.m_DiffuseColor._v[1],
                                 params.m_DiffuseColor._v[2], params.m_SpecularIblIntensity};
    constants->m_DirLightDirection = {m_DirLightDirection._v[0], m_DirLightDirection._v[1],
                                      m_DirLightDirection._v[2], 0.0f};
    constants->m_DirLightColor = {params.m_DirLightColor._v[0], params.m_DirLightColor._v[1],
                                  params.m_DirLightColor._v[2], 0.0f};
    // The flags become numbers for the shader.
    constants->m_UsesUniqueDirLight = {static_cast<f32>(m_WaterFallUsesUniqueDirLight),
                                       static_cast<f32>(m_PondUsesUniqueDirLight),
                                       static_cast<f32>(m_BubbleBlowerUsesUniqueDirLight), 0.0f};
    constants->m_Time = {params.m_Time, params.m_ExtraFlag ? 1.0f : 0.0f, 0.0f, 0.0f};
    constants->m_WaterFall = {params.m_WaterFallDetailParams[0], params.m_WaterFallDetailParams[1],
                              params.m_BubbleBlowerEnablesShaderScroll ? 1.0f : 0.0f,
                              params.m_BubbleBlowerWaterFallAnmScale};
    constants->m_Pond = {params.m_PondAnmScale, params.m_AuroraRepeat, params.m_PondDetailParams[0],
                         params.m_PondDetailParams[1]};
    constants->m_PondScroll = {params.m_BubbleBlowerPondStartScrollOffset, 0.0f, 0.0f, 0.0f};
    constants->m_BubbleBlower = {params.m_BubbleBlowerColorNoise[0], params.m_BubbleBlowerColorNoise[1],
                                 params.m_BubbleBlowerRepeat, params.m_BubbleBlowerAnmScale};
    constants->m_ShapeNoise = {params.m_BubbleBlowerShapeNoise[0], params.m_BubbleBlowerShapeNoise[1],
                               params.m_BubbleBlowerShapeNoise[2], params.m_ExtraParam};
    constants->m_Extra = {static_cast<f32>(params.m_ExtraFlag2), params.m_ExtraValues[0], params.m_ExtraValues[2],
                          params.m_ExtraValues[1]};
    m_Constants.unmap();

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

    element::Manager* elements = m_ElementManager.get();
    Camera* camera = m_Camera;
    elements->m_ViewMode = element::Manager::VIEW_MODE_MATRIX;
    if (camera != nullptr) {
        nn::util::MatrixRowMajor4x4fType viewProj;
        viewProj._m = nn::util::neon::MatrixMultiply4x3(camera->m_ViewMtx._m, camera->m_ProjMtx._m);
        nn::util::MatrixStore(&elements->m_ViewProjMtx, viewProj);
    }
    m_ElementManager->m_ViewMode = element::Manager::VIEW_MODE_ORTHOGRAPHIC;
}

/** Draws the elements of RENDER_CATEGORY_BUBBLE_BLOWER. */
void AuroraFilmRenderer::draw(CommandBuffer& buffer) {
    if (m_Models.empty()) {
        return;
    }
    util::Collect(m_Models, m_ElementManager.get(), COLLECT_TYPE_DEFAULT, true);
    s32 count = m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_RenderCategory == RENDER_CATEGORY_BUBBLE_BLOWER; },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    if (count == 0) {
        return;
    }
    buffer.current().SetBlendState(&m_Blend);
    std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setRenderTarget(buffer, 0);
    std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    m_ElementManager->drawPicked(buffer, element::KEEP_BLEND, MODEL_SHADER_AUTO);
}

/** Nothing to wait for: the caller may delete the object at once. */
bool AuroraFilmRenderer::destroy() {
    return true;
}

/** Takes no events. */
bool AuroraFilmRenderer::onEvent(s32 event, const void* arg) {
    return false;
}

/** Exchanges the "aurora_film" parameters with `archive`. */
void AuroraFilmRenderer::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("aurora_film");
    if (exchangeVisible(archive)) {
        Params& params = m_Params;
        archive.exchange("diffuseColor", &params.m_DiffuseColor, params.m_DiffuseColor);
        archive.exchange("specularIblIntensity", &params.m_SpecularIblIntensity, params.m_SpecularIblIntensity);
        archive.exchange("altitude", &params.m_Altitude, params.m_Altitude);
        archive.exchange("azimuth", &params.m_Azimuth, params.m_Azimuth);
        if (archive.m_IsReading) {
            m_DirLightDirection = CalcLightDirection(params.m_Azimuth, params.m_Altitude);
        }
        archive.exchange("dirLightColor", &params.m_DirLightColor, params.m_DirLightColor);
        archive.exchange("waterFall_UseUniqueDirLight", &m_WaterFallUsesUniqueDirLight,
                         m_WaterFallUsesUniqueDirLight);
        archive.exchange("waterFallDetailParamsX", &params.m_WaterFallDetailParams[0],
                         params.m_WaterFallDetailParams[0]);
        archive.exchange("waterFallDetailParamsY", &params.m_WaterFallDetailParams[1],
                         params.m_WaterFallDetailParams[1]);
        archive.exchange("pond_UseUniqueDirLight", &m_PondUsesUniqueDirLight, m_PondUsesUniqueDirLight);
        archive.exchange("pondAnmScale", &params.m_PondAnmScale, params.m_PondAnmScale);
        archive.exchange("auroraRepeat", &params.m_AuroraRepeat, params.m_AuroraRepeat);
        archive.exchange("pondDetailParamsX", &params.m_PondDetailParams[0], params.m_PondDetailParams[0]);
        archive.exchange("pondDetailParamsY", &params.m_PondDetailParams[1], params.m_PondDetailParams[1]);
        archive.exchange("bubbleBlower_UseUniqueDirLight", &m_BubbleBlowerUsesUniqueDirLight,
                         m_BubbleBlowerUsesUniqueDirLight);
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

static_assert(sizeof(AuroraFilmRenderer) == 0x760, "");

}  // namespace gfx
