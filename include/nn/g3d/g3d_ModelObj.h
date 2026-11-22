#pragma once

// Parts of NintendoWare g3d's model runtime (statically linked into main). Only what game code
// uses is here; the offsets are read off the inlined accessors.

#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "types.h"

namespace nn {
namespace g3d {

// A model resource.
class ResModel {
public:
    // The names of the materials, or null.
    const ResDic* GetMaterialDic() const { return m_pMaterialDic; }
    // The index of the material called `name`, or -1 (0x710027151c).
    int FindMaterialIndex(const char* name) const;

private:
    u8 pad_0[0x48];
    const ResDic* m_pMaterialDic;  // 0x48
};

// A model instance: its skeleton, shapes and materials.
class ModelObj {
public:
    const ResModel* GetResource() const { return m_pRes; }
    int GetShapeCount() const { return m_ShapeCount; }
    int GetMaterialCount() const { return m_MaterialCount; }
    const SkeletonObj* GetSkeleton() const { return m_pSkeleton; }
    const ShapeObj* GetShape(int shapeIndex) const { return &m_pShapeArray[shapeIndex]; }
    MaterialObj* GetMaterial(int materialIndex) { return &m_pMaterialArray[materialIndex]; }
    // Whether bone `boneIndex` is visible (one bit per bone).
    bool IsBoneVisible(int boneIndex) const { return (m_pBoneVisArray[static_cast<size_t>(boneIndex) >> 5] >> (boneIndex & 0x1f)) & 1; }

private:
    const ResModel* m_pRes;  // 0x0
    u32* m_pBoneVisArray;    // 0x8
    u32* m_pMatVisArray;     // 0x10
    u8 pad_18[0x30 - 0x18];
    u16 m_ShapeCount;     // 0x30
    u16 m_MaterialCount;  // 0x32
    u8 pad_34[0x38 - 0x34];
    SkeletonObj* m_pSkeleton;       // 0x38
    ShapeObj* m_pShapeArray;        // 0x40
    MaterialObj* m_pMaterialArray;  // 0x48
};

}  // namespace g3d
}  // namespace nn
