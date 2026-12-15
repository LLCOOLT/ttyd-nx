// gfx::CaptureImage.
//
// Lambda numbers: main numbers _writeStencilMask's element filter $_0, then the constructor's
// sampler and state lambdas $_1-$_7, so _writeStencilMask comes before the constructor here.

#include <cstring>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(CaptureImage, m_Scene) == 0x630, "");
static_assert(offsetof(CaptureImage, m_CopyShaders) == 0x710, "");
static_assert(offsetof(CaptureImage, m_StackTextures) == 0x740, "");
static_assert(offsetof(CaptureImage, m_Sampler) == 0x7e0, "");
static_assert(offsetof(CaptureImage, m_BlendShader) == 0x8a8, "");
static_assert(offsetof(CaptureImage, m_BlendConstants) == 0x960, "");
static_assert(offsetof(CaptureImage, m_UsesViewport) == 0xa29, "");

namespace {

// The barrier between the copies: the primitives drawn, then the textures read again.
const int COPY_BARRIER = NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT;

// The first view of `buffer` and its slot.
CaptureImage::StackTexture MakeStackTexture(ColorBuffer* buffer) {
    CaptureImage::StackTexture texture;
    texture.m_View = buffer->m_Views.get();
    texture.m_Slot = buffer->getSlot();
    return texture;
}

// Sets the viewport and the scissor rectangle to `x`, `y`, `width`, `height` (Manager::setViewport
// at an origin; inlined).
void SetViewport(Manager* manager, CommandBuffer& buffer, f32 x, f32 y, f32 width, f32 height) {
    nn::gfx::ViewportScissorState& state = manager->m_ViewportStates[manager->getDrawThreadIndex()].m_State;
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    data->viewport[0] = x;
    data->viewport[1] = y;
    data->viewport[2] = width;
    data->viewport[3] = height;
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = static_cast<s32>(x);
    data->scissor[1] = static_cast<s32>(y);
    data->scissor[2] = static_cast<s32>(width);
    data->scissor[3] = static_cast<s32>(height);
    buffer.current().SetViewportScissorState(&state);
}

}  // namespace

// 0x71009cdbc0
void CaptureImage::_writeStencilMask(CommandBuffer& buffer) {
    if (!m_WritesStencilMask) {
        return;
    }
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        frame->setDepthTarget(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
    s32 count = m_Scene->m_ElementManager->pickup([](const element::Element* e) { return e->m_ShaderType == 0xd; },
                                                  0);
    if (count <= 0) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_Camera->m_Uniform.getGpuAddress(&address);
    {
        nn::gfx::CommandBuffer& cmd = buffer.current();
        cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Camera::Uniform));
        cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
    }
    buffer.current().SetBlendState(&m_Blend);
    if (m_CreateMaskType != 0) {
        buffer.current().SetDepthStencilState(&m_MaskNoDepthStencil);
    } else {
        buffer.current().SetDepthStencilState(&m_MaskDepthStencil);
    }
    // FIXME: pass 11 of the renderer's views, which drawPicked culls against; not traced.
    Manager* manager = m_Manager;
    manager->m_Renderer->m_Views[11] = m_Camera->m_RenderView;
    m_Manager->m_Renderer->clearDrawCache();
    m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x25);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
}

// The screen size the viewport is given in, stored as one vector.
static const float32x2_t kScreenSize = {1600.0f, 900.0f};

