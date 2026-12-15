// collision::hit::RelayPoint and RelayTable: the player's contacts collected from the hit records.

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

namespace collision {
namespace hit {

// 0x710022270c
std::string RelayPoint::getPath() const {
    std::string name(m_Shape == nullptr ? m_Info->getName().c_str() : m_Name.c_str());
    const std::string& mesh = m_Info->getMeshName();
    if (mesh == "") {
        return name;
    }
    return name + "/" + m_Info->getMeshName().c_str();
}

// 0x7100222a98
bool RelayPoint::isHit(const char* path) const {
    return isHit(std::string(path));
}

// 0x7100222ba0
bool RelayPoint::isHit(const std::string& path) const {
    size_t slash = path.find("/");
    if (slash != std::string::npos && (m_Info->getType() == HIT_TYPE_SHAPE || m_Info->getType() == HIT_TYPE_MESH)) {
        std::string name = path.substr(0, slash);
        std::string mesh = path.substr(slash + 1);
        bool hit = false;
        if (name == "map") {
            if (m_ShapeGroup == 0x100 || (m_ShapeGroup == 0 && m_Info->getType() == HIT_TYPE_MESH)) {
                hit = mesh == m_Info->getMeshName().c_str();
            }
        } else if (name == (m_Shape == nullptr ? m_Info->getName().c_str() : m_Name.c_str())) {
            hit = mesh == m_Info->getMeshName().c_str();
        }
        return hit;
    }
    return path == (m_Shape == nullptr ? m_Info->getName().c_str() : m_Name.c_str());
}

// 0x7100222f34
s32 RelayPoint::getPlace() const {
    switch (m_ShapeGroup) {
    case 0: {
        const HitInfo* info = m_Info;
        const ResultAreaHit* area = info->GetResult<ResultAreaHit>();
        if (area != nullptr) {
            return area->m_Type == 2 ? RELAY_PLACE_MESH : (area->m_Type == 3 ? RELAY_PLACE_MESH_SIDE : RELAY_PLACE_NONE);
        }
        return info->GetResult<result::ResultMeshHit>() != nullptr ? RELAY_PLACE_MESH : RELAY_PLACE_NONE;
    }
    case 2:
        return RELAY_PLACE_OTHER;
    case 8:
        return RELAY_PLACE_SHAPE;
    case 0x10:
        return 3;
    case 0x100:
        return RELAY_PLACE_MESH;
    case 0x200:
        return RELAY_PLACE_MESH_SIDE;
    case 0x800:
        return RELAY_PLACE_SHAPE;
    case 0x4000:
    case 0x8000:
        return RELAY_PLACE_OTHER;
    }
    return RELAY_PLACE_NONE;
}

// The partners whose contacts do not count as Mario's (wld::chr::Chr::m_Name, UTF-8).
static bool IsSeparatePartner(const char* name) {
    return strcmp(name, "\xe3\x83\x90\xe3\x83\xac\xe3\x83\xab") == 0 ||                          // Bobbery
           strcmp(name, "\xe3\x82\xaf\xe3\x83\xa9\xe3\x82\xa6\xe3\x83\x80") == 0 ||              // Flurrie
           strcmp(name, "\xe3\x83\x8e\xe3\x82\xb3\xe3\x82\xbf\xe3\x83\xad\xe3\x82\xa6") == 0;  // Koops
}

// The object a shape belongs to, or null.
static object::ObjRoot* GetShapeOwner(const ShapeObj* shape) {
    return shape != nullptr ? shape->m_Owner : nullptr;
}

// 0x7100223114
void RelayTable::update() {
    for (size_t i = 0; i < m_Count; i++) {
        m_Points[i].m_Name.clear();
        m_Points[i].m_Name.shrink_to_fit();
    }
    m_Count = 0;
    for (u32 i = 0; i < GROUP_MAX; i++) {
        m_Lists[i] = nullptr;
    }

    wld::chr::Chr* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return;
    }
    object::ObjRoot* marioObj = reinterpret_cast<object::ObjRoot*>(mario->m_HitShape);
    wld::chr::Chr* partner = nullptr;
    std::list<wld::fld::party::Party*> parties = wld::fld::g_Manager->m_PartyManager->getPartyList();
    if (!parties.empty()) {
        wld::fld::party::Party* first = parties.front();
        if (!IsSeparatePartner(first->m_Name)) {
            partner = first;
        }
    }

    // Mario's records: the hits of his shapes, the area hits of type 3 on him and the hits of the
    // shapes in group 0x10000.
    std::vector<const HitInfo*> infos;
    std::vector<object::ObjRoot*>& objects = ::g_Wld->m_ShapeObjManager->m_Objects;
    for (std::vector<object::ObjRoot*>::iterator obj = objects.begin(); obj != objects.end(); ++obj) {
        std::vector<HitInfoUnit*>& units = (*obj)->m_HitInfos.m_Units;
        for (std::vector<HitInfoUnit*>::iterator it = units.begin(); it != units.end(); ++it) {
            const HitInfo* info = *it;
            bool take = GetShapeOwner(info->m_Other) == marioObj;
            if (!take && GetShapeOwner(info->m_Self) == marioObj) {
                const ResultAreaHit* area = info->GetResult<ResultAreaHit>();
                take = area != nullptr && area->m_Type == 3;
            }
            if (!take && info->m_Other != nullptr && info->m_Other->m_Group == 0x10000) {
                take = true;
            }
            if (take) {
                infos.push_back(info);
            }
        }
    }

