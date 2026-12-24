#include "math/hit_capsule_shape.h"

namespace math {

/** Sets the capsule from `pos1` to `pos2` with the radius `r`. */
void HitCapsuleShape::SetParam(Vec3 pos1, Vec3 pos2, f32 r) {
    m_Pos = pos1;
    m_EndPos = pos2;
    m_Vec = m_EndPos - m_Pos;
    m_LenSquared = m_Vec.LengthSquared();
    m_R = r;
    m_LenValid = false;
}

/** A sphere at `pos` (a capsule of length 0), or the capsule from `pos1` to `pos2`. */
void HitCapsuleShape::SetParam(Vec3 pos, f32 r) {
    SetParam(pos, pos, r);
}

/** Whether the two capsules meet. */
bool HitCapsuleShape::Hit(HitCapsuleShape& b) {
    return Length(b) <= m_R + b.m_R;
}

/**
 * The distance between the axes of the two capsules. Each capsule's m_AnsPos gets its point closest to the
 * other; this one's m_AnsVec and m_AnsLen get the vector between the two.
 */
f32 HitCapsuleShape::Length(HitCapsuleShape& b) {
    if (b.m_LenSquared == 0.0f) {
        if (m_LenSquared == 0.0f) {
            m_AnsPos = m_Pos;
        } else {
            m_AnsPos = Line_Pos_Length(b.m_Pos);
        }
        b.m_AnsPos = b.m_Pos;
        m_AnsVec = b.m_Pos - m_AnsPos;
        m_AnsLen = m_AnsVec.Length();
        return m_AnsLen;
    } else if (m_LenSquared == 0.0f) {
        b.m_AnsPos = b.Line_Pos_Length(m_Pos);
        m_AnsPos = m_Pos;
        m_AnsVec = b.m_AnsPos - m_Pos;
        m_AnsLen = m_AnsVec.Length();
        return m_AnsLen;
    } else {
        if (!m_LenValid) {
            UpdateLen();
        }
        if (!b.m_LenValid) {
            b.UpdateLen();
        }
        const Vec3& unitA = m_UnitVec;
        const Vec3& unitB = b.m_UnitVec;
        f32 dot = unitB.Dot(unitA);
        if (dot == 1.0f || dot == -1.0f) {
            // Parallel axes: the ends of the shorter one against the longer one.
            if (m_LenSquared > b.m_LenSquared) {
                Vec3 start;
                start = Line_Pos_Length(b.m_Pos);
                Vec3 end;
                end = Line_Pos_Length(b.m_EndPos);
                Vec3 vecStart = b.m_Pos - start;
                Vec3 vecEnd = b.m_EndPos - end;
                if (vecStart.LengthSquared() < vecEnd.LengthSquared()) {
                    b.m_AnsPos = b.m_Pos;
                    m_AnsPos = start;
                    m_AnsVec = vecStart;
                    m_AnsLen = m_AnsVec.Length();
                    return m_AnsLen;
                } else {
                    b.m_AnsPos = b.m_EndPos;
                    m_AnsPos = end;
                    m_AnsVec = vecEnd;
                    m_AnsLen = m_AnsVec.Length();
                    return m_AnsLen;
                }
            } else {
                Vec3 start;
                start = b.Line_Pos_Length(m_Pos);
                Vec3 end;
                end = b.Line_Pos_Length(m_EndPos);
                Vec3 vecStart = start - m_Pos;
                Vec3 vecEnd = end - m_EndPos;
                if (vecStart.LengthSquared() < vecEnd.LengthSquared()) {
                    m_AnsPos = m_Pos;
                    b.m_AnsPos = start;
                    m_AnsVec = vecStart;
                    m_AnsLen = m_AnsVec.Length();
                    return m_AnsLen;
                } else {
                    m_AnsPos = m_EndPos;
                    b.m_AnsPos = end;
                    m_AnsVec = vecEnd;
                    m_AnsLen = m_AnsVec.Length();
                    return m_AnsLen;
                }
            }
        } else {
            // The closest points of the two lines, clamped to the segments.
            Vec3 diff = b.m_Pos - m_Pos;
            f32 denom = 1.0f - dot * dot;
            f32 projA = unitA.Dot(diff);
            f32 projB = unitB.Dot(diff);
            f32 tA = (projA - dot * projB) / denom;
            f32 tB = (dot * projA - projB) / denom;
            m_AnsPos = Line_Pos_Length(m_Pos + m_Vec * tA);
            b.m_AnsPos = b.Line_Pos_Length(b.m_Pos + b.m_Vec * tB);
            m_AnsVec = b.m_AnsPos - m_AnsPos;
            m_AnsLen = m_AnsVec.Length();
            return m_AnsLen;
        }
    }
}

/** The point of the axis closest to `b_pos`. */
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

/** One end of the axis. */
Vec3 HitCapsuleShape::GetPos() const {
    return m_Pos;
}
/** The other end of the axis. */
Vec3 HitCapsuleShape::GetEndPos() const {
    return m_EndPos;
}
/** The way from one end of the axis to the other. */
Vec3 HitCapsuleShape::GetVec() const {
    return m_Vec;
}
/** The square of the length of the axis. */
f32 HitCapsuleShape::GetLenSquared() const {
    return m_LenSquared;
}
/** The radius. */
f32 HitCapsuleShape::GetR() const {
    return m_R;
}

/** The length and direction of the axis, computed on first use. */
f32 HitCapsuleShape::GetLen() {
    if (!m_LenValid) {
        UpdateLen();
    }
    return m_Len;
}

/** The direction of the axis, one unit long. */
Vec3 HitCapsuleShape::GetUnitVec() {
    if (!m_LenValid) {
        UpdateLen();
    }
    return m_UnitVec;
}

/** The point of the axis closest to the other capsule in the last test. */
Vec3 HitCapsuleShape::GetAnsPos() const {
    return m_AnsPos;
}
/** The way between the closest points of the last test. */
Vec3 HitCapsuleShape::GetAnsVec() const {
    return m_AnsVec;
}
/** The distance between the axes in the last test. */
f32 HitCapsuleShape::GetAnsLen() const {
    return m_AnsLen;
}

}  // namespace math
