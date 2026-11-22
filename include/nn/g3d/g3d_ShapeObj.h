#pragma once

// Parts of NintendoWare g3d's shape runtime (statically linked into main): a shape's resource and
// the shape object of a model. Only what game code uses is here; the offsets are read off the
// inlined accessors.

#include "types.h"

namespace nn {
namespace g3d {

// A shape resource (0x60 bytes).
class ResShape {
public:
    int GetMaterialIndex() const { return m_MaterialIndex; }
    // The bone the shape follows.
    int GetBoneIndex() const { return m_BoneIndex; }

private:
    u8 pad_0[0x52];
    u16 m_MaterialIndex;  // 0x52
    u16 m_BoneIndex;      // 0x54
    u8 pad_56[0x60 - 0x56];
};

// A shape instance of a model (0x70 bytes).
class ShapeObj {
public:
    const ResShape* GetResource() const { return m_pRes; }

private:
    const ResShape* m_pRes;  // 0x0
    u8 pad_8[0x70 - 0x8];
};

}  // namespace g3d
}  // namespace nn