// 0x71009cc56c
CaptureImage::CaptureImage(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(0)),
      m_StackBuffers{},
      m_CopyType(COPY_TYPE_MASKED),
      m_FlipType(0),
      m_CreateMaskType(0),
      m_ExtMaskType(0),
      m_StackIndex(0),
      m_CaptureIndex(0),
      m_IsCaptureRequested(false),
      m_IsCaptured(false),
      m_HoldsCapture(false),
      m_IsCleared(false),
      m_WritesStencilMask(true),
      m_UsesViewport(false) {

    m_CopyShaders[0] = std::make_shared<Shader>("filter", "copy");
    m_CopyShaders[0]->addOption("v_flip", 0);
    m_CopyShaders[0]->addOption("alpha_fixed_to_1", 1);
    m_CopyShaders[0]->selectProgram();
    m_CopyShaders[1] = std::make_shared<Shader>("filter", "copy");
    m_CopyShaders[1]->addOption("v_flip", 1);
    m_CopyShaders[1]->addOption("alpha_fixed_to_1", 1);
    m_CopyShaders[1]->selectProgram();

    m_Viewport = math::Vec4(0.0f, 0.0f, 1600.0f, 900.0f);
    vst1_f32(m_ViewportScreen, kScreenSize);
    m_StackBuffers[0] = m_Manager->findColorBuffer("capture_r10g10b10a2");
    m_StackTextures[0] = MakeStackTexture(m_StackBuffers[0]);
    m_StackBuffers[1] = m_Manager->findColorBuffer("capture_r10g10b10a2-1");
    m_StackTextures[1] = MakeStackTexture(m_StackBuffers[1]);

    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
            info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        },
        &m_Finalizer);
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
            info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        },
        &m_Finalizer);

    // The stencil mask is written to bits 0-2 with 1, through the depth test or not.
    util::InitializeDepthStencilState(
        &m_MaskDepthStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(7);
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
        &m_MaskNoDepthStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(false);
            info.SetStencilReadMask(7);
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
    // The copies inside and outside the mask: no depth test, the stencil compared with 1.
    util::InitializeDepthStencilState(
        &m_InsideMaskDepthStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_OutsideMaskDepthStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);

    m_BlendShader = std::make_shared<Shader>("housedoor", "blend_capture");
    m_BlendShader->selectProgram();
    util::InitializeBlendState(&m_BlendState, 1, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    m_BlendSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);
    m_BlendConstants.initialize(m_Manager->m_BufferMemory, 8);
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        *static_cast<u64*>(m_BlendConstants.m_Buffers[m_BlendConstants.m_Current].m_Buffer.Map()) = 0;
        m_BlendConstants.m_Buffers[m_BlendConstants.m_Current].m_Buffer.Unmap();
        m_BlendConstants.m_Current ^= 1;
    }
    m_Finalizer += &m_BlendConstants;
    util::InitializeBlendState(&m_AlphaBlend, 0, 1, 8, false, &m_Finalizer);
}

// 0x71009ccfb4
CaptureImage::~CaptureImage() {
    m_Finalizer.finalize();
}

// 0x71009cd21c
void CaptureImage::calc() {
    if (m_HoldsCapture) {
        if (!m_IsCaptureRequested) {
            if (m_IsCaptured) {
                m_IsCaptured = false;
            }
            m_CreateMaskType = 0;
            m_ExtMaskType = 0;
            m_IsCaptureRequested = true;
            m_CaptureIndex = m_StackIndex;
        }
    } else if (!m_IsCaptureRequested) {
        return;
    }
    ScreenSpaceObj::calc();
    if (!m_UsesViewport) {
        return;
    }
    s32 width = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->m_Width;
    s32 height = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->m_Height;
    // The screen size read as one pair (main: ldr d, lane 1 moved out).
    float32x2_t screen = vld1_f32(m_ViewportScreen);
    f32 x = vgetq_lane_f32(m_Viewport._v, 0);
    f32 y = vgetq_lane_f32(m_Viewport._v, 1);
    f32 viewWidth = vgetq_lane_f32(m_Viewport._v, 2);
    f32 viewHeight = vgetq_lane_f32(m_Viewport._v, 3);
    SceneObj* scene = m_Scene;
    scene->waitUpdateTask();
    f32 screenWidth = static_cast<f32>(width);
    f32 scaleX = screenWidth / vget_lane_f32(screen, 0);
    f32 screenHeight = static_cast<f32>(height);
    f32 scaleY = screenHeight / vget_lane_f32(screen, 1);
    f32 scaledY = y * scaleY;
    f32 scaledWidth = viewWidth * scaleX;
    f32 scaledHeight = viewHeight * scaleY;
    f32 yRate = scaledY / screenHeight;
    f32 widthRate = scaledWidth / screenWidth;
    f32 heightRate = scaledHeight / screenHeight;
    f32 param0 = 1.0f / widthRate;
    f32 param2 = ((-x * scaleX) / screenWidth) * param0;
    f32 param1 = 1.0f / heightRate;
    f32 param3 = param1 * (yRate + heightRate - 1.0f);
    for (ModelObj* model : scene->m_Models) {
        if (model == nullptr) {
            continue;
        }
        MonitorComponent* monitor = FindComponent<MonitorComponent>(model);
        if (monitor == nullptr) {
            continue;
        }
        monitor->m_ScreenParams[0] = param0;
        monitor->m_ScreenParams[1] = param1;
        monitor->m_ScreenParams[2] = param2;
        monitor->m_ScreenParams[3] = param3;
    }
}

