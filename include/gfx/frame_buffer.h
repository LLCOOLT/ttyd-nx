#pragma once

// gfx::FrameBuffer (RTTI name, from std::shared_ptr<gfx::FrameBuffer>): up to eight color buffers
// and a depth buffer, owned. Member names are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/texture.h"
#include "types.h"

namespace gfx {

class CommandBuffer;

class FrameBuffer {
public:
    static const s32 COLOR_COUNT_MAX = 8;

    // Destroys and frees every buffer.
    void finalize() {
        for (s32 i = 0; i < m_ColorCount; i++) {
            if (m_Colors[i]) {
                m_Colors[i]->finalize();
                m_Colors[i].reset();
            }
        }
        if (m_Depth) {
            m_Depth->finalize();
            m_Depth.reset();
        }
    }

    // Makes every colour buffer and the depth buffer the render targets (0x7100915c38).
    void setRenderTargets(CommandBuffer& buffer);
    // Makes colour buffer `index` and the depth buffer the render targets (0x7100915c78).
    void setRenderTarget(CommandBuffer& buffer, s32 index);
    // Clears the depth buffer to 1 and its stencil to 0 (0x7100915d28).
    void clearDepthStencil(CommandBuffer& buffer);
    // Sets the viewport and the scissor rectangle of the frame buffer's size (0x7100915d70;
    // provisional name).
    void setViewport(CommandBuffer& buffer);

    // The depth view the frame buffer is drawn with: the shared buffer's when there is one.
    nn::gfx::DepthStencilView* getDepthTarget() const {
        nn::gfx::DepthStencilView* target = m_Depth ? m_Depth->m_Targets.get() : nullptr;
        if (m_SharedDepth != nullptr) {
            target = m_SharedDepth->m_Targets.get();
        }
        return target;
    }
    // The depth buffer the frame buffer is drawn with.
    DepthBuffer* getDepthBuffer() const { return m_SharedDepth != nullptr ? m_SharedDepth : m_Depth.get(); }

    u8 pad_00[0x10];
    s32 m_ColorCount;  // 0x10
    u8 pad_14[0x28 - 0x14];
    std::unique_ptr<ColorBuffer> m_Colors[COLOR_COUNT_MAX];  // 0x28
    std::unique_ptr<DepthBuffer> m_Depth;                    // 0x68
    // A depth buffer used in place of m_Depth, if set (provisional name).
    DepthBuffer* m_SharedDepth;                              // 0x70
    // The views the colour buffers are drawn through.
    const nn::gfx::ColorTargetView* m_ColorTargets[COLOR_COUNT_MAX];  // 0x78
};

}  // namespace gfx
