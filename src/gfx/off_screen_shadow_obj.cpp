// gfx::OffScreenShadowObj: the drop shadow drawn from an off-screen view.

#include "gfx/off_screen_shadow_obj.h"

#include "gfx/param_archive.h"
#include <algorithm>
#include <cmath>
#include <cstring>

#include "gfx/lct/locator.h"
#include "gfx/light_base.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/texture.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "gfx/camera.h"
#include "gfx/gaussian_filter.h"
#include "gfx/manager.h"
#include "gfx/scene_obj_offscreen.h"
#include "gfx/util/model.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

namespace {

/** The width and height of the shadow view at each resolution level (m_BufferIndex). */
const s32 s_ShadowViewSizes[2] = {180, 720};

/**
 * What a frame buffer with colour buffers of one mip level is built from: `colorFormat` is that of the first
 * one, the others have none yet.
 */
FrameBuffer::Info MakeFrameBufferInfo(s32 width, s32 height, nn::gfx::ImageFormat colorFormat,
                                      nn::gfx::ImageFormat depthFormat, bool hasDepth, s32 colorCount) {
    return {width, height, {colorFormat}, depthFormat, true, hasDepth, colorCount, 1, {1}};
}

/** A frame buffer of `manager`, not initialized yet. */
std::unique_ptr<FrameBuffer> CreateFrameBuffer(Manager* manager) {
    return std::make_unique<FrameBuffer>(manager);
}

/** Registers the image views of `texture`, if it has none yet, so that a compute pass can write it. */
void EnableImageSlots(Texture* texture) {
    texture->m_HasImageSlots = true;
    if (texture->m_ImageSlots.empty() && texture->m_ViewCount != 0) {
        texture->m_ImageSlots.resize(texture->m_ViewCount);
        for (s32 i = 0; i < texture->m_ViewCount; i++) {
            texture->m_ImageSlots[i] = texture->m_Manager->registerImage(&texture->m_Views[i]);
        }
    }
}

/** What m_Constants holds: the receivers' constant buffer 12. */
struct Constants {
    nn::util::Float4 m_Fade;         // 0x00: start, end, whether it is used, the darkness correction
    nn::util::Float4 m_Translate;    // 0x10: the scene's shadow offset (x, y), whether it is used
    nn::util::Float4 m_ShadowColor;  // 0x20
};

/**
 * Where the locator `name` of the model that `component` draws is, the origin without the bone or without a
 * locator on it.
 */
math::Vec3 GetLocatorPos(OffscreenComponent* component, const char* name) {
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(component->m_TargetModel->getG3dModel());
    if (g3dModel->GetSkeleton()->GetResource()->FindBoneIndex(name) < 0) {
        return math::Vec3(0.0f, 0.0f, 0.0f);
    }
    lct::Locator* locator = static_cast<models::DefaultObj*>(component->m_TargetModel)->m_Locators->findLocator(name);
    if (locator == nullptr) {
        return math::Vec3(0.0f, 0.0f, 0.0f);
    }
    return locator->m_WorldPos;
}

/**
 * The z of the "Lct_Play" locator of the models that offscreen components of `scene` draw (the last one
 * found), 0 when there is none.
 */
f32 FindPlayDepth(SceneObj* scene) {
    f32 depth = 0.0f;
    for (ModelObj* model : scene->m_Models) {
        OffscreenComponent* component = FindComponent<OffscreenComponent>(model);
        if (component != nullptr && component->m_RenderType == OffscreenComponent::RENDER_TYPE_ALL) {
            depth = GetLocatorPos(component, "Lct_Play").get_z();
        }
    }
    return depth;
}

/** Binds a constant buffer of the Gaussian filter to slot 4 of the pixel and compute stages. */
void BindFilterParams(CommandBuffer& buffer, const UniformBuffer& params) {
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

/** Draws the casters from the off-screen view, blurs them and lays the shadow over the scene. */
void OffScreenShadowObj::draw(CommandBuffer& buffer) {
    SceneObjOffscreen* scene = m_Scene;
    scene->waitUpdateTask();
    util::Collect(scene->m_Models, m_ElementManager.get(), COLLECT_TYPE_OFFSCREEN_SHADOW, true);
    s32 picked = m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_RenderCategory != RENDER_CATEGORY_OTHERS_NO_DRAW; }, 0);
    m_PickedCount = picked;
    if (m_PickedCount == 0) {
        return;
    }

