// The check of the cases hit::EntryAreaOut sets up: wld::fld::cases::Check_HitObjAreaOut (a
// character leaves an area).

#include "wld/fld/cases/check_area.h"

namespace wld {
namespace fld {
namespace cases {

// 0x7100571030
void Check_HitObjAreaOut::onEntry(Obj* obj) {
    Param* param = obj->m_Param.get<Param>();
    if (param->m_Hit != nullptr) {
        param->m_Hit = nullptr;
    }
    param->m_Inside = false;
}

// True on the frame the character goes out.
// 0x71005710a8
bool Check_HitObjAreaOut::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    bool inside = IsChrInArea(obj, param->m_Box, param->m_Sphere, chr, 2, 3);
    bool left = !inside && param->m_Inside;
    param->m_Inside = inside;
    return left;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
