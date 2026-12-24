#pragma once

// The area test the area checks of the field's cases share.

#include "collision/hit/hit_place.h"
#include "math/angle.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "script/game.h"

namespace wld {
namespace fld {
namespace cases {

/**
 * Whether `pos` is in the box (when there is one) or else the sphere of an area. The param
 * (m_Box, m_Sphere) is passed as a pointer: its fields are read only on their own paths.
 */
template <class P>
static inline bool IsInArea(const P* param, const math::Vec3& pos) {
    if (const AreaBox* box = param->m_Box; box != nullptr) {
        math::Vec3 p(pos.get_x(), pos.get_y(), pos.get_z());
        const math::Vec3* center = box->m_Center;
        const f32 (*rows)[4] = box->m_Rows;
        math::Vec3 diff = p - *center;
        math::Mtx43 mtx;
        nn::util::neon::MatrixTranspose4x3(&mtx._m, vld1q_f32(rows[0]), vld1q_f32(rows[1]),
                                           vld1q_f32(rows[2]));
        math::Vec3 local = mtx.Transform(diff);
        const math::Vec3& half = box->m_HalfSize;
        return !(local.get_z() > half.get_z() || local.get_z() < -half.get_z()) &&
               !(local.get_x() > half.get_x()) && !(local.get_x() < -half.get_x()) &&
               !(local.get_y() > half.get_y() || local.get_y() < -half.get_y());
    }
    if (const AreaSphere* sphere = param->m_Sphere; sphere != nullptr) {
        math::Vec3 p = pos;
        math::Vec3 d(sphere->m_Center.get_x() - p.get_x(), sphere->m_Center.get_y() - p.get_y(),
                     sphere->m_Center.get_z() - p.get_z());
        return d.LengthSquared() < sphere->m_Radius * sphere->m_Radius;
    }
    return false;
}

/** The point of `chr` that is tested for the hit place `type`: head, front, back or else the feet. */
static inline math::Vec3 GetAreaCheckPos(s32 type, chr::Chr* chr) {
    math::Vec3 pos = chr->m_Position;
    switch (type) {
    case collision::hit::HIT_PLACE_HEAD:
        pos.set_y(chr->m_HitHeight + pos.get_y());
        break;
    case collision::hit::HIT_PLACE_FRONT:
        pos.set_y(chr->m_HitHeight * 0.5f + pos.get_y());
        math::MoveDir(pos, chr->m_HitWidth * 0.5f, chr->m_Dir);
        break;
    case collision::hit::HIT_PLACE_BACK:
        pos.set_y(chr->m_HitHeight * 0.5f + pos.get_y());
        math::MoveDir(pos, chr->m_HitWidth * 0.5f, chr->m_Dir + 180.0f);
        break;
    default:
        break;
    }
    return pos;
}

/**
 * Whether the character is in the area with the point of the case's hit place (GetAreaCheckPos); for a case without
 * one, with the point of `firstType` or that of `secondType`.
 */
template <class P>
static inline bool IsChrInArea(const Obj* obj, const P* param, chr::Chr* chr,
                               s32 firstType = collision::hit::HIT_PLACE_FOOT,
                               s32 secondType = collision::hit::HIT_PLACE_HEAD) {
    math::Vec3 pos = obj->m_CaseType == collision::hit::HIT_PLACE_NONE ? GetAreaCheckPos(firstType, chr)
                                           : GetAreaCheckPos(obj->m_CaseType, chr);
    if (IsInArea(param, pos)) {
        return true;
    }
    if (obj->m_CaseType == collision::hit::HIT_PLACE_NONE) {
        return IsInArea(param, GetAreaCheckPos(secondType, chr));
    }
    return false;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