    // Clear the shadow view: colour 0 to black, colour 1 to white, the depth to 1.
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        const std::unique_ptr<FrameBuffer>& shadow = m_ShadowBuffers[m_BufferIndex];
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* target = const_cast<nn::gfx::ColorTargetView*>(shadow->m_ColorTargets[0]);
        buffer.m_Buffers[current].ClearColor(target, 0.0f, 0.0f, 0.0f, 1.0f, nullptr);
    }
    {
        const std::unique_ptr<FrameBuffer>& shadow = m_ShadowBuffers[m_BufferIndex];
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* target = const_cast<nn::gfx::ColorTargetView*>(shadow->m_ColorTargets[1]);
        buffer.m_Buffers[current].ClearColor(target, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
    }
    if (nn::gfx::DepthStencilView* depth = m_ShadowBuffers[m_BufferIndex]->getDepthTarget()) {
        buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }

    SceneObjOffscreen* offscreen =
        dynamic_cast<SceneObjOffscreen*>(g_Manager->m_Renderer->findObj("offScreenScene"));
    offscreen->drawCaptureImage(buffer);
    offscreen->overWriteAlpha(buffer);
    offscreen->writeStencilMask(buffer, true, false);
    {
        s32 index = buffer.m_Current;
        nn::gfx::GpuAddress address;
        m_Constants.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.m_Buffers[index];
        current.SetConstantBuffer(12, nn::gfx::ShaderStage_Vertex, address, 0x30);
        current.SetConstantBuffer(12, nn::gfx::ShaderStage_Pixel, address, 0x30);
    }

    if (m_IsEnabled) {
        // The casters, into colour 1 of the shadow view.
        {
            nn::gfx::DepthStencilView* depth = m_ShadowBuffers[m_BufferIndex]->getDepthTarget();
            const nn::gfx::ColorTargetView* target = m_ShadowBuffers[m_BufferIndex]->m_ColorTargets[1];
            buffer.current().SetRenderTargets(1, &target, depth);
        }
        m_ShadowBuffers[m_BufferIndex]->setViewport(buffer);
        Camera* camera = m_Scene->m_Cameras[m_Scene->m_CameraIndex];
        {
            nn::gfx::GpuAddress address;
            camera->m_Uniform.getGpuAddress(&address);
            nn::gfx::CommandBuffer& current = buffer.current();
            current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
            current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
        }
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_CasterDepthStencil);
        buffer.current().SetRasterizerState(&m_CasterRasterizer);
        m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_AUTO);

        nn::gfx::DescriptorSlot imageA = m_BlurImagesA[m_BufferIndex]->m_Colors[0]->getSlot();
        nn::gfx::DescriptorSlot imageB = m_BlurImagesB[m_BufferIndex]->m_Colors[0]->getSlot();
        nn::gfx::DescriptorSlot imageSampler = m_ImageSampler.m_Slot;
        if (m_Params.m_UsesRangeCheck) {
            // The compute blur: the shadow depth through both passes, then the filter's own.
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            nn::gfx::DescriptorSlot depth = m_ShadowBuffers[m_BufferIndex]->getDepthBuffer()->getSlot();
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Compute, depth, m_BlurSampler.m_Slot);
            nn::gfx::DescriptorSlot target = m_BlurBuffers[m_BufferIndex]->m_Colors[0]->getImageSlot(0);
            buffer.current().SetImage(1, nn::gfx::ShaderStage_Compute, target);
            // One work group per 32 columns of the blur image.
            s32 groups = (m_BlurImagesA[m_BufferIndex]->m_Width + 31) / 32;
            m_GaussianFilter->m_Phase0.m_Shaders[5]->m_Program->Load(&buffer.current());
            nn::gfx::DescriptorSlot image = m_BlurImagesA[m_BufferIndex]->m_Colors[0]->getImageSlot(0);
            buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute, image);
            BindFilterParams(buffer, m_GaussianFilter->m_ParamBuffer);
            buffer.current().Dispatch(1, groups, 1);
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

            m_GaussianFilter->m_Phase1.m_Shaders[5]->m_Program->Load(&buffer.current());
            image = m_BlurImagesB[m_BufferIndex]->m_Colors[0]->getImageSlot(0);
            buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute, image);
            buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Compute, imageA, imageSampler);
            BindFilterParams(buffer, m_GaussianFilter->m_LateParamBuffer);
            buffer.current().Dispatch(1, groups, 1);
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            m_GaussianFilter->blur(buffer, 5, imageA, imageB);
        }

        if (!m_SkipsBlur) {
            // The two pixel passes: the shadow view into the blur buffer and back.
            buffer.current().SetDepthStencilState(&m_BlurDepthStencil);
            buffer.current().SetRasterizerState(&m_Rasterizer);
            m_GaussianFilter->loadProgram(buffer, 5, 0, m_Params.m_UsesRangeCheck, m_FrameParams.m_UsesDistanceFade,
                                          true);
            BindFilterParams(buffer, m_GaussianFilter->m_ParamBuffer);
            buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, imageA, m_ImageSampler.m_Slot);
            _drawBlurPass(buffer, m_ShadowBuffers[m_BufferIndex].get(), m_BlurBuffers[m_BufferIndex].get(),
                          m_BlurSampler, m_Params.m_UsesRangeCheck, true, m_Params.m_UsesHalfBlur);

            m_GaussianFilter->loadProgram(buffer, 5, 1, m_Params.m_UsesRangeCheck, m_FrameParams.m_UsesDistanceFade,
                                          true);
            BindFilterParams(buffer, m_GaussianFilter->m_LateParamBuffer);
            buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, imageB, m_ImageSampler.m_Slot);
            _drawBlurPass(buffer, m_BlurBuffers[m_BufferIndex].get(), m_ShadowBuffers[m_BufferIndex].get(),
                          m_BlurSampler, m_Params.m_UsesRangeCheck, false, false);
        }
    }

    // The shadow view for the receivers.
    {
        nn::gfx::DescriptorSlot slot = m_ShadowBuffers[m_BufferIndex]->m_Colors[0]->getSlot();
        buffer.current().SetTextureAndSampler(0x18, nn::gfx::ShaderStage_Pixel, slot, m_ShadowSampler.m_Slot);
    }
    {
        nn::gfx::DescriptorSlot slot = m_ShadowBuffers[m_BufferIndex]->m_Colors[1]->getSlot();
        buffer.current().SetTextureAndSampler(0x19, nn::gfx::ShaderStage_Pixel, slot, m_ShadowSampler2.m_Slot);
    }
    if (m_FrameParams.m_EnablesFrameBufferShadow) {
        {
            const nn::gfx::ColorTargetView* target =
                std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Colors[0]->m_Targets.get();
            buffer.current().SetRenderTargets(1, &target, nullptr);
        }
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
            frame->setRenderTargets(buffer);
        }
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
            frame->setViewport(buffer);
        }
        buffer.current().SetDepthStencilState(&m_ReceiverDepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetBlendState(&m_ReceiverBlend);
        const std::shared_ptr<Shader>& shader =
            !m_FrameParams.m_UsesDistanceFade ? m_ReceiverShader : m_ReceiverFadeShader;
        shader->m_Program->Load(&buffer.current());
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
}

