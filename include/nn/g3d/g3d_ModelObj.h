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
    int GetShapeCount() const { return m_ShapeCount; }
    const ResSkeleton* GetSkeleton() const { return m_pSkeleton; }
    const ResShape* GetShape(int shapeIndex) const { return &m_pShapeArray[shapeIndex]; }
    const ResMaterial* GetMaterial(int materialIndex) const { return &m_pMaterialArray[materialIndex]; }

private:
    u8 pad_0[0x18];
    const ResSkeleton* m_pSkeleton;  // 0x18
    u8 pad_20[0x28 - 0x20];
    ResShape* m_pShapeArray;  // 0x28
    u8 pad_30[0x38 - 0x30];
    ResMaterial* m_pMaterialArray;  // 0x38
    u8 pad_40[0x48 - 0x40];
    const ResDic* m_pMaterialDic;  // 0x48
    u8 pad_50[0x6a - 0x50];
    u16 m_ShapeCount;  // 0x6a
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
    // Whether material `materialIndex` is visible (one bit per material).
    bool IsMatVisible(int materialIndex) const { return (m_pMatVisArray[static_cast<size_t>(materialIndex) >> 5] >> (materialIndex & 0x1f)) & 1; }
    // Computes the skeleton's, the materials' and the shapes' buffers `bufferIndex`
    // (0x71001ec5c8, 0x71001ec850, 0x71001ec77c), then the view-dependent ones of view
    // `viewIndex` (0x71001ec5d0).
    void CalculateSkeleton(int bufferIndex);
    void CalculateMaterial(int bufferIndex);
    void CalculateShape(int bufferIndex);
    void CalculateView(int viewIndex, const nn::util::MatrixRowMajor4x3fType& cameraMtx, int bufferIndex);
    // Whether bone `boneIndex` is visible (one bit per bone).
    bool IsBoneVisible(int boneIndex) const { return (m_pBoneVisArray[static_cast<size_t>(boneIndex) >> 5] >> (boneIndex & 0x1f)) & 1; }
    // Shows or hides bone `boneIndex`; the callback hears of a change.
    void SetBoneVisibility(int boneIndex, bool visible) {
        u32& word = m_pBoneVisArray[boneIndex >> 5];
        u32 bit = 1u << boneIndex;
        bool wasVisible = (word & bit) != 0;
        word = (word & ~bit) | (static_cast<u32>(visible) << boneIndex);
        if (m_pBoneVisibilityCallback != nullptr && wasVisible != visible) {
            m_pBoneVisibilityCallback(this, boneIndex, visible);
        }
    }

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
    u8 pad_50[0x78 - 0x50];
    // Called when a bone is shown or hidden.
    void (*m_pBoneVisibilityCallback)(ModelObj* model, int boneIndex, bool visible);  // 0x78
};

}  // namespace g3d
}  // namespace nn
