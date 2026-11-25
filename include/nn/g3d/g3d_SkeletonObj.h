#pragma once

// Parts of NintendoWare g3d's skeleton runtime (statically linked into main).

#include <cstring>
#include <string_view>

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
    // The i-th name (a length-prefixed string; the characters follow the 16-bit length).
    const char* GetKeyString(int index) const { return m_Entries[index + 1].pKey->chars; }

    // The index of the name `pKey` (null for the empty name), or -1.
    int FindIndex(const char* pKey) const {
        std::string_view key(pKey, pKey != nullptr ? std::strlen(pKey) : 0);
        const Entry* pEntry = FindImpl(key);
        std::string_view found(pEntry->pKey->chars, pEntry->pKey->length);
        if (found.compare(key) == 0) {
            return static_cast<int>(pEntry - &m_Entries[1]);
        }
        return -1;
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

    static int ExtractRefBit(std::string_view key, int refBit) {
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

private:
    u8 pad_0[0x2a];
    u16 m_ParentIndex;  // 0x2a
    u8 pad_2c[0x60 - 0x2c];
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

private:
    u8 pad_0[0x8];
    const ResDic* m_pBoneDic;  // 0x8
    ResBone* m_pBoneArray;     // 0x10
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
    const nn::util::MatrixRowMajor4x3fType* GetWorldMtxArray() const { return m_pWorldMtxArray; }

private:
    const ResSkeleton* m_pRes;  // 0x0
    u8 pad_8[0x18 - 0x8];
    LocalMtx* m_pLocalMtxArray;  // 0x18
    nn::util::MatrixRowMajor4x3fType* m_pWorldMtxArray;  // 0x20
    u8 pad_28[0x50 - 0x28];
    u16 m_BoneCount;  // 0x50

public:
    int GetBoneCount() const { return m_BoneCount; }
};

}  // namespace g3d
}  // namespace nn
