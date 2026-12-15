// gfx::LdrCorrectionFilter.

#include "gfx/ldr_correction_filter.h"

#include <string>

#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/texture.h"

namespace gfx {

static_assert(offsetof(LdrCorrectionFilter, m_CorrectShader) == 0x618, "");
static_assert(offsetof(LdrCorrectionFilter, m_Constants) == 0x628, "");
static_assert(offsetof(LdrCorrectionFilter, m_PreHud) == 0x6d8, "");
static_assert(offsetof(LdrCorrectionFilter, m_GradationPos) == 0x708, "");

namespace {

// What calc tells the render objects (event 7; the layout of the renderer's events, see
// SceneObj::drawMain).
struct LdrCorrectionEvent {
    f32 m_Enable = 0.0f;    // 0x00: 1 while the correction is on
    f32 m_Strength = 0.0f;  // 0x04
    f32 pad_08[8] = {};
    s32 m_Type = 2;         // 0x28
    CommandBuffer* m_Buffer = nullptr;  // 0x30
    std::string m_Name;     // 0x38

    LdrCorrectionEvent() {}
    LdrCorrectionEvent& setEnable(bool enable) {
        m_Enable = enable ? 1.0f : 0.0f;
        return *this;
    }
    LdrCorrectionEvent& setStrength(f32 strength) {
        m_Strength = strength;
        return *this;
    }
};

// Sets the viewport and scissor to the rectangle at `pos` of `size`, scaled from 1920x1080 to the
// screen.
inline void SetViewportRect(Manager* manager, CommandBuffer& buffer, const math::Vec2& pos, const math::Vec2& size) {
    f32 fx = pos.x / 1920.0f;
    f32 fw = size.x / 1920.0f;
    f32 fy = pos.y / 1080.0f;
    f32 fh = size.y / 1080.0f;
    f32 width = manager->m_IsDocked ? 1920.0f : 1280.0f;
    f32 height = manager->m_IsDocked ? 1080.0f : 720.0f;
    // FAKE: `&` rather than `&&`, so both compares are made and the sizes are selected without a
    // branch, as in main.
    bool is4k = (manager->m_Width == 3840) & (manager->m_Height == 2160);
    f32 screenWidth = is4k ? 3840.0f : width;
    f32 screenHeight = is4k ? 2160.0f : height;
    f32 x = fx * screenWidth;
    f32 w = fw * screenWidth;
    f32 y = fy * screenHeight;
    f32 h = fh * screenHeight;
    nn::gfx::ViewportScissorState& state = manager->m_ViewportStates[manager->getDrawThreadIndex()].m_State;
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    data->viewport[0] = x;
    data->viewport[1] = y;
    data->viewport[2] = w;
    data->viewport[3] = h;
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = static_cast<s32>(x);
    data->scissor[1] = static_cast<s32>(y);
    data->scissor[2] = static_cast<s32>(w);
    data->scissor[3] = static_cast<s32>(h);
    buffer.current().SetViewportScissorState(&state);
}

}  // namespace

// 0x71003aebc8
LdrCorrectionFilter::LdrCorrectionFilter(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(1)) {
    m_PreHud = m_Manager->findColorBuffer("pre_hud");
    m_CorrectShader = std::make_shared<Shader>("filter", "correct");
    m_CorrectShader->selectProgram();
    m_GradationShader = std::make_shared<Shader>("filter", "gradation");
    m_GradationShader->selectProgram();
    m_Constants.initialize(m_Manager->m_BufferMemory, 0x10);
    m_Constants.zero();
}

// 0x71003aeef8 (the deleting destructor is 0x71003aefdc)
LdrCorrectionFilter::~LdrCorrectionFilter() {
    m_Constants.finalize();
}

// 0x71003af020
void LdrCorrectionFilter::calc() {
    s32 width = g_Manager->m_Width;
    s32 height = g_Manager->m_Height;
    if (width != m_Width || height != m_Height) {
        m_Width = width;
        m_Height = height;
    }
    f32 step = (m_MaxStrength - m_MinStrength) * 0.125f;
    m_Strength = m_MinStrength + step * static_cast<f32>(m_Level + 4);
    f32* constants = m_Constants.map<f32>();
    if (constants != nullptr) {
        constants[0] = m_Strength;
        m_Constants.unmap();
    }
    // FAKE: the event is copied from a temporary, which dies before the event is sent.
    LdrCorrectionEvent event = LdrCorrectionEvent().setEnable(m_Enable).setStrength(m_Strength);
    m_Manager->m_Renderer->sendEvent(7, &event);
}

// 0x71003af1d4
// TODO: stays U: the inlined FrameBuffer::setRenderTargets loads the command buffer's index
// before the target count, main after it; the rest follows.
void LdrCorrectionFilter::draw(CommandBuffer& buffer) {
    if (!m_Enable && !m_ShowsGradation) {
        return;
    }
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_SceneFrameBuffer;
        frame->setRenderTargets(buffer);
    }
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = m_Constants.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_Constants.m_Size);
    }
    if (m_Enable) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        SetViewportRect(m_Manager, buffer, m_CorrectPos, m_CorrectSize);
        m_CorrectShader->load(buffer.current());
        buffer.current().SetTexture(0, nn::gfx::ShaderStage_Pixel, m_PreHud->getSlot());
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
    if (m_ShowsGradation) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        SetViewportRect(m_Manager, buffer, m_GradationPos, m_GradationSize);
        m_GradationShader->load(buffer.current());
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
}

}  // namespace gfx
