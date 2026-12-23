#pragma once

// Parts of NintendoWare g3d's model runtime (statically linked into main). Only what game code
// uses is here; the offsets are read off the inlined accessors.

#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "types.h"

namespace nn {
namespace g3d {

// One bit per index in an array of 32-bit words (the visibility arrays). Separate reads of the
// word, as NintendoWare's bit helpers do: the visibility setters then test the old bit before the
// store (tst + cset), not after it.
inline bool IsBitOn(const u32* bits, int index) { return (bits[index >> 5] & (1u << (index & 0x1f))) != 0; }
inline void SetBit(u32* bits, int index, int value) {
    bits[index >> 5] = (bits[index >> 5] & ~(1u << (index & 0x1f))) | (static_cast<u32>(value) << (index & 0x1f));
}

// A model resource.
class ResModel {
public:
    // The names of the materials, or null.
    const ResDic* GetMaterialDic() const { return m_pMaterialDic; }
    // The index of the material called `name`, or -1 (0x710027151c).
    int FindMaterialIndex(const char* name) const;
    int GetShapeCount() const { return m_ShapeCount; }
    const ResSkeleton* GetSkeleton() const { return m_pSkeleton; }
    ResSkeleton* GetSkeleton() { return m_pSkeleton; }
    const ResShape* GetShape(int shapeIndex) const { return &m_pShapeArray[shapeIndex]; }
    const ResMaterial* GetMaterial(int materialIndex) const { return &m_pMaterialArray[materialIndex]; }
    const void* GetUserDataArray() const { return m_pUserDataArray; }
    const ResDic* GetUserDataDic() const { return m_pUserDataDic; }

    // The model's name (its characters follow a 16-bit length).
    const char* GetName() const { return m_pName->chars; }

private:
    u8 pad_0[0x8];
    const nn::util::BinString* m_pName;  // 0x08
    u8 pad_10[0x18 - 0x10];
    ResSkeleton* m_pSkeleton;  // 0x18
    u8 pad_20[0x28 - 0x20];
    ResShape* m_pShapeArray;  // 0x28
    u8 pad_30[0x38 - 0x30];
    ResMaterial* m_pMaterialArray;  // 0x38
    u8 pad_40[0x48 - 0x40];
    const ResDic* m_pMaterialDic;  // 0x48
    const void* m_pUserDataArray;  // 0x50
    const ResDic* m_pUserDataDic;  // 0x58
    u8 pad_60[0x6a - 0x60];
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

        explicit InitializeArgument(const ResModel* res) : m_pResModel(res) {
            m_WorkMemorySize = 0;
            m_pBuffer = nullptr;
        }

