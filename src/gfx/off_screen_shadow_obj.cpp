// gfx::OffScreenShadowObj.

#include "gfx/off_screen_shadow_obj.h"

#include "gfx/param_archive.h"
// For the constructor and calc.
#include <cmath>
#include <cstring>

#include "gfx/lct/locator.h"
#include "gfx/light_base.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/texture.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_ModelObj.h"
// For draw.
#include "gfx/camera.h"
#include "gfx/gaussian_filter.h"
#include "gfx/manager.h"
#include "gfx/scene_obj_offscreen.h"
#include "gfx/util/model.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

namespace {

// The width and height of the shadow view at each resolution level (m_BufferIndex).
const s32 s_ShadowViewSizes[2] = {180, 720};

// No blending; the stencil test is off, its masks are 0xff and its function is Equal.
ScreenSpaceObj::InitArg MakeShadowInitArg() {
    ScreenSpaceObj::InitArg arg = {};
    arg.m_Stencil.m_StencilReadMask = 0xff;
    arg.m_Stencil.m_StencilWriteMask = 0xff;
    arg.m_Stencil.m_StencilFunction = nn::gfx::ComparisonFunction_Equal;
    return arg;
}

// Registers the image views of `texture`, if it has none yet, so that a compute pass can write
// it. Only inlined copies exist.
void EnableImageSlots(Texture* texture) {
    texture->m_HasImageSlots = true;
    if (texture->m_ImageSlots.empty() && texture->m_ViewCount != 0) {
        texture->m_ImageSlots.resize(texture->m_ViewCount);
        for (s32 i = 0; i < texture->m_ViewCount; i++) {
            texture->m_ImageSlots[i] = texture->m_Manager->registerImage(&texture->m_Views[i]);
        }
    }
}

// The z of the "Lct_Play" locator of the models that offscreen components of `scene` draw (the
// last one found), 0 when there is none.
f32 FindPlayDepth(SceneObj* scene) {
    f32 depth = 0.0f;
    for (ModelObj* model : scene->m_Models) {
        OffscreenComponent* component = FindComponent<OffscreenComponent>(model);
        if (component == nullptr || component->m_RenderType != 0) {
            continue;
        }
        models::DefaultObj* target = static_cast<models::DefaultObj*>(component->m_TargetModel);
        nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(target->getG3dModel());
        if (g3dModel->GetSkeleton()->GetResource()->FindBoneIndex("Lct_Play") < 0) {
            depth = 0.0f;
            continue;
        }
        lct::Locator* locator = target->m_Locators->findLocator("Lct_Play");
        depth = locator != nullptr ? locator->m_WorldPos.GetZ() : 0.0f;
    }
    return depth;
}

}  // namespace

