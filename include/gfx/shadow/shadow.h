#pragma once

// gfx::shadow::Shadow (RTTI: the lambda `gfx::shadow::Shadow::initialize(int, int, bool, bool,
// bool)::$_0`): a depth map a shadow is drawn into, the light's view of it and the states it is
// drawn with. gfx::DepthShadowObj keeps one per cascade. Member names are invented
// (NAME_PROVENANCE.md).

#include <functional>
#include <memory>

#include "gfx/cam/viewproj.h"
#include "gfx/finalizer.h"
#include "gfx/frame_buffer.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class CommandBuffer;
class Manager;
class Shader;

namespace shadow {

class Shadow : public Finalizer {
public:
    // Inline; gfx::DepthShadowObj's file emits the copy at 0x710091bd18, and the implicit
    // destructor at 0x710091b878.
    explicit Shadow(Manager* manager) : m_Manager(manager) {}

    // Sets the shadow up as number `index` with a `size` x `size` map; `second` adds the second
    // frame buffer (0x71009201e8).
    void initialize(int index, int size, bool second, bool usesAltFormat, bool usesColor);

    // Binds the depth map (of the second frame buffer with `second`) as texture
    // m_GetTextureSlot(m_Index) of the pixel and compute stages (0x7100921304).
    void bindMap(CommandBuffer& buffer, bool second);

    // The constants of m_Params (constant buffer 2 of the vertex and pixel stages; 0x1f0 bytes,
    // not mapped yet).
    struct Params {
        u8 pad_00[0x1f0];
    };

    // Sets up the draw of the map: binds m_Params, the states, clears the map once a frame
    // (always with `clears`) and makes `target`'s depth (with its size as the viewport) or the
    // first frame buffer the render target (0x7100920de0).
    void beginDraw(CommandBuffer& buffer, FrameBuffer* target, bool clears);
    // Sets up the second frame buffer's draw: the states, and as render target `target`'s
    // depth (with its size as the viewport) or the cleared second frame buffer (0x71009210c4).
    void beginSecondDraw(CommandBuffer& buffer, FrameBuffer* target);
    // Sets the viewport and scissor to the size of `target`. Only inlined copies exist.
    void setViewport(CommandBuffer& buffer, const FrameBuffer* target);

    Manager* m_Manager;                         // 0x18
    std::unique_ptr<FrameBuffer> m_FrameBuffers[2];  // 0x20: the second only with initialize's third argument
    // The map was cleared this frame; DepthShadowObj::_drawCommon resets it (provisional name).
    bool m_IsCleared = false;                   // 0x30
    // Set by DepthShadowObj::_drawCommon once the map was drawn or skipped this frame.
    bool m_IsDone = false;                      // 0x31
    u8 pad_32[0x38 - 0x32];
    nn::gfx::BlendState m_BlendState;           // 0x38
    nn::gfx::DepthStencilState m_DepthStencilState;  // 0x60
    u8 pad_7c[0x80 - 0x7c];
    nn::gfx::BlendState m_SecondBlendState;     // 0x80
    nn::gfx::util::ViewportScissorStateHolder<1> m_Viewport;  // 0xa8
    nn::gfx::DescriptorSlot m_SamplerSlot;      // 0xf8
    nn::gfx::Sampler m_Sampler;                 // 0x100
    u8 pad_178[0x200 - 0x178];
    // The shadow's number, which m_GetTextureSlot turns into a texture slot.
    s32 m_Index = 0;                            // 0x200
    // initialize's fourth argument; picks the other image format for the map (provisional name).
    bool m_UsesAltFormat = false;               // 0x204
    // The map is the first colour buffer rather than the depth buffer.
    bool m_UsesColor = false;                   // 0x205
    UniformBuffer m_Params;                     // 0x208
    UniformBuffer m_SecondParams;               // 0x2a8
    std::shared_ptr<Shader> m_Shader;           // 0x348: "filter"
    u8 pad_358[0x380 - 0x358];
    cam::RenderView m_RenderView;               // 0x380: the light's view
    nn::util::Vector4fType m_Vectors[8];        // 0x470
    // The texture slot the map is bound to for a shadow number (by default 8 past it).
    std::function<int(int)> m_GetTextureSlot;   // 0x4f0
    // Set by DepthShadowObj's update; the second makes _drawCommon draw through another path
    // (provisional names).
    bool m_IsUpdated = false;                   // 0x520
    bool m_UsesFilter = false;                  // 0x521
    u8 pad_522[0x530 - 0x522];
};

}  // namespace shadow
}  // namespace gfx
