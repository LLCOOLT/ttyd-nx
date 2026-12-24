// The check of the cases hit::EntryAreaIn sets up: wld::fld::cases::Check_HitObjAreaIn (a
// character enters an area).

#include "wld/fld/cases/check_area.h"

namespace wld {
namespace fld {
namespace cases {

/** A new case starts outside the area. */
void Check_HitObjAreaIn::onEntry(Obj* obj) {
    Param* param = obj->m_Param.get<Param>();
    if (param->m_Hit != nullptr) {
        param->m_Hit = nullptr;
    }
    param->m_Inside = false;
}

/**
 * IsInArea written out for this check. With `DiffFirst` the box's centre is read before its rows, as the original does
 * for the second point.
 */
template <bool DiffFirst>
static inline bool IsInAreaLocal(const Check_HitObjAreaIn::Param* param, const math::Vec3& pos) {
    if (const AreaBox* box = param->m_Box; box != nullptr) {
        math::Vec3 p(pos.get_x(), pos.get_y(), pos.get_z());
        const math::Vec3* center = box->m_Center;
        math::Vec3 diff;
        const f32(*rows)[4];
        if constexpr (DiffFirst) {
            diff = p - *center;
            rows = box->m_Rows;
        } else {
            rows = box->m_Rows;
            diff = p - *center;
        }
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
        f32 pz = p.get_z();
        const math::Vec3& center = sphere->m_Center;
        f32 cx = center.get_x();
        f32 cy = center.get_y();
        f32 cz = center.get_z();
        f32 radius = sphere->m_Radius;
        f32 dx = cx - p.get_x();
        f32 dz = cz - pz;
        f32 dy = cy - p.get_y();
        math::Vec3 d(dx, dy, dz);
        return d.LengthSquared() < radius * radius;
    }
    return false;
}

/** True on the frame the character comes in. */
bool Check_HitObjAreaIn::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    math::Vec3 pos = obj->m_CaseType == collision::hit::HIT_PLACE_NONE ? GetAreaCheckPos(collision::hit::HIT_PLACE_FOOT, chr)
                                                                       : GetAreaCheckPos(obj->m_CaseType, chr);
    bool inside = IsInAreaLocal<false>(param, pos);
    if (!inside && obj->m_CaseType == collision::hit::HIT_PLACE_NONE) {
        inside = IsInAreaLocal<true>(param, GetAreaCheckPos(collision::hit::HIT_PLACE_HEAD, chr));
    }
    bool entered = inside && !param->m_Inside;
    param->m_Inside = inside;
    return entered;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
