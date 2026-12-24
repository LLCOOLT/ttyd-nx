#pragma once

// gfx::models::FillObj: a model object that fills the screen with one colour, drawn with the "final"
// archive's "fill" shader from a GPU memory of its own ("Pool_FillObj"). Member names are invented.

#include <memory>

#include "gfx/command_buffer.h"
#include "gfx/model_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_Color.h"
#include "types.h"

namespace gfx {
namespace models {

/** A state and the work memory it is given. */
template <class State, size_t MemorySize>
struct StateWithMemory {
    u8 m_Memory[MemorySize];
    State m_State;
};

/** Fills the screen with one colour. */
class FillObj : public ModelObj {
public:
    /** Makes the fill, called `name` ("<noname>" for null). */
    FillObj(Manager* manager, SceneObj* scene, const char* const& name);
    ~FillObj() override;
    void calcWorld() override {}
    bool collect(element::Manager& manager, CollectType type) const override;
    /** The quad has two triangles. */
    u32 getTriangleCount() const override { return 2; }
    void calc() override {}
    /** Draws the full-screen quad in the fill colour. */
    void draw(CommandBuffer& buffer) override;

    /** Creates the render states and fills the buffers from m_Memory. */
    void initializeStates();

    u8 pad_5d0[0x5d8 - 0x5d0];
    StateWithMemory<nn::gfx::VertexState, 0x48> m_VertexState;  // 0x5d8: the state is at 0x620
    StateWithMemory<nn::gfx::BlendState, 0x8> m_BlendState;     // 0x640: the state is at 0x648
    nn::gfx::DepthStencilState m_DepthStencilState;  // 0x670
    nn::gfx::RasterizerState m_RasterizerState;      // 0x68c
    u8 pad_6bc[0x6c0 - 0x6bc];
    UniformBuffer m_ConstantBuffer;             // 0x6c0
    nn::gfx::Buffer m_IndexBuffer;              // 0x760: the quad's four indices
    nn::util::Color4f m_Color;                  // 0x7b0: black until set
    u32 reserved_7c0;                               // 0x7c0: cleared by the constructor; its use is unknown
    u8 pad_7c4[0x7c8 - 0x7c4];
    std::shared_ptr<Shader> m_Shader;           // 0x7c8
    GpuMemory* m_Memory;                        // 0x7d8
};
static_assert(sizeof(FillObj) == 0x7e0, "FillObj layout");
static_assert(offsetof(FillObj, m_VertexState) == 0x5d8, "FillObj layout");
static_assert(offsetof(FillObj, m_Memory) == 0x7d8, "FillObj layout");

}  // namespace models
}  // namespace gfx
