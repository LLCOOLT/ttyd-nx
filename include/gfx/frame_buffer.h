#pragma once

// gfx::FrameBuffer (RTTI name, from std::shared_ptr<gfx::FrameBuffer>): up to eight color buffers and a depth
// buffer, owned. Member names are invented.

#include <memory>

#include "gfx/command_buffer.h"
#include "gfx/texture.h"
#include "types.h"

namespace gfx {

class CommandBuffer;
class Manager;

class FrameBuffer {
public:
    static const s32 COLOR_COUNT_MAX = 8;

    /**
     * What initialize builds (gfx::shadow::Shadow::initialize fills one on the stack; field names are
     * invented).
     */
    struct Info {
        s32 m_Width;                                        // 0x00
        s32 m_Height;                                       // 0x04
        nn::gfx::ImageFormat m_ColorFormats[COLOR_COUNT_MAX];  // 0x08
        nn::gfx::ImageFormat m_DepthFormat;                 // 0x28
        bool m_HasColor;                                    // 0x2c: builds the colour buffers
        bool m_HasDepth;                                    // 0x2d: builds the depth buffer
        s32 m_ColorCount;                                   // 0x30
        // Passed on to every buffer's view setup.
        s32 m_ViewKind;                                     // 0x34
        // Per colour buffer; below 2 counts as 1.
        s32 m_MipCounts[COLOR_COUNT_MAX];                   // 0x38
    };

    explicit FrameBuffer(Manager* manager) : m_Manager(manager) {}
    // FAKE: always_inline, so that it is inlined at every use, as in the original.
    __attribute__((always_inline)) ~FrameBuffer() = default;

    /** Builds the buffers `info` describes, in `memory` if given. */
    void initialize(const Info& info, void* memory);

    /** Destroys and frees every buffer. */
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

    /** Makes every colour buffer and the depth buffer the render targets. */
    void setRenderTargets(CommandBuffer& buffer);
    /** Makes colour buffer `index` and the depth buffer the render targets. */
    void setRenderTarget(CommandBuffer& buffer, s32 index);
    /** Recreates every buffer at a new size. */
    void resize(s32 width, s32 height);
    /** Makes the depth view the only render target, if there is one. */
    void setDepthTarget(CommandBuffer& buffer);
    /** Clears the depth buffer to 1 and its stencil to 0. */
    void clearDepthStencil(CommandBuffer& buffer);
    /** Sets the viewport and the scissor rectangle of the frame buffer's size. */
    void setViewport(CommandBuffer& buffer);

    /** Clears the first colour buffer to m_ClearColor and the others to zero. */
    void clearColors(CommandBuffer& buffer);

    /** The depth view the frame buffer is drawn with: the shared buffer's when there is one. */
    nn::gfx::DepthStencilView* getDepthTarget() const {
        nn::gfx::DepthStencilView* target = m_Depth ? m_Depth->m_Targets.get() : nullptr;
        if (m_SharedDepth != nullptr) {
            target = m_SharedDepth->m_Targets.get();
        }
        return target;
    }
    /** The view of `sharedDepth` if there is one, else of `depth`. */
    static nn::gfx::DepthStencilView* SelectDepthTarget(DepthBuffer* depth, DepthBuffer* sharedDepth) {
        nn::gfx::DepthStencilView* target = depth != nullptr ? depth->m_Targets.get() : nullptr;
        if (sharedDepth != nullptr) {
            target = sharedDepth->m_Targets.get();
        }
        return target;
    }
    /** The descriptor slot of colour buffer `index`. */
    nn::gfx::DescriptorSlot getColorSlot(s32 index) const;
    /**
     * The same without getColorSlot's branch weight, for the callers whose block layout does not have it
     * (filters::Silhouette::draw).
     */
    nn::gfx::DescriptorSlot getColorTextureSlot(s32 index) const;
    /** The slot colour buffer `index` is bound as an image with. */
    nn::gfx::DescriptorSlot getColorImageSlot(s32 index) const;
    /** The descriptor slot of the depth buffer the frame buffer is drawn with. */
    nn::gfx::DescriptorSlot getDepthSlot() const;
    /** Makes the target of colour buffer `index`, if it has one, and `depth` the render targets. */
    void setColorTarget(CommandBuffer& buffer, s32 index, const nn::gfx::DepthStencilView* depth) const;
    /** The depth buffer the frame buffer is drawn with. */
    DepthBuffer* getDepthBuffer() const { return m_SharedDepth != nullptr ? m_SharedDepth : m_Depth.get(); }

    Manager* m_Manager;  // 0x00
    // The size of the buffers (gfx::shadow::Shadow sets its viewport to it).
    s32 m_Width = 0;       // 0x08
    s32 m_Height = 0;      // 0x0c
    s32 m_ColorCount = 0;  // 0x10
    f32 m_ClearColor[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // 0x14: what clearColors clears the first colour buffer to
    u8 pad_24[0x28 - 0x24];
    // FAKE: every element spelled out: a default-constructed array is cleared through a loop, which moves a
    // make_unique temporary's stores.
    std::unique_ptr<ColorBuffer> m_Colors[COLOR_COUNT_MAX] = {nullptr, nullptr, nullptr, nullptr,
                                                              nullptr, nullptr, nullptr, nullptr};  // 0x28
    std::unique_ptr<DepthBuffer> m_Depth;                    // 0x68
    // A depth buffer used in place of m_Depth, if set.
    DepthBuffer* m_SharedDepth = nullptr;                    // 0x70
    // The views the colour buffers are drawn through.
    const nn::gfx::ColorTargetView* m_ColorTargets[COLOR_COUNT_MAX];  // 0x78
};
static_assert(sizeof(FrameBuffer) == 0xb8, "FrameBuffer layout");
static_assert(offsetof(FrameBuffer, m_ColorTargets) == 0x78, "FrameBuffer layout");
static_assert(sizeof(FrameBuffer::Info) == 0x58, "FrameBuffer::Info layout");
static_assert(offsetof(FrameBuffer::Info, m_MipCounts) == 0x38, "FrameBuffer::Info layout");

}  // namespace gfx
