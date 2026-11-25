// gfx::FrameBuffer.

#include "gfx/frame_buffer.h"

#include "gfx/command_buffer.h"

namespace gfx {

void FrameBuffer::setRenderTargets(CommandBuffer& buffer) {
    nn::gfx::DepthStencilView* depth = getDepthTarget();
    buffer.current().SetRenderTargets(m_ColorCount, m_ColorTargets, depth);
}

void FrameBuffer::setRenderTarget(CommandBuffer& buffer, s32 index) {
    nn::gfx::DepthStencilView* depth = getDepthTarget();
    const nn::gfx::ColorTargetView* target = m_ColorTargets[index];
    buffer.current().SetRenderTargets(1, &target, depth);
}

void FrameBuffer::clearDepthStencil(CommandBuffer& buffer) {
    nn::gfx::DepthStencilView* depth = getDepthTarget();
    if (depth != nullptr) {
        buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }
}

}  // namespace gfx
