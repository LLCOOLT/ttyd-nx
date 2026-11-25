#pragma once

// Parts of NintendoWare g3d's shape runtime (statically linked into main): a shape's resource and
// the shape object of a model. Only what game code uses is here; the offsets are read off the
// inlined accessors.

#include "nn/g3d/g3d_Bounding.h"
#include "types.h"

namespace nn {
namespace g3d {

// A mesh resource of a shape: one level of detail (only the first is used here; the size is not
// known).
class ResMesh {
public:
    int GetSubMeshCount() const { return m_SubMeshCount; }

private:
    u8 pad_0[0x34];
    u16 m_SubMeshCount;  // 0x34
};

// A shape resource (0x60 bytes).
class ResShape {
public:
    int GetMaterialIndex() const { return m_MaterialIndex; }
    // The bone the shape follows.
    int GetBoneIndex() const { return m_BoneIndex; }

    // The number of submeshes of the first mesh (each has a bounding box).
    int GetSubMeshCount() const { return m_pMeshArray->GetSubMeshCount(); }
    // The number of bones that skin each vertex; 0 for a rigid shape.
    int GetVtxSkinCount() const { return m_VtxSkinCount; }

private:
    u8 pad_0[0x18];
    const ResMesh* m_pMeshArray;  // 0x18
    u8 pad_20[0x52 - 0x20];
    u16 m_MaterialIndex;  // 0x52
    u16 m_BoneIndex;      // 0x54
    u8 pad_56[0x5a - 0x56];
    u8 m_VtxSkinCount;  // 0x5a
    u8 pad_5b[0x60 - 0x5b];
};

// A shape instance of a model (0x70 bytes).
class ShapeObj {
public:
    const ResShape* GetResource() const { return m_pRes; }

    // A rigid shape has no skinning.
    bool IsRigidBody() const { return m_pRes->GetVtxSkinCount() == 0; }
    // The bounding sphere of the shape.
    const Sphere* GetBounding() const { return m_pBounding; }
    // The bounding boxes of the submeshes of the first mesh.
    const Aabb* GetSubMeshBoundingArray() const { return m_pSubMeshBounding; }

private:
    const ResShape* m_pRes;  // 0x0
    u8 pad_8[0x38 - 0x8];
    Sphere* m_pBounding;        // 0x38
    Aabb* m_pSubMeshBounding;   // 0x40
    u8 pad_48[0x70 - 0x48];
};

}  // namespace g3d
}  // namespace nn
