// collision::hit::HitInfoList: the hit records of a shape, entered each frame and aged by update().

#include "collision/hit/shape_obj_manager.h"

#include <string.h>

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "collision/dbg/debug_flag.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/result_area_hit.h"
#include "collision/hit/shape_obj.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "global/c_collision_scene.h"
#include "math/matrix.h"
#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/manager.h"

// Kept (possibly original): the hit record pool's Initialize is inlined into every user here, but main also keeps it
// out of line (0x7100222534); an explicit instantiation emits it.
template void util::FastAllocBase<collision::hit::HitInfoUnit, 0, u8>::Pool::Initialize(u8 capacity, u32 alignment);
// Kept (possibly original): main's unit has the record pool's vtable and deleting destructor (0x7100222210) next to its
// Initialize; ShapeObjManager::createObj (another unit) reaches them through the GOT.
template class util::FastAllocMini<collision::hit::HitInfoUnit, 0>;

namespace collision {
namespace hit {

// 0x7100221af0
HitInfoList::~HitInfoList() {
    for (std::vector<HitInfoUnit*>::iterator it = m_Units.begin(), end = m_Units.end(); it != end; ++it) {
        HitInfoUnit* unit = *it;
        unit->~HitInfoUnit();
        m_Alloc.Free(unit);
    }
    m_Units.clear();
}

// A record made from `contact` in a slot of `alloc` (main copies the contact before taking the
// slot).
static inline HitInfoUnit* NewUnit(util::FastAllocMini<HitInfoUnit, 0>& alloc, HitContact contact) {
    return new (alloc.Alloc()) HitInfoUnit(contact);
}

// 0x7100221c50
void HitInfoList::entry(const HitContact& info) {
    std::vector<HitInfoUnit*>::iterator it =
        std::find_if(m_Units.begin(), m_Units.end(), [&](const HitInfoUnit* unit) { return unit->IsSame(info); });
    if (it != m_Units.end()) {
        HitInfoUnit* unit = *it;
        if (unit->m_Updated) {
            return;
        }
        unit->m_Result = info.m_Result != nullptr ? info.m_Result->Clone() : nullptr;
        (*it)->m_Updated = true;
        return;
    }
    HitInfoUnit* unit = NewUnit(m_Alloc, info);
    unit->m_Updated = true;
    m_Units.push_back(unit);
    dbg::g_DebugFlag.m_HitInfoCount = m_Alloc.m_Pool.m_Used;
}

// The state a record moves to when it was not entered again (from HIT_STATE_ENTER, STAY, LEAVE).
static const s32 sNextStateUnhit[] = {HIT_STATE_LEAVE, HIT_STATE_LEAVE, HIT_STATE_DEAD};

// 0x7100221f60
void HitInfoList::update() {
    for (std::vector<HitInfoUnit*>::iterator it = m_Units.begin(), end = m_Units.end(); it != end; ++it) {
        HitInfoUnit* unit = *it;
        if (!unit->m_Updated) {
            s32 idx = unit->m_State - HIT_STATE_ENTER;
            if (static_cast<u32>(idx) <= 2) {
                // FAKE: empty asm barrier; the game indexes with the sign-extended s32 (sxtw), which
                // the range test would otherwise let the optimiser turn into a zero extension.
                FAKE_VALUE(idx);
                unit->m_State = sNextStateUnhit[idx];
            }
        } else {
            switch (unit->m_State) {
            case HIT_STATE_NONE:
            case HIT_STATE_LEAVE:
                unit->m_State = HIT_STATE_ENTER;
                break;
            case HIT_STATE_ENTER:
                unit->m_State = HIT_STATE_STAY;
                break;
            default:
                break;
            }
        }
        unit->m_Updated = false;
    }
    std::vector<HitInfoUnit*>::iterator dead = std::partition(
        m_Units.begin(), m_Units.end(), [](const HitInfoUnit* unit) { return unit->m_State != HIT_STATE_DEAD; });
    if (dead != m_Units.end()) {
        for (std::vector<HitInfoUnit*>::iterator it = dead, end = m_Units.end(); it != end; ++it) {
            HitInfoUnit* unit = *it;
            unit->~HitInfoUnit();
            m_Alloc.Free(unit);
        }
        m_Units.erase(dead, m_Units.end());
    }
}

// 0x7100222110
const HitInfo* HitInfoList::find(std::function<bool(const HitInfo&)> pred) const {
    std::vector<HitInfoUnit*>::const_iterator it =
        std::find_if(m_Units.begin(), m_Units.end(), [pred](const HitInfoUnit* unit) { return pred(*unit); });
    return it != m_Units.end() ? *it : nullptr;
}

const std::vector<HitInfoUnit*>& HitInfoList::getUnits() const { return m_Units; }

}  // namespace hit
}  // namespace collision