/** Makes the shadow view and the blur targets, the shaders, samplers and states, and the filter. */
OffScreenShadowObj::OffScreenShadowObj(Manager& manager) : ScreenSpaceObj(manager, InitArg(util::BLEND_MODE_OPAQUE)) {
    m_IsEnabled = true;
    m_OverwritesParams = false;
    m_TightClipsFar = false;
    m_FitsCameraView = true;
    m_SkipsBlur = false;

    m_ShadowSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_OpaqueBlack);
        },
        &m_Finalizer);
    m_ShadowSampler2.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        },
        &m_Finalizer);
    m_BlurSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_ImageSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_ReceiverBlend, util::BLEND_MODE_MULTIPLY, 1, nn::gfx::ChannelMask_All, false,
                               &m_Finalizer);
    util::InitializeDepthStencilState(&m_CasterDepthStencil, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
    }, &m_Finalizer);
    util::InitializeDepthStencilState(&m_BlurDepthStencil, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
    }, &m_Finalizer);
    util::InitializeDepthStencilState(&m_ReceiverDepthStencil, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilReadMask(2);
        info.SetStencilWriteMask(2);
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        front.SetStencilRef(2);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        back.SetStencilRef(2);
    }, &m_Finalizer);
    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_CasterRasterizer.Initialize(&g_Manager->m_Device, info);
        m_Finalizer += &m_CasterRasterizer;
    }

    for (s32 i = 0; i < 2; i++) {
        s32 size = s_ShadowViewSizes[i];
        // The shadow view and the blur target: depth in colour 0, coverage in colour 1.
        // FAKE: the formats are written again below.
        FrameBuffer::Info info = MakeFrameBufferInfo(size, size, nn::gfx::ImageFormat_R16_G16_Float,
                                                     nn::gfx::ImageFormat_D32_Float, true, 2);
        info.m_ColorFormats[0] = nn::gfx::ImageFormat_R16_G16_Float;
        info.m_ColorFormats[1] = nn::gfx::ImageFormat_R8_Unorm;
        info.m_DepthFormat = nn::gfx::ImageFormat_D16_Unorm;
        m_ShadowBuffers[i] = CreateFrameBuffer(m_Manager);
        m_ShadowBuffers[i]->initialize(info, nullptr);
        std::memset(m_ShadowBuffers[i]->m_ClearColor, 0, sizeof(m_ShadowBuffers[i]->m_ClearColor));
        info.m_HasDepth = false;
        m_BlurBuffers[i] = CreateFrameBuffer(m_Manager);
        m_BlurBuffers[i]->initialize(info, nullptr);
        std::memset(m_BlurBuffers[i]->m_ClearColor, 0, sizeof(m_BlurBuffers[i]->m_ClearColor));
        EnableImageSlots(m_BlurBuffers[i]->m_Colors[0].get());

        // The compute blur's images: one row.
        FrameBuffer::Info imageInfo = MakeFrameBufferInfo(size, 1, nn::gfx::ImageFormat_R16_G16_Float,
                                                          nn::gfx::ImageFormat_D32_Float, false, 1);
        m_BlurImagesA[i] = CreateFrameBuffer(m_Manager);
        m_BlurImagesA[i]->initialize(imageInfo, nullptr);
        FrameBuffer* imageA = m_BlurImagesA[i].get();
        imageA->m_ClearColor[0] = 0.0f;
        imageA->m_ClearColor[1] = 1.0f;
        imageA->m_ClearColor[2] = 0.0f;
        imageA->m_ClearColor[3] = 1.0f;
        EnableImageSlots(m_BlurImagesA[i]->m_Colors[0].get());
        m_BlurImagesB[i] = CreateFrameBuffer(m_Manager);
        m_BlurImagesB[i]->initialize(imageInfo, nullptr);
        FrameBuffer* imageB = m_BlurImagesB[i].get();
        imageB->m_ClearColor[0] = 0.0f;
        imageB->m_ClearColor[1] = 1.0f;
        imageB->m_ClearColor[2] = 0.0f;
        imageB->m_ClearColor[3] = 1.0f;
        EnableImageSlots(m_BlurImagesB[i]->m_Colors[0].get());
    }

    element::Manager::InitArg arg;
    arg.m_IsParallel = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x200;
    arg.m_Name = "OffScreenShadow";
    m_ElementManager.reset(new element::Manager(arg));

    m_ReceiverShader = std::make_shared<Shader>("receive_shadow", "receive_offscreen_shadow");
    m_ReceiverShader->selectProgram();
    m_ReceiverFadeShader = std::make_shared<Shader>("receive_shadow", "receive_offscreen_shadow");
    m_ReceiverFadeShader->addOption("use_distance_fade", 1);
    m_ReceiverFadeShader->selectProgram();

    m_LightPos.x = 50.0f;
    m_LightPos.y = 50.0f;
    m_LightPos.z = 0.0f;
    m_Params.m_Azimuth = 170.0f;
    m_Params.m_Altitude = 15.0f;
    m_Params.m_DropShadowDarkness = 0.8f;
    m_Params.m_DropShadowAmount = 0.36f;
    m_GaussianFilter = std::make_unique<GaussianFilter>(*m_Manager);

    m_Constants.initialize(g_Manager->m_BufferMemory, 0x30);
    m_Constants.zero();
}

