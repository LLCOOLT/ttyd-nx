// gfx::shadow::Shadow.

#include "gfx/shadow/shadow.h"

#include "gfx/command_buffer.h"
#include "gfx/texture.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {
namespace shadow {

static_assert(offsetof(Shadow, m_Index) == 0x200, "");
static_assert(offsetof(Shadow, m_Shader) == 0x348, "");
static_assert(offsetof(Shadow, m_RenderView) == 0x380, "");
static_assert(offsetof(Shadow, m_GetTextureSlot) == 0x4f0, "");
static_assert(sizeof(Shadow) == 0x530, "");

void Shadow::bindMap(CommandBuffer& buffer, bool second) {
    if (!m_GetTextureSlot) {
        return;
    }
    std::unique_ptr<FrameBuffer>& frame = second ? m_FrameBuffers[1] : m_FrameBuffers[0];
    if (!frame) {
        return;
    }
    s32 slot = m_GetTextureSlot(m_Index);
    Texture* texture;
    if (m_UsesColor) {
        texture = frame->m_Colors[0].get();
    } else {
        texture = frame->getDepthBuffer();
    }
    nn::gfx::DescriptorSlot textureSlot = texture->getSlot();
    buffer.current().SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, textureSlot, m_SamplerSlot);
    buffer.current().SetTextureAndSampler(slot, nn::gfx::ShaderStage_Compute, textureSlot, m_SamplerSlot);
}

// Makes the depth view of `frame` the only render target.
static inline void SetDepthTarget(CommandBuffer& buffer, const FrameBuffer* frame) {
    nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(frame->m_Depth.get(), frame->m_SharedDepth);
    if (depth != nullptr) {
        nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr, depth->ToData()->pNvnTexture,
                                         depth->ToData()->pNvnTextureView);
    }
}

void Shadow::setViewport(CommandBuffer& buffer, const FrameBuffer* target) {
    f32 width = target->m_Width;
    f32 height = target->m_Height;
    nn::gfx::ViewportScissorState& state = m_Viewport.Get();
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    data->viewport[0] = 0.0f;
    data->viewport[1] = 0.0f;
    data->viewport[2] = width;
    data->viewport[3] = height;
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = 0;
    data->scissor[1] = 0;
    data->scissor[2] = static_cast<s32>(width);
    data->scissor[3] = static_cast<s32>(height);
    buffer.current().SetViewportScissorState(&state);
}

// Not matched: main ends with a tail call of SetViewportScissorState, which the address local
// (passed to GetGpuAddress) prevents here; the clear colour's operands are also ordered
// differently.
void Shadow::beginDraw(CommandBuffer& buffer, FrameBuffer* target, bool clears) {
    m_IsDone = false;
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address;
    m_Params.getGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Params));
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Params));
    buffer.current().SetBlendState(&m_BlendState);
    nvnDepthStencilStateSetDepthTestEnable(m_DepthStencilState.GetNvnDepthStencilState(), true);
    nvnDepthStencilStateSetDepthWriteEnable(m_DepthStencilState.GetNvnDepthStencilState(), true);
    buffer.current().SetDepthStencilState(&m_DepthStencilState);
    if (!m_IsCleared && (clears || target == nullptr)) {
        bool clearsColor = m_UsesAltFormat;
        FrameBuffer* frame = m_FrameBuffers[0].get();
        if (!clearsColor) {
            frame->clearDepthStencil(buffer);
        } else {
            nn::gfx::ColorTargetView* view = const_cast<nn::gfx::ColorTargetView*>(frame->m_ColorTargets[0]);
            buffer.current().ClearColor(view, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
        }
        m_IsCleared = true;
    }
    if (target != nullptr) {
        SetDepthTarget(buffer, target);
        setViewport(buffer, target);
    } else {
        FrameBuffer* frame = m_FrameBuffers[0].get();
        if (m_UsesAltFormat) {
            nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(frame->m_Depth.get(), frame->m_SharedDepth);
            const nn::gfx::ColorTargetView* const* targets = frame->m_ColorTargets;
            s32 count = frame->m_ColorCount;
            buffer.current().SetRenderTargets(count, targets, depth);
        } else {
            SetDepthTarget(buffer, frame);
        }
    }
    buffer.current().SetViewportScissorState(&m_Viewport.Get());
}

// Not matched: main reads m_UsesColor before the frame buffer's depth pointers, and uses x9 for
// the cleared depth buffer.
void Shadow::beginSecondDraw(CommandBuffer& buffer, FrameBuffer* target) {
    if (!m_FrameBuffers[1]) {
        return;
    }
    buffer.current().SetBlendState(&m_BlendState);
    nvnDepthStencilStateSetDepthTestEnable(m_DepthStencilState.GetNvnDepthStencilState(), true);
    nvnDepthStencilStateSetDepthWriteEnable(m_DepthStencilState.GetNvnDepthStencilState(), true);
    buffer.current().SetDepthStencilState(&m_DepthStencilState);
    if (target != nullptr) {
        SetDepthTarget(buffer, target);
        setViewport(buffer, target);
    } else {
        m_FrameBuffers[1]->clearDepthStencil(buffer);
        FrameBuffer* frame = m_FrameBuffers[1].get();
        if (m_UsesColor) {
            nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(frame->m_Depth.get(), frame->m_SharedDepth);
            const nn::gfx::ColorTargetView* const* targets = frame->m_ColorTargets;
            s32 count = frame->m_ColorCount;
            buffer.current().SetRenderTargets(count, targets, depth);
        } else {
            SetDepthTarget(buffer, frame);
        }
    }
    buffer.current().SetViewportScissorState(&m_Viewport.Get());
}

}  // namespace shadow
}  // namespace gfx
