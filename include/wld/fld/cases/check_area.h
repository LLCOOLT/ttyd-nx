#pragma once

// The area test the area checks of the field's cases share (inline in each).

#include "math/angle.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "script/game.h"

namespace wld {
namespace fld {
namespace cases {

// Whether `pos` is in the box (when there is one) or else the sphere of an area.
static inline bool IsInArea(const AreaBox* const& box, const AreaSphere* const& sphere,
                            const math::Vec3& pos) {
    if (box != nullptr) {
        const f32 (*rows)[4] = box->m_Rows;
        math::Mtx43 mtx;
        nn::util::neon::MatrixTranspose4x3(&mtx._m, vld1q_f32(rows[0]), vld1q_f32(rows[1]),
                                           vld1q_f32(rows[2]));
        math::Vec3 local = mtx.Transform(pos - *box->m_Center);
        const math::Vec3& half = *reinterpret_cast<const math::Vec3*>(box->m_HalfSize);
        return !(local.get_z() > half.get_z() || local.get_z() < -half.get_z()) &&
               !(local.get_x() > half.get_x()) && !(local.get_x() < -half.get_x()) &&
               !(local.get_y() > half.get_y() || local.get_y() < -half.get_y());
    }
    if (sphere != nullptr) {
        math::Vec3 d = sphere->m_Center - pos;
        return d.LengthSquared() < sphere->m_Radius * sphere->m_Radius;
    }
    return false;
}

// Whether the character is in the area, by the case's type: its feet (-1, and then behind),
// its head (1), or half its height up and half its width ahead (2) or behind (3).
static inline bool IsChrInArea(const Obj* obj, const AreaBox* const& box,
                               const AreaSphere* const& sphere, chr::Chr* chr) {
    math::Vec3 pos = chr->m_Position;
    switch (obj->m_CaseType) {
    case 1:
        pos.set_y(chr->m_HitHeight + pos.get_y());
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
    if (obj->m_CaseType == -1) {
        math::Vec3 pos2 = chr->m_Position;
        pos2.set_y(chr->m_HitHeight * 0.5f + pos2.get_y());
        math::MoveDir(pos2, chr->m_HitWidth * 0.5f, chr->m_Dir + 180.0f);
        return IsInArea(box, sphere, pos2);
    }
    return false;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