// 0x71009d8a74
void OffScreenShadowObj::draw(CommandBuffer& buffer) {
    SceneObjOffscreen* scene = m_Scene;
    scene->waitUpdateTask();
    util::Collect(scene->m_Models, m_ElementManager.get(), static_cast<CollectType>(0x13), true);
    m_PickedCount = m_ElementManager->pickup([](const element::Element* e) { return e->m_ShaderType != 0xd; }, 0);
    if (m_PickedCount == 0) {
        return;
    }

    // Clear the shadow view: colour 0 to black, colour 1 to white, the depth to 1.
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    FrameBuffer* shadow = m_ShadowBuffers[m_BufferIndex].get();
    buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(shadow->m_ColorTargets[0]), 0.0f, 0.0f, 0.0f,
                                1.0f, nullptr);
    buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(shadow->m_ColorTargets[1]), 1.0f, 1.0f, 1.0f,
                                1.0f, nullptr);
    if (nn::gfx::DepthStencilView* depth = shadow->getDepthTarget()) {
        buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }

    SceneObjOffscreen* offscreen =
        dynamic_cast<SceneObjOffscreen*>(g_Manager->m_Renderer->findObj("offScreenScene"));
    offscreen->drawCaptureImage(buffer);
    offscreen->overWriteAlpha(buffer);
    offscreen->writeStencilMask(buffer, true, false);
    {
        nn::gfx::CommandBuffer& current = buffer.current();
        nn::gfx::GpuAddress address;
        m_Constants.getGpuAddress(&address);
        current.SetConstantBuffer(12, nn::gfx::ShaderStage_Vertex, address, 0x30);
        current.SetConstantBuffer(12, nn::gfx::ShaderStage_Pixel, address, 0x30);
    }

    if (m_IsEnabled) {
        // The casters, into colour 1 of the shadow view.
        const nn::gfx::ColorTargetView* target = m_ShadowBuffers[m_BufferIndex]->m_ColorTargets[1];
        buffer.current().SetRenderTargets(1, &target, m_ShadowBuffers[m_BufferIndex]->getDepthTarget());
        m_ShadowBuffers[m_BufferIndex]->setViewport(buffer);
        Camera* camera = m_Scene->m_Cameras[m_Scene->m_CameraIndex];
        nn::gfx::GpuAddress address;
        camera->m_Uniform.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_CasterDepthStencil);
        buffer.current().SetRasterizerState(&m_CasterRasterizer);
        m_ElementManager->drawPicked(buffer, 5, 0x25);

        nn::gfx::DescriptorSlot imageA = m_BlurImagesA[m_BufferIndex]->m_Colors[0]->getSlot();
        nn::gfx::DescriptorSlot imageB = m_BlurImagesB[m_BufferIndex]->m_Colors[0]->getSlot();
        nn::gfx::DescriptorSlot imageSampler = m_ImageSampler.m_Slot;
        GaussianFilter* filter = m_GaussianFilter.get();
        if (m_Params.m_UsesRangeCheck) {
            // The compute blur: the shadow depth through both passes, then the filter's own.
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Compute, shadow->getDepthBuffer()->getSlot(),
                                                  m_BlurSampler.m_Slot);
            buffer.current().SetImage(1, nn::gfx::ShaderStage_Compute,
                                      m_BlurBuffers[m_BufferIndex]->m_Colors[0]->getImageSlot(0));
            // One work group per 32 columns of the blur image.
            s32 groups = (m_BlurImagesA[m_BufferIndex]->m_Width + 31) / 32;
            m_GaussianFilter->m_Passes[0].m_Shaders[5]->load(buffer.current());
            buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute,
                                      m_BlurImagesA[m_BufferIndex]->m_Colors[0]->getImageSlot(0));
            m_GaussianFilter->m_ParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_GaussianFilter->m_ParamBuffer.m_Size);
            m_GaussianFilter->m_ParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address, m_GaussianFilter->m_ParamBuffer.m_Size);
            buffer.current().Dispatch(1, groups, 1);
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

            m_GaussianFilter->m_Passes[1].m_Shaders[5]->load(buffer.current());
            buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute,
                                      m_BlurImagesB[m_BufferIndex]->m_Colors[0]->getImageSlot(0));
            buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Compute, imageA, imageSampler);
            m_GaussianFilter->m_LateParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                               m_GaussianFilter->m_LateParamBuffer.m_Size);
            m_GaussianFilter->m_LateParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                               m_GaussianFilter->m_LateParamBuffer.m_Size);
            buffer.current().Dispatch(1, groups, 1);
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            filter->blur(buffer, 5, imageA, imageB);
        }

        if (!m_SkipsBlur) {
            // The two pixel passes: the shadow view into the blur buffer and back.
            buffer.current().SetDepthStencilState(&m_BlurDepthStencil);
            buffer.current().SetRasterizerState(&m_Rasterizer);
            s32 options[5] = {5, 0, m_Params.m_UsesRangeCheck, m_FrameParams.m_UsesDistanceFade, 1};
            filter->m_Selector.find(options, 5)->load(buffer.current());
            filter->m_ParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, filter->m_ParamBuffer.m_Size);
            filter->m_ParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address, filter->m_ParamBuffer.m_Size);
            buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, imageA, imageSampler);
            _drawBlurPass(buffer, m_ShadowBuffers[m_BufferIndex].get(), m_BlurBuffers[m_BufferIndex].get(),
                          m_BlurSampler, m_Params.m_UsesRangeCheck, true, m_Params.m_UsesHalfBlur);

            options[1] = 1;
            filter->m_Selector.find(options, 5)->load(buffer.current());
            filter->m_LateParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                               filter->m_LateParamBuffer.m_Size);
            filter->m_LateParamBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                               filter->m_LateParamBuffer.m_Size);
            buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, imageB, imageSampler);
            _drawBlurPass(buffer, m_BlurBuffers[m_BufferIndex].get(), m_ShadowBuffers[m_BufferIndex].get(),
                          m_BlurSampler, m_Params.m_UsesRangeCheck, false, false);
        }
    }

    // The shadow view for the receivers.
    shadow = m_ShadowBuffers[m_BufferIndex].get();
    buffer.current().SetTextureAndSampler(0x18, nn::gfx::ShaderStage_Pixel, shadow->m_Colors[0]->getSlot(),
                                          m_ShadowSampler.m_Slot);
    buffer.current().SetTextureAndSampler(0x19, nn::gfx::ShaderStage_Pixel, shadow->m_Colors[1]->getSlot(),
                                          m_ShadowSampler2.m_Slot);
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
            m_FrameParams.m_UsesDistanceFade ? m_ReceiverFadeShader : m_ReceiverShader;
        shader->load(buffer.current());
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
}