        void SetViewCount(int count) { m_ViewCount = count; }
        void SetSkeletonBufferingCount(int count) { m_SkeletonBufferingCount = count; }
        void SetShapeBufferingCount(int count) { m_ShapeBufferingCount = count; }
        void SetMaterialBufferingCount(int count) { m_MaterialBufferingCount = count; }
        void SetLodCount(int count) { m_LodCount = count; }
        int GetLodCount() const { return m_LodCount; }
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
        size_t m_WorkMemorySize;              // 0x38
        void* m_pBuffer;                      // 0x40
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
    const MaterialObj* GetMaterial(int materialIndex) const { return &m_pMaterialArray[materialIndex]; }
    // The material called `name`, or null (0x7100253390; out of line in the game's code).
    MaterialObj* FindMaterial(const char* name);
    // Whether material `materialIndex` is visible (one bit per material).
    bool IsMatVisible(int materialIndex) const {
        int bit = materialIndex & 0x1f;
        return (m_pMatVisArray[static_cast<size_t>(materialIndex) >> 5] >> bit) & 1;
    }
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
    void ClearBoneVisibility();  // 0x71001ebe4c
    void ClearMatVisibility();   // 0x71001ebf00
    // Whether bone `boneIndex` is visible (one bit per bone; the bit is taken before the word, as in IsMatVisible).
    bool IsBoneVisible(int boneIndex) const {
        int bit = boneIndex & 0x1f;
        return (m_pBoneVisArray[boneIndex >> 5] >> bit) & 1;
    }
    // Whether the bone of shape `shape` is visible (the bit array read before the bone index).
    bool IsBoneVisible(const ResShape* shape) const {
        const u32* bits = m_pBoneVisArray;
        int boneIndex = shape->GetBoneIndex();
        int word = boneIndex >> 5;
        int shift = boneIndex & 0x1f;
        return (bits[word] & (1u << shift)) != 0;
    }
    // Shows or hides bone `boneIndex`; the callback hears of a change.
    void SetBoneVisibility(int boneIndex, bool visible) {
        bool wasVisible = IsBitOn(m_pBoneVisArray, boneIndex);
        SetBit(m_pBoneVisArray, boneIndex, visible);
        if (m_pBoneVisibilityCallback != nullptr && wasVisible != visible) {
            m_pBoneVisibilityCallback(this, boneIndex);
        }
    }
    // Shows or hides material `materialIndex`; the callback hears of a change (main passes it only
    // the model and the index: Anim::unbind sets no w2 before the call).
    void SetMatVisibility(int materialIndex, bool visible) {
        bool wasVisible = IsBitOn(m_pMatVisArray, materialIndex);
        SetBit(m_pMatVisArray, materialIndex, visible);
        if (m_pMatVisibilityCallback != nullptr && wasVisible != visible) {
            m_pMatVisibilityCallback(this, materialIndex);
        }
    }

private:
    const ResModel* m_pRes;  // 0x0
    u32* m_pBoneVisArray;    // 0x8
    u32* m_pMatVisArray;     // 0x10
    // What Initialize keeps of its argument and its state (zeroed by the constructor;
    // provisional names).
    u8 m_MaterialBufferingCount;  // 0x18
    u8 m_ViewCount;               // 0x19
    u16 m_Flags;                  // 0x1a
    u8 pad_1c[0x20 - 0x1c];
    void* m_pViewBlockArray;      // 0x20
    void* m_pShapeUserArea;       // 0x28
    u16 m_ShapeCount;     // 0x30
    u16 m_MaterialCount;  // 0x32
    u8 pad_34[0x38 - 0x34];
    SkeletonObj* m_pSkeleton;       // 0x38
    ShapeObj* m_pShapeArray;        // 0x40
    MaterialObj* m_pMaterialArray;  // 0x48
    Sphere* m_pBounding;  // 0x50
    void* m_pUserPtr;    // 0x58
    void* m_pBufferPtr;  // 0x60: the work memory
    // Where SetupBlockBuffer placed the GPU buffers.
    nn::gfx::MemoryPool* m_pMemoryPool;  // 0x68
    ptrdiff_t m_MemoryPoolOffset;        // 0x70
    // Called when a bone is shown or hidden.
    void (*m_pBoneVisibilityCallback)(ModelObj* model, int boneIndex);  // 0x78
    // Called when a material is shown or hidden.
    void (*m_pMatVisibilityCallback)(ModelObj* model, int materialIndex);  // 0x80
    bool m_IsBlockBufferValid;  // 0x88 (provisional name)
    u8 pad_89[0x8c - 0x89];
    int m_LodCount;  // 0x8c: InitializeArgument's

public:
    // An empty object, until Initialize (inlined into the constructors of its holders).
    ModelObj()
        : m_pRes(nullptr), m_pBoneVisArray(nullptr), m_pMatVisArray(nullptr), m_MaterialBufferingCount(0),
          m_ViewCount(0), m_Flags(0), m_pViewBlockArray(nullptr), m_pShapeUserArea(nullptr), m_ShapeCount(0),
          m_MaterialCount(0), m_pSkeleton(nullptr), m_pShapeArray(nullptr), m_pMaterialArray(nullptr),
          m_pBounding(nullptr), m_pUserPtr(nullptr), m_pBufferPtr(nullptr), m_pMemoryPool(nullptr),
          m_MemoryPoolOffset(0), m_pBoneVisibilityCallback(nullptr), m_pMatVisibilityCallback(nullptr),
          m_IsBlockBufferValid(false), m_LodCount(0) {}
};
static_assert(sizeof(ModelObj) == 0x90, "ModelObj size");
static_assert(sizeof(ModelObj::InitializeArgument) == 0x168, "ModelObj::InitializeArgument layout");
static_assert(sizeof(ModelObj::InitializeArgument::MemoryBlock) == 0x20,
              "ModelObj::InitializeArgument::MemoryBlock layout");
static_assert(offsetof(ModelObj::InitializeArgument::MemoryBlock, m_Offset) == 0x18,
              "ModelObj::InitializeArgument::MemoryBlock layout");

}  // namespace g3d
}  // namespace nn
