#pragma once

// Parts of NintendoWare g3d's shape runtime (linked into the game): a shape's resource and the shape
// object of a model. Only what game code uses is here; the offsets are read off the inlined accessors.

#include "nn/g3d/g3d_Bounding.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_CommandBuffer.h"
#include "types.h"

namespace nn {
namespace g3d {

/**
 * A mesh resource of a shape: one level of detail (only the first is used here; the size is not
 * known).
 */
class ResMesh {
public:
    int GetSubMeshCount() const { return m_SubMeshCount; }
    /** Draws submeshes [`submeshIndex`, +`submeshCount`) of the mesh, `instanceCount` times. */
    void Draw(nn::gfx::CommandBuffer* commandBuffer, int submeshIndex, int submeshCount, int instanceCount) const;
    /**
     * Draws submeshes [`submeshIndex`, +`submeshCount`) of the mesh, `instanceCount` times starting
     * at `baseInstance`.
     */
    void Draw(nn::gfx::CommandBuffer* commandBuffer, int submeshIndex, int submeshCount, int instanceCount,
              int baseInstance) const;

    /** The number of indices of the mesh. */
    u32 GetIndexCount() const { return m_IndexCount; }

private:
    u8 pad_0[0x2c];
    u32 m_IndexCount;    // 0x2c
    u8 pad_30[0x34 - 0x30];
    u16 m_SubMeshCount;  // 0x34
};

/** A vertex attribute of a vertex resource (0x10 bytes). */
class ResVertexAttr {
public:
    const char* GetName() const { return m_pName->chars; }
    nn::gfx::AttributeFormat GetFormat() const { return static_cast<nn::gfx::AttributeFormat>(m_Format); }
    /** The attribute's place in an element of its buffer. */
    int GetOffset() const { return m_Offset; }
    int GetBufferIndex() const { return m_BufferIndex; }

private:
    const nn::util::BinString* m_pName;  // 0x00
    u32 m_Format;                        // 0x08
    u16 m_Offset;                        // 0x0c
    u8 m_BufferIndex;                    // 0x0e
    u8 pad_f[0x10 - 0x0f];
};
static_assert(sizeof(ResVertexAttr) == 0x10, "ResVertexAttr layout");

/** A vertex resource: the attributes and buffers of a shape's vertices. */
class ResVertex {
public:
    /** The index of the attribute called `name`, or -1. */
    int FindVertexAttrIndex(const char* name) const {
        return m_pVertexAttrDic != nullptr
                   ? m_pVertexAttrDic->FindIndex(std::string_view(name, name != nullptr ? std::strlen(name) : 0))
                   : -1;
    }
    const ResVertexAttr* GetVertexAttr(int attrIndex) const { return &m_pVertexAttrArray[attrIndex]; }
    const nn::gfx::Buffer* GetVertexBuffer(int bufferIndex) const { return m_pVertexBufferArray[bufferIndex]; }
    size_t GetVertexBufferSize(int bufferIndex) const { return m_pVertexBufferInfoArray[bufferIndex].m_Size; }
    ptrdiff_t GetVertexBufferStride(int bufferIndex) const { return m_pVertexBufferStateArray[bufferIndex].m_Stride; }

private:
    /** The size and the stride of a buffer, 0x10 bytes each. */
    struct BufferInfo {
        u32 m_Size;
        u8 pad_4[0x10 - 0x4];
    };
    struct BufferState {
        s32 m_Stride;
        u8 pad_4[0x10 - 0x4];
    };

    u8 pad_0[0x8];
    const ResVertexAttr* m_pVertexAttrArray;  // 0x08
    const nn::util::ResDic* m_pVertexAttrDic;  // 0x10
    u8 pad_18[0x28 - 0x18];
    const nn::gfx::Buffer* const* m_pVertexBufferArray;  // 0x28
    const BufferInfo* m_pVertexBufferInfoArray;           // 0x30
    const BufferState* m_pVertexBufferStateArray;         // 0x38
};
static_assert(sizeof(ResVertex) == 0x40, "ResVertex layout");

/** A shape resource (0x60 bytes). */
class ResShape {
public:
    const ResVertex* GetVertex() const { return m_pVertex; }
    const char* GetName() const { return m_pName->chars; }
    int GetMaterialIndex() const { return m_MaterialIndex; }
    /** The bone the shape follows. */
    int GetBoneIndex() const { return m_BoneIndex; }

