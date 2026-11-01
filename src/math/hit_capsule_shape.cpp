#include "math/hit_capsule_shape.h"

namespace math {

void HitCapsuleShape::SetParam(Vec3 pos1, Vec3 pos2, f32 r) {
    m_Pos = pos1;
    m_EndPos = pos2;
    m_R = r;
    m_LenValid = false;
    m_Vec = m_EndPos - m_Pos;
    m_LenSquared = m_Vec.LengthSquared();
}

void HitCapsuleShape::SetParam(Vec3 pos, f32 r) { SetParam(pos, pos, r); }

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