OffScreenShadowObj::~OffScreenShadowObj() {
    if (m_BlurImagesA[0]) {
        m_BlurImagesA[0]->finalize();
    }
    if (m_BlurImagesB[0]) {
        m_BlurImagesB[0]->finalize();
    }
    m_ShadowBuffers[0]->finalize();
    m_BlurBuffers[0]->finalize();
    if (m_BlurImagesA[1]) {
        m_BlurImagesA[1]->finalize();
    }
    if (m_BlurImagesB[1]) {
        m_BlurImagesB[1]->finalize();
    }
    m_ShadowBuffers[1]->finalize();
    m_BlurBuffers[1]->finalize();
    m_Finalizer.finalize();
    m_Constants.finalize();
}

/** Works out the view the shadow is drawn from, the blur's weights and the constants of the receivers. */
void OffScreenShadowObj::calc() {
    ScreenSpaceObj::calc();
    CaptureParams capture;
    m_FrameParams = m_Params;

    SceneObjOffscreen* offscreen =
        dynamic_cast<SceneObjOffscreen*>(g_Manager->m_Renderer->findObj("offScreenScene"));
    if (offscreen->findModelCaptureParams(&capture)) {
        // FAKE: the order of these copies; it does not change the values.
        Params& params = m_FrameParams;
        params.m_Altitude = capture.m_Altitude;
        params.m_MaxShadowDarknessCorrection = capture.m_MaxShadowDarknessCorrection;
        params.m_DropShadowAmount = capture.m_DropShadowAmount;
        params.m_Azimuth = capture.m_Azimuth;
        params.m_BlurBias = capture.m_BlurBias;
        params.m_BlurIntensity = capture.m_BlurIntensity;
        params.m_FadeEndDistance = capture.m_FadeEndDistance;
        params.m_BlurSamplingCount = static_cast<s32>(capture.m_BlurSamplingCount);
        params.m_DropShadowDarkness = capture.m_DropShadowDarkness;
        params.m_FadeStartDistance = capture.m_FadeStartDistance;
        params.m_UsesDistanceFade = capture.m_DistanceFade != 0.0f;
        params.m_ResolutionLevel = capture.m_ResolutionLevel;
        params.m_UsesSceneShadowOffset = capture.m_UsesSceneShadowOffset;
        params.m_LightingBlendRate = capture.m_LightingBlendRate;
        params.m_Near = capture.m_Near;
        params.m_ShadowColor = capture.m_ShadowColor;
        params.m_UsesDistanceBlurFade = capture.m_UsesDistanceBlurFade;
        params.m_Far = capture.m_Far;
        params.m_BlurFadeStartDistance = capture.m_BlurFadeStartDistance;
        params.m_BlurFadeEndDistance = capture.m_BlurFadeEndDistance;
        params.m_MaxBlurIntensity = capture.m_MaxBlurIntensity;
        params.m_EnablesShadow = capture.m_EnablesShadow;
        params.m_CameraOffset = capture.m_DistanceOffset;
        params.m_UsesHalfBlur = capture.m_UsesHalfBlur;
        params.m_UsesRangeCheck = capture.m_UsesRangeCheck;
        params.m_EnablesFrameBufferShadow = capture.m_EnablesFrameBufferShadow;
        params.m_MaxBlurBias = capture.m_MaxBlurBias;
        m_BufferIndex = capture.m_ResolutionLevel;
    } else {
        m_BufferIndex = m_FrameParams.m_ResolutionLevel;
    }
    if (!m_OverwritesParams) {
        m_IsEnabled = m_FrameParams.m_EnablesShadow;
    }
    if (m_ReversesLightDir) {
        m_FrameParams.m_Azimuth = 360.0f - m_FrameParams.m_Azimuth;
    }
    m_LightDir = CalcLightDirection(m_FrameParams.m_Azimuth, m_FrameParams.m_Altitude);

    // The off-screen view: the eye is up the light from the world origin, looking at the origin.
    auto* scene = m_Scene;
    math::Mtx44 projection;
    math::Mtx43 view;
    if (m_FitsCameraView) {
        // The distance at which the camera's own field of view frames 540 units either side of the
        // origin, plus the camera offset; the projection is the camera's perspective.
        f32 halfFovy = nn::util::DegreeToRadian(scene->m_Cameras[scene->m_CameraIndex]->m_Projection->m_FovyDeg * 0.5f);
        f32 halfExtent = 540.0f / nn::util::TanEst(halfFovy);
        nn::util::VectorNormalize(&m_LightDir, m_LightDir);
        f32 distance = m_FrameParams.m_CameraOffset + halfExtent;
        m_LightPos.x = m_LightDir._v[0] * -distance;
        m_LightPos.y = m_LightDir._v[1] * -distance;
        m_LightPos.z = m_LightDir._v[2] * -distance;
        math::Vec3 eye(m_LightPos.x, m_LightPos.y, m_LightPos.z);
        nn::util::neon::MatrixLookAtRightHanded(&view._m, eye._v, nn::util::Vector3f::ConstantZero._v,
                                                nn::util::Vector3f::ConstantUnitY._v);
        // The camera's frustum at the shadow's near plane.
        const cam::Projection* camera = scene->m_Cameras[scene->m_CameraIndex]->m_Projection;
        f32 fovy = camera->m_FovyRad;
        f32 aspect = camera->m_Aspect;
        f32 near = m_FrameParams.m_Near;
        f32 far = m_FrameParams.m_Far;
        f32 top = near * nn::util::TanEst(fovy * 0.5f);
        f32 right = aspect * top;
        projection = math::Mtx44::PerspectiveOffCenterRightHanded(-right, right, -top, top, near, far);
    } else {
        // The eye is the scene camera's far distance up the light, with the fixed orthographic view.
        f32 distance = scene->m_Cameras[scene->m_CameraIndex]->m_Projection->m_Far;
        nn::util::VectorNormalize(&m_LightDir, m_LightDir);
        m_LightPos.x = m_LightDir._v[0] * -distance;
        m_LightPos.y = m_LightDir._v[1] * -distance;
        m_LightPos.z = m_LightDir._v[2] * -distance;
        math::Vec3 eye(m_LightPos.x, m_LightPos.y, m_LightPos.z);
        nn::util::neon::MatrixLookAtRightHanded(&view._m, eye._v, nn::util::Vector3f::ConstantZero._v,
                                                nn::util::Vector3f::ConstantUnitY._v);
        projection = math::Mtx44::OrthographicOffCenterRightHanded(-960.0f, 960.0f, -540.0f, 540.0f,
                                                                   m_FrameParams.m_Near, m_FrameParams.m_Far);
    }

    // The Gaussian filter's weights.
    m_GaussianFilter->setRadii(static_cast<f32>(m_FrameParams.m_BlurTaps[0]),
                               static_cast<f32>(m_FrameParams.m_BlurTaps[1]));
    GaussianFilter* filter = m_GaussianFilter.get();
    filter->m_LateScale = m_Params.m_UsesHalfBlur ? 0.5f : 1.0f;
    f32 intensity = m_FrameParams.m_BlurIntensity;
    f32 bias = m_FrameParams.m_BlurBias;
    s32 count = m_FrameParams.m_BlurSamplingCount;
    if (m_FrameParams.m_UsesDistanceBlurFade) {
        f32 maxIntensity = m_FrameParams.m_MaxBlurIntensity;
        f32 maxBias = m_FrameParams.m_MaxBlurBias;
        f32 start = m_FrameParams.m_BlurFadeStartDistance;
        f32 end = m_FrameParams.m_BlurFadeEndDistance;
        SceneObjOffscreen* scene =
            dynamic_cast<SceneObjOffscreen*>(g_Manager->m_Renderer->findObj("offScreenScene"));
        scene->waitUpdateTask();
        f32 rate = (FindPlayDepth(scene) - start) / (end - start);
        rate = rate < 0.0f ? 0.0f : std::min(rate, 1.0f);
        rate *= rate;
        intensity += (maxIntensity - intensity) * rate;
        bias += (maxBias - bias) * rate;
    }
    m_GaussianFilter->setWeights(count, intensity, bias);
    Texture* blurTarget = m_BlurBuffers[m_BufferIndex]->m_Colors[0].get();
    m_GaussianFilter->updateParams(static_cast<f32>(blurTarget->m_Info->GetWidth()),
                                   static_cast<f32>(blurTarget->m_Info->GetHeight()));

    // The light, for the receivers.
    Renderer* renderer = m_Manager->m_Renderer;
    float32x4x4_t rows = view._m;
    rows.val[3] = vsetq_lane_f32(1.0f, rows.val[3], 3);
    math::Mtx44 viewProj(nn::util::neon::MatrixMultiply4x4(rows, projection._m));
    renderer->m_DropShadowDarkness = m_FrameParams.m_DropShadowDarkness;
    renderer->m_DropShadowAmount = m_FrameParams.m_DropShadowAmount;
    nn::util::Float4 light = {m_LightDir._v[0], m_LightDir._v[1], m_LightDir._v[2],
                              m_FrameParams.m_LightingBlendRate};
    reinterpret_cast<nn::util::Float4&>(renderer->m_DropShadowLightDir) = light;  // with the blend rate
    nn::util::MatrixStore(&renderer->m_DropShadowViewProj, viewProj);

    // The receivers' constants.
    Constants* constants = m_Constants.map<Constants>();
    constants->m_Fade = nn::util::Float4{m_FrameParams.m_FadeStartDistance, m_FrameParams.m_FadeEndDistance,
                                         m_FrameParams.m_UsesDistanceFade ? 1.0f : 0.0f,
                                         m_FrameParams.m_MaxShadowDarknessCorrection};
    f32 translateX = 0.0f;
    f32 translateY = 0.0f;
    for (ModelObj* model : m_Scene->m_Models) {
        OffscreenComponent* component = FindComponent<OffscreenComponent>(model);
        if (component != nullptr && component->m_RenderType == OffscreenComponent::RENDER_TYPE_ALL) {
            translateX = component->m_TranslateRate.x;
            translateY = component->m_TranslateRate.y;
            break;
        }
    }
    constants->m_Translate =
        nn::util::Float4{translateX, translateY, m_FrameParams.m_UsesSceneShadowOffset ? 1.0f : 0.0f, 0.0f};
    constants->m_ShadowColor = nn::util::Float4{m_FrameParams.m_ShadowColor._v[0], m_FrameParams.m_ShadowColor._v[1],
                                                m_FrameParams.m_ShadowColor._v[2], 0.0f};
    m_Constants.unmap();
}