    /** The number of submeshes of the first mesh (each has a bounding box). */
    int GetSubMeshCount() const { return m_pMeshArray->GetSubMeshCount(); }
    /** Level of detail `meshIndex` (0x38 bytes each). */
    const ResMesh* GetMesh(int meshIndex) const { return &m_pMeshArray[meshIndex]; }
    /** The number of bones that skin each vertex; 0 for a rigid shape. */
    int GetVtxSkinCount() const { return m_VtxSkinCount; }
    /** The number of meshes (levels of detail). */
    int GetMeshCount() const { return m_MeshCount; }

private:
    u8 pad_0[0x8];
    const nn::util::BinString* m_pName;  // 0x08
    const ResVertex* m_pVertex;          // 0x10
    const ResMesh* m_pMeshArray;  // 0x18
    u8 pad_20[0x52 - 0x20];
    u16 m_MaterialIndex;  // 0x52
    u16 m_BoneIndex;      // 0x54
    u8 pad_56[0x5a - 0x56];
    u8 m_VtxSkinCount;  // 0x5a
    u8 m_MeshCount;     // 0x5b
    u8 pad_5c[0x60 - 0x5c];
};
static_assert(sizeof(ResShape) == 0x60, "ResShape layout");

class ViewVolume;

/**
 * A run of submeshes of a shape (0x14 bytes), as ShapeObj::MakeSubMeshRange walks them. Its first
 * value is 0 and its second -1 when a walk starts.
 */
struct SubMeshRange {
    s32 m_Next = 0;   // 0x00: the submesh the next step starts at
    s32 reserved_04 = -1;  // 0x04
    s32 m_Start = 0;  // 0x08: the first submesh of the run
    s32 m_Count = 0;  // 0x0c: the submeshes of the run
    s32 reserved_10 = 0;  // 0x10
};
static_assert(sizeof(SubMeshRange) == 0x14, "SubMeshRange layout");
static_assert(offsetof(SubMeshRange, m_Count) == 0xc, "SubMeshRange layout");

/** A shape instance of a model (0x70 bytes). */
class ShapeObj {
public:
    const ResShape* GetResource() const { return m_pRes; }

    /** A rigid shape has no skinning. */
    bool IsRigidBody() const { return m_pRes->GetVtxSkinCount() == 0; }
    /** The bounding sphere of the shape. */
    const Sphere* GetBounding() const { return m_pBounding; }
    /** The bounding boxes of the submeshes of the first mesh. */
    const Aabb* GetSubMeshBoundingArray() const { return m_pSubMeshBounding; }
    /** The submesh count of the shape's first mesh. */
    int GetSubMeshCount() const { return m_pRes->GetSubMeshCount(); }
    static const u8 BLOCK_BUFFER_VALID = 0x1;
    bool IsBlockBufferValid() const { return (m_Flag & BLOCK_BUFFER_VALID) != 0; }
    /** The shape block of calculation buffer `bufferIndex`, or null without one. */
    const nn::gfx::Buffer* GetShapeBlock(int bufferIndex) const {
        return m_pShapeBlockArray != nullptr ? &m_pShapeBlockArray[bufferIndex] : nullptr;
    }
    /** The alignment of the shape blocks. */
    size_t GetBlockBufferAlignment(nn::gfx::Device* device) const;
    /**
     * Moves `range` to the next run of submeshes of level `lodLevel` that `volume` sees; false at
     * the end (the SDK's name is not known, this one is provisional).
     */
    bool MakeSubMeshRange(SubMeshRange* range, const ViewVolume& volume, int lodLevel) const;
    /**
     * Works out the bounding sphere of the shape from the skeleton's world matrices (the SDK's name is not
     * known, this one is provisional).
     */
    void CalculateBounding(const SkeletonObj* skeleton, int lodLevel);
    /** The same for the bounding boxes of the submeshes of level `lodLevel` (name invented). */
    void CalculateSubMeshBounding(const SkeletonObj* skeleton, int lodLevel);
    void ClearBlendWeights();

private:
    const ResShape* m_pRes;  // 0x0
    u8 m_Flag;  // 0x8: BLOCK_BUFFER_VALID once the shape block buffers are set up
    u8 pad_9[0x20 - 0x9];
    nn::gfx::Buffer* m_pShapeBlockArray;  // 0x20: one per calculation buffer
    u8 pad_28[0x38 - 0x28];
    Sphere* m_pBounding;        // 0x38
    Aabb* m_pSubMeshBounding;   // 0x40
    u8 pad_48[0x70 - 0x48];
};
static_assert(sizeof(ShapeObj) == 0x70, "ShapeObj layout");

}  // namespace g3d
}  // namespace nn
