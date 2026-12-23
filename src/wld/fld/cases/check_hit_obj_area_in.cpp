// The check of the cases hit::EntryAreaIn sets up: wld::fld::cases::Check_HitObjAreaIn (a
// character enters an area).

#include "fake.h"
#include "wld/fld/cases/check_area.h"

namespace wld {
namespace fld {
namespace cases {

// 0x7100570c0c
void Check_HitObjAreaIn::onEntry(Obj* obj) {
    Param* param = obj->m_Param.get<Param>();
    if (param->m_Hit != nullptr) {
        param->m_Hit = nullptr;
    }
    param->m_Inside = false;
}

template <bool DiffFirst>
static inline bool IsInAreaLocal(const Check_HitObjAreaIn::Param* param, const math::Vec3& pos) {
    if (const AreaBox* box = param->m_Box; box != nullptr) {
        math::Vec3 p(pos.get_x(), pos.get_y(), pos.get_z());
        const math::Vec3* center = box->m_Center;
        math::Vec3 diff;
        const f32 (*rows)[4];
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
        const math::Vec3& half = *reinterpret_cast<const math::Vec3*>(box->m_HalfSize);
        return !(local.get_z() > half.get_z() || local.get_z() < -half.get_z()) &&
               !(local.get_x() > half.get_x()) && !(local.get_x() < -half.get_x()) &&
               !(local.get_y() > half.get_y() || local.get_y() < -half.get_y());
    }
    if (const AreaSphere* sphere = param->m_Sphere; sphere != nullptr) {
        math::Vec3 p = pos;
        if constexpr (DiffFirst) {
            f32 pz2 = p.get_z();
            // FAKE: an empty asm hides `pz2` from the optimiser.
            FAKE_VALUE_FP(pz2);
            register f32 cz asm("s5") = sphere->m_Center.get_z();
            FAKE_VALUE_FP_DEP(cz, pz2);
            f32 dz = cz - pz2;
            asm volatile("" : "+r"(sphere) : "w"(dz));
            // FAKE: the annotation hides `sphere` from the optimiser.
            const AreaSphere* sphere2 =
                reinterpret_cast<const AreaSphere*>(__builtin_annotation(
                    reinterpret_cast<uintptr_t>(sphere), "fake"));
            f32 cx = sphere->m_Center.get_x();
            f32 dx = cx - p.get_x();
            // FAKE: an empty asm hides `dx` from the optimiser and reads `dz`, which fixes their order.
            FAKE_VALUE_FP_DEP(dx, dz);
            f32 cy = sphere2->m_Center.get_y();
            FAKE_VALUE_FP_DEP(cy, dx);
            f32 dy = cy - p.get_y();
            FAKE_VALUE_FP_DEP(dy, dx);
            asm("" : "+r"(sphere) : "w"(dx), "w"(dy));
            register f32 r asm("s6") = sphere->m_Radius;
            // FAKE: an empty asm hides `r` from the optimiser and reads `dy`, which fixes their order.
            FAKE_VALUE_FP_DEP(r, dy);
            math::Vec3 d(dx, dy, dz);
            return d.LengthSquared() < r * r;
        } else {
            f32 dx = sphere->m_Center.get_x() - p.get_x();
            f32 cy = sphere->m_Center.get_y();
            register f32 pz asm("s1") = p.get_z();
            // FAKE: an empty asm hides `pz` from the optimiser.
            FAKE_VALUE_FP(pz);
            f32 py = p.get_y();
            f32 cz = sphere->m_Center.get_z();
            f32 r = sphere->m_Radius;
            FAKE_VALUE_FP_DEP(r, cz);
            f32 dy = cy - py;
            // FAKE: an empty asm hides `dy` from the optimiser and reads `r`, which fixes their order.
            FAKE_VALUE_FP_DEP(dy, r);
            f32 cz2 = cz;
            // FAKE: an empty asm hides `cz2` from the optimiser and reads `dy`, which fixes their order.
            FAKE_VALUE_FP_DEP(cz2, dy);
            f32 dz = cz2 - pz;
            math::Vec3 d(dx, dy, dz);
            return d.LengthSquared() < r * r;
        }
    }
    return false;
}

// True on the frame the character comes in.
// 0x7100570c84
bool Check_HitObjAreaIn::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    math::Vec3 pos = obj->m_CaseType == -1 ? GetAreaCheckPos(0, chr)
                                           : GetAreaCheckPos(obj->m_CaseType, chr);
    bool inside = IsInAreaLocal<false>(param, pos);
    if (!inside && obj->m_CaseType == -1) {
        inside = IsInAreaLocal<true>(param, GetAreaCheckPos(1, chr));
    }
    bool entered = inside && !param->m_Inside;
    param->m_Inside = inside;
    return entered;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
