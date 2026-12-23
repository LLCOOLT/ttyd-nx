#pragma once

// The script value type math::HitCapsuleShape (registered size 0x80): a capsule from `pos` to
// `endPos` with radius `r`, and the closest points of the last hit test (`Ans*`).
// The hit tests: Hit (0x7100287188), Length (0x71002871c0) and Line_Pos_Length (0x71002876e8).

#include "math/vector.h"
#include "types.h"

namespace math {

class HitCapsuleShape {
public:
    HitCapsuleShape() { SetParam(Vec3Static::Zero(), Vec3Static::Zero(), 0.0f); }
    HitCapsuleShape(Vec3 pos, f32 r) { SetParam(pos, r); }
    HitCapsuleShape(Vec3 pos1, Vec3 pos2, f32 r) { SetParam(pos1, pos2, r); }

    // A sphere at `pos` (a capsule of length 0), or the capsule from `pos1` to `pos2`.
    void SetParam(Vec3 pos, f32 r);
    void SetParam(Vec3 pos1, Vec3 pos2, f32 r);

    bool Hit(HitCapsuleShape& b);
    f32 Length(HitCapsuleShape& b);
    Vec3 Line_Pos_Length(Vec3 b_pos);

    Vec3 GetPos() const;
    Vec3 GetEndPos() const;
    Vec3 GetVec() const;
    f32 GetLenSquared() const;
    f32 GetR() const;

    // The length and direction of the axis, computed on first use.
    f32 GetLen();
    Vec3 GetUnitVec();

    Vec3 GetAnsPos() const;
    Vec3 GetAnsVec() const;
    f32 GetAnsLen() const;

private:
    void UpdateLen() {
        m_Len = m_Vec.Length();
        m_UnitVec = m_Vec / m_Len;
        m_LenValid = true;
    }

    Vec3 m_Pos;          // 0x00
    Vec3 m_EndPos;       // 0x10
    Vec3 m_Vec;          // 0x20: m_EndPos - m_Pos
    f32 m_LenSquared;    // 0x30
    f32 m_R;             // 0x34
    bool m_LenValid;     // 0x38
    f32 m_Len;           // 0x3c
    Vec3 m_UnitVec;      // 0x40
    Vec3 m_AnsPos;       // 0x50
    Vec3 m_AnsVec;       // 0x60
    f32 m_AnsLen;        // 0x70
};
static_assert(sizeof(HitCapsuleShape) == 0x80, "HitCapsuleShape layout");

}  // namespace math
