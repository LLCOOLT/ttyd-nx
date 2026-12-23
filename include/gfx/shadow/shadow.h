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
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class CommandBuffer;
class Manager;
class Shader;

namespace shadow {

// One edge of a clipped body (0x20 bytes; only its size is known).
struct Edge {
    nn::util::Vector3fType m_Points[2];
};
static_assert(sizeof(Edge) == 0x20, "Edge layout");

class Shadow : public Finalizer {
public:
    // Inline; gfx::DepthShadowObj's file emits the copy at 0x710091bd18, and the implicit
    // destructor at 0x710091b878.
    // FAKE: noinline: main calls it out of line, and clang would inline it.
    __attribute__((noinline)) explicit Shadow(Manager* manager) : m_Manager(manager) {}

    // Sets the shadow up as number `index` with a `size` x `size` map; `second` adds the second
    // frame buffer (0x71009201e8).
    void initialize(int index, int size, bool second, bool usesAltFormat, bool usesColor);

    // Binds the depth map (of the second frame buffer with `second`) as texture
    // m_GetTextureSlot(m_Index) of the pixel and compute stages (0x7100921304).
    void bindMap(CommandBuffer& buffer, bool second);

    // The constants of m_Params (constant buffer 2 of the vertex and pixel stages). Only what
    // initialize writes is mapped; the member names are provisional.
    struct Params {
        Params() {
            nn::util::MatrixStore(&m_Projection, nn::util::MatrixRowMajor4x4f::ConstantIdentity);
            nn::util::MatrixStore(&m_Views[0], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::MatrixStore(&m_Views[1], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::MatrixStore(&m_ViewProjections[0], nn::util::MatrixRowMajor4x4f::ConstantIdentity);
            nn::util::MatrixStore(&m_ViewProjections[1], nn::util::MatrixRowMajor4x4f::ConstantIdentity);
            nn::util::VectorStore(&m_Direction, nn::util::Vector3f::ConstantZero);
        }

        nn::util::FloatColumnMajor4x3 m_Views[2];            // 0x00
        u8 pad_60[0x90 - 0x60];
        nn::util::FloatColumnMajor4x4 m_Projection;          // 0x90
        u8 pad_d0[0x110 - 0xd0];
        nn::util::FloatColumnMajor4x4 m_ViewProjections[2];  // 0x110
        u8 pad_190[0x1d0 - 0x190];
        nn::util::Float3 m_Direction;                        // 0x1d0
        u8 pad_1dc[0x1f0 - 0x1dc];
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
    // Works out the light's view and projection for this frame (a light space perspective
    // shadow map unless the shadow is number 3), the view-projection into `viewProj`, the
    // corners and planes of the light's volume (m_Vectors, m_RenderView), and writes the
    // matrices to m_Params (0x7100920ac4; the argument names are provisional). What
    // DepthShadowObj::calc passes: the camera's view and projection matrices, its eye followed
    // by its direction, the light's direction, the
    // distances the cascades cover (see DepthShadowObj::calc), and its CasterVolume.
    // The label is the older, invented name of the row in data/functions.csv.
    // FAKE: declared with the symbol name of the original as an asm label.
    void calcMatrices(const nn::util::MatrixRowMajor4x3fType& cameraView,
                      const nn::util::MatrixRowMajor4x4fType& cameraProjection, const nn::util::Vector3fType& eye,
                      const nn::util::Vector4fType& lightDir, const f32* range,
                      nn::util::MatrixRowMajor4x4fType* viewProj, bool flag, const void* volume)
        __asm__("_ZN3gfx6shadow6Shadow12calcMatricesERKN2nn4util12Vector3fTypeES6_S6_RKNS3_12Vector4fTypeES6_PNS3_22MatrixRowMajor4x4fTypeEbPKv");

    Manager* m_Manager;                         // 0x18
    std::unique_ptr<FrameBuffer> m_FrameBuffer0;  // 0x20
    std::unique_ptr<FrameBuffer> m_FrameBuffer1;  // 0x28: only with initialize's third argument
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
    u8 pad_178[0x180 - 0x178];
    // The light's view and projection; initialize makes both the identity (provisional names).
    nn::util::MatrixRowMajor4x3fType m_View;        // 0x180
    nn::util::MatrixRowMajor4x4fType m_Projection;  // 0x1c0
    // The shadow's number, which m_GetTextureSlot turns into a texture slot.
    s32 m_Index = 0;                            // 0x200
    // initialize's fourth argument; picks the other image format for the map (provisional name).
    bool m_UsesAltFormat = false;               // 0x204
    // The map is the first colour buffer rather than the depth buffer.
    bool m_UsesColor = false;                   // 0x205
    UniformBuffer m_Params;                     // 0x208
    UniformBuffer m_SecondParams;               // 0x2a8
    std::shared_ptr<Shader> m_Shader;           // 0x348: "filter"
    u8 pad_358[0x370 - 0x358];
    // Set by DepthShadowObj before calcMatrices, which writes it to m_SecondParams (provisional
    // name).
    nn::util::Vector4fType m_SecondValue;       // 0x370
    cam::RenderView m_RenderView;               // 0x380: the light's view
    nn::util::Vector3fType m_Vectors[8];        // 0x470: zero after initialize
    // The texture slot the map is bound to for a shadow number (by default 8 past it).
    std::function<int(int)> m_GetTextureSlot;   // 0x4f0
    // Set by DepthShadowObj's update; the second makes _drawCommon draw through another path
    // (provisional names).
    bool m_IsUpdated = false;                   // 0x520
    bool m_UsesFilter = false;                  // 0x521
    u8 pad_522[0x530 - 0x522];
};
static_assert(sizeof(Shadow) == 0x530, "Shadow layout");
static_assert(offsetof(Shadow, m_Manager) == 0x18, "Shadow layout");
static_assert(offsetof(Shadow, m_Viewport) == 0xa8, "Shadow layout");
static_assert(offsetof(Shadow, m_SecondParams) == 0x2a8, "Shadow layout");
static_assert(offsetof(Shadow, m_UsesFilter) == 0x521, "Shadow layout");
static_assert(offsetof(Shadow::Params, m_Direction) == 0x1d0, "Shadow::Params layout");

}  // namespace shadow
}  // namespace gfx
