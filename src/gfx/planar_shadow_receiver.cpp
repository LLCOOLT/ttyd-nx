// gfx::PlanarShadowReceiver: the shadows on flat ground. The functions stand in the order in which the game's
// lambda types are numbered.

#include "gfx/planar_shadow_receiver.h"

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(PlanarShadowReceiver, m_Renderer) == 0x630, "");
static_assert(offsetof(PlanarShadowReceiver, m_Sampler) == 0x6c8, "");
static_assert(offsetof(PlanarShadowReceiver, m_Elements) == 0x748, "");
static_assert(offsetof(PlanarShadowReceiver, m_ReceivesShadowOnBackground) == 0x760, "");

/** Draws the receivers (name from its lambda). */
void PlanarShadowReceiver::drawEx(CommandBuffer& buffer) {
    if ((m_HideFlags & RenderObj::HIDE_BY_PARAMS) != 0) {
        return;
    }
    m_Target = m_Manager->findColorBuffer("full_r8g8b8a8");
    if (m_Target == nullptr) {
        return;
    }
    s32 count = m_Elements->pickup(
        [](const element::Element* e) { return (e->m_ShaderType & ~1) == 0x30; },
        [](const element::Element* a, const element::Element* b) { return a->m_SortOrder < b->m_SortOrder; });
    if (count <= 0) {
        return;
    }
    {
        s32 current = buffer.m_Current;
        ColorBuffer* target = m_Target;
        buffer.m_Buffers[current].ClearColor(&target->m_Targets[0], 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
    }
    {
        nn::gfx::GpuAddress address;
        m_Scene->m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& cmd = buffer.current();
        cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    buffer.current().SetRasterizerState(&m_Rasterizer);
    {
        ColorBuffer* target = m_Target;
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot slot = target->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(6, nn::gfx::ShaderStage_Pixel, slot, m_Sampler.m_Slot);
    }

    // The casters (0x30) into the target, then each receiver (0x31) after a caster into the frame
    // buffer, reading the target.
    // The receiver (0x31) is drawn into the frame buffer, reading the target; the caster (0x30) into the target.
    auto drawReceiver = [&](const element::Element* e) {
        buffer.current().SetBlendState(&m_ReceiverBlend);
        buffer.current().SetDepthStencilState(&m_DepthEqual);
        m_FrameBuffer->setRenderTargets(buffer);
        m_Manager->setSceneViewport(buffer);
        e->m_Draw(buffer, static_cast<ModelShaderType>(0x22));
    };
    auto drawCaster = [&](const element::Element* e) {
        buffer.current().SetBlendState(&m_CasterBlend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        const nn::gfx::ColorTargetView* target = &m_Target->m_Targets[0];
        buffer.current().SetRenderTargets(1, &target, nullptr);
        m_Manager->setScreenViewport(buffer);
        e->m_Draw(buffer, static_cast<ModelShaderType>(0x25));
    };
    s32 casters = 0;
    for (const element::Element* e : m_Elements->m_Picked) {
        s32 type = e->m_ShaderType;
        if (type == 0x30) {
            casters++;
        }
        if (type == 0x31 && casters != 0) {
            drawReceiver(e);
        } else if (type == 0x30) {
            drawCaster(e);
        } else {
            continue;
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), 0x12);
    }
    m_FrameBuffer->setRenderTargets(buffer);
    m_Manager->setSceneViewport(buffer);
    if (m_ReceivesShadowOnBackground) {
        // The background receives the shadow too: one full-screen triangle.
        buffer.current().SetBlendState(&m_ReceiverBlend);
        buffer.current().SetDepthStencilState(&m_DepthEqual);
        m_Shader->m_Program->Load(&buffer.current());
        ColorBuffer* target = m_Target;
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot slot = target->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, slot, m_Sampler.m_Slot);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        nvnCommandBufferBarrier(buffer.currentNvn(), 0x12);
    }
    m_Manager->m_Renderer->clearDrawCache();
}

PlanarShadowReceiver::PlanarShadowReceiver(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}),
      m_Renderer(m_Manager->m_Renderer),
      m_Target(nullptr),
      m_FrameBuffer(nullptr),
      m_Scene(nullptr),
      reserved_758(nullptr),
      m_ReceivesShadowOnBackground(false) {
    m_Shader = std::make_shared<Shader>("receive_shadow", "receive_planar_shadow");
    m_Shader->selectProgram();

    element::Manager::InitArg arg;
    arg.m_Flag = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Name = nullptr;
    arg.m_Capacity = 0x400;
    m_Elements.reset(new element::Manager(arg));

    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthEqual,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_CasterBlend, 10, 1, 0xf, false, &m_Finalizer);
    util::InitializeBlendState(&m_ReceiverBlend, 3, 1, 0xf, false, &m_Finalizer);
}

PlanarShadowReceiver::~PlanarShadowReceiver() {
    m_Finalizer.finalize();
}

/** Collects the scene's models into m_Elements as collect type 0x17. */
void PlanarShadowReceiver::calc() {
    SceneObj* scene = m_Scene;
    scene->waitUpdateTask();
    util::Collect(scene->m_Models, m_Elements.get(), static_cast<CollectType>(0x17), true);
}

/** Nothing: drawEx draws the receivers. */
void PlanarShadowReceiver::draw(CommandBuffer& buffer) {}

/** Handles event 0 only. */
bool PlanarShadowReceiver::onEvent(s32 event, const void* arg) {
    return event == 0;
}

/** Hands the object to the manager's delayed deletion. */
bool PlanarShadowReceiver::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

/** The parameters, under the object's name. */
void PlanarShadowReceiver::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix(m_Name);
    archive.exchange("useReceiveShadowToBackGround", &m_ReceivesShadowOnBackground, false);
    archive.popPrefix();
}

}  // namespace gfx
