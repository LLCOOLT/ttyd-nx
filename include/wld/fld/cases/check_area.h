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
        return !(local.get_z() > box->m_HalfSize[2] || local.get_z() < -box->m_HalfSize[2]) &&
               !(local.get_x() > box->m_HalfSize[0]) && !(local.get_x() < -box->m_HalfSize[0]) &&
               !(local.get_y() > box->m_HalfSize[1] || local.get_y() < -box->m_HalfSize[1]);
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
static inline bool IsChrInArea(const Obj* obj, const AreaBox* const& box,
                               const AreaSphere* const& sphere, chr::Chr* chr) {
    if (obj->m_CaseType == -1) {
        math::Vec3 pos = chr->m_Position;
        if (IsInArea(box, sphere, pos)) {
            return true;
        }
        math::Vec3 head = chr->m_Position;
        head.set_y(chr->m_HitHeight + head.get_y());
        return IsInArea(box, sphere, head);
    }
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
    return IsInArea(box, sphere, pos);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
