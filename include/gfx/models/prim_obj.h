#pragma once

// gfx::models::PrimObj and gfx::models::PrimMaskObj (RTTI; both derived from gfx::ModelObj): a
// model built from primitives the game gives it (coloured, optionally textured vertices), and
// the mask its triangles draw into the stencil. Both are in one file: PrimMaskObj's collect
// lambda is $_1 after PrimObj's $_0. Member names are invented (NAME_PROVENANCE.md).

#include <cstring>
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

// Vertex state and the work memory it is given (same pattern as FillObj's StateWithMemory).
struct VertexStateWithMemory {
    u8 m_Memory[0x48];
    nn::gfx::VertexState m_State;
};

class PrimObj : public ModelObj {
public:
    // One vertex as the game sets it (0x30 bytes; 0x24 bytes in the vertex buffer).
    struct Vertex {
        nn::util::Vector3fType m_Position;  // 0x00
        nn::util::Vector2fType m_TexCoord;  // 0x10
        u8 pad_18[0x20 - 0x18];
        nn::util::Vector4fType m_Color;     // 0x20: replaced by a cycling hue in rainbow mode

        // FAKE: a copy constructor that takes the tail's address before the position and the
        // texture coordinate are copied. In vector growth the newest use of the new buffer is then
        // the texture coordinate's store, so the inliner's SimplifyCFG drops libc++'s `cap != 0 ?
        // allocate : nullptr` test as main does. The move constructor stays trivial, so growth
        // still moves the old elements by memcpy.
        Vertex() = default;
        Vertex(Vertex&&) = default;
        Vertex& operator=(const Vertex&) = default;
        Vertex(const Vertex& other) {
            u8* rest = pad_18;
            m_Position = other.m_Position;
            m_TexCoord = other.m_TexCoord;
            std::memcpy(rest, other.pad_18, sizeof(pad_18) + sizeof(m_Color));
        }
    };
    // One triangle of the mask (0x30 bytes).
    struct Triangle {
        nn::util::Vector3fType m_Positions[3];
    };

    // What a PrimObj is created from: the vertex count, the line width, the flags copied to the
    // members of the same names (a PrimMaskObj is made with m_HasMask) and the topology.
    // The name comes from ModelObj::InitArg (0x00).
    struct CreateArg : ModelObj::InitArg {
        s32 m_VertexCount;         // 0x08
        f32 m_LineWidth;           // 0x0c
        bool m_IsRainbow;          // 0x10
        bool m_UsesTexture;        // 0x11
        bool m_UseSrgb;            // 0x12: the shader's "use_srgb" option
        bool m_HasMask;            // 0x13
        s32 m_PrimitiveTopology;   // 0x14
    };

    // Creates the vertex buffer, the "ui"/"prim" shader and, with m_HasMask, the mask in the
    // world's scene (0x710094d570).
    PrimObj(Manager& manager, SceneObj* scene, const CreateArg& arg);
    // Initializes the vertex buffer and vertex state (name invented; inlined into the constructor,
    // as FillObj::initializeStates).
    void initializeStates();
    // Adds a white vertex at `position` to m_Vertices (0x710094f190).
    void addVertex(nn::util::Vector3fType position);
    // Rebuilds the mask from the vertices (0x710094e940; the name is a
    // guess from the scissor game, which calls it once its loop is closed).
    void updateMask();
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

    bool m_Reserved;                     // 0x5d0: cleared by ModelObj's constructor; nothing else reads it (as BatchObj)
    u8 pad_5d1[0x5d8 - 0x5d1];
    VertexStateWithMemory m_VertexState;  // 0x5d8: the state is at 0x620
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
    bool m_UseSrgb;                      // 0x7a9
    u8 pad_7aa[0x7b0 - 0x7aa];
    std::vector<Triangle> m_MaskTriangles;  // 0x7b0
    PrimMaskObj* m_Mask;                 // 0x7c8
};
static_assert(sizeof(PrimObj) == 0x7d0, "PrimObj layout");
static_assert(offsetof(PrimObj, m_VertexState) == 0x5d8, "PrimObj layout");
static_assert(offsetof(PrimObj, m_VertexCount) == 0x798, "PrimObj layout");
static_assert(offsetof(PrimObj, m_Mask) == 0x7c8, "PrimObj layout");
static_assert(sizeof(PrimObj::Vertex) == 0x30, "PrimObj::Vertex layout");
static_assert(offsetof(PrimObj::Vertex, m_Color) == 0x20, "PrimObj::Vertex layout");
static_assert(sizeof(PrimObj::Triangle) == 0x30, "PrimObj::Triangle layout");
static_assert(sizeof(PrimObj::CreateArg) == 0x18, "PrimObj::CreateArg layout");
static_assert(offsetof(PrimObj::CreateArg, m_VertexCount) == 0x8, "PrimObj::CreateArg layout");
static_assert(offsetof(PrimObj::CreateArg, m_PrimitiveTopology) == 0x14, "PrimObj::CreateArg layout");

class PrimMaskObj : public ModelObj {
public:
    // The mask of the owner's triangles in `scene` (inlined into PrimObj's constructor).
    PrimMaskObj(Manager* manager, SceneObj* scene, const char* name, s32 vertexCount, PrimObj* owner);
    ~PrimMaskObj() override;  // 0x710094f068
    // Writes the owner's mask triangles to the vertex buffer (0x710094f1e0).
    void calcWorld() override;
    // Adds one stencil element of shader type 13 for collect type 9 (0x710094f3ac).
    bool collect(element::Manager& manager, CollectType type) const override;
    void calc() override {}  // 0x710094f1d8
    void draw(CommandBuffer& buffer) override;  // 0x710094f2c0

    bool m_Reserved;                     // 0x5d0: cleared by ModelObj's constructor; nothing else reads it (as BatchObj)
    u8 pad_5d1[0x5d8 - 0x5d1];
    VertexStateWithMemory m_VertexState;  // 0x5d8: the state is at 0x620
    UniformBuffer m_VertexBuffer;        // 0x640
    std::shared_ptr<Shader> m_Shader;    // 0x6e0
    GpuMemory* m_Memory;                 // 0x6f0
    s32 m_VertexCount;                   // 0x6f8: the owner's
    u8 pad_6fc[0x700 - 0x6fc];
    PrimObj* m_Owner;                    // 0x700
};
static_assert(sizeof(PrimMaskObj) == 0x710, "PrimMaskObj layout");
static_assert(offsetof(PrimMaskObj, m_VertexState) == 0x5d8, "PrimMaskObj layout");
static_assert(offsetof(PrimMaskObj, m_Owner) == 0x700, "PrimMaskObj layout");

}  // namespace models
}  // namespace gfx