/** EVENT_RESIZE ends the overwriting of the parameters. */
bool OffScreenShadowObj::onEvent(s32 event, const void* arg) {
    if (event == Renderer::EVENT_RESIZE) {
        m_OverwritesParams = false;
    }
    return event == Renderer::EVENT_RESIZE;
}

/**
 * A full-screen blur pass from `source`'s colours (with `fromDepth`, its depth in place of colour 0) into
 * `target`, cleared first; at half size with `half`, as a strip with `strip`.
 */
void OffScreenShadowObj::_drawBlurPass(CommandBuffer& buffer, FrameBuffer* source, FrameBuffer* target,
                                       const util::Sampler& sampler, bool strip, bool fromDepth, bool half) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(target->m_ColorTargets[0]), 0.0f, 0.0f, 0.0f,
                                0.0f, nullptr);
    buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(target->m_ColorTargets[1]), 1.0f, 1.0f, 1.0f,
                                1.0f, nullptr);
    nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(target->m_Depth.get(), target->m_SharedDepth);
    buffer.current().SetRenderTargets(target->m_ColorCount, target->m_ColorTargets, depth);
    f32 width = target->m_Width;
    s32 height = target->m_Height;
    f32 scale = half ? 0.5f : 1.0f;
    g_Manager->setViewport(buffer, scale * width, scale * height);
    for (s32 i = 0; i < source->m_ColorCount; i++) {
        // With `fromDepth`, texture 0 is the depth instead of the first colour.
        nn::gfx::DescriptorSlot slot = source->m_Colors[i]->getSlot();
        if (fromDepth && i == 0) {
            slot = source->getDepthBuffer()->getSlot();
        }
        buffer.current().SetTextureAndSampler(i, nn::gfx::ShaderStage_Pixel, slot, sampler.m_Slot);
    }
    if (strip) {
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLE_STRIP, 0, 4);
    } else {
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
}

