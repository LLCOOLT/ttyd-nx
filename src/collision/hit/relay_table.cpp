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
#include "fake.h"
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

std::string RelayPoint::getPath() const {
    std::string name(m_Chr == nullptr ? m_Info->getName().c_str() : m_Name.c_str());
    const std::string& mesh = m_Info->getMeshName();
    if (mesh == "") {
        return name;
    }
    return name + "/" + m_Info->getMeshName().c_str();
}

bool RelayPoint::isHit(const char* path) const {
    return isHit(std::string(path));
}

bool RelayPoint::isHit(const std::string& path) const {
    size_t slash = path.find("/");
    if (slash != std::string::npos && (m_Info->getType() == HIT_TYPE_SHAPE || m_Info->getType() == HIT_TYPE_MESH)) {
        std::string name = path.substr(0, slash);
        std::string mesh = path.substr(slash + 1);
        bool hit = false;
        if (name == "map") {
            if (m_ShapeGroup == SHAPE_GROUP_MAP || (m_ShapeGroup == 0 && m_Info->getType() == HIT_TYPE_MESH)) {
                hit = mesh == m_Info->getMeshName().c_str();
            }
        } else if (name == (m_Chr == nullptr ? m_Info->getName().c_str() : m_Name.c_str())) {
            hit = mesh == m_Info->getMeshName().c_str();
        }
        return hit;
    }
    return path == (m_Chr == nullptr ? m_Info->getName().c_str() : m_Name.c_str());
}

s32 RelayPoint::getObjType() const {
    switch (m_ShapeGroup) {
    case 0: {
        const HitInfo* info = m_Info;
        const ResultAreaHit* area = info->GetResult<ResultAreaHit>();
        if (area != nullptr) {
            return area->m_Type == HIT_TYPE_MESH ? HITOBJTYPE_MAP : (area->m_Type == HIT_TYPE_AREA ? HITOBJTYPE_AREA : HITOBJTYPE_NOOBJ);
        }
        return info->GetResult<result::ResultMeshHit>() != nullptr ? HITOBJTYPE_MAP : HITOBJTYPE_NOOBJ;
    }
    case SHAPE_GROUP_NPC:
        return HITOBJTYPE_NPC;
    case SHAPE_GROUP_MOBJ_MESH:
        return HITOBJTYPE_MOBJ;
    case SHAPE_GROUP_ITEM:
        return HITOBJTYPE_ITEM;
    case SHAPE_GROUP_MAP:
        return HITOBJTYPE_MAP;
    case SHAPE_GROUP_AREA:
        return HITOBJTYPE_AREA;
    case SHAPE_GROUP_MOBJ:
        return HITOBJTYPE_MOBJ;
    case SHAPE_GROUP_NPC_ATTACK:
    case SHAPE_GROUP_NPC_HAMMER_HIT:
        return HITOBJTYPE_NPC;
    }
    return HITOBJTYPE_NOOBJ;
}

/** The partners whose contacts count as Mario's (wld::chr::Chr::m_Name, UTF-8): those that ride with him. */
static bool IsRidingPartner(std::string_view name) {
    return name == "\xe3\x83\x8e\xe3\x82\xb3\xe3\x82\xbf\xe3\x83\xad\xe3\x82\xa6" ||  // Koops
           name == "\xe3\x82\xaf\xe3\x83\xa9\xe3\x82\xa6\xe3\x83\x80" ||          // Flurrie
           name == "\xe3\x83\x90\xe3\x83\xac\xe3\x83\xab";                        // Bobbery
}

/** The character of the object a shape belongs to, or null. */
static wld::chr::Chr* GetShapeChr(const ShapeObj* shape) {
    object::ObjRoot* owner = shape != nullptr ? shape->m_Owner : nullptr;
    return owner != nullptr ? owner->m_Chr : nullptr;
}

/** The type of the hit (HIT_TYPE_*), as HitInfo::getType gives it. */
static inline s32 GetHitType(const HitInfo* info) {
    const ResultAreaHit* area = info->GetResult<ResultAreaHit>();
    if (area != nullptr) {
        return area->m_Type;
    }
    return info->GetResult<result::ResultMeshHit>() != nullptr ? HIT_TYPE_MESH : HIT_TYPE_SHAPE;
}

