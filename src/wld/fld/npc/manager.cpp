// The field's NPC manager (wld::fld::npc::Manager) and the NPC tests the states share
// (0x7100548d70-0x710054c0f4).

#include "util/handle.h"

// FAKE: GetHandleObject only reads, so it is declared pure here, and this unit's NpcHandle copies go through
// it and the out-of-line setLink (npc.h, docs/FAKES.md). Both are inlined only at the link: m_BattleEntries'
// growth in Manager::entryBattle (0x710054a53c) then has main's shape.
namespace util {
__attribute__((pure)) HandlePtr* GetHandleObject(const HandleBase& handle);
}  // namespace util
#define TTYD_NPC_HANDLE_COPY_DEFERRED

#include "wld/chr/kind_cast.h"
#include "wld/fld/npc/manager.h"

#include <cmath>
#include <cstring>
#include <new>
#include <string>

#include "collision/hit/hit_info.h"
#include "collision/object/obj_root.h"
#include "dbg/draw_manager.h"
#include "fake.h"
#include "gfx/cam/viewproj.h"
#include "gfx/scene_obj.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "sys/system.h"
#include "wld/btl/battle.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/battle_entries.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {

// 0x7100548d70
bool IsSameBattleSet(Npc* a, Npc* b) {
    if (a == b) {
        return false;
    }
    std::string setA = a->m_BattleSetId;
    std::string setB = b->m_BattleSetId;
    if (!setA.empty() && !setB.empty() && setA == setB) {
        return true;
    }
    return false;
}

Manager::Manager(cam::RoadData* road)
    : chr::Manager(road),
      m_Unk50(0),
      m_ReactionNpc(nullptr),
      pad_98{},
      m_DeleteEscaped(true),
      m_BattleEncountType(0),
      m_BattleAttackMode(0),
      m_BattleAttackFlag(0),
      m_HideDisabled(false) {
    m_Pool.Initialize(0x100, 0x20);
}

// 0x7100548ec8 (the pool, the battle entries and m_BattleNpc are destroyed after the body)
// 0x7100549120 (the deleting destructor)
Manager::~Manager() {
    m_Pool.Finalize();
}

// 0x7100549164
void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(*chr);
    Npc* npc = chr::KindCast<Npc>(chr);
    npc->~Npc();
    m_Pool.Free(npc);
}

// FAKE: `used` keeps the table out of RelLookupTableConverter (one use), so it stays absolute 8-byte entries as main.
__attribute__((used)) static const char* const s_NpcStateNames[] = {
    "DisposPrepare", "Prepare", "EntryWait", "Entry", "Normal", "Block", "Reaction",
    "FindPlayer", "LostPlayer", "Return", "Encount", "Escaped", "Exit",
    "ExitByFirstAttack", "ExitByDashAttack", "Draw", "Talkable", "Talking",
    "Zombie", "Pause", "Damage", "Fall", "Event", "Dead", "EventWait",
    "RangeAction", "ReactionWind",
};

