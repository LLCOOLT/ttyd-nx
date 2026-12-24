// The check of the cases hit::EntryPushMsec sets up: wld::fld::cases::Check_HitObjPushMsec (a
// character pushes against a hit object for a time).

#include "collision/hit/hit_info.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/player/hammer.h"

namespace wld {
namespace fld {
namespace cases {

/**
 * True once the character has walked into the hit object's mesh (against its normal) for longer
 * than Work::m_Msec; the time runs by the field timer's frames and starts again whenever the
 * push stops.
 */
bool Check_HitObjPushMsec::check(Obj* obj, chr::Chr* chr) {
    // FAKE: with no work the pointer is a little past null, where get<Work>() would give null.
    Work* work = obj->m_Param.m_Ptr != nullptr
                     ? obj->m_Param.get<Work>()
                     : reinterpret_cast<Work*>(reinterpret_cast<u8*>(this) + 8);
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    bool pushed = false;
    if (point != nullptr) {
        u32 flags = point->m_Flags;
        u32 mask = ContactStayMask(obj, point);
        u32 hit = flags & mask;
        const collision::result::ResultMeshHit* mesh =
            point->m_Info->GetResult<collision::result::ResultMeshHit>();
        math::Vec3 normal = mesh != nullptr ? mesh->normal : math::Vec3();
        math::Vec3 dir = chr->getDirVec();
        if (hit == mask) {
            math::Vec3 move = dir * chr->m_MoveSpeed;
            if (move.Dot(normal) < -0.1f) {
                work->m_Elapsed +=
                    sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * 16.666666f;
                pushed = true;
            }
        }
    }
    if (!pushed) {
        work->m_Elapsed = 0.0f;
    }
    f32 elapsed = work->m_Elapsed;
    f32 msec = work->m_Msec;
    if (elapsed > msec) {
        KeepContactChr(obj, point);
    }
    return elapsed > msec;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