// The parameters' defaults are Params' initialisers; the stores of all three copies come first.
// 0x71009d663c
OffScreenShadowObj::OffScreenShadowObj(Manager& manager) : ScreenSpaceObj(manager, MakeShadowInitArg()) {
    m_PickedCount = 0;
    m_BufferIndex = 1;
    m_LightPos = {{50.0f, 50.0f, 0.0f, 0.0f}};
    m_ReversesLightDir = false;
    m_IsEnabled = true;
    m_OverwritesParams = false;
    m_TightClipsFar = false;
    m_FitsCameraView = true;
    m_SkipsBlur = false;

    m_ShadowSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(static_cast<nn::gfx::FilterMode>(0x2a));
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_OpaqueBlack);
        },
        &m_Finalizer);
    m_ShadowSampler2.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
            info.SetFilterMode(static_cast<nn::gfx::FilterMode>(0x2a));
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        },
        &m_Finalizer);
    m_BlurSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(static_cast<nn::gfx::FilterMode>(0x2a));
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_ImageSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(static_cast<nn::gfx::FilterMode>(0x15));
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_ReceiverBlend, 3, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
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
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_CasterRasterizer.Initialize(&g_Manager->m_Device, info);
        m_Finalizer += &m_CasterRasterizer;
    }

    for (s32 i = 0; i < 2; i++) {
        s32 size = s_ShadowViewSizes[i];
        // The shadow view and the blur target: depth in colour 0, coverage in colour 1.
        FrameBuffer::Info info = {};
        info.m_Width = size;
        info.m_Height = size;
        info.m_ColorFormats[0] = nn::gfx::ImageFormat_R16_G16_Float;
        info.m_ColorFormats[1] = nn::gfx::ImageFormat_R8_Unorm;
        info.m_DepthFormat = static_cast<nn::gfx::ImageFormat>(0xa07);  // FIXME: D16, not in the enum yet
        info.m_HasColor = true;
        info.m_HasDepth = true;
        info.m_ColorCount = 2;
        info.m_ViewKind = 1;
        info.m_MipCounts[0] = 1;
        m_ShadowBuffers[i] = std::unique_ptr<FrameBuffer>(new FrameBuffer(m_Manager));
        m_ShadowBuffers[i]->initialize(info, nullptr);
        std::memset(m_ShadowBuffers[i]->m_ClearColor, 0, sizeof(m_ShadowBuffers[i]->m_ClearColor));
        info.m_HasDepth = false;
        m_BlurBuffers[i] = std::unique_ptr<FrameBuffer>(new FrameBuffer(m_Manager));
        m_BlurBuffers[i]->initialize(info, nullptr);
        std::memset(m_BlurBuffers[i]->m_ClearColor, 0, sizeof(m_BlurBuffers[i]->m_ClearColor));
        EnableImageSlots(m_BlurBuffers[i]->m_Colors[0].get());

        // The compute blur's images: one row.
        FrameBuffer::Info imageInfo = {};
        imageInfo.m_Width = size;
        imageInfo.m_Height = 1;
        imageInfo.m_ColorFormats[0] = nn::gfx::ImageFormat_R16_G16_Float;
        imageInfo.m_DepthFormat = nn::gfx::ImageFormat_D24_Unorm_S8_Uint;
        imageInfo.m_HasColor = true;
        imageInfo.m_HasDepth = false;
        imageInfo.m_ColorCount = 1;
        imageInfo.m_ViewKind = 1;
        imageInfo.m_MipCounts[0] = 1;
        m_BlurImagesA[i] = std::unique_ptr<FrameBuffer>(new FrameBuffer(m_Manager));
        m_BlurImagesA[i]->initialize(imageInfo, nullptr);
        m_BlurImagesA[i]->m_ClearColor[0] = 0.0f;
        m_BlurImagesA[i]->m_ClearColor[1] = 1.0f;
        m_BlurImagesA[i]->m_ClearColor[2] = 0.0f;
        m_BlurImagesA[i]->m_ClearColor[3] = 1.0f;
        EnableImageSlots(m_BlurImagesA[i]->m_Colors[0].get());
        m_BlurImagesB[i] = std::unique_ptr<FrameBuffer>(new FrameBuffer(m_Manager));
        m_BlurImagesB[i]->initialize(imageInfo, nullptr);
        m_BlurImagesB[i]->m_ClearColor[0] = 0.0f;
        m_BlurImagesB[i]->m_ClearColor[1] = 1.0f;
        m_BlurImagesB[i]->m_ClearColor[2] = 0.0f;
        m_BlurImagesB[i]->m_ClearColor[3] = 1.0f;
        EnableImageSlots(m_BlurImagesB[i]->m_Colors[0].get());
    }

    element::Manager::InitArg arg;
    arg.m_Flag = false;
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

    m_LightPos = {{50.0f, 50.0f, 0.0f, 0.0f}};
    m_Params.m_Azimuth = 170.0f;
    m_Params.m_Altitude = 15.0f;
    m_Params.m_DropShadowDarkness = 0.8f;
    m_Params.m_DropShadowAmount = 0.36f;
    m_GaussianFilter.reset(new GaussianFilter(*m_Manager));

    m_Constants.initialize(g_Manager->m_BufferMemory, 0x30);
    m_Constants.zero();
}