// 0x71005492dc
void Manager::drawDebugName() {
    if (m_DrawDebugName <= 0) {
        return;
    }
    dbg::g_DrawManager->m_Style2D->m_Mode = 0;
    // The NPCs to label, gathered into groups less than a unit apart; each group's labels are
    // stacked at the position of its first NPC.
    std::list<Npc*> npcs = getNpcList();
    std::list<std::list<Npc*>> groups;
    for (Npc*& npc : npcs) {
        {
            math::Vec3 pos = npc->m_Position;
            if (!isDebugDrawRange(pos) || !isDebugDrawTarget(npc)) {
                continue;
            }
        }
        if (m_DrawDebugName == 2) {
            if (!npc->m_IsEnemy) {
                continue;
            }
        } else if (m_DrawDebugName == 3) {
            if (npc->m_IsEnemy) {
                continue;
            }
        }
        bool grouped = false;
        for (std::list<Npc*>& group : groups) {
            math::Vec3 d = group.front()->m_Position - npc->m_Position;
            if (d.Dot(d) <= 1.0f) {
                group.push_back(npc);
                grouped = true;
                break;
            }
        }
        if (!grouped) {
            std::list<Npc*> group;
            group.push_back(npc);
            groups.push_back(group);
        }
    }
    for (std::list<Npc*>& group : groups) {
        // The group's screen position (the text drawn at it is left out of the release build).
        {
            nn::util::Vector3f screen;  // not zeroed (main stores nothing to it before the call)
            math::Vec3 world = group.front()->m_Position;
            group.front()->m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(static_cast<math::Vec3*>(&screen), world);
        }
        for (Npc*& npc : group) {
            dbg::g_DrawManager->m_Style2D->m_Color =
                npc->m_IsEnemy ? math::Vec4(0.2f, 0.0f, 0.0f, 0.8f) : math::Vec4(0.0f, 0.2f, 0.0f, 0.8f);
            std::string text;
            std::string state = "";
            if (!npc->m_ModelLoads.m_Model->m_Visible) {
                state += "Hide";
            }
            if (npc->isCheckToHitMapLower() && !npc->isDrawn()) {
                if (state != "") {
                    state += ", ";
                }
                state += "Fly";
            }
            if (state != "") {
                state = " - " + state;
            }
            const char* id = npc->getId();
            text = std::string(npc->m_Name) + (id != nullptr ? "  [" + std::string(id) + "]" : "") + state;
            if (m_DrawDebugNameState) {
                text += "\n";
                text += "State[";
                text += s_NpcStateNames[static_cast<u32>(npc->m_StateMachine->m_Current->m_Id)];
                text += "]";
            } else if (npc->m_IsEnemy) {
                text += "\n";
                text += "[";
                text += npc->m_BattleSetData.m_Group->m_Id;
                text += "]";
                text += "(";
                text += npc->m_BattleSetId;
                text += ")";
            } else {
                bool prevExists;
                std::string prevInfo;
                npc->getActionPrevInfo(&prevExists, &prevInfo);
                if (prevExists) {
                    text += "\n";
                    text += "Prev[";
                    text += prevInfo;
                    text += "]";
                }
            }
            (void)text;
        }
    }
}

// 0x7100549e84
std::list<Npc*> Manager::getNpcList() {
    std::list<Npc*> list;
    for (chr::Chr& chr : m_ChrList) {
        bool active = chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            Npc* npc = static_cast<Npc*>(&chr);
            if (!type->isKindOf(Npc::GetStaticType())) {
                npc = nullptr;
            }
            list.push_back(npc);
        }
    }
    return list;
}

// 0x7100549fe8
Npc* Manager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            const chr::ChrType* target = Npc::GetStaticType();
            if (type != target) {
                do {
                    type = type->m_Parent;
                } while (type != nullptr && type != target);
                return type == nullptr ? nullptr : static_cast<Npc*>(&chr);
            }
            return static_cast<Npc*>(&chr);
        }
    }
    return nullptr;
}

// 0x710054a100
NpcHandle Manager::entry(const EntryData* data) {
    const DisposNpc* dispos = static_cast<const DisposNpc*>(data->dispos);
    Npc* npc = find(dispos->name);
    if (npc != nullptr) {
        if (npc->m_StateManager.isDefeated()) {
            npc->m_StateManager.setDefeat(false);
            npc->m_Position = npc->m_FirstPos;
            npc->m_Dir = npc->m_FirstDir;
            if (!npc->m_DisposHidden) {
                npc->show();
            }
            if (npc->m_StateMachine->m_Current != nullptr && npc->m_StateMachine->m_Current->m_Id != 0) {
                npc->m_PrevStateId = npc->m_StateMachine->m_Current->m_Id;
            }
            npc->m_StateMachine->change(NPC_STATE_DISPOS_PREPARE);
        }
        // FAKE (docs/FAKES.md): main keeps util::Handle<Npc>'s vtable store on this path only.
        return NpcHandle(npc, util::Handle<Npc>::DeferredTag());
    }
    npc = new (m_Pool.Alloc()) Npc(this);
    npc->entry(data);
    m_ChrList.push_back(*npc);
    return NpcHandle(npc);
}

// 0x710054a30c
void Manager::entryBattle(Npc* npc, s32 arg1, s32 arg2, s32 mode) {
    m_BattleEncountType = arg1;
    m_BattleAttackMode = arg2;
    m_BattleAttackFlag = mode;
    npc->m_BattleStarted = false;
    m_BattleEntries.push_back(NpcHandle(npc));
}

s32 GetBattleEntryNum(const Manager* manager) {
    return static_cast<s32>(manager->m_BattleEntries.size());
}

