#pragma once

// Parts of NintendoWare g3d's skeleton runtime (statically linked into main).

#include "nn/util/util_Vector.h"
#include "types.h"

namespace nn {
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

}  // namespace g3d
}  // namespace nn
