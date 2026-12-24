#pragma once

// What the contact checks of the field's cases share.

#include "collision/hit/hit_place.h"
#include "collision/hit/relay_point.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace cases {

/** The character of a contact. */
inline chr::Chr* ContactChr(const collision::hit::RelayPoint* point) {
    return point->m_Chr;
}

// The bits of RelayPoint::m_Flags that only a contact that began this frame has (parts of RELAY_FLAG_ENTER and
// RELAY_FLAG_FIRST_ENTER).
const u32 CONTACT_BEGAN = 0x2 | 0x20;

// The hit places of a range or a blow, where several things are hit at once: FLG_NEAREST_CHECK does not count there.
const u32 RANGE_HIT_PLACES =
    collision::hit::HIT_PLACE_FLAG_HAMMER_IMPACT_RANGE | collision::hit::HIT_PLACE_FLAG_HAMMER_SHAKE_RANGE |
    collision::hit::HIT_PLACE_FLAG_HIPATTACK_IMPACT_RANGE | collision::hit::HIT_PLACE_FLAG_HIPATTACK_SHAKE_RANGE |
    collision::hit::HIT_PLACE_FLAG_KOOPABREATH | collision::hit::HIT_PLACE_FLAG_WINDHIT |
    collision::hit::HIT_PLACE_FLAG_BLASTHIT;

/**
 * The RelayPoint::m_Flags bit a contact needs to count for `obj`: that it lasts (RELAY_FLAG_STAY), or with
 * Obj::FLG_NEAREST_CHECK that it is also the first of its hit place, unless it is with an area or at one of
 * RANGE_HIT_PLACES.
 */
inline u32 ContactStayMask(const Obj* obj, const collision::hit::RelayPoint* point) {
    if ((obj->m_Flags & Obj::FLG_NEAREST_CHECK) == 0) {
        return collision::hit::RELAY_FLAG_STAY;
    }
    if (point->getObjType() == collision::hit::HITOBJTYPE_AREA ||
        ((1u << (point->m_Info->m_Place & 0x1f)) & RANGE_HIT_PLACES) != 0) {
        return collision::hit::RELAY_FLAG_STAY;
    }
    return collision::hit::RELAY_FLAG_FIRST_STAY;
}

/** True when the contact flags `flags` have all of `mask` (ContactStayMask). */
inline bool ContactStays(u32 flags, u32 mask) {
    return (mask & ~flags) == 0;
}

/** The same, written the other way round. */
inline bool ContactHasAll(u32 flags, u32 mask) {
    return (mask & flags) == mask;
}

/** Keeps the character of the contact in the case. */
inline void KeepContactChr(Obj* obj, const collision::hit::RelayPoint* point) {
    obj->m_Chr.assign(ContactChr(point));
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
