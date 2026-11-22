#pragma once

// gfx::Shape (RTTI name): one shape of a model, as the draw elements point to it. Only the
// fields the decompiled element filters read are mapped; the names are invented
// (NAME_PROVENANCE.md).

#include "types.h"

namespace gfx {

class Shape {
public:
    // What the shape belongs to; the forward scenes order the shapes of one owner by their
    // element flags (provisional name, the type is not traced).
    const void* m_Model;  // 0x000
    u8 pad_008[0x69a - 0x008];
    // gfx::DepthShadowObj's filters: the shape casts no depth shadow (unless the object draws
    // hidden shapes too), or casts it in the second pass.
    bool m_HidesDepthShadow;     // 0x69a
    bool m_CastsLateDepthShadow;  // 0x69b
    u8 pad_69c[0x6a8 - 0x69c];
    // Bits that select the shape for special passes (set by gfx::util::SetSpecialMaskBit,
    // 0x7100252670); gfx::ReflectionObj's filters test bits 0-3, 7 and 8.
    u32 m_SpecialMask;           // 0x6a8
    u8 pad_6ac[0x6b0 - 0x6ac];
    s32 m_PlaneReflectionCount;  // 0x6b0: positive for a shape drawn into the plane reflection
};

}  // namespace gfx
