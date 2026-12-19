#pragma once

// gfx::models::FillObj (RTTI; derived from gfx::ModelObj): a model object that fills the screen
// with one colour, drawn with the "final" archive's "fill" shader from a GPU memory of its own
// ("Pool_FillObj"). Member names are invented (NAME_PROVENANCE.md).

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

class FillObj : public ModelObj {
public:
    // Not decompiled yet (0x7100271618); `name` is the object's, "<noname>" for null.
    FillObj(Manager* manager, SceneObj* scene, const char* const& name);
    ~FillObj() override;  // 0x7100271ccc
    void calcWorld() override {}  // 0x7100271eb4
    bool collect(element::Manager& manager, CollectType type) const override;  // 0x7100272080
    // Drawn with blending, never opaque.
    u32 getDrawFlags() const override { return 2; }  // 0x7100272178
    void calc() override {}  // 0x7100271eac
    // Draws the full-screen quad in the fill colour (0x7100271eb8).
    void draw(CommandBuffer& buffer) override;

    u8 pad_5d0[0x5d8 - 0x5d0];
    u8 m_VertexStateMemory[0x48];               // 0x5d8: given to m_VertexState
    nn::gfx::VertexState m_VertexState;         // 0x620
    u8 m_BlendStateMemory[0x8];                 // 0x640: given to m_BlendState
    nn::gfx::BlendState m_BlendState;           // 0x648
    nn::gfx::DepthStencilState m_DepthStencilState;  // 0x670
    nn::gfx::RasterizerState m_RasterizerState;      // 0x68c
    u8 pad_6bc[0x6c0 - 0x6bc];
    UniformBuffer m_ConstantBuffer;             // 0x6c0
    nn::gfx::Buffer m_IndexBuffer;              // 0x760: the quad's four indices
    nn::util::Color4f m_Color;                  // 0x7b0: black until set
    u32 m_Unk7c0;                               // 0x7c0: cleared by the constructor; its use is not traced
    u8 pad_7c4[0x7c8 - 0x7c4];
    std::shared_ptr<Shader> m_Shader;           // 0x7c8
    GpuMemory* m_Memory;                        // 0x7d8
};

}  // namespace models
}  // namespace gfx
