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

// The next point of group `group` after `prev`, or the first when `prev` is null: findNext
// without a path.
inline collision::hit::RelayPoint* NextOfGroup(collision::hit::RelayTable& table,
                                               const collision::hit::RelayPoint* prev, u32 group) {
    collision::hit::RelayPoint* const* first = prev != nullptr ? &prev->m_Next : &table.m_Lists[group];
    collision::hit::RelayPoint* found = nullptr;
    for (collision::hit::RelayPoint* point = *first; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == group) {
            found = point;
            if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

// The first point of the groups in `groupMask` that `path` names.
inline collision::hit::RelayPoint* FindInGroups(u32 groupMask, const char* path) {
    collision::hit::RelayTable& table = collision::hit::GetRelayTable();
    // FAKE: uninitialised. main leaves x2 unset before the call; find does not use its character.
    const chr::Chr* chr;
    for (u32 i = 0; i < collision::hit::RelayTable::GROUP_MAX; i++) {
        if ((groupMask >> i) & 1) {
            collision::hit::RelayPoint* point = table.find(i, chr, path);
            if (point != nullptr) {
                return point;
            }
        }
    }
    return nullptr;
}

}  // namespace

// The case's locator names the contact: a hit object, "<name>/<mesh>", or "map/<branch>" for
// a mesh of the map model.
// 0x710056e994
collision::hit::RelayPoint* ObjCheck::_isHit(Obj* obj, chr::Chr* chr) {
    const char* locate = obj->m_Locate;
    const char* mapSlash = strstr(locate, "map/");
    collision::hit::RelayPoint* found = nullptr;
    u32 mask = obj->m_CaseType == -1 ? ~0u : ~(1u << (obj->m_CaseType & 0x1f));
    u32 typeMask = obj->m_TypeMask;
    // The contact the case takes; found itself is captured by the visitors below.
    collision::hit::RelayPoint* hit;
    if ((mask & typeMask) != 0) {
        found = FindInGroups(typeMask, locate);
        if (found == nullptr) {
            if (obj->m_Flags & 0x1000) {
                collision::hit::ForEachRelayPoint(typeMask, chr, [&found, locate](collision::hit::RelayPoint* point) {
                    if (point == nullptr || point->isHit(locate) || IsHiddenMobj(point)) {
                        return;
                    }
                    const char* node = point->m_Info->getMeshName().c_str();
                    std::string path(locate);
                    size_t slash = path.rfind('/');
                    if (slash == std::string::npos) {
                        if (collision::hit::CheckBranch(ContactChr(point), locate, node)) {
                            found = point;
                        }
                        return;
                    }
                    std::string name = path.substr(0, slash);
                    std::string branch = path.substr(slash + 1);
                    if (ContactChr(point) != nullptr && name == ContactChr(point)->m_Name &&
                        collision::hit::CheckBranch(ContactChr(point), branch.c_str(), node)) {
                        found = point;
                    }
                });
            } else if (obj->m_Flags & 0x800) {
                collision::hit::ForEachRelayPoint(typeMask, chr, [&found, locate](collision::hit::RelayPoint* point) {
                    if (point == nullptr || IsHiddenMobj(point)) {
                        return;
                    }
                    std::string path = point->getPath();
                    if (strncmp(path.c_str(), locate, strlen(locate)) == 0) {
                        found = point;
                    }
                });
            }
        }
        hit = found;
    } else {
        const collision::hit::RelayPoint* prev;
        while (true) {
            prev = found;
            if (obj->m_Flags & 0x1000) {
                u32 group = obj->m_CaseType;
                found = NextOfGroup(collision::hit::GetRelayTable(), prev, group);
            } else if (obj->m_Flags & 0x800) {
                u32 group = obj->m_CaseType;
                found = NextOfGroup(collision::hit::GetRelayTable(), prev, group);
            } else {
                u32 group = obj->m_CaseType;
                found = collision::hit::GetRelayTable().findNext(prev, group, chr, locate);
            }
            if (found == nullptr) {
                return nullptr;
            }
            if (IsHiddenMobj(found)) {
                continue;
            }
            if (!found->isHit(locate)) {
                if (obj->m_Flags & 0x1000) {
                    std::string path(locate);
                    std::string branch(path);
                    size_t slash = path.rfind('/');
                    if (slash != std::string::npos) {
                        std::string name = path.substr(0, slash);
                        branch = path.substr(slash + 1);
                        if (name == "map") {
                            if (found->getPlace() != collision::hit::RELAY_PLACE_MESH) {
                                continue;
                            }
                        } else if (ContactChr(found) == nullptr || name != ContactChr(found)->m_Name) {
                            continue;
                        }
                    }
                    const char* node = found->m_Info->getMeshName().c_str();
                    if (!collision::hit::CheckBranch(ContactChr(found), branch.c_str(), node)) {
                        continue;
                    }
                } else if (obj->m_Flags & 0x800) {
                    std::string path = found->getPath();
                    if (strncmp(path.c_str(), locate, strlen(locate)) != 0) {
                        continue;
                    }
                }
            }
            if (mapSlash == nullptr) {
                hit = found;
                if (hit->getPlace() != collision::hit::RELAY_PLACE_MESH) {
                    break;
                }
            } else {
                hit = found;
                if (hit->getPlace() == collision::hit::RELAY_PLACE_MESH) {
                    break;
                }
            }
        }
    }
    if (hit != nullptr) {
        found->getPlace();
    }
    return found;
}

// 0x710056e7a4
void ObjCheck::run(Obj* obj, chr::Chr* chr) {
    if (obj->m_Running.get() == nullptr) {
        return;
    }
    obj->m_Running.get()->m_LocalWork[0] = as::string(obj->m_Name);
    obj->m_Running.get()->m_LocalWork[1] = as::string(obj->m_Locate);
}

// The player's access request; the parameter is read after the arguments.
static inline void RequestAccess(std::string_view name, std::string_view locate, s32 balloon, const math::Vec3* pos,
                                 const math::Vec3* prevPos, std::string_view text) {
    g_Wld->m_FldManager->m_PlayerManager->m_Param->requestAccess(name, locate, balloon, pos, prevPos, text);
}

// 0x710056f1ac
void ObjCheck::_checkAccess(Obj* obj, chr::Chr* chr, s32 balloon, bool touch) {
    if (!touch) {
        // Only while the player's access names the case's locator.
        const char* locate = obj->m_Locate;
        const std::string& current = player::g_Manager->m_Param->m_SEVariant;
        bool empty = current.empty();
        const char* cur = current.c_str();
        if (empty || cur == nullptr) {
            return;
        }
        if (std::string_view(cur) != std::string_view(locate)) {
            return;
        }
        player::CancelAccess(std::string_view(obj->m_Name), std::string_view(locate));
        return;
    }
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point != nullptr) {
        u32 flags = point->m_Flags;
        u32 stay;
        u32 first;
        if ((obj->m_Flags & Obj::FLAG_MESH_SIDE) != 0 && point->getPlace() != collision::hit::RELAY_PLACE_MESH_SIDE &&
            ((1u << (point->m_Info->m_Group & 0x1f)) & 0x32c30000) == 0) {
            stay = 0x10;
            first = 0x40;
        } else {
            stay = collision::hit::RELAY_FLAG_STAY;
            first = collision::hit::RELAY_FLAG_LEAVE;
        }
        player::PlayerParam* param = player::g_Manager->m_Param.get();
        bool empty = param->m_SEVariant.empty();
        const char* cur = param->m_SEVariant.c_str();
        if ((empty || cur == nullptr) && param->canAccess(balloon)) {
            if ((stay & flags) == 0) {
                return;
            }
            bool hasPos = obj->m_HasPos;
            std::string_view name(obj->m_Name);
            std::string_view locate(obj->m_Locate);
            if (hasPos) {
                RequestAccess(name, locate, balloon, &obj->m_Pos, &obj->m_PrevPos, obj->m_Text);
            } else {
                RequestAccess(name, locate, balloon, &obj->m_Pos, nullptr, obj->m_Text);
            }
            return;
        }
        if ((first & flags) == 0 && player::g_Manager->m_Param->canAccess(balloon)) {
            return;
        }
    }
    player::CancelAccess(std::string_view(obj->m_Name), std::string_view(obj->m_Locate));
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