/** The first party member when it is one that rides with Mario, or null. */
static inline wld::chr::Chr* GetRidingPartner() {
    wld::chr::Chr* partner = nullptr;
    {
        // FAKE: union with std::list<void*> forces a bitcast around getPartyList()'s sret (as in
        // party Command's LastParty), keeping the copy loop's `str [x9, #8]!`.
        union ListStorage {
            std::list<void*> raw;
            std::list<wld::fld::party::Party*> list;
            ListStorage() {}
            ~ListStorage() {}
        } storage;
        new (&storage.list) std::list<wld::fld::party::Party*>(wld::fld::g_Manager->m_PartyManager->getPartyList());
        if (storage.list.begin() != storage.list.end()) {
            wld::fld::party::Party* first = *storage.list.begin();
            partner = first;
            if (!IsRidingPartner(first->m_Name)) {
                partner = nullptr;
            }
        }
        storage.list.~list();
    }
    return partner;
}

/**
 * Mario's records: the hits on his shapes, the area hits of his shapes and the hits on the
 * attacks' shapes (SHAPE_GROUP_ATTACK).
 */
static inline void CollectInfos(std::vector<const HitInfo*>& infos, const wld::chr::Chr* mario) {
    for (object::ObjRoot* obj : ::g_Wld->m_ShapeObjManager->m_Objects) {
        for (HitInfoUnit* const& unit : obj->m_HitInfos.m_Units) {
            const HitInfo* info = unit;
            bool take = GetShapeChr(info->m_Other) == mario;
            if (!take && GetShapeChr(info->m_Self) == mario) {
                take = GetHitType(info) == HIT_TYPE_AREA;
            }
            if (!take && info->m_Other != nullptr && info->m_Other->m_Group == SHAPE_GROUP_ATTACK) {
                take = true;
            }
            if (take) {
                // FAKE: the vector's end pointer as a new value. GVN then uses the capacity end for the size in
                // push_back's growth path (`sub x25, x25, x22`), as main does; the two are equal there.
                FAKE_VALUE(reinterpret_cast<const HitInfo***>(&infos)[1]);
                infos.push_back(*reinterpret_cast<const HitInfo* const*>(&unit));
            }
        }
    }
}

/** Files one record in the table: a point at the head of the list of the record's place. */
static inline void AddPoint(RelayTable* table, const HitInfo* info, const wld::chr::Chr* mario,
                            const wld::chr::Chr* partner) {
    u32 place = info->m_Place;
    if (place == static_cast<u32>(-1) || table->m_Count >= RelayTable::POINT_MAX) {
        return;
    }
    RelayPoint* point = new (&table->m_Points[table->m_Count++]) RelayPoint();
    point->m_Prev = nullptr;
    point->m_Next = nullptr;
    point->m_Info = info;
    // The character of the other side and its shape.
    ShapeObj* shape = nullptr;
    if (GetShapeChr(info->m_Other) == partner) {
        point->m_Chr = GetShapeChr(info->m_Self);
        shape = info->m_Self;
    }
    if (GetShapeChr(info->m_Self) == mario) {
        point->m_Chr = GetShapeChr(info->m_Other);
        shape = info->m_Other;
    }
    if (GetShapeChr(info->m_Other) == mario) {
        point->m_Chr = GetShapeChr(info->m_Self);
        shape = info->m_Self;
    }
    if (shape != nullptr) {
        point->m_ShapeGroup = shape->m_Group;
    }
    if (point->m_Chr != nullptr) {
        switch (point->m_ShapeGroup) {
        case SHAPE_GROUP_ITEM:
            goto chr;
        case SHAPE_GROUP_MAP:
            goto mesh;
        case SHAPE_GROUP_AREA:
        side:
            point->m_Name = point->m_Info->getName();
            break;
        case 0:
            if (GetHitType(point->m_Info) == HIT_TYPE_AREA) {
                goto side;
            }
            [[fallthrough]];
        default:
            if (point->m_ShapeGroup == SHAPE_GROUP_MAP ||
                (point->m_ShapeGroup == 0 && GetHitType(point->m_Info) == HIT_TYPE_MESH)) {
            mesh:
                point->m_Name = point->m_Info->getName();
            } else if (point->m_Chr != nullptr) {
            chr:
                point->m_Name = point->m_Chr->m_Name;
            } else {
                point->m_Name = shape->m_Owner->m_Name;
            }
            break;
        }
    }
    RelayPoint*& head = table->m_Lists[place];
    if (head != nullptr) {
        head->m_Prev = point;
        point->m_Next = head;
    }
    head = point;
}

