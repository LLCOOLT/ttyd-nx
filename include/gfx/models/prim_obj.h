#pragma once

// gfx::models::PrimObj and gfx::models::PrimMaskObj (RTTI; both derived from gfx::ModelObj): a
// model built from primitives the game gives it (coloured, optionally textured vertices), and
// the mask its triangles draw into the stencil. Both are in one file: PrimMaskObj's collect
// lambda is $_1 after PrimObj's $_0. Member names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <vector>

#include "gfx/model_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

struct GpuMemory;

namespace models {

class PrimMaskObj;

class PrimObj : public ModelObj {
public:
    // One vertex as the game sets it (0x30 bytes; 0x24 bytes in the vertex buffer).
    struct Vertex {
        nn::util::Vector3fType m_Position;  // 0x00
        f32 m_TexCoord[2];                  // 0x10
        u8 pad_18[0x20 - 0x18];
        nn::util::Vector4fType m_Color;     // 0x20: replaced by a cycling hue in rainbow mode
    };
    // One triangle of the mask (0x30 bytes).
    struct Triangle {
        nn::util::Vector3fType m_Positions[3];
    };

    ~PrimObj() override;  // 0x710094e120
    // Destroys the mask with the model (0x710094e304).
    bool destroy() override;
    // Writes the vertices to the vertex buffer (0x710094e374).
    void calcWorld() override;
    // Adds one element that draws the model (0x710094e6e4).
    bool collect(element::Manager& manager, CollectType type) const override;
    // Drawn with blending (0x710094f46c).
    u32 getDrawFlags() const override { return 2; }
    void calc() override {}  // 0x710094e36c
    // Draws the vertices with the topology and line width set (0x710094e58c).
    void draw(CommandBuffer& buffer) override;

    u8 pad_5d0[0x620 - 0x5d0];
    nn::gfx::VertexState m_VertexState;  // 0x620
    UniformBuffer m_VertexBuffer;        // 0x640: double-buffered vertices
    std::shared_ptr<Shader> m_Shader;    // 0x6e0
    GpuMemory* m_Memory;                 // 0x6f0
    nn::gfx::DescriptorSlot m_TextureSlot;  // 0x6f8
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x700
    nn::gfx::Sampler m_Sampler;          // 0x708
    std::vector<Vertex> m_Vertices;      // 0x780
    s32 m_VertexCount;                   // 0x798: at most the size of m_Vertices is drawn
    f32 m_LineWidth;                     // 0x79c
    bool m_IsRainbow;                    // 0x7a0
    u8 pad_7a1[0x7a4 - 0x7a1];
    s32 m_PrimitiveTopology;             // 0x7a4
    bool m_UsesTexture;                  // 0x7a8
    u8 pad_7a9[0x7b0 - 0x7a9];
    std::vector<Triangle> m_MaskTriangles;  // 0x7b0
    PrimMaskObj* m_Mask;                 // 0x7c8
};

class PrimMaskObj : public ModelObj {
public:
    ~PrimMaskObj() override;  // 0x710094f068
    // Writes the owner's mask triangles to the vertex buffer (0x710094f1e0).
    void calcWorld() override;
    // Adds one stencil element of shader type 13 for collect type 9 (0x710094f3ac).
    bool collect(element::Manager& manager, CollectType type) const override;
    void calc() override {}  // 0x710094f1d8
    void draw(CommandBuffer& buffer) override;  // 0x710094f2c0

    u8 pad_5d0[0x620 - 0x5d0];
    nn::gfx::VertexState m_VertexState;  // 0x620
    UniformBuffer m_VertexBuffer;        // 0x640
    std::shared_ptr<Shader> m_Shader;    // 0x6e0
    GpuMemory* m_Memory;                 // 0x6f0
    u8 pad_6f8[0x700 - 0x6f8];
    PrimObj* m_Owner;                    // 0x700
};

}  // namespace models
}  // namespace gfx
