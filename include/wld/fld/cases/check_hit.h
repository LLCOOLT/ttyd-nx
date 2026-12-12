#pragma once

// What the contact checks of the field's cases share (inline in each check).

#include "collision/hit/relay_point.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace cases {

// The character of a contact.
// FIXME: RelayPoint::m_Shape is typed as a collision::hit::ShapeObj; the cases read it as the
// character of the contact (its handle, position and map model).
inline chr::Chr* ContactChr(const collision::hit::RelayPoint* point) {
    return reinterpret_cast<chr::Chr*>(point->m_Shape);
}

// The RelayPoint::m_Flags bit a contact needs: staying (RELAY_FLAG_STAY), or with
// Obj::FLAG_MESH_SIDE the first point of the group, unless the contact is a mesh side or of one
// of the groups 16, 17, 22, 23, 25, 28 and 29.
inline u32 ContactStayMask(const Obj* obj, const collision::hit::RelayPoint* point) {
    if ((obj->m_Flags & Obj::FLAG_MESH_SIDE) == 0) {
        return collision::hit::RELAY_FLAG_STAY;
    }
    if (point->getPlace() == collision::hit::RELAY_PLACE_MESH_SIDE ||
        ((1u << (point->m_Info->m_Group & 0x1f)) & 0x32c30000) != 0) {
        return collision::hit::RELAY_FLAG_STAY;
    }
    return collision::hit::RELAY_FLAG_FIRST_STAY;
}

// True when the contact has every flag ContactStayMask asks for.
inline bool ContactStays(u32 flags, u32 mask) { return (mask & ~flags) == 0; }

// True when the contact has all of the flags `mask` asks for.
inline bool ContactHasAll(u32 flags, u32 mask) { return (mask & flags) == mask; }

// Keeps the character of the contact in the case.
inline void KeepContactChr(Obj* obj, const collision::hit::RelayPoint* point) {
    obj->m_Chr.assign(ContactChr(point));
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
