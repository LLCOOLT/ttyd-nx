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

    // The model's name (its characters follow a 16-bit length).
    const char* GetName() const { return m_pName->chars; }

private:
    u8 pad_0[0x8];
    const nn::util::BinString* m_pName;  // 0x08
    u8 pad_10[0x18 - 0x10];
    const ResSkeleton* m_pSkeleton;  // 0x18
    u8 pad_20[0x28 - 0x20];
    ResShape* m_pShapeArray;  // 0x28
    u8 pad_30[0x38 - 0x30];
    ResMaterial* m_pMaterialArray;  // 0x38
    u8 pad_40[0x48 - 0x40];
    const ResDic* m_pMaterialDic;  // 0x48
    u8 pad_50[0x6a - 0x50];
    u16 m_ShapeCount;  // 0x6a
    u16 m_MaterialCount;  // 0x6c
    u8 pad_6e[0x78 - 0x6e];

public:
    int GetMaterialCount() const { return m_MaterialCount; }
};
static_assert(sizeof(ResModel) == 0x78, "ResModel size");

// A model instance: its skeleton, shapes and materials.
class ModelObj {
public:
    // What a model object is set up from: the resource, the buffering counts and the work
    // memory blocks CalculateMemorySize lays out (0x168 bytes; inlined defaults).
    class InitializeArgument {
    public:
        // One block of the work memory.
        struct MemoryBlock {
            size_t m_Size = 0;       // 0x00
            size_t m_Alignment = 8;  // 0x08
            void* m_Ptr = nullptr;   // 0x10
            ptrdiff_t m_Offset = -1; // 0x18
        };

        explicit InitializeArgument(const ResModel* res) : m_pResModel(res) {}

        void SetViewCount(int count) { m_ViewCount = count; }
        void SetSkeletonBufferingCount(int count) { m_SkeletonBufferingCount = count; }
        void SetShapeBufferingCount(int count) { m_ShapeBufferingCount = count; }
        void SetMaterialBufferingCount(int count) { m_MaterialBufferingCount = count; }
        void SetLodCount(int count) { m_LodCount = count; }
        void SetBoundingEnabled(bool enabled) { m_IsBoundingEnabled = enabled; }
        // Lays out the work memory of the object (0x71001eb4f4).
        void CalculateMemorySize();
        size_t GetWorkMemorySize() const { return m_WorkMemorySize; }

    private:
        const ResModel* m_pResModel;          // 0x00
        void* m_pSkeleton = nullptr;          // 0x08
        int m_ViewCount = 1;                  // 0x10
        int m_SkeletonBufferingCount = 1;     // 0x14
        int m_ShapeBufferingCount = 1;        // 0x18
        int m_MaterialBufferingCount = 1;     // 0x1c
        int m_LodCount = 1;                   // 0x20
        void* m_pUserPtr = nullptr;           // 0x28
        bool m_IsBoundingEnabled = false;     // 0x30
        size_t m_WorkMemorySize = 0;          // 0x38
        void* m_pBuffer = nullptr;            // 0x40
        MemoryBlock m_MemoryBlock[9];         // 0x48
    };

    // Builds the object in `buffer` (the work memory `arg` laid out) (0x71001eb890).
    bool Initialize(const InitializeArgument& arg, void* buffer, size_t bufferSize);
    // The size and alignment of the GPU buffers of the object (0x71001ec0a0, 0x71001ebfa4).
    size_t CalculateBlockBufferSize(nn::gfx::Device* device);
    size_t GetBlockBufferAlignment(nn::gfx::Device* device) const;
    // Places the GPU buffers at `offset` of `pool` (0x71001ec1d0) and drops them (0x71001ec3a8).
    void SetupBlockBuffer(nn::gfx::Device* device, nn::gfx::MemoryPool* pool, ptrdiff_t offset, size_t size);
    void CleanupBlockBuffer(nn::gfx::Device* device);
    // The work memory Initialize was given.
    void* GetBufferPtr() const { return m_pBufferPtr; }

    const ResModel* GetResource() const { return m_pRes; }
    int GetShapeCount() const { return m_ShapeCount; }
    int GetMaterialCount() const { return m_MaterialCount; }
    const SkeletonObj* GetSkeleton() const { return m_pSkeleton; }
    SkeletonObj* GetSkeleton() { return m_pSkeleton; }
    const ShapeObj* GetShape(int shapeIndex) const { return &m_pShapeArray[shapeIndex]; }
    ShapeObj* GetShape(int shapeIndex) { return &m_pShapeArray[shapeIndex]; }
    // The sphere around the shapes' bounding spheres, as the shapes' calculation leaves it.
    Sphere* GetBounding() const { return m_pBounding; }
    MaterialObj* GetMaterial(int materialIndex) { return &m_pMaterialArray[materialIndex]; }
    // The material called `name`, or null (0x7100253390; out of line in the game's code).
    MaterialObj* FindMaterial(const char* name);
    // Whether material `materialIndex` is visible (one bit per material).
    bool IsMatVisible(int materialIndex) const { return (m_pMatVisArray[static_cast<size_t>(materialIndex) >> 5] >> (materialIndex & 0x1f)) & 1; }
    // Computes the skeleton's, the materials' and the shapes' buffers `bufferIndex`
    // (0x71001ec5c8, 0x71001ec850, 0x71001ec77c), then the view-dependent ones of view
    // `viewIndex` (0x71001ec5d0).
    void CalculateSkeleton(int bufferIndex);
    // Computes the world matrices of the skeleton from `baseMtx` (0x71001ec480).
    void CalculateWorld(const nn::util::MatrixRowMajor4x3fType& baseMtx);
    // Works out the bounding sphere of the model from its shapes' (0x71001ec488).
    void CalculateBounding(int viewIndex);
    void CalculateMaterial(int bufferIndex);
    void CalculateShape(int bufferIndex);
    void CalculateView(int viewIndex, const nn::util::MatrixRowMajor4x3fType& cameraMtx, int bufferIndex);
    // Whether bone `boneIndex` is visible (one bit per bone).
    bool IsBoneVisible(int boneIndex) const { return (m_pBoneVisArray[boneIndex >> 5] >> (boneIndex & 0x1f)) & 1; }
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
    Sphere* m_pBounding;  // 0x50
    u8 pad_58[0x60 - 0x58];
    void* m_pBufferPtr;  // 0x60: the work memory
    u8 pad_68[0x78 - 0x68];
    // Called when a bone is shown or hidden.
    void (*m_pBoneVisibilityCallback)(ModelObj* model, int boneIndex, bool visible);  // 0x78
};

}  // namespace g3d
}  // namespace nn
