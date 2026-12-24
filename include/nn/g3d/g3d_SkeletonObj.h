#pragma once

// Parts of NintendoWare g3d's skeleton runtime (linked into the game).

#include <cstring>
#include <string_view>

#include "nn/gfx/gfx_Device.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_ResDic.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace nn {
namespace g3d {

using nn::util::ResDic;

/** What a world-matrix callback is told about the bone being computed. */
class CalculateWorldCallbackArg {
public:
    int GetBoneIndex() const { return m_BoneIndex; }
    /** The next bone the callback wants to be called for. */
    void SetCallbackBoneIndex(int boneIndex) { m_CallbackBoneIndex = boneIndex; }

private:
    const int& m_BoneIndex;
    int m_CallbackBoneIndex;
};

/** The world matrix of the bone being computed, and its flags. */
class WorldMtxManip {
public:
    // The flags that say the matrix is known to be an identity (or its rotation, its scale);
    // editing the matrix clears them.
    static const u32 FLAG_IDENTITY_MASK = 0xcc000000;

    nn::util::MatrixRowMajor4x3fType* EditMtx() {
        *m_pFlag &= ~FLAG_IDENTITY_MASK;
        return m_pMtx;
    }

private:
    nn::util::MatrixRowMajor4x3fType* m_pMtx;
    nn::util::Vector3fType* m_pScale;
    u32* m_pFlag;
};

/** Called for each bone while a skeleton's world matrices are computed. */
class ICalculateWorldCallback {
public:
    virtual ~ICalculateWorldCallback() {}
    virtual void Exec(CalculateWorldCallbackArg& arg, WorldMtxManip& manip) = 0;
};

/** A bone resource (0x60 bytes). */
class ResBone {
public:
    static const u16 InvalidIndex = 0xffff;

    /** The parent bone, or InvalidIndex for the root. */
    int GetParentIndex() const { return m_ParentIndex; }
    /** The bone's own index in its skeleton. */
    int GetIndex() const { return m_Index; }
    /** The user data called `name`, or null. */
    const class ResUserData* FindUserData(const char* name) const;
    /**
     * The same lookup for the callers that have it in place in the original, without a check of the data array (name
     * invented).
     */
    const class ResUserData* FindUserDataInline(const char* name) const;
    const char* GetName() const { return m_pName->chars; }
    /** The same for a name the bone is known to have (no check that it is there). */
    int FindUserDataIndexUnverified(const char* name) const { return m_pUserDataDic->FindIndexUnverified(name); }
    /** The names of the user data, or null. */
    const ResDic* GetUserDataDic() const { return m_pUserDataDic; }
    /** The user data at `index` (unchecked; defined in g3d_ResUserData.h). */
    const class ResUserData* GetUserData(int index) const;

private:
    const util::BinString* m_pName;             // 0x00
    const class ResUserData* m_pUserDataArray;  // 0x08
    const ResDic* m_pUserDataDic;               // 0x10
    u8 pad_18[0x28 - 0x18];
    u16 m_Index;        // 0x28
    u16 m_ParentIndex;  // 0x2a
    u8 pad_2c[0x34 - 0x2c];
    u32 m_Flag;                    // 0x34: the transform flags (rotation mode, identity bits)
    nn::util::Float3 m_Scale;      // 0x38
    nn::util::Float4 m_Rotate;     // 0x44: Euler angles in x, y and z (or a quaternion)
    nn::util::Float3 m_Translate;  // 0x54

public:
    u32 GetFlag() const { return m_Flag; }
    void SetFlag(u32 flag) { m_Flag = flag; }
    bool IsVisible() const { return (m_Flag & 1) != 0; }
    const nn::util::Float3& GetScale() const { return m_Scale; }
    const nn::util::Float4& GetRotate() const { return m_Rotate; }
    const nn::util::Float3& GetTranslate() const { return m_Translate; }
    void SetScale(const nn::util::Float3& scale) { m_Scale = scale; }
    void SetRotate(const nn::util::Float4& rotate) { m_Rotate = rotate; }
    void SetTranslate(const nn::util::Float3& translate) { m_Translate = translate; }
};
static_assert(sizeof(ResBone) == 0x60, "ResBone layout");

/** A skeleton resource. */
class ResSkeleton {
public:
    /** The names of the bones, or null. */
    const ResDic* GetBoneDic() const { return m_pBoneDic; }
    /** The bones, or null. */
    const ResBone* GetBoneArray() const { return m_pBoneArray; }
    /** The index of the bone called `name`, or -1. */
    int FindBoneIndex(const char* name) const;
    const ResBone* GetBone(int boneIndex) const { return &m_pBoneArray[boneIndex]; }
    ResBone* GetBone(int boneIndex) { return &m_pBoneArray[boneIndex]; }

public:
    u32 GetFlag() const { return m_Flag; }

private:
    u8 pad_0[0x4];
    u32 m_Flag;  // 0x4
    const ResDic* m_pBoneDic;  // 0x8
    ResBone* m_pBoneArray;     // 0x10
    const s16* m_pMtxToBoneTable;      // 0x18: the bone of each matrix, the smooth ones first
    const float* m_pInvModelMtxArray;  // 0x20: the inverse bind matrix of each smooth matrix, 12 floats (3 vectors) each
    u8 pad_28[0x38 - 0x28];
    u16 m_BoneCount;  // 0x38
    u16 m_SmoothMtxCount;  // 0x3a
    u16 m_RigidMtxCount;   // 0x3c

public:
    int GetBoneCount() const { return m_BoneCount; }
    int GetSmoothMtxCount() const { return m_SmoothMtxCount; }
    int GetRigidMtxCount() const { return m_RigidMtxCount; }
    const s16* GetMtxToBoneTable() const { return m_pMtxToBoneTable; }
    /** The three vectors of the inverse bind matrix of smooth matrix `mtxIndex`. */
    const float* GetInvModelMtx(int mtxIndex) const { return m_pInvModelMtxArray + mtxIndex * 12; }
};
static_assert(sizeof(ResSkeleton) == 0x40, "ResSkeleton layout");

/** The local transform of a bone (0x60 bytes). */
struct LocalMtx {
    // The flags that say the transform is known to be an identity; editing it clears them.
    static const u32 FLAG_IDENTITY_MASK = 0x0f000000;

