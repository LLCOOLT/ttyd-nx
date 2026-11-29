// The condition of a field case: wld::fld::cases::ObjCheck, the base of the Check_* classes.
// The player's contacts of the frame come from the relay table (collision::hit::GetRelayTable).

#include <string.h>

#include <functional>
#include <string>
#include <string_view>

#include "as/context.h"
#include "as/string.h"
#include "collision/hit/relay_point.h"
#include "wld/fld/cases/obj.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/player/manager.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace cases {

namespace {

// The character of a contact: the shape of the other side is one.
// FIXME: RelayPoint::m_Shape is typed as a collision::hit::ShapeObj; the cases read it as the
// character (handle, position, map model) of the contact.
inline chr::Chr* ContactChr(const collision::hit::RelayPoint* point) {
    return reinterpret_cast<chr::Chr*>(point->m_Shape);
}

// A contact with a map object that is hidden or in a house does not count.
inline bool IsHiddenMobj(const collision::hit::RelayPoint* point) {
    mobj::Mobj* mobj = chr::DynamicCast<mobj::Mobj>(ContactChr(point));
    return mobj != nullptr && (!mobj->isVisible() || !mobj->isHouseOut());
}

}  // namespace

// The case's locator names the contact: a hit object, "<name>/<mesh>", or "map/<branch>" for
// a mesh of the map model.
// 0x710056e994
collision::hit::RelayPoint* ObjCheck::_isHit(Obj* obj, chr::Chr* chr) {
    const char* locate = obj->m_Locate;
    collision::hit::RelayPoint* found = nullptr;
    if (strstr(locate, "map/") != nullptr) {
        // A contact with the map model's mesh `branch` (or below it): the first one of every
        // group.
        std::function<void(collision::hit::RelayPoint*)> byBranch = [&found, locate](collision::hit::RelayPoint* point) {
            // 0x710056f4f0
            if (point == nullptr || point->isHit(locate) || IsHiddenMobj(point)) {
                return;
            }
            // TODO: the node name of the contact is the mesh name of its HitInfo's shape (the
            // object's type node at +0x18 of the info's shape), or a static empty string.
            std::string node;
            std::string path(locate);
            size_t slash = path.rfind('/');
            if (slash == std::string::npos) {
                if (collision::hit::CheckBranch(ContactChr(point), path, node)) {
                    found = point;
                }
                return;
            }
            std::string name(path, 0, slash);
            std::string branch(path, slash + 1, std::string::npos);
            chr::Chr* other = ContactChr(point);
            if (other != nullptr && name.size() == strlen(other->m_Name) && name.compare(other->m_Name) == 0 &&
                collision::hit::CheckBranch(other, branch, node)) {
                found = point;
            }
        };
        // By the path's start: "<name>/<mesh>" names every mesh below the name.
        std::function<void(collision::hit::RelayPoint*)> byPath = [&found, locate](collision::hit::RelayPoint* point) {
            // 0x710056f8e4
            if (point == nullptr || IsHiddenMobj(point)) {
                return;
            }
            std::string path = point->getPath();
            if (strncmp(path.c_str(), locate, strlen(locate)) == 0) {
                found = point;
            }
        };
        // TODO: which of the two the 2 KB body passes to collision::hit::ForEachRelayPoint for the
        // case's group mask, and the tests after it.
        collision::hit::ForEachRelayPoint(~0u, 0, byBranch);
        if (found == nullptr) {
            collision::hit::ForEachRelayPoint(~0u, 0, byPath);
        }
        return found;
    }
    // TODO: the walk of the points of the group m_CaseType (RelayTable::findNext, or the group's
    // list when FLAG bit 11 or 12 of the case is set), skipping hidden map objects, until one
    // isHit(locate) or (bit 11) whose getPath() starts with it.
    (void)chr;
    return found;
}

// 0x710056e7a4
void ObjCheck::run(Obj* obj, chr::Chr* chr) {
    as::Context* context = obj->m_Running.get();
    if (context == nullptr) {
        return;
    }
    context->m_LocalWork[0] = as::string(obj->m_Name);
    obj->m_Running.get()->m_LocalWork[1] = as::string(obj->m_Locate);
}

// 0x710056f1ac
bool ObjCheck::_checkAccess(Obj* obj, chr::Chr* chr, s32 balloon, bool touch) {
    player::PlayerParam* param = player::g_Manager->m_Param;
    std::string_view name(obj->m_Name);
    std::string_view locate(obj->m_Locate);
    if (!touch) {
        // Only while the player's access names the case's locator.
        const std::string& current = param->m_SEVariant;
        if (current.empty() || current.c_str() == nullptr) {
            return false;
        }
        if (strlen(current.c_str()) != locate.size() || memcmp(current.c_str(), obj->m_Locate, locate.size()) != 0) {
            return false;
        }
        player::CancelAccess(name, locate);
        return false;
    }
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point != nullptr) {
        u32 flags = point->m_Flags;
        u32 stay = collision::hit::RELAY_FLAG_STAY;
        u32 first = collision::hit::RELAY_FLAG_FIRST_STAY;
        if ((obj->m_Flags & Obj::FLAG_MESH_SIDE) != 0 && point->getPlace() != collision::hit::RELAY_PLACE_MESH_SIDE &&
            ((1u << (point->m_Info->m_Group & 0x1f)) & 0x32c30000) == 0) {
            stay = 0x10;
            first = 0x40;
        }
        player::PlayerParam* access = param;
        if (access->m_SEVariant.empty() && access->canAccess(balloon)) {
            if ((stay & flags) == 0) {
                return true;
            }
            const math::Vec3* prevPos = obj->m_HasPos ? &obj->m_PrevPos : nullptr;
            return g_Wld->m_FldManager->m_PlayerManager->m_Param->requestAccess(name, locate, balloon, &obj->m_Pos,
                                                                              prevPos, obj->m_Text.c_str());
        }
        if ((first & flags) == 0 && param->canAccess(balloon)) {
            return true;
        }
    }
    player::CancelAccess(name, locate);
    return false;
}

// 0x710056f420
void ObjCheck::onEntry(Obj* obj) {}

// 0x710056f424
void ObjCheck::onCancel(Obj* obj) {}

// 0x710056f428
void ObjCheck::onUncancel(Obj* obj) {}

}  // namespace cases
}  // namespace fld
}  // namespace wld
