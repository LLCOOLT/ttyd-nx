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
    (void)chr;
    const char* locate = obj->m_Locate;
    const char* mapSlash = strstr(locate, "map/");
    collision::hit::RelayPoint* found = nullptr;
    u32 mask = obj->m_CaseType != -1 ? ~(1u << (obj->m_CaseType & 0x1f)) : ~0u;
    if ((mask & obj->m_TypeMask) == 0) {
        for (;;) {
            if (obj->m_Flags & 0x1000) {
                collision::hit::RelayPoint* p =
                    found != nullptr ? found->m_Next
                                     : collision::hit::GetRelayTable().m_Lists[obj->m_CaseType];
                found = nullptr;
                for (; p != nullptr; p = p->m_Next) {
                    if (p->m_ShapeGroup == static_cast<u32>(obj->m_CaseType) &&
                        (p->m_Flags & collision::hit::RELAY_FLAG_STAY)) {
                        found = p;
                        break;
                    }
                }
            } else if (obj->m_Flags & 0x800) {
                collision::hit::RelayPoint* p =
                    found != nullptr ? found->m_Next
                                     : collision::hit::GetRelayTable().m_Lists[obj->m_CaseType];
                found = nullptr;
                for (; p != nullptr; p = p->m_Next) {
                    if (p->m_ShapeGroup == static_cast<u32>(obj->m_CaseType) &&
                        (p->m_Flags & collision::hit::RELAY_FLAG_STAY)) {
                        found = p;
                        break;
                    }
                }
            } else {
                found = collision::hit::GetRelayTable().findNext(found, obj->m_CaseType, 0, locate);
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
                    bool checkBranch = true;
                    bool matched = false;
                    if (slash != std::string::npos) {
                        std::string name(path, 0, slash);
                        branch = std::string(path, slash + 1, std::string::npos);
                        if (name == "map") {
                            if (found->getPlace() == collision::hit::RELAY_PLACE_MESH) {
                                matched = true;
                            }
                            checkBranch = false;
                        } else {
                            chr::Chr* other = ContactChr(found);
                            if (other != nullptr && name == other->m_Name) {
                                matched = true;
                            } else {
                                checkBranch = false;
                            }
                        }
                    }
                    if (checkBranch) {
                        const std::string& node = found->m_Info->getMeshName();
                        matched = collision::hit::CheckBranch(ContactChr(found), branch.c_str(), node.c_str());
                    }
                    if (!matched) {
                        continue;
                    }
                } else if (obj->m_Flags & 0x800) {
                    std::string path = found->getPath();
                    if (strncmp(path.c_str(), locate, strlen(locate)) != 0) {
                        continue;
                    }
                }
            }
            s32 place = found->getPlace();
            if (mapSlash == nullptr) {
                if (place != collision::hit::RELAY_PLACE_MESH) {
                    break;
                }
            } else {
                if (place == collision::hit::RELAY_PLACE_MESH) {
                    break;
                }
            }
        }
        return found;
    }
    for (u32 i = 0; i < 32; i++) {
        if ((mask >> i) & 1) {
            found = collision::hit::GetRelayTable().find(i, 0, locate);
            if (found != nullptr) {
                found->getPlace();
                return found;
            }
        }
    }
    if (obj->m_Flags & 0x1000) {
        std::function<void(collision::hit::RelayPoint*)> byBranch =
            [&found, locate](collision::hit::RelayPoint* point) {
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
            };
        collision::hit::ForEachRelayPoint(mask, 0, byBranch);
    } else if (obj->m_Flags & 0x800) {
        std::function<void(collision::hit::RelayPoint*)> byPath =
            [&found, locate](collision::hit::RelayPoint* point) {
                if (point == nullptr || IsHiddenMobj(point)) {
                    return;
                }
                std::string path = point->getPath();
                if (strncmp(path.c_str(), locate, strlen(locate)) == 0) {
                    found = point;
                }
            };
        collision::hit::ForEachRelayPoint(mask, 0, byPath);
    }
    if (found != nullptr) {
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