NpcHandle GetBattleEntry(const Manager* manager, s32 index) {
    return manager->m_BattleEntries.at(index);
}

void ChangeStateBattleEntries(Manager* manager, NpcStateId state) {
    std::vector<NpcHandle>::iterator it = manager->m_BattleEntries.begin();
    std::vector<NpcHandle>::iterator end = manager->m_BattleEntries.end();
    if (it == end) {
        return;
    }
    for (++it; it != end; ++it) {
        it->get()->changeState(state, false);
    }
}

// 0x710054a6e0
void Manager::onBattleEnd() {
    std::list<Npc*> npcs = getNpcList();
    for (std::list<Npc*>::iterator it = npcs.begin(); it != npcs.end(); ++it) {
        (*it)->resumeMainAction();
    }
}

// 0x710054ae24
void Manager::setBattleResult(s32 result) {
    for (std::vector<NpcHandle>::iterator it = m_BattleEntries.begin(), end = m_BattleEntries.end(); it != end; ++it) {
        Npc* npc = it->get();
        if (npc == nullptr) {
            continue;
        }
        if (result == 1) {
            if ((m_BattleAttackFlag & 2) == 0) {
                npc->changeStateExit(1);
                std::list<Npc*> npcs = getNpcList();
                for (Npc*& other : npcs) {
                    if (!other->m_AreaEncountDisabled && IsSameBattleSet(it->get(), other)) {
                        other->changeStateExit(1);
                    }
                }
            }
        } else if (result == 4) {
            if ((m_BattleAttackFlag & 2) == 0) {
                npc->changeState(NPC_STATE_ESCAPED, false);
                std::list<Npc*> npcs = getNpcList();
                for (Npc*& other : npcs) {
                    if (!other->m_AreaEncountDisabled && IsSameBattleSet(it->get(), other)) {
                        other->changeState(NPC_STATE_ESCAPED, false);
                    }
                }
            }
        } else if (result == 6) {
            npc->changeState(NPC_STATE_DRAW, false);
        }
    }
}

// The flag an NPC's defeat is kept in: "<map>_<prefix>_<name>_DEFEAT" style names built from the
// field's map, the entry's prefix and, for an NPC without a prowl route, "NPC_" or
// "NPC_MapGroup_<n>_" by the map's NPC group.
// TODO: the exact pieces (0x710054a7f8 and 0x710054ab08 build them the same way) are not
// followed: the appended strings are not read yet.
static inline std::string DefeatFlag(const NpcEntry* entry) {
    const DisposNpc* dispos = reinterpret_cast<const DisposNpc*>(entry);
    std::string flag;
    flag += fld::g_Manager->m_GmapManager->getGmap()->m_Name;
    flag += "_";
    flag += dispos->name;
    return flag;
}

// Appends `n` in decimal. Inlined, so its to_string temporary gets the first stack slot (shared
// with the "NPC_" name), which keeps the two name arms' assignments apart.
static inline void AppendNumber(std::string& s, s32 n) { s += std::to_string(n); }

// 0x710054a7f8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void NpcEntry::setDefeat(bool defeat) {
    const DisposNpc* dispos = reinterpret_cast<const DisposNpc*>(this);
    std::string flag = DefeatFlag(this);
    if (dispos->modelName != nullptr) {
        if (std::strcmp(dispos->modelName, "GF") == 0) {
            pouch::g_Switch->setGswf(flag.c_str(), defeat);
        } else if (std::strcmp(dispos->modelName, "CF") == 0) {
            pouch::g_Switch->setLswf("COURCE", flag.c_str(), defeat);
        } else {
            pouch::g_Switch->setLswf(dispos->modelName, flag.c_str(), defeat);
        }
    } else {
        std::string lswf;
        const gmap::MapData* mapData = fld::g_Manager->m_MapData;
        if (mapData != nullptr && mapData->m_GroupName != nullptr &&
            std::strcmp(mapData->m_GroupName, "グループ") == 0) {
            std::string tmp = "NPC_MapGroup_";
            AppendNumber(tmp, mapData->m_NpcGroup);
            lswf = tmp;
        } else {
            std::string tmp = "NPC_";
            tmp += dispos->dataName;
            lswf = tmp;
        }
        pouch::g_Switch->setLswf(lswf.c_str(), flag.c_str(), defeat);
    }
}

