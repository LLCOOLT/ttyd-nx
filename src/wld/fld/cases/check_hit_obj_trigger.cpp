// The check of the cases hit::Entry sets up: wld::fld::cases::Check_HitObjTrigger (a character
// touches a hit object).

#include "script/game.h"
#include "wld/fld/cases/check_hit.h"

namespace wld {
namespace fld {
namespace cases {

// True from the frame the touch starts until the case has run, while it lasts.
// 0x7100571640
bool Check_HitObjTrigger::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point != nullptr) {
        bool touching = ContactHasAll(point->m_Flags, ContactStayMask(obj, point));
        if (touching) {
            KeepContactChr(obj, point);
        }
        if (chr::Chr* other = ContactChr(point)) {
            obj->m_HitPos.Set(other->m_Position.get_x(), other->m_Position.get_y(), other->m_Position.get_z());
        }
        if (!param->m_Touching && touching) {
            param->m_Pending = true;
            param->m_Touching = true;
            return true;
        }
        param->m_Touching = touching;
        if (touching) {
            return param->m_Pending;
        }
    } else {
        param->m_Touching = false;
    }
    param->m_Pending = false;
    return false;
}

// 0x71005717e4
void Check_HitObjTrigger::run(Obj* obj, chr::Chr* chr) {
    obj->m_Param.get<Param>()->m_Pending = false;
    // FAKE: main passes no character (x2 is whatever the vtable call left); ObjCheck::run ignores it
    chr::Chr* unspecified;
    ObjCheck::run(obj, unspecified);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
