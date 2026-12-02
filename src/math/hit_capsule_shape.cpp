#include "math/hit_capsule_shape.h"

namespace math {

// 0x71002870d8
void HitCapsuleShape::SetParam(Vec3 pos1, Vec3 pos2, f32 r) {
    m_Pos = pos1;
    m_EndPos = pos2;
    m_R = r;
    m_LenValid = false;
    m_Vec = m_EndPos - m_Pos;
    m_LenSquared = m_Vec.LengthSquared();
}

// 0x7100287150
void HitCapsuleShape::SetParam(Vec3 pos, f32 r) { SetParam(pos, pos, r); }

// 0x7100287188
bool HitCapsuleShape::Hit(HitCapsuleShape& b) { return Length(b) <= m_R + b.m_R; }

// 0x71002871c0
// The distance between the axes of the two capsules. Each capsule's m_AnsPos gets its point
// closest to the other; this one's m_AnsVec and m_AnsLen get the vector between the two.
f32 HitCapsuleShape::Length(HitCapsuleShape& b) {
    if (b.m_LenSquared == 0.0f) {
        m_AnsPos = m_LenSquared == 0.0f ? m_Pos : Line_Pos_Length(b.m_Pos);
        b.m_AnsPos = b.m_Pos;
    } else if (m_LenSquared == 0.0f) {
        b.m_AnsPos = b.Line_Pos_Length(m_Pos);
        m_AnsPos = m_Pos;
    } else {
        Vec3 unitA = GetUnitVec();
        Vec3 unitB = b.GetUnitVec();
        f32 dot = unitB.Dot(unitA);
        if (dot == 1.0f || dot == -1.0f) {
            // Parallel axes: the ends of the shorter one against the longer one.
            bool thisLonger = m_LenSquared > b.m_LenSquared;
            HitCapsuleShape& longer = thisLonger ? *this : b;
            HitCapsuleShape& shorter = thisLonger ? b : *this;
            Vec3 start = longer.Line_Pos_Length(shorter.m_Pos);
            Vec3 end = longer.Line_Pos_Length(shorter.m_EndPos);
            Vec3 toStart = shorter.m_Pos - start;
            Vec3 toEnd = shorter.m_EndPos - end;
            if (toEnd.LengthSquared() > toStart.LengthSquared()) {
                shorter.m_AnsPos = shorter.m_Pos;
                longer.m_AnsPos = start;
            } else {
                shorter.m_AnsPos = shorter.m_EndPos;
                longer.m_AnsPos = end;
            }
        } else {
            // The closest points of the two lines, clamped to the segments.
            Vec3 diff = b.m_Pos - m_Pos;
            f32 denom = 1.0f - dot * dot;
            f32 projA = unitA.Dot(diff);
            f32 projB = unitB.Dot(diff);
            f32 tA = (projA - dot * projB) / denom;
            m_AnsPos = Line_Pos_Length(m_Pos + m_Vec * tA);
            b.m_AnsPos = b.Line_Pos_Length(m_AnsPos);
        }
    }
    m_AnsVec = b.m_AnsPos - m_AnsPos;
    m_AnsLen = m_AnsVec.Length();
    return m_AnsLen;
}

// 0x71002876e8
// The point of the axis closest to `b_pos`.
Vec3 HitCapsuleShape::Line_Pos_Length(Vec3 b_pos) {
    f32 t = m_Vec.Dot(b_pos - m_Pos) / m_LenSquared;
    Vec3 res;
    if (t <= 0.0f) {
        res = m_Pos;
    } else if (t >= 1.0f) {
        res = m_EndPos;
    } else {
        res = m_Pos + m_Vec * t;
    }
    return Vec3(vsetq_lane_f32(0.0f, res._v, 3));
}

Vec3 HitCapsuleShape::GetPos() const { return m_Pos; }
Vec3 HitCapsuleShape::GetEndPos() const { return m_EndPos; }
Vec3 HitCapsuleShape::GetVec() const { return m_Vec; }
f32 HitCapsuleShape::GetLenSquared() const { return m_LenSquared; }
f32 HitCapsuleShape::GetR() const { return m_R; }

f32 HitCapsuleShape::GetLen() {
    if (!m_LenValid) {
        UpdateLen();
    }
    return m_Len;
}

Vec3 HitCapsuleShape::GetUnitVec() {
    if (!m_LenValid) {
        UpdateLen();
    }
    return m_UnitVec;
}

Vec3 HitCapsuleShape::GetAnsPos() const { return m_AnsPos; }
Vec3 HitCapsuleShape::GetAnsVec() const { return m_AnsVec; }
f32 HitCapsuleShape::GetAnsLen() const { return m_AnsLen; }

}  // namespace math
