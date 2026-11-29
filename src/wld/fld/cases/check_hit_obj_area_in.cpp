// The check of the cases hit::EntryAreaIn sets up: wld::fld::cases::Check_HitObjAreaIn (a
// character enters an area).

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

// True on the frame the character comes in.
// 0x7100570c84
bool Check_HitObjAreaIn::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    bool inside = IsChrInArea(obj, param->m_Box, param->m_Sphere, chr);
    bool entered = inside && !param->m_Inside;
    param->m_Inside = inside;
    return entered;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