// 0x71009cd484
void CaptureImage::draw(CommandBuffer& buffer) {
    if (m_IsCleared) {
        for (s32 i = 0; i < 2; i++) {
            s32 current = buffer.m_Current;
            nn::gfx::ColorTargetView* clearTarget = m_StackBuffers[i]->m_Targets.get();
            buffer.m_Buffers[current].ClearColor(clearTarget, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
            m_Viewport = math::Vec4(0.0f, 0.0f, 1600.0f, 900.0f);
            vst1_f32(m_ViewportScreen, kScreenSize);
            nvnCommandBufferBarrier(buffer.currentNvn(), COPY_BARRIER);
        }
        m_IsCleared = false;
    }
    if (!m_IsCaptureRequested) {
        return;
    }
    if (m_CopyType != COPY_TYPE_FULL && m_ExtMaskType == 0) {
        _writeStencilMask(buffer);
    }
    s32 index = m_CaptureIndex;
    s32 current = buffer.m_Current;
    nn::gfx::ColorTargetView* clearTarget = m_StackBuffers[index]->m_Targets.get();
    buffer.m_Buffers[current].ClearColor(clearTarget, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    nn::gfx::DescriptorSlot source = std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getColorSlot(0);
    {
        const nn::gfx::ColorTargetView* target = m_StackBuffers[index]->m_Targets.get();
        nn::gfx::DepthStencilView* depth;
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            DepthBuffer* shared = frame->m_SharedDepth;
            DepthBuffer* own = frame->m_Depth.get();
            depth = (shared != nullptr ? shared : own)->m_Targets.get();
        }
        buffer.current().SetRenderTargets(1, &target, depth);
    }
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), COPY_BARRIER);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, source, m_Sampler.m_Slot);
    nn::g3d::ResShaderProgram* program = m_CopyShaders[m_FlipType]->m_Program;
    program->Load(&buffer.current());
    if (m_ExtMaskType == 0) {
        const nn::gfx::DepthStencilState* states[] = {&m_InsideMaskDepthStencil, &m_OutsideMaskDepthStencil,
                                                      &m_DepthStencil};
        // The buffer index, the state, then the buffer (main).
        s32 bufferIndex = buffer.m_Current;
        const nn::gfx::DepthStencilState* state = states[m_CopyType];
        buffer.m_Buffers[bufferIndex].SetDepthStencilState(state);
    } else {
        buffer.current().SetDepthStencilState(&m_DepthStencil);
    }
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    nvnCommandBufferBarrier(buffer.currentNvn(), COPY_BARRIER);
    if (!m_HoldsCapture) {
        m_IsCaptureRequested = false;
    }
    m_IsCaptured = true;

    if (m_ExtMaskType != 1) {
        return;
    }
    // The copy again, inside the viewport and only into the alpha.
    if (m_CopyType != COPY_TYPE_FULL) {
        _writeStencilMask(buffer);
    }
    index = m_CaptureIndex;
    source = std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getColorSlot(0);
    {
        const nn::gfx::ColorTargetView* target = m_StackBuffers[index]->m_Targets.get();
        nn::gfx::DepthStencilView* depth;
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            DepthBuffer* shared = frame->m_SharedDepth;
            DepthBuffer* own = frame->m_Depth.get();
            depth = (shared != nullptr ? shared : own)->m_Targets.get();
        }
        buffer.current().SetRenderTargets(1, &target, depth);
    }
    // The screen size read as one pair (main: ldr d, lane 1 moved out).
    // The width, the screen, then the viewport between the two sizes (main: viewport lanes first in each fmul).
    f32 width = static_cast<f32>(m_StackBuffers[index]->m_Info->GetWidth());
    float32x2_t screen = vld1_f32(m_ViewportScreen);
    f32 scaleX = width / vget_lane_f32(screen, 0);
    float32x4_t vp = m_Viewport._v;
    f32 scaleY = static_cast<f32>(m_StackBuffers[index]->m_Info->GetHeight()) / vget_lane_f32(screen, 1);
    SetViewport(m_Manager, buffer, vgetq_lane_f32(vp, 0) * scaleX, vgetq_lane_f32(vp, 1) * scaleY,
                vgetq_lane_f32(vp, 2) * scaleX, vgetq_lane_f32(vp, 3) * scaleY);
    {
        const f32 zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        nvnCommandBufferClearColor(buffer.currentNvn(), 0, zero, 8);
    }
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, source, m_Sampler.m_Slot);
    program = m_CopyShaders[m_FlipType]->m_Program;
    program->Load(&buffer.current());
    const nn::gfx::DepthStencilState* states[] = {&m_InsideMaskDepthStencil, &m_OutsideMaskDepthStencil,
                                                  &m_DepthStencil};
    s32 bufferIndex = buffer.m_Current;
    const nn::gfx::DepthStencilState* state = states[m_CopyType];
    buffer.m_Buffers[bufferIndex].SetDepthStencilState(state);
    buffer.current().SetBlendState(&m_AlphaBlend);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    nvnCommandBufferBarrier(buffer.currentNvn(), COPY_BARRIER);
}

