#pragma once

// Parts of NintendoWare g3d's skeleton runtime (statically linked into main).

#include <cstring>
#include <string_view>

#include "nn/gfx/gfx_Device.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace nn {
namespace util {

// A length-prefixed name in a resource file: the characters follow the 16-bit length.
struct BinString {
    u16 length;
    char chars[1];
};

}  // namespace util

namespace g3d {

// What a world-matrix callback is told about the bone being computed.
class CalculateWorldCallbackArg {
public:
    int GetBoneIndex() const { return m_BoneIndex; }
    // The next bone the callback wants to be called for.
    void SetCallbackBoneIndex(int boneIndex) { m_CallbackBoneIndex = boneIndex; }

private:
    const int& m_BoneIndex;
    int m_CallbackBoneIndex;
};

// The world matrix of the bone being computed, and its flags.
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

// Called for each bone while a skeleton's world matrices are computed.
class ICalculateWorldCallback {
public:
    virtual ~ICalculateWorldCallback() {}
    virtual void Exec(CalculateWorldCallbackArg& arg, WorldMtxManip& manip) = 0;
};

// A resource dictionary (nn::util::ResDic): names of a resource's entries, found by a Patricia
// trie. Entry 0 is the root; entry i + 1 is the i-th name.
class ResDic {
public:
    // The number of names.
    int GetCount() const { return m_Count; }
    // The i-th name (a length-prefixed string; the characters follow the 16-bit length).
    const char* GetKeyString(int index) const { return m_Entries[index + 1].pKey->chars; }

    // The index of the name `pKey` (null for the empty name), or -1.
    int FindIndex(const char* pKey) const {
        std::string_view key(pKey, pKey != nullptr ? std::strlen(pKey) : 0);
        const Entry* pEntry = FindImpl(key);
        const nn::util::BinString* found = pEntry->pKey;
        size_t foundLength = found->length;
        size_t length = std::min(foundLength, key.length());
        int result = length != 0 ? std::memcmp(found->chars, key.data(), length) : 0;
        if (result == 0 && key.length() >= foundLength && key.length() <= foundLength) {
            return static_cast<int>(pEntry - &m_Entries[1]);
        }
        return -1;
    }

    // The index of the entry the trie leads `pKey` to, for a name known to be there (no compare of the name).
    int FindIndexUnverified(const char* pKey) const {
        std::string_view key(pKey, pKey != nullptr ? std::strlen(pKey) : 0);
        return static_cast<int>(FindImpl(key) - &m_Entries[1]);
    }

private:
    struct Entry;

    // The entry the trie leads `key` to: each step down tests the bit `refBit` of the key, counted
    // from its last character, until the bits stop increasing.
    const Entry* FindImpl(std::string_view key) const {
        const Entry* pParent = &m_Entries[0];
        const Entry* pChild = &m_Entries[pParent->children[0]];
        while (pParent->refBit < pChild->refBit) {
            pParent = pChild;
            pChild = &m_Entries[pChild->children[ExtractRefBit(key, pChild->refBit)]];
        }
        return pChild;
    }

    static size_t ExtractRefBit(std::string_view key, int refBit) {
        int charIndex = refBit >> 3;
        if (static_cast<size_t>(charIndex) < key.length()) {
            int bitIndex = refBit & 7;
            // FAKE: the signed char matches main's ldrsb; bits 0-7 are the same either way.
            return (static_cast<signed char>(key[key.length() - charIndex - 1]) >> bitIndex) & 1;
        }
        return 0;
    }

    struct Entry {
        s32 refBit;
        u16 children[2];
        const nn::util::BinString* pKey;
    };

    u32 m_Signature;  // 0x0
    s32 m_Count;      // 0x4
    Entry m_Entries[1];  // 0x8
};

// A bone resource (0x60 bytes).
class ResBone {
public:
    static const u16 InvalidIndex = 0xffff;

    // The parent bone, or InvalidIndex for the root.
    int GetParentIndex() const { return m_ParentIndex; }
    // The bone's own index in its skeleton.
    int GetIndex() const { return m_Index; }
    // The user data called `name`, or null (0x710026c0b0).
    const class ResUserData* FindUserData(const char* name) const;
    // The same lookup written out, as main inlines it into some callers: no check of the data array
    // (name invented).
    const class ResUserData* FindUserDataInline(const char* name) const;
    const char* GetName() const { return m_pName->chars; }
    // The index of the user data called `name` in the dictionary (no check that the bone has one).
    int FindUserDataIndex(const char* name) const { return m_pUserDataDic->FindIndex(name); }
    // The same for a name the bone is known to have (no check that it is there).
    int FindUserDataIndexUnverified(const char* name) const { return m_pUserDataDic->FindIndexUnverified(name); }
    // The user data at `index` (unchecked; defined in g3d_ResUserData.h).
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

// A skeleton resource.
class ResSkeleton {
public:
    // The names of the bones, or null.
    const ResDic* GetBoneDic() const { return m_pBoneDic; }
    // The bones, or null.
    const ResBone* GetBoneArray() const { return m_pBoneArray; }
    // The index of the bone called `name`, or -1 (0x7100252280).
    int FindBoneIndex(const char* name) const;
    const ResBone* GetBone(int boneIndex) const { return &m_pBoneArray[boneIndex]; }
    ResBone* GetBone(int boneIndex) { return &m_pBoneArray[boneIndex]; }

private:
    u8 pad_0[0x8];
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
    // The three vectors of the inverse bind matrix of smooth matrix `mtxIndex`.
    const float* GetInvModelMtx(int mtxIndex) const { return m_pInvModelMtxArray + mtxIndex * 12; }
};

// The local transform of a bone (0x60 bytes).
struct LocalMtx {
    // The flags that say the transform is known to be an identity; editing it clears them.
    static const u32 FLAG_IDENTITY_MASK = 0x0f000000;

    u32 flag;                             // 0x00
    u8 pad_4[0x10 - 0x4];
    nn::util::Vector3fType scale;         // 0x10
    nn::util::MatrixRowMajor4x3fType mtx;  // 0x20
};

// A skeleton instance of a model.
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
    // The matrix palette of calculation buffer `bufferIndex`, or null without one.
    const nn::gfx::Buffer* GetMtxBlock(int bufferIndex) const {
        return m_pMtxBlockArray != nullptr ? &m_pMtxBlockArray[bufferIndex] : nullptr;
    }
    size_t GetMtxBlockSize() const { return m_MtxBlockSize; }
    // The size of the GPU buffers of the skeleton (0x71001fbaf4).
    size_t CalculateBlockBufferSize(nn::gfx::Device* device) const;
    // Puts every bone back in its bind pose (0x71001fb648).
    void ClearLocalMtx();
    ICalculateWorldCallback* GetCalculateWorldCallback() const { return m_pCallback; }
    void SetCalculateWorldCallback(ICalculateWorldCallback* callback) { m_pCallback = callback; }
    void SetCallbackBoneIndex(int boneIndex) { m_CallbackBone = static_cast<u16>(boneIndex); }
};

}  // namespace g3d
}  // namespace nn
