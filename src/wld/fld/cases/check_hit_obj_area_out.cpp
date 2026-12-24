// The check of the cases hit::EntryAreaOut sets up: wld::fld::cases::Check_HitObjAreaOut (a
// character leaves an area).

#include "wld/fld/cases/check_area.h"

namespace wld {
namespace fld {
namespace cases {

/** A new case starts outside the area. */
void Check_HitObjAreaOut::onEntry(Obj* obj) {
    Param* param = obj->m_Param.get<Param>();
    if (param->m_Hit != nullptr) {
        param->m_Hit = nullptr;
    }
    param->m_Inside = false;
}

/**
 * IsInArea, with the box's offset from its center taken before its rows and the sphere's radius
 * read before its offset.
 */
static inline bool IsInAreaOut(const Check_HitObjAreaOut::Param* param, const math::Vec3& pos) {
    if (const AreaBox* box = param->m_Box; box != nullptr) {
        math::Vec3 p(pos.get_x(), pos.get_y(), pos.get_z());
        math::Vec3 diff = p - *box->m_Center;
        const f32 (*rows)[4] = box->m_Rows;
        math::Mtx43 mtx;
        nn::util::neon::MatrixTranspose4x3(&mtx._m, vld1q_f32(rows[0]), vld1q_f32(rows[1]),
                                           vld1q_f32(rows[2]));
        math::Vec3 local = mtx.Transform(diff);
        const math::Vec3& half = box->m_HalfSize;
        if (local.get_z() > half.get_z() || local.get_z() < -half.get_z()) {
            return false;
        }
        if (local.get_x() > half.get_x() || local.get_x() < -half.get_x()) {
            return false;
        }
        if (local.get_y() > half.get_y() || local.get_y() < -half.get_y()) {
            return false;
        }
        return true;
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

/** The hit place the case was entered with. */
static inline s32 GetCaseType(const Obj* obj) {
    return obj->m_CaseType;
}

/** IsChrInArea for the front and the back of the character, by IsInAreaOut. */
static inline bool IsChrInAreaOut(const Obj* obj, const Check_HitObjAreaOut::Param* param,
                                  chr::Chr* chr) {
    s32 type = obj->m_CaseType == collision::hit::HIT_PLACE_NONE ? collision::hit::HIT_PLACE_FRONT : GetCaseType(obj);
    math::Vec3 pos = GetAreaCheckPos(type, chr);
    if (IsInAreaOut(param, pos)) {
        return true;
    }
    if (obj->m_CaseType == collision::hit::HIT_PLACE_NONE) {
        return IsInAreaOut(param, GetAreaCheckPos(collision::hit::HIT_PLACE_BACK, chr));
    }
    return false;
}

/** True on the frame the character goes out. */
bool Check_HitObjAreaOut::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    bool inside = IsChrInAreaOut(obj, param, chr);
    bool left = !inside && param->m_Inside;
    param->m_Inside = inside;
    return left;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
