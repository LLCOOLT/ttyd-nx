// gfx::FrameBuffer.

#include "gfx/frame_buffer.h"

#include "fake.h"
#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

// 0x7100915844
void FrameBuffer::initialize(const Info& info, void* memory) {
    for (s32 i = 0; i < COLOR_COUNT_MAX; i++) {
        m_ColorTargets[i] = nullptr;
    }
    m_Width = info.m_Width;
    m_Height = info.m_Height;
    m_ColorCount = info.m_ColorCount;
    if (info.m_HasColor) {
        for (s32 i = 0; i < m_ColorCount; i++) {
            Manager* manager = m_Manager;
            m_Colors[i].reset(new ColorBuffer(manager));
            ColorBuffer* color = m_Colors[i].get();
            TextureInitArg arg;
            arg.m_Depth = 1;
            arg.m_TileMode = 2;
            arg.m_GpuAccessFlags = 0xa0;
            arg.m_MemoryIndex = 2;
            arg.m_Format = info.m_ColorFormats[i];
            arg.m_Width = info.m_Width;
            arg.m_Height = info.m_Height;
            arg.m_ArrayLength = info.m_ViewKind;
            // FIXME: the last field of the arg takes the mip count here.
            arg.m_MultisampleCount = info.m_MipCounts[i] < 2 ? 1 : info.m_MipCounts[i];
            if (static_cast<GpuMemory*>(memory) != nullptr) {
                color->initialize(arg, static_cast<GpuMemory*>(memory));
            } else {
                color->initialize(arg);
            }
            color->createTargets(arg.m_ArrayLength, arg.m_Format);
        }
        for (s32 i = 0; i < m_ColorCount; i++) {
            m_ColorTargets[i] = m_Colors[i]->m_Targets.get();
        }
    }
    if (info.m_HasDepth) {
        Manager* manager = m_Manager;
        m_Depth.reset(new DepthBuffer(manager));
        DepthBuffer* depth = m_Depth.get();
        TextureInitArg arg;
        arg.m_MemoryIndex = 2;
        arg.m_TileMode = 2;
        arg.m_Width = info.m_Width;
        arg.m_Height = info.m_Height;
        arg.m_MultisampleCount = 1;
        arg.m_GpuAccessFlags = 0x120;
        arg.m_Depth = 1;
        arg.m_Format = info.m_DepthFormat;
        arg.m_ArrayLength = info.m_ViewKind;
        if (static_cast<GpuMemory*>(memory) != nullptr) {
            depth->initialize(arg, static_cast<GpuMemory*>(memory));
        } else {
            depth->initialize(arg);
        }
        depth->createTargets(arg.m_ArrayLength);
    }
}

// 0x7100915b20
void FrameBuffer::resize(s32 width, s32 height) {
    for (s32 i = 0; i < m_ColorCount; i++) {
        if (m_Colors[i]) {
            m_Colors[i]->resize(width, height);
            m_ColorTargets[i] = m_Colors[i]->m_Targets.get();
        }
    }
    if (m_Depth) {
        m_Depth->resize(width, height);
    }
    m_Width = width;
    m_Height = height;
}

void FrameBuffer::setRenderTargets(CommandBuffer& buffer) {
    DepthBuffer* sharedDepth = m_SharedDepth;
    nn::gfx::DepthStencilView* depth = SelectDepthTarget(m_Depth.get(), sharedDepth);
    const nn::gfx::ColorTargetView* const* targets = m_ColorTargets;
    s32 count = m_ColorCount;
    buffer.current().SetRenderTargets(count, targets, depth);
}

void FrameBuffer::setRenderTarget(CommandBuffer& buffer, s32 index) {
    nn::gfx::DepthStencilView* depth = getDepthTarget();
    const nn::gfx::ColorTargetView* target = m_ColorTargets[index];
    buffer.current().SetRenderTargets(1, &target, depth);
}

// 0x7100915ce0
void FrameBuffer::setDepthTarget(CommandBuffer& buffer) {
    DepthBuffer* sharedDepth = m_SharedDepth;
    nn::gfx::DepthStencilView* depth = SelectDepthTarget(m_Depth.get(), sharedDepth);
    if (depth != nullptr) {
        nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr, depth->ToData()->pNvnTexture,
                                         depth->ToData()->pNvnTextureView);
    }
}

void FrameBuffer::clearDepthStencil(CommandBuffer& buffer) {
    nn::gfx::DepthStencilView* depth = getDepthTarget();
    if (depth != nullptr) {
        buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }
}

void FrameBuffer::clearColors(CommandBuffer& buffer) {
    if (m_ColorCount > 0) {
        buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(m_ColorTargets[0]), m_ClearColor[0],
                                    m_ClearColor[1], m_ClearColor[2], m_ClearColor[3], nullptr);
        for (s32 i = 1; i < m_ColorCount; i++) {
            buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(m_ColorTargets[i]), 0.0f, 0.0f, 0.0f,
                                        0.0f, nullptr);
        }
    }
}

// 0x7100915d70
void FrameBuffer::setViewport(CommandBuffer& buffer) {
    f32 width = m_Width;
    f32 height = m_Height;
    m_Manager->setViewport(buffer, width, height);
}

nn::gfx::DescriptorSlot FrameBuffer::getColorSlot(s32 index) const {
    // ColorBuffer::getSlot() spelled out.
    const ColorBuffer* color = m_Colors[index].get();
    // FAKE: __builtin_expect_with_probability (docs/FAKES.md): the two weights order the copies'
    // blocks in SsaoObj::drawEx and GlowFilter::draw as main has them.
    if (__builtin_expect_with_probability(color->m_ViewSlots.empty(), 0, 0.6) ||
        __builtin_expect_with_probability(color->m_ViewCount < 1, 0, 0.665)) {
        return nn::gfx::DescriptorSlot();
    }
    return color->m_ViewSlots[0];
}

nn::gfx::DescriptorSlot FrameBuffer::getColorTextureSlot(s32 index) const {
    return m_Colors[index]->getSlot();
}

nn::gfx::DescriptorSlot FrameBuffer::getColorImageSlot(s32 index) const {
    return m_Colors[index]->getImageSlot(0);
}

nn::gfx::DescriptorSlot FrameBuffer::getDepthSlot() const {
    return getDepthBuffer()->getSlot();
}

void FrameBuffer::setColorTarget(CommandBuffer& buffer, s32 index, const nn::gfx::DepthStencilView* depth) const {
    // The current buffer's index is read first, then the target; the buffer is taken last.
    s32 current = buffer.m_Current;
    const nn::gfx::ColorTargetView* target = m_Colors[index]->m_Targets.get();
    s32 count = target != nullptr ? 1 : 0;
    buffer.m_Buffers[current].SetRenderTargets(count, &target, depth);
}

}  // namespace gfx