/** Fills the table from the records, then sets the flags of the points. */
static inline void AddPoints(RelayTable* table, std::vector<const HitInfo*>& infos, const wld::chr::Chr* mario,
                             const wld::chr::Chr* partner) {
    for (const HitInfo* info : infos) {
        AddPoint(table, info, mario, partner);
    }

    for (RelayPoint* first : table->m_Lists) {
        for (RelayPoint* point = first; point != nullptr; point = point->m_Next) {
            point->m_Flags = 0;
            switch (point->m_Info->m_State) {
            case HIT_STATE_ENTER:
                point->m_Flags = RELAY_FLAG_ENTER;
                if (point == first) {
                    first->m_Flags |= RELAY_FLAG_FIRST_ENTER;
                }
                break;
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
            }
        }
    }
}

void RelayTable::update() {
    for (size_t i = 0; m_Count > i; i++) {
        m_Points[i].~RelayPoint();
    }
    m_Count = 0;
    for (u32 i = 0; i < PLACE_MAX; i++) {
        m_Lists[i] = nullptr;
    }

    wld::chr::Chr* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return;
    }
    wld::chr::Chr* partner = GetRidingPartner();

    std::vector<const HitInfo*> infos;
    CollectInfos(infos, mario);

    AddPoints(this, infos, mario, partner);
}

RelayPoint* RelayTable::find(u32 place, const wld::chr::Chr* chr, const char* path) {
    RelayPoint* found = nullptr;
    for (RelayPoint* point = m_Lists[place]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Place == place && point->isHit(std::string(path))) {
            found = point;
            if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

RelayPoint* RelayTable::findNext(const RelayPoint* prev, u32 place, const wld::chr::Chr* chr, const char* path) {
    RelayPoint* const* first = prev != nullptr ? &prev->m_Next : &m_Lists[place];
    RelayPoint* found = nullptr;
    for (RelayPoint* point = *first; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Place == place && point->isHit(std::string(path))) {
            found = point;
            if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

// FAKE: unit-local copy of RelayPoint::getObjType() with [[likely]] on the 9 switch cases and
// __builtin_expect(..., 1) on both case-0 m_Result null checks so
// MachineBlockPlacement tail-duplicates the match check into the unconditional arms without
// regressing RelayPoint::getObjType().
static inline s32 GetObjTypeInline(const RelayPoint* point) {
    switch (point->m_ShapeGroup) {
    [[likely]] case 0: {
        const HitInfo* info = point->m_Info;
        const ResultAreaHit* area =
            __builtin_expect(info->m_Result != nullptr, 1) ? info->GetResult<ResultAreaHit>() : nullptr;
        if (area != nullptr) {
            return area->m_Type == HIT_TYPE_MESH ? HITOBJTYPE_MAP : (area->m_Type == HIT_TYPE_AREA ? HITOBJTYPE_AREA : HITOBJTYPE_NOOBJ);
        }
        // Kept (possibly original): branch hint.
        const result::ResultMeshHit* mesh =
            __builtin_expect(info->m_Result != nullptr, 1) ? info->GetResult<result::ResultMeshHit>() : nullptr;
        return mesh != nullptr ? HITOBJTYPE_MAP : HITOBJTYPE_NOOBJ;
    }
    [[likely]] case SHAPE_GROUP_NPC:
        return HITOBJTYPE_NPC;
    [[likely]] case SHAPE_GROUP_MOBJ_MESH:
        return HITOBJTYPE_MOBJ;
    // Kept (possibly original): branch hint.
    [[likely]] case SHAPE_GROUP_ITEM:
        return HITOBJTYPE_ITEM;
    [[likely]] case SHAPE_GROUP_MAP:
        return HITOBJTYPE_MAP;
    [[likely]] case SHAPE_GROUP_AREA:
        return HITOBJTYPE_AREA;
    [[likely]] case SHAPE_GROUP_MOBJ:
        return HITOBJTYPE_MOBJ;
    [[likely]] case SHAPE_GROUP_NPC_ATTACK:
    [[likely]] case SHAPE_GROUP_NPC_HAMMER_HIT:
        return HITOBJTYPE_NPC;
    }
    return HITOBJTYPE_NOOBJ;
}

RelayPoint* RelayTable::findObjType(u32 place, s32 objType) {
    RelayPoint* found = nullptr;
    for (RelayPoint* point = m_Lists[place]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Place == place && GetObjTypeInline(point) == objType) {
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