    for (std::vector<const HitInfo*>::iterator it = infos.begin(); it != infos.end(); ++it) {
        const HitInfo* info = *it;
        u32 group = info->m_Group;
        if (group == static_cast<u32>(-1) || m_Count >= POINT_MAX) {
            continue;
        }
        RelayPoint* point = &m_Points[m_Count++];
        point->m_Info = info;
        point->m_Prev = nullptr;
        point->m_Next = nullptr;
        point->m_Shape = nullptr;
        point->m_Flags = 0;
        point->m_ShapeGroup = 0;
        // The shape of the other side: the one that is not Mario's (or the partner's).
        object::ObjRoot* other = GetShapeOwner(info->m_Other);
        if (other == reinterpret_cast<object::ObjRoot*>(partner) || other == marioObj) {
            point->m_Shape = info->m_Self;
        } else {
            point->m_Shape = info->m_Other;
        }
        if (point->m_Shape != nullptr) {
            point->m_ShapeGroup = point->m_Shape->m_Group;
            switch (point->m_ShapeGroup) {
            case 0x10:
                point->m_Name = point->m_Shape->m_Name;
                break;
            case 0x100:
            case 0x200:
                point->m_Name = info->getName();
                break;
            default:
                if (point->m_ShapeGroup == 0 && info->getType() == HIT_TYPE_MESH) {
                    point->m_Name = info->getName();
                } else {
                    point->m_Name = point->m_Shape->m_Name;
                }
                break;
            }
        }
        RelayPoint*& head = m_Lists[group];
        if (head != nullptr) {
            head->m_Prev = point;
            point->m_Next = head;
        }
        head = point;
    }

    for (u32 i = 0; i < GROUP_MAX; i++) {
        RelayPoint* first = m_Lists[i];
        for (RelayPoint* point = first; point != nullptr; point = point->m_Next) {
            point->m_Flags = 0;
            switch (point->m_Info->m_State) {
            case HIT_STATE_LEAVE:
                point->m_Flags = RELAY_FLAG_LEAVE;
                if (point == first) {
                    first->m_Flags |= RELAY_FLAG_FIRST_LEAVE;
                }
                break;
            case HIT_STATE_STAY:
                point->m_Flags = RELAY_FLAG_STAY;
                if (point == first) {
                    first->m_Flags |= RELAY_FLAG_FIRST_STAY;
                }
                break;
            case HIT_STATE_ENTER:
                point->m_Flags = RELAY_FLAG_ENTER;
                if (point == first) {
                    first->m_Flags |= RELAY_FLAG_FIRST_ENTER;
                }
                break;
            }
        }
    }
}

// 0x7100223940
RelayPoint* RelayTable::find(u32 group, const wld::chr::Chr* chr, const char* path) {
    RelayPoint* found = nullptr;
    for (RelayPoint* point = m_Lists[group]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == group && point->isHit(std::string(path))) {
            found = point;
            if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

// 0x7100223a94
RelayPoint* RelayTable::findNext(const RelayPoint* prev, u32 group, u32 unused, const char* path) {
    RelayPoint* const* first = prev != nullptr ? &prev->m_Next : &m_Lists[group];
    RelayPoint* found = nullptr;
    for (RelayPoint* point = *first; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == group && point->isHit(std::string(path))) {
            found = point;
            if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

// FAKE: unit-local copy of RelayPoint::getPlace() with [[likely]] on the 9 switch cases and
// __builtin_expect(..., 1) on both case-0 m_Result null checks (docs/FAKES.md) so
// MachineBlockPlacement tail-duplicates the match check into the unconditional arms without
// regressing RelayPoint::getPlace().
static inline s32 getPlaceFindKind(const RelayPoint* point) {
    switch (point->m_ShapeGroup) {
    [[likely]] case 0: {
        const HitInfo* info = point->m_Info;
        const ResultAreaHit* area =
            __builtin_expect(info->m_Result != nullptr, 1) ? info->GetResult<ResultAreaHit>() : nullptr;
        if (area != nullptr) {
            return area->m_Type == 2 ? RELAY_PLACE_MESH : (area->m_Type == 3 ? RELAY_PLACE_MESH_SIDE : RELAY_PLACE_NONE);
        }
        const result::ResultMeshHit* mesh =
            __builtin_expect(info->m_Result != nullptr, 1) ? info->GetResult<result::ResultMeshHit>() : nullptr;
        return mesh != nullptr ? RELAY_PLACE_MESH : RELAY_PLACE_NONE;
    }
    [[likely]] case 2:
        return RELAY_PLACE_OTHER;
    [[likely]] case 8:
        return RELAY_PLACE_SHAPE;
    [[likely]] case 0x10:
        return 3;
    [[likely]] case 0x100:
        return RELAY_PLACE_MESH;
    [[likely]] case 0x200:
        return RELAY_PLACE_MESH_SIDE;
    [[likely]] case 0x800:
        return RELAY_PLACE_SHAPE;
    [[likely]] case 0x4000:
    [[likely]] case 0x8000:
        return RELAY_PLACE_OTHER;
    }
    return RELAY_PLACE_NONE;
}

// 0x7100223bfc
RelayPoint* RelayTable::findKind(u32 group, s32 place) {
    RelayPoint* found = nullptr;
    for (RelayPoint* point = m_Lists[group]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == group && getPlaceFindKind(point) == place) {
            found = point;
            if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

}  // namespace hit
}  // namespace collision
