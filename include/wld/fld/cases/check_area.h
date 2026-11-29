#pragma once

// The area test the area checks of the field's cases share (inline in each).

#include "math/angle.h"
#include "math/vector.h"
#include "script/game.h"

namespace wld {
namespace fld {
namespace cases {

// Whether `pos` is in the box (when there is one) or else the sphere of an area.
inline bool IsInArea(const AreaBox* box, const AreaSphere* sphere, const math::Vec3& pos) {
    if (box != nullptr) {
        f32 dx = pos.get_x() - box->m_Center->get_x();
        f32 dy = pos.get_y() - box->m_Center->get_y();
        f32 dz = pos.get_z() - box->m_Center->get_z();
        const f32 (*m)[4] = box->m_Rows;
        f32 lx = m[0][3] + m[0][0] * dx + m[0][1] * dy + m[0][2] * dz;
        f32 ly = m[1][3] + m[1][0] * dx + m[1][1] * dy + m[1][2] * dz;
        f32 lz = m[2][3] + m[2][0] * dx + m[2][1] * dy + m[2][2] * dz;
        return !(lz > box->m_HalfSize[2] || lz < -box->m_HalfSize[2]) && !(lx > box->m_HalfSize[0]) &&
               !(lx < -box->m_HalfSize[0]) && !(ly > box->m_HalfSize[1] || ly < -box->m_HalfSize[1]);
    }
    if (sphere != nullptr) {
        math::Vec3 d = sphere->m_Center - pos;
        return d.get_z() * d.get_z() + d.get_x() * d.get_x() + d.get_y() * d.get_y() + 0.0f <
               sphere->m_Radius * sphere->m_Radius;
    }
    return false;
}

// Whether the character is in the area, by the case's type: its feet (-1, and then its head),
// its head (1), or half its height up and half its width ahead (2) or behind (3).
inline bool IsChrInArea(const Obj* obj, const AreaBox* box, const AreaSphere* sphere, chr::Chr* chr) {
    math::Vec3 pos = chr->m_Position;
    switch (obj->m_CaseType) {
    case 1:
        pos.set_y(pos.get_y() + chr->m_HitHeight);
        break;
    case 2:
        pos.set_y(chr->m_HitHeight * 0.5f + pos.get_y());
        math::MoveDir(pos, chr->m_HitWidth * 0.5f, chr->m_Dir);
        break;
    case 3:
        pos.set_y(chr->m_HitHeight * 0.5f + pos.get_y());
        math::MoveDir(pos, chr->m_HitWidth * 0.5f, chr->m_Dir + 180.0f);
        break;
    default:
        break;
    }
    if (IsInArea(box, sphere, pos)) {
        return true;
    }
    if (obj->m_CaseType != -1) {
        return false;
    }
    math::Vec3 head = chr->m_Position;
    head.set_y(chr->m_HitHeight + head.get_y());
    return IsInArea(box, sphere, head);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