// 0x710054ab08
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool NpcEntry::isDefeated() {
    const DisposNpc* dispos = reinterpret_cast<const DisposNpc*>(this);
    std::string flag = DefeatFlag(this);
    if (dispos->modelName != nullptr) {
        if (std::strcmp(dispos->modelName, "GF") == 0) {
            if (pouch::g_Switch->getGswf(flag.c_str())) {
                return true;
            }
        } else if (std::strcmp(dispos->modelName, "CF") == 0) {
            if (pouch::g_Switch->getLswf("COURCE", flag.c_str())) {
                return true;
            }
        } else {
            if (pouch::g_Switch->getLswf(dispos->modelName, flag.c_str())) {
                return true;
            }
        }
    } else {
        std::string lswf;
        const gmap::MapData* mapData = fld::g_Manager->m_MapData;
        if (mapData != nullptr && mapData->m_GroupName != nullptr &&
            std::strcmp(mapData->m_GroupName, "グループ") == 0) {
            std::string tmp = "NPC_MapGroup_";
            AppendNumber(tmp, mapData->m_NpcGroup);
            lswf = tmp;
        } else {
            std::string tmp = "NPC_";
            tmp += dispos->dataName;
            lswf = tmp;
        }
        if (pouch::g_Switch->getLswf(lswf.c_str(), flag.c_str())) {
            return true;
        }
    }
    return false;
}

static inline const void* GetShapeOwner(const collision::hit::ShapeObj* shape) {
    if (shape == nullptr || shape->m_Owner == nullptr) {
        return nullptr;
    }
    return shape->m_Owner->m_User;
}

// 0x710054b730
bool IsBlocked(const Npc* npc, const player::Player* player) {
    if (npc->m_IsEnemy) {
        return false;
    }
    if (npc->m_Ride != nullptr && npc->m_Ride->chr.get() != nullptr) {
        return false;
    }
    if (const_cast<player::Player*>(player)->isLowPriorityStop()) {
        return false;
    }
    if (!npc->m_BlockDisabled) {
        const collision::object::ObjRoot* obj =
            reinterpret_cast<const collision::object::ObjRoot*>(npc->m_HitShape);
        const collision::hit::HitInfo* hit = obj->m_HitInfos.find(
            [player](const collision::hit::HitInfo& info) {
                bool owned = GetShapeOwner(info.m_Other) == player;
                bool inGroup = ((1u << (info.m_Group & 0x1f)) & 0xc) != 0;
                return owned && inGroup;
            });
        if (hit != nullptr) {
            return true;
        }
    }
    return false;
}

// 0x710054b870
bool IsAccessedByPlayer(const Npc* npc, const player::Player* player) {
    if (npc->m_IsEnemy) {
        return false;
    }
    if (npc->m_Ride != nullptr && npc->m_Ride->chr.get() != nullptr) {
        return false;
    }
    if (const_cast<player::Player*>(player)->isLowPriorityStop()) {
        return false;
    }
    const collision::object::ObjRoot* obj =
        reinterpret_cast<const collision::object::ObjRoot*>(npc->m_HitShape);
    const collision::hit::ShapeObj* access = obj->FindShape("access");
    const std::vector<collision::hit::HitInfoUnit*>& units = obj->m_HitInfos.m_Units;
    std::vector<collision::hit::HitInfoUnit*>::const_iterator it = std::find_if(
        units.begin(), units.end(),
        [access](const collision::hit::HitInfoUnit* unit) { return (unit->m_Self == access) & (unit->m_State != 3); });
    const collision::hit::HitInfo* hit = it != units.end() ? *it : nullptr;
    if (hit == nullptr) {
        return false;
    }
    return GetShapeOwner(hit->m_Other) == player;
}

bool IsTalkOffered(const Npc* npc) {
    const chr::Access* access = npc->m_Access;
    return access != nullptr && access->offered && access->offeredSeen && access->balloonSubType == 2;
}

// The player's "." part (its body), or a default shape when it has none.
// FAKE: always_inline (docs/FAKES.md): main reads the body part at each test.
__attribute__((always_inline)) static inline const collision::hit::ShapeObj* GetBodyPart(const player::Player* player) {
    collision::hit::ShapeObj* part =
        reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)->m_Shapes.GetShape(".");
    if (part == nullptr) {
        static collision::hit::ShapeObj s_DefaultPart = [] {
            collision::hit::ShapeObj empty;
            empty.m_Active = false;
            return empty;
        }();
        part = &s_DefaultPart;
    }
    return part;
}