// 0x71009ce89c
void CaptureImage::setToModel(const char* model, const char* scene, const char* material, const char* suffix,
                              bool useStackTex) {
    // 64-bit: main sign-extends the index on its own (`sxtw`), not folded into the address add.
    s64 index = useStackTex ? 1 - m_StackIndex : m_StackIndex;
    SceneObj* target = m_Manager->m_Renderer->find<SceneObj>(scene);
    if (target == nullptr) {
        return;
    }
    target->waitUpdateTask();
    // By reference: main reads each model pointer from the vector again after every call.
    for (auto& obj : target->m_Models) {
        if (std::strcmp(model, obj->m_Name) != 0) {
            continue;
        }
        for (s32 i = 0; i < static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetMaterialCount(); i++) {
            nn::g3d::MaterialObj* materialObj =
                static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetMaterial(i);
            if (material != nullptr && *material != '\0' &&
                std::strcmp(material, materialObj->GetResource()->GetName()) != 0) {
                continue;
            }
            s32 count = materialObj->GetResource()->GetSamplerCount();
            for (s32 sampler = 0; sampler < count; sampler++) {
                if (suffix == nullptr ||
                    std::strcmp(materialObj->GetResource()->GetSamplerName(sampler), suffix) == 0) {
                    // FAKE: the capture's view and slot are handed over in place as a TextureRef
                    // (docs/FAKES.md): main reads the new slot only after storing the new view, and
                    // reads the view again for the change test.
                    materialObj->SetTexture(sampler,
                                            reinterpret_cast<const nn::g3d::TextureRef&>(m_StackTextures[index]));
                }
            }
        }
    }
}

// 0x71009ce278
bool CaptureImage::onEvent(s32 event, const void* arg) {
    bool ret = false;
    switch (event) {
    case 0:
        ret = true;
        break;
    case 1:
        m_UsesViewport = false;
        ret = true;
        break;
    }
    return ret;
}

// 0x71009ce29c
void CaptureImage::drawBlend(CommandBuffer& buffer, bool masked) {
    s32 index = m_StackIndex;
    std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->setRenderTargets(buffer);
    nn::gfx::DescriptorSlot slot = m_StackTextures[index].m_Slot;
    buffer.current().SetBlendState(&m_BlendState);
    nvnCommandBufferBarrier(buffer.currentNvn(), COPY_BARRIER);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, slot, m_BlendSampler.m_Slot);
    m_BlendConstants.bindVertexPixel(buffer, 4, 8);
    m_BlendShader->m_Program->Load(&buffer.current());
    if (!masked) {
        buffer.current().SetDepthStencilState(&m_DepthStencil);
    }
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    nvnCommandBufferBarrier(buffer.currentNvn(), COPY_BARRIER);
}

}  // namespace gfx