// 0x71009d7558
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

// The off-screen view and its projection are worked out on the stack and only their product
// reaches the renderer.
// 0x71009d7c50
void OffScreenShadowObj::calc() {
    ScreenSpaceObj::calc();
    m_FrameParams = m_Params;

    SceneObjOffscreen* offscreen =
        dynamic_cast<SceneObjOffscreen*>(g_Manager->m_Renderer->findObj("offScreenScene"));
    CaptureParams capture;
    capture.m_UsesHalfBlur = true;
    capture.m_UsesRangeCheck = true;
    if (offscreen->findModelCaptureParams(&capture)) {
        Params& params = m_FrameParams;
        params.m_Azimuth = capture.m_Azimuth;
        params.m_Altitude = capture.m_Altitude;
        params.m_ResolutionLevel = capture.m_ResolutionLevel;
        params.m_EnablesShadow = capture.m_EnablesShadow;
        params.m_EnablesFrameBufferShadow = capture.m_EnablesFrameBufferShadow;
        params.m_UsesSceneShadowOffset = capture.m_UsesSceneShadowOffset;
        params.m_DropShadowDarkness = capture.m_DropShadowDarkness;
        params.m_MaxShadowDarknessCorrection = capture.m_MaxShadowDarknessCorrection;
        params.m_DropShadowAmount = capture.m_DropShadowAmount;
        params.m_ShadowColor = capture.m_ShadowColor;
        params.m_UsesHalfBlur = capture.m_UsesHalfBlur;
        params.m_UsesRangeCheck = capture.m_UsesRangeCheck;
        params.m_BlurSamplingCount = static_cast<s32>(capture.m_BlurSamplingCount);
        params.m_BlurIntensity = capture.m_BlurIntensity;
        params.m_BlurBias = capture.m_BlurBias;
        params.m_UsesDistanceBlurFade = capture.m_UsesDistanceBlurFade;
        params.m_BlurFadeStartDistance = capture.m_BlurFadeStartDistance;
        params.m_BlurFadeEndDistance = capture.m_BlurFadeEndDistance;
        params.m_MaxBlurIntensity = capture.m_MaxBlurIntensity;
        params.m_MaxBlurBias = capture.m_MaxBlurBias;
        params.m_Near = capture.m_Near;
        params.m_Far = capture.m_Far;
        params.m_CameraOffset = capture.m_DistanceOffset;
        params.m_UsesDistanceFade = capture.m_DistanceFade != 0.0f;
        params.m_FadeStartDistance = capture.m_FadeStartDistance;
        params.m_FadeEndDistance = capture.m_FadeEndDistance;
        params.m_LightingBlendRate = capture.m_LightingBlendRate;
    } else {
        capture.m_ResolutionLevel = m_FrameParams.m_ResolutionLevel;
    }
    m_BufferIndex = capture.m_ResolutionLevel;
    if (!m_OverwritesParams) {
        m_IsEnabled = m_FrameParams.m_EnablesShadow;
    }
    if (m_ReversesLightDir) {
        m_FrameParams.m_Azimuth = 360.0f - m_FrameParams.m_Azimuth;
    }
    m_LightDir = CalcLightDirection(m_FrameParams.m_Azimuth, m_FrameParams.m_Altitude);

    // The off-screen view: the eye is up the light from the world origin, looking at the origin.
    // The camera is read again after the light position is stored.
    auto* scene = m_Scene;
    math::Mtx44 projection;
    math::Mtx43 view;
    if (m_FitsCameraView) {
        // The distance at which the camera's own field of view frames 540 units either side of the
        // origin, plus the camera offset; the projection is the camera's perspective.
        nn::util::VectorNormalize(&m_LightDir, m_LightDir);
        f32 halfFovy = nn::util::DegreeToRadian(scene->m_Cameras[scene->m_CameraIndex]->m_Projection->m_FovyDeg * 0.5f);
        f32 distance = m_FrameParams.m_CameraOffset + 540.0f / nn::util::TanEst(halfFovy);
        nn::util::VectorMultiply(&m_LightPos, m_LightDir, -distance);
        math::Vec3 eye(m_LightPos._v);
        nn::util::neon::MatrixLookAtRightHanded(&view._m, eye._v, nn::util::Vector3f::ConstantZero._v,
                                                nn::util::Vector3f::ConstantUnitY._v);
        // The camera's frustum at the shadow's near plane.
        const cam::Projection* camera = scene->m_Cameras[scene->m_CameraIndex]->m_Projection;
        f32 top = m_FrameParams.m_Near * nn::util::TanEst(camera->m_FovyRad * 0.5f);
        f32 right = camera->m_Aspect * top;
        projection = math::Mtx44::PerspectiveOffCenterRightHanded(-right, right, -top, top, m_FrameParams.m_Near,
                                                                  m_FrameParams.m_Far);
    } else {
        // The eye is the scene camera's far distance up the light, with the fixed orthographic view.
        nn::util::VectorNormalize(&m_LightDir, m_LightDir);
        nn::util::VectorMultiply(&m_LightPos, m_LightDir, -scene->m_Cameras[scene->m_CameraIndex]->m_Projection->m_Far);
        math::Vec3 eye(m_LightPos._v);
        nn::util::neon::MatrixLookAtRightHanded(&view._m, eye._v, nn::util::Vector3f::ConstantZero._v,
                                                nn::util::Vector3f::ConstantUnitY._v);
        projection = math::Mtx44::OrthographicOffCenterRightHanded(-960.0f, 960.0f, -540.0f, 540.0f,
                                                                   m_FrameParams.m_Near, m_FrameParams.m_Far);
    }

    // The Gaussian filter's weights.
    GaussianFilter* filter = m_GaussianFilter.get();
    filter->m_Radius = static_cast<s32>(static_cast<f32>(m_FrameParams.m_BlurTaps[0]));
    filter->m_LateRadius = static_cast<s32>(static_cast<f32>(m_FrameParams.m_BlurTaps[1]));
    filter->m_LateScale = m_FrameParams.m_UsesHalfBlur ? 0.5f : 1.0f;
    f32 intensity = m_FrameParams.m_BlurIntensity;
    f32 bias = m_FrameParams.m_BlurBias;
    s32 count = m_FrameParams.m_BlurSamplingCount;
    if (m_FrameParams.m_UsesDistanceBlurFade) {
        f32 start = m_FrameParams.m_BlurFadeStartDistance;
        f32 end = m_FrameParams.m_BlurFadeEndDistance;
        f32 maxIntensity = m_FrameParams.m_MaxBlurIntensity;
        f32 maxBias = m_FrameParams.m_MaxBlurBias;
        SceneObj* scene = dynamic_cast<SceneObjOffscreen*>(g_Manager->m_Renderer->findObj("offScreenScene"));
        scene->waitUpdateTask();
        f32 rate = (FindPlayDepth(scene) - start) / (end - start);
        rate = rate < 0.0f ? 0.0f : std::fmin(rate, 1.0f);
        rate *= rate;
        intensity += (maxIntensity - intensity) * rate;
        bias += (maxBias - bias) * rate;
    }
    for (s32 i = 0; i < GaussianFilter::WEIGHT_COUNT; i++) {
        filter->m_Weights[i] = 0.0f;
    }
    filter->m_Param3d0 = intensity;
    filter->m_Param3d4 = bias;
    filter->m_Spread = count;
    if (count > 0) {
        f32 sum = 0.0f;
        for (s32 i = 0; i < count; i++) {
            f32 x = bias * static_cast<f32>(i);
            f32 weight = intensity * std::exp(x * -x);
            filter->m_Weights[i] = weight;
            sum += i == 0 ? weight : weight + weight;
        }
        f32 scale = 1.0f / sum;
        for (s32 i = 0; i < count; i++) {
            filter->m_Weights[i] *= scale;
        }
    }
    Texture* blurTarget = m_BlurBuffers[m_BufferIndex]->m_Colors[0].get();
    filter->updateParams(static_cast<f32>(blurTarget->m_Info->GetWidth()),
                         static_cast<f32>(blurTarget->m_Info->GetHeight()));

    // The light, for the receivers.
    Renderer* renderer = m_Manager->m_Renderer;
    math::Mtx44 viewProj = view * projection;
    nn::util::MatrixStore(reinterpret_cast<nn::util::FloatColumnMajor4x4*>(renderer->m_DropShadowViewProj), viewProj);
    renderer->m_DropShadowDarkness = m_FrameParams.m_DropShadowDarkness;
    renderer->m_DropShadowAmount = m_FrameParams.m_DropShadowAmount;
    renderer->m_DropShadowLightDir[0] = m_LightDir._v[0];
    renderer->m_DropShadowLightDir[1] = m_LightDir._v[1];
    renderer->m_DropShadowLightDir[2] = m_LightDir._v[2];
    renderer->m_DropShadowLightingBlendRate = m_FrameParams.m_LightingBlendRate;

    // The receivers' constants.
    f32* constants = m_Constants.map<f32>();
    constants[0] = m_FrameParams.m_FadeStartDistance;
    constants[1] = m_FrameParams.m_FadeEndDistance;
    constants[2] = m_FrameParams.m_UsesDistanceFade ? 1.0f : 0.0f;
    constants[3] = m_FrameParams.m_MaxShadowDarknessCorrection;
    f32 translateX = 0.0f;
    f32 translateY = 0.0f;
    for (ModelObj* model : m_Scene->m_Models) {
        OffscreenComponent* component = FindComponent<OffscreenComponent>(model);
        if (component != nullptr && component->m_RenderType == 0) {
            translateX = component->m_TranslateRate.x;
            translateY = component->m_TranslateRate.y;
            break;
        }
    }
    constants[4] = translateX;
    constants[5] = translateY;
    constants[6] = m_FrameParams.m_UsesSceneShadowOffset ? 1.0f : 0.0f;
    constants[7] = 0.0f;
    constants[8] = m_FrameParams.m_ShadowColor._v[0];
    constants[9] = m_FrameParams.m_ShadowColor._v[1];
    constants[10] = m_FrameParams.m_ShadowColor._v[2];
    constants[11] = 0.0f;
    m_Constants.unmap();
}

// 0x71009d9c80
bool OffScreenShadowObj::onEvent(s32 event, const void* arg) {
    if (event == 0) {
        m_OverwritesParams = false;
    }
    return event == 0;
}

// 0x71009d98e0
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