/** Exchanges the "drop_shadow" parameters with `archive`, then applies them. */
void OffScreenShadowObj::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("drop_shadow");
    Params& params = m_Params;
    archive.exchange("enableShadow", &params.m_EnablesShadow, params.m_EnablesShadow);
    archive.exchange("enableFrameBufferShadow", &params.m_EnablesFrameBufferShadow, params.m_EnablesFrameBufferShadow);
    archive.exchange("m_azimuth", &params.m_Azimuth, params.m_Azimuth);
    archive.exchange("m_altitude", &params.m_Altitude, params.m_Altitude);
    archive.exchange("resolutionLevel", &params.m_ResolutionLevel, params.m_ResolutionLevel);
    archive.exchange("useSceneShadowOffset", &params.m_UsesSceneShadowOffset, params.m_UsesSceneShadowOffset);
    archive.exchange("dropShadowDarkness", &params.m_DropShadowDarkness, params.m_DropShadowDarkness);
    archive.exchange("maxShadowDarknessCorrection", &params.m_MaxShadowDarknessCorrection,
                     params.m_MaxShadowDarknessCorrection);
    archive.exchange("dropShadowAmount", &params.m_DropShadowAmount, params.m_DropShadowAmount);
    archive.exchange("shadowColor", &params.m_ShadowColor, params.m_ShadowColor);
    archive.exchange("blurSamplingCount", &params.m_BlurSamplingCount, params.m_BlurSamplingCount);
    archive.exchange("blurIntensity", &params.m_BlurIntensity, params.m_BlurIntensity);
    archive.exchange("blurBias", &params.m_BlurBias, params.m_BlurBias);
    archive.exchange("near", &params.m_Near, params.m_Near);
    archive.exchange("far", &params.m_Far, params.m_Far);
    archive.exchange("cameraOffset", &params.m_CameraOffset, params.m_CameraOffset);
    archive.exchange("useDistanceBlurFade", &params.m_UsesDistanceBlurFade, params.m_UsesDistanceBlurFade);
    archive.exchange("blurFadeStartDistance", &params.m_BlurFadeStartDistance, params.m_BlurFadeStartDistance);
    archive.exchange("blurFadeEndDistance", &params.m_BlurFadeEndDistance, params.m_BlurFadeEndDistance);
    archive.exchange("maxBlurIntensity", &params.m_MaxBlurIntensity, params.m_MaxBlurIntensity);
    archive.exchange("maxBlurBias", &params.m_MaxBlurBias, params.m_MaxBlurBias);
    archive.exchange("useDistanceFade", &params.m_UsesDistanceFade, params.m_UsesDistanceFade);
    archive.exchange("fadeStartDistance", &params.m_FadeStartDistance, params.m_FadeStartDistance);
    archive.exchange("fadeEndDistance", &params.m_FadeEndDistance, params.m_FadeEndDistance);
    archive.exchange("lightingBlendRate", &params.m_LightingBlendRate, params.m_LightingBlendRate);
    archive.exchange("useHalfBlur", &params.m_UsesHalfBlur, true);
    archive.exchange("useRangeCheck", &params.m_UsesRangeCheck, true);
    archive.popPrefix();
    m_AppliedParams = m_Params;
}

}  // namespace gfx
