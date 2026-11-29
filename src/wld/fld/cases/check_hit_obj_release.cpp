// The check of the cases hit::EntryRelease sets up: wld::fld::cases::Check_HitObjRelease (a
// character leaves a hit object).

#include "script/game.h"
#include "wld/fld/cases/check_hit.h"

namespace wld {
namespace fld {
namespace cases {

// True from the frame the touch ends until the case has run.
// 0x710057146c
bool Check_HitObjRelease::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point != nullptr && (ContactStayMask(obj, point) & ~point->m_Flags) == 0) {
        KeepContactChr(obj, point);
        param->m_Touching = true;
        param->m_Pending = false;
        return false;
    }
    bool hit;
    if (param->m_Touching) {
        hit = true;
        param->m_Pending = true;
    } else {
        hit = param->m_Pending;
    }
    param->m_Touching = false;
    return hit;
}

// 0x71005715d4
void Check_HitObjRelease::run(Obj* obj, chr::Chr* chr) {
    obj->m_Param.get<Param>()->m_Pending = false;
    ObjCheck::run(obj, chr);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
