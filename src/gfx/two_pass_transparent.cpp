// gfx::TwoPassTransparent.
//
// Lambda numbers: draw's filter and sort function are $_0-$_1 and the constructor's states
// $_2-$_3, so the constructor
// comes after draw here.

#include "gfx/two_pass_transparent.h"

#include <cstring>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/extra_materials.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(TwoPassTransparent, m_DepthPassBlend) == 0x5a8, "");
static_assert(offsetof(TwoPassTransparent, m_DepthWrite) == 0x5f8, "");
static_assert(offsetof(TwoPassTransparent, m_Constants) == 0x630, "");

// 0x71003ad998
void TwoPassTransparent::calc() {
    std::memset(m_Constants.map<void>(), 0, m_Constants.m_Size);
    m_Constants.m_Buffers[m_Constants.m_Current].m_Buffer.Unmap();
}

// 0x71003ad9ec
void TwoPassTransparent::draw(CommandBuffer& buffer) {
    m_Manager->setScreenViewport(buffer);
    nn::gfx::GpuAddress address;
    m_Camera->m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
    materials->m_Buffer.getGpuAddress(&address);
    buffer.current().SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, materials->getSize());

    element::Manager* elements = m_Scene->m_ElementManager.get();
    s32 count = elements->pickup(
        [](const element::Element* e) { return e->m_ShaderType == SHADER_TYPE; },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; });
    if (count <= 0) {
        return;
    }

    // The depth pass: the depth target alone.
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        buffer.current().SetRenderTargets(0, nullptr, frame->getDepthTarget());
    }
    buffer.current().SetBlendState(&m_DepthPassBlend);
    buffer.current().SetDepthStencilState(&m_DepthWrite);
    m_Constants.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(10, nn::gfx::ShaderStage_Pixel, address, m_Constants.m_Size);
    m_Manager->m_Renderer->clearDrawCache();
    elements->drawPicked(buffer, 5, 1);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

    // The colour pass, where the depth is the elements' own.
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        const nn::gfx::ColorTargetView* target = frame->m_ColorTargets[0];
        buffer.current().SetRenderTargets(1, &target, frame->getDepthTarget());
    }
    buffer.current().SetBlendState(&m_ColorPassBlend);
    buffer.current().SetDepthStencilState(&m_DepthEqual);
    m_Manager->m_Renderer->clearDrawCache();
    elements->drawPicked(buffer, 5, 7);
}

// 0x71003ad40c
TwoPassTransparent::TwoPassTransparent(Manager& manager) : RenderObj(manager) {
    util::InitializeBlendState(&m_DepthPassBlend, 0, 1, 0xf, false);
    util::InitializeBlendState(&m_ColorPassBlend, 1, 1, 0xf, false);
    util::InitializeDepthStencilState(&m_DepthWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
    });
    util::InitializeDepthStencilState(&m_DepthEqual, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
    });
    m_Constants.initialize(m_Manager->m_BufferMemory, 0x40);
    m_Constants.zero();
}

// 0x71003ad7e4 (the deleting destructor is 0x71003ad954)
TwoPassTransparent::~TwoPassTransparent() {
    m_Constants.finalize();
    util::FinalizeBlendState(&m_DepthPassBlend);
    util::FinalizeBlendState(&m_ColorPassBlend);
    m_DepthWrite.Finalize(&g_Manager->m_Device);
    m_DepthEqual.Finalize(&g_Manager->m_Device);
}

// 0x71003adefc
bool TwoPassTransparent::onEvent(s32 event, const void* arg) {
    return false;
}

bool TwoPassTransparent::destroy() {
    return true;
}

}  // namespace gfx
