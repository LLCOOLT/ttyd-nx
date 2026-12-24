#pragma once

// wld::base::Srt (RTTI name, derived from gfx::Srt): the transform of a world model. Its
// constructor builds the fixed orders, named in Japanese by the game: scale
// (スケール), the offset before the rotation (回転前のオフセット), two rotations (回転（１）,
// 回転（２）), the offset undone after them (回転後のオフセット戻す) and the position (座標).
// Member names are invented after those (NAME_PROVENANCE.md).

#include "gfx/srt.h"
#include "types.h"

namespace wld {
namespace base {

/** A model's transform: scale, two rotations about an offset point, and position. */
class Srt : public gfx::Srt {
public:
    /** The identity. */
    Srt();
    ~Srt() override;

    gfx::SrtOrderVec3* m_Pos;               // 0x78: 座標
    gfx::SrtOrderVec3* m_Scale;             // 0x80: スケール
    gfx::SrtOrderRotateVec3* m_Rotate1;     // 0x88: 回転（１）
    gfx::SrtOrderRotateVec3* m_Rotate2;     // 0x90: 回転（２）
    gfx::SrtOrderVec3* m_RotateOffset;      // 0x98: 回転前のオフセット
    u8 pad_a0[0xa8 - 0xa0];                 // 0xa0: cleared by the constructor
};
static_assert(sizeof(Srt) == 0xb0, "Srt layout");
static_assert(offsetof(Srt, m_Pos) == 0x78, "Srt layout");
static_assert(offsetof(Srt, m_RotateOffset) == 0x98, "Srt layout");

}  // namespace base
}  // namespace wld
