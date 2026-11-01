#pragma once

// Parts of NintendoWare g3d's model runtime (statically linked into main). Only what game code
// uses is here; the offsets are read off the inlined accessors.

#include "nn/g3d/g3d_MaterialObj.h"
#include "types.h"

namespace nn {
namespace g3d {

// A model instance: its skeleton, shapes and materials.
class ModelObj {
public:
    int GetMaterialCount() const { return m_MaterialCount; }
    MaterialObj* GetMaterial(int materialIndex) { return &m_pMaterialArray[materialIndex]; }

private:
    u8 pad_0[0x632];
    u16 m_MaterialCount;  // 0x632
    u8 pad_634[0x648 - 0x634];
    MaterialObj* m_pMaterialArray;  // 0x648
};

}  // namespace g3d
}  // namespace nn
