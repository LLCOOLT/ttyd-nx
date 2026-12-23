// The check of the cases hit::EntryRelease sets up: wld::fld::cases::Check_HitObjRelease (a
// character leaves a hit object).

#include "script/game.h"
#include "wld/fld/cases/check_hit.h"

namespace wld {
namespace fld {
namespace cases {

/** True from the frame the touch ends until the case has run. */
bool Check_HitObjRelease::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    bool hit;
    // The flag cleared last: the pending one while touching, else the touch itself.
    bool* cleared;
    if (point != nullptr && ContactHasAll(point->m_Flags, ContactStayMask(obj, point))) {
        KeepContactChr(obj, point);
        hit = false;
        param->m_Touching = true;
        cleared = &param->m_Pending;
    } else {
        if (param->m_Touching) {
            hit = true;
            param->m_Pending = true;
        } else {
            hit = param->m_Pending;
        }
        cleared = &param->m_Touching;
    }
    *cleared = false;
    return hit;
}

/** Runs the case; the touch it waited to end is over. */
void Check_HitObjRelease::run(Obj* obj, chr::Chr* chr) {
    obj->m_Param.get<Param>()->m_Pending = false;
    // FAKE: main passes no character (x2 is whatever the vtable call left); ObjCheck::run ignores it
    chr::Chr* unspecified;
    ObjCheck::run(obj, unspecified);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