    u32 flag;                             // 0x00
    u8 pad_4[0x10 - 0x4];
    nn::util::Vector3fType scale;         // 0x10
    nn::util::MatrixRowMajor4x3fType mtx;  // 0x20
};
static_assert(sizeof(LocalMtx) == 0x60, "LocalMtx layout");
static_assert(offsetof(LocalMtx, mtx) == 0x20, "LocalMtx layout");

/** A skeleton instance of a model. */
class SkeletonObj {
public:
    const ResSkeleton* GetResource() const { return m_pRes; }
    LocalMtx* GetLocalMtxArray() const { return m_pLocalMtxArray; }
    const ResBone* GetBoneArray() const { return m_pBoneArray; }
    const nn::util::MatrixRowMajor4x3fType* GetWorldMtxArray() const { return m_pWorldMtxArray; }

private:
    const ResSkeleton* m_pRes;  // 0x0
    u8 m_Flag;  // 0x8: BLOCK_BUFFER_VALID once the matrix palette buffers are set up
    u8 pad_9[0x10 - 0x9];
    const ResBone* m_pBoneArray;  // 0x10: the bones' resources (their bind pose)
    LocalMtx* m_pLocalMtxArray;  // 0x18
    nn::util::MatrixRowMajor4x3fType* m_pWorldMtxArray;  // 0x20
    u8 pad_28[0x40 - 0x28];
    nn::gfx::Buffer* m_pMtxBlockArray;  // 0x40: the matrix palette, one buffer per calculation buffer
    size_t m_MtxBlockSize;               // 0x48

    u16 m_BoneCount;  // 0x50
    u16 m_CallbackBone;  // 0x52: the first bone the world callback runs for (0xffff: none)
    u8 pad_54[0x58 - 0x54];
    ICalculateWorldCallback* m_pCallback;  // 0x58

public:
    int GetBoneCount() const { return m_BoneCount; }
    static const u8 BLOCK_BUFFER_VALID = 0x1;
    bool IsBlockBufferValid() const { return (m_Flag & BLOCK_BUFFER_VALID) != 0; }
    /** The matrix palette of calculation buffer `bufferIndex`, or null without one. */
    const nn::gfx::Buffer* GetMtxBlock(int bufferIndex) const {
        return m_pMtxBlockArray != nullptr ? &m_pMtxBlockArray[bufferIndex] : nullptr;
    }
    size_t GetMtxBlockSize() const { return m_MtxBlockSize; }
    /** The size of the GPU buffers of the skeleton. */
    size_t CalculateBlockBufferSize(nn::gfx::Device* device) const;
    /** Their alignment. */
    size_t GetBlockBufferAlignment(nn::gfx::Device* device) const;
    /** Puts every bone back in its bind pose. */
    void ClearLocalMtx();
    ICalculateWorldCallback* GetCalculateWorldCallback() const { return m_pCallback; }
    void SetCalculateWorldCallback(ICalculateWorldCallback* callback) { m_pCallback = callback; }
    void SetCallbackBoneIndex(int boneIndex) { m_CallbackBone = static_cast<u16>(boneIndex); }
};
static_assert(sizeof(SkeletonObj) == 0x60, "SkeletonObj layout");

}  // namespace g3d
}  // namespace nn
