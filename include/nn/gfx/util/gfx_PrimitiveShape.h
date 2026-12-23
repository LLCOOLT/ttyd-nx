#pragma once

// nn::gfx::util primitive shapes from the NintendoSDK (statically linked into main): the vertex and
// index data of a simple solid, written into buffers the caller made. Only what the game's code
// calls is declared; the member names are invented (NAME_PROVENANCE.md).

#include "nn/gfx/gfx_Enum.h"
#include "types.h"

namespace nn {
namespace gfx {
namespace util {

// What a vertex of a shape holds, in this order: the position, the normal, the texture coordinates.
enum PrimitiveShapeFormat {
    PrimitiveShapeFormat_Pos = 1 << 0,     // 12 bytes
};

class PrimitiveShape {
public:
    virtual ~PrimitiveShape();  // 0x710017cf34 (the complete destructor does nothing)

    // The bytes of one vertex (0x710017cf38).
    ptrdiff_t GetVertexStride() const;
    // The bytes the vertices (0x710017cf64) and the indices (0x710017cf6c) take.
    ptrdiff_t GetVertexBufferSize() const;
    ptrdiff_t GetIndexBufferSize() const;
    // The topology (0x710017cf74), the index format (0x710017cf7c) and the index count
    // (0x710017cf84).
    PrimitiveTopology GetPrimitiveTopology() const;
    IndexFormat GetIndexFormat() const;
    int GetIndexCount() const;
    // Writes the vertices and the indices into the memory of the buffers (calls slot 2,
    // 0x710017cf8c).
    void Calculate(void* vertices, ptrdiff_t vertexSize, void* indices, ptrdiff_t indexSize);

private:
    u8 m_Reserved[0x38];  // 0x08: the format, the counts and the buffers' sizes
};
static_assert(sizeof(PrimitiveShape) == 0x40, "PrimitiveShape layout");

// A cone of `divCount` slices, apex up, base closed (0x710017cf98 builds one, 0x48 bytes).
class ConeShape : public PrimitiveShape {
public:
    ConeShape(PrimitiveShapeFormat format, PrimitiveTopology topology, s32 divCount);  // 0x710017cf98
    ~ConeShape() override;                                                            // 0x710017d018

private:
    s32 m_DivCount;  // 0x40
};
static_assert(sizeof(ConeShape) == 0x48, "ConeShape layout");

}  // namespace util
}  // namespace gfx
}  // namespace nn
