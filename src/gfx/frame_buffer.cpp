// gfx::FrameBuffer: up to eight colour buffers and a depth buffer that are drawn into together.

#include "gfx/frame_buffer.h"

#include "fake.h"
#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

/** Builds the buffers `info` describes, in `memory` if given. */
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
            arg.m_StorageDimension = nn::gfx::ImageStorageDimension_2d;
            arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_ColorBuffer;
            arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
            arg.m_Format = info.m_ColorFormats[i];
            arg.m_Width = info.m_Width;
            arg.m_Height = info.m_Height;
            arg.m_ArrayLength = info.m_ArrayLength;
            // The mip count goes into the field named for the sample count.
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
        arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
        arg.m_StorageDimension = nn::gfx::ImageStorageDimension_2d;
        arg.m_Width = info.m_Width;
        arg.m_Height = info.m_Height;
        arg.m_MultisampleCount = 1;
        arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_DepthStencil;
        arg.m_Depth = 1;
        arg.m_Format = info.m_DepthFormat;
        arg.m_ArrayLength = info.m_ArrayLength;
        if (static_cast<GpuMemory*>(memory) != nullptr) {
            depth->initialize(arg, static_cast<GpuMemory*>(memory));
        } else {
            depth->initialize(arg);
        }
        depth->createTargets(arg.m_ArrayLength);
    }
}

/** Recreates every buffer at a new size. */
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

/** Makes every colour buffer and the depth buffer the render targets. */
void FrameBuffer::setRenderTargets(CommandBuffer& buffer) {
    DepthBuffer* sharedDepth = m_SharedDepth;
    nn::gfx::DepthStencilView* depth = SelectDepthTarget(m_Depth.get(), sharedDepth);
    const nn::gfx::ColorTargetView* const* targets = m_ColorTargets;
    s32 count = m_ColorCount;
    buffer.current().SetRenderTargets(count, targets, depth);
}

/** Makes colour buffer `index` and the depth buffer the render targets. */
void FrameBuffer::setRenderTarget(CommandBuffer& buffer, s32 index) {
    nn::gfx::DepthStencilView* depth = getDepthTarget();
    const nn::gfx::ColorTargetView* target = m_ColorTargets[index];
    buffer.current().SetRenderTargets(1, &target, depth);
}

/** Makes the depth view the only render target, if there is one. */
void FrameBuffer::setDepthTarget(CommandBuffer& buffer) {
    DepthBuffer* sharedDepth = m_SharedDepth;
    nn::gfx::DepthStencilView* depth = SelectDepthTarget(m_Depth.get(), sharedDepth);
    if (depth != nullptr) {
        nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr, depth->ToData()->pNvnTexture,
                                         depth->ToData()->pNvnTextureView);
    }
}

/** Clears the depth buffer to 1 and its stencil to 0. */
void FrameBuffer::clearDepthStencil(CommandBuffer& buffer) {
    nn::gfx::DepthStencilView* depth = getDepthTarget();
    if (depth != nullptr) {
        buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }
}

/** Clears the first colour buffer to m_ClearColor and the others to zero. */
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

/** Sets the viewport and the scissor rectangle of the frame buffer's size. */
void FrameBuffer::setViewport(CommandBuffer& buffer) {
    f32 width = m_Width;
    f32 height = m_Height;
    m_Manager->setViewport(buffer, width, height);
}

/** The descriptor slot of colour buffer `index`. */
nn::gfx::DescriptorSlot FrameBuffer::getColorSlot(s32 index) const {
    const ColorBuffer* color = m_Colors[index].get();
    // FAKE: ColorBuffer::getSlot() written out; the branch weights only decide the order of the code.
    if (__builtin_expect_with_probability(color->m_ViewSlots.empty(), 0, 0.6) ||
        __builtin_expect_with_probability(color->m_ViewCount < 1, 0, 0.665)) {
        return nn::gfx::DescriptorSlot();
    }
    return color->m_ViewSlots[0];
}

/** The descriptor slot colour buffer `index` is read as a texture with. */
nn::gfx::DescriptorSlot FrameBuffer::getColorTextureSlot(s32 index) const {
    return m_Colors[index]->getSlot();
}

/** The slot colour buffer `index` is bound as an image with. */
nn::gfx::DescriptorSlot FrameBuffer::getColorImageSlot(s32 index) const {
    return m_Colors[index]->getImageSlot(0);
}

/** The descriptor slot of the depth buffer the frame buffer is drawn with. */
nn::gfx::DescriptorSlot FrameBuffer::getDepthSlot() const {
    return getDepthBuffer()->getSlot();
}

/** Makes the target of colour buffer `index`, if it has one, and `depth` the render targets. */
void FrameBuffer::setColorTarget(CommandBuffer& buffer, s32 index, const nn::gfx::DepthStencilView* depth) const {
    s32 current = buffer.m_Current;
    const nn::gfx::ColorTargetView* target = m_Colors[index]->m_Targets.get();
    s32 count = target != nullptr ? 1 : 0;
    buffer.m_Buffers[current].SetRenderTargets(count, &target, depth);
}

}  // namespace gfx
