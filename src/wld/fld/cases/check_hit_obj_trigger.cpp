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
        u32 flags = point->m_Flags;
        u32 mask = ContactStayMask(obj, point);
        if (ContactHasAll(flags, mask)) {
            KeepContactChr(obj, point);
        }
        if (chr::Chr* other = ContactChr(point)) {
            obj->m_HitPos._v = other->m_Position._v;
            obj->m_HitPos._v = vsetq_lane_f32(0.0f, obj->m_HitPos._v, 3);
        }
        bool touching = ContactHasAll(flags, mask);
        // The first frame of the touch returns true without reading m_Pending back.
        bool result = false;
        if (!param->m_Touching && touching) {
            param->m_Pending = true;
            result = true;
        }
        // Tested again, not `touching`: main sets the byte from a compare made where it is stored.
        param->m_Touching = ContactHasAll(flags, mask);
        if (touching) {
            return result || param->m_Pending;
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