// The tests of IsFindPlayer, written as main's helpers: the flag pairs read through references
// (both bytes loaded and or-ed, no branch between), the area and view copied inside the helpers
// (their by-value copies then share one stack slot).
static inline bool IsFindStopped(const Npc& npc) {
    return npc.m_FindDisabled || npc.m_FindPaused;
}

static inline bool IsStarMode(const player::Player& player) {
    return player.m_Star || player.m_StarRequest;
}

static inline bool IsInTraceArea(const Npc* npc, const chr::Chr* target) {
    return IsInsideArea(npc->m_TraceArea, target);
}

static inline bool IsInView(const Npc* npc, const chr::Chr* target) {
    return IsInsideView(npc->m_View, npc, target);
}

// 0x710054b9c0
bool IsFindPlayer(const Npc* npc, const player::Player* player) {
    if (!npc->m_IsEnemy || IsFindStopped(*npc)) {
        return false;
    }
    if (IsStarMode(*player)) {
        return false;
    }
    if ((player->m_StatusFlags & 0x40) != 0) {
        return false;
    }
    if (GetBodyPart(player)->m_Group == 4) {
        return false;
    }
    if (!const_cast<player::Player*>(player)->isEnableEncount()) {
        return false;
    }
    if ((player->m_Flags->event & 0x1000) != 0) {
        return false;
    }
    if (npc->m_FindManually) {
        return true;
    }
    if (npc->m_ViewLine) {
        return false;
    }
    if (!IsInTraceArea(npc, player)) {
        return false;
    }
    return IsInView(npc, player);
}

// 0x710054bb70
bool IsLostPlayer(const Npc* npc, const player::Player* player) {
    if (!npc->m_IsEnemy || IsFindStopped(*npc)) {
        return true;
    }
    if ((player->m_StatusFlags & 0x40) != 0 || (player->m_Flags->event & 0x1000) != 0) {
        return true;
    }
    if (GetBodyPart(player)->m_Group == 4 || !const_cast<player::Player*>(player)->isEnableEncount()) {
        return true;
    }
    bool lost = true;
    if (npc->m_FindManually || IsInsideView(npc->m_View, npc, player) || IsInsideArea(npc->m_TraceArea, player)) {
        lost = false;
    }
    return lost;
}

// 0x710054bd00
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::updateFreeFall() {
    if (m_Floating) {
        if (m_FloorOffset == 0.0f) {
            return;
        }
        f32 range = std::fabsf(m_FloorOffset) + 10.0f;
        math::Vec3 offset(0.0f, range, 0.0f);
        CollisionSegment seg;
        seg.m_Start = m_Position + offset;
        seg.m_End = m_Position - offset;
        CollisionResult res;
        if (g_CollisionScene->checkSegment(&res, seg, nullptr, 0x0210b6c084318b15ULL)) {
            // FAKE: `this` passed through FAKE_VALUE (docs/FAKES.md): main loads m_FloorOffset as a
            // scalar (ldr s0); with `this`'s dereferenceable size known, VectorCombine widens the
            // splat's load to 8 bytes (ldr d0).
            Npc* self = this;
            FAKE_VALUE(self);
            self->m_Position = res.m_Hit.m_Pos + math::Vec3Static::UnitY() * self->m_FloorOffset;
        }
        return;
    }
    if (!isCheckToHitMap() || !isCheckToHitMapLower() || !isCheckMapAdhere() ||
        m_FreeFallDisabled || m_LowerCheckDisabled) {
        return;
    }
    if (m_Ride != nullptr && m_Ride->chr.get() != nullptr) {
        return;
    }
    if ((sys::GetActiveSystemFlags() & m_SystemFlag) != 0) {
        return;
    }
    if (m_DrawFlags & 0x80) {
        m_FallSpeed = 0.0f;
    } else {
        f32 accel = -100.0f * 0.033333f;
        f32 speed = m_FallSpeed + accel;
        m_FallSpeed = speed;
        f32 delta = (speed + accel * 0.5f) * 0.033333f;
        m_Position.set_y(m_Position.get_y() + delta);
    }
}

// 0x710054c048
chr::ChrHandle NpcHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

}  // namespace npc
}  // namespace fld
}  // namespace wld
