// The field's partner manager (wld::fld::party::Manager).

#include <string.h>

#include <list>
#include <new>
#include <string>

#include "wld/chr/kind_cast.h"
#include "as/manager.h"
#include "dbg/draw_manager.h"
#include "fake.h"
#include "gfx/cam/viewproj.h"
#include "gfx/scene_obj.h"
#include "wld/chr/chr.h"
#include "wld/chr/hit_part.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/active.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/party/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {

// FAKE: Manager::getPartyList() for Party::updateMove (party.cpp), where main inlines it at the link; the other callers
// need the copy that party.cpp defines.
std::list<Party*> GetPartyListCopy(const Manager* manager) {
    return manager->m_PartyList;
}

// FAKE: the reset of a function's context for Party::init (party.cpp), where main inlines it only at the link.
void ResetFuncAtLink(chr::ScriptFunc* func) {
    func->m_Context.reset();
}

// The party member type of the partner whose ability is the wind (Party::m_PartyMemberType).
const s32 PARTY_MEMBER_WIND = 5;
// The group of the wind's hit part.
const u32 PART_GROUP_WIND = 5;
// Mario's player::Flags::action bits of using the wind.
const u32 PLAYER_ACTION_WIND = 0x200 | 0x800;

// Whether the context of `handle` is running.
static inline bool IsContextRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

Manager::Manager(cam::RoadData* road)
    : chr::Manager(road),
      m_Following(nullptr),
      m_ScriptEntry(false),
      m_CloudWindTimeMax(1000.0f),
      m_CloudWindTime(0.0f),
      m_CloudWindPower(1.0f),
      m_CloudWindPowerMax(1.0f) {
    m_PartyAlloc.Initialize(8, 0x20);
}

// 0x710055b644
Manager::~Manager() {
    m_PartyAlloc.Finalize();
    m_PartyList.clear();
}

std::list<Party*> Manager::getActivePartyList() {
    std::list<Party*> list;
    for (chr::Chr& chr : m_ChrList) {
        bool active = chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            Party* party = static_cast<Party*>(&chr);
            if (!type->isKindOf(Party::GetStaticType())) {
                party = nullptr;
            }
            list.push_back(party);
        }
    }
    return list;
}

Party* GetFirstActiveParty() {
    std::list<Party*> list = fld::g_Manager->m_PartyManager->getActivePartyList();
    return list.begin() == list.end() ? nullptr : list.front();
}

// Whether the wind partner is currently blowing wind.
static inline bool IsBlowingWind() {
    player::Player* mario = player::g_Manager->find("mario");
    if (mario == nullptr) {
        return false;
    }
    Party* party = g_Manager->m_Following;
    if (party == nullptr || party->m_PartyMemberType != PARTY_MEMBER_WIND) {
        return false;
    }
    bool running = IsContextRunning(party->m_Command);
    if (IsContextRunning(party->m_CancelAction)) {
        running = true;
    }
    if ((player::g_Manager->find("mario")->m_Flags->action & PLAYER_ACTION_WIND) == 0 && !running) {
        return false;
    }
    return true;
}

// The chr as a partner, or null when it is none (KindCast with the failed walk tested first).
static inline Party* CastToParty(chr::Chr* chr) {
    if (chr != nullptr) {
        const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getDefaultParam());
        const chr::ChrType* target = Party::GetStaticType();
        if (type == target) {
            return static_cast<Party*>(chr);
        }
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            return nullptr;
        }
        return static_cast<Party*>(chr);
    }
    return nullptr;
}

// 0x710055c3d0
Party* Manager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        if (strcmp(chr.m_Name, name) == 0) {
            return CastToParty(&chr);
        }
    }
    return nullptr;
}

// 0x710055c4e8
void Manager::updateLast() {}

// 0x710055ca58
bool Manager::canStartAbility() {
    if (m_PartyList.empty()) {
        return true;
    }
    for (Party* party : m_PartyList) {
        if (party->m_FloatState != nullptr && party->m_FloatState->independent) {
            if (IsContextRunning(party->m_ActionContext)) {
                return false;
            }
            if (!party->isVisible()) {
                return false;
            }
            continue;
        }
        if (!party->isVisible()) {
            continue;
        }
        if (IsContextRunning(party->m_ActionContext)) {
            return false;
        }
        if (party->m_NoFollowMove) {
            return false;
        }
        if (party->m_StopRequest.get()) {
            return false;
        }
        if (party->m_Action.get()) {
            return false;
        }
    }
    return true;
}

// 0x710055c4ec
void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(*chr);
    Party* party = chr::KindCast<Party>(chr);
    party->~Party();
    m_PartyAlloc.Free(party);
}

// 0x710055c664
void Manager::removeParty(Party* party) {
    if (party == nullptr) {
        return;
    }
    if (m_Following == party) {
        m_Following = nullptr;
    }
    // The partner after it follows what it followed.
    if (party->m_Target.isSecond) {
        Party* next = party->m_NextFollower;
        player::Player* mario = player::g_Manager->find("mario");
        mario->m_Party = next;
        mario->m_PartyNoFollowArea = false;
        if (next != nullptr) {
            next->m_Target.first = nullptr;
            next->m_Target.isSecond = true;
            next->m_Target.second = player::g_Manager->find("mario");
        }
    } else {
        Party* next = party->m_NextFollower;
        Party* prev = static_cast<Party*>(party->m_Target.first);
        if (prev != nullptr) {
            prev->m_NextFollower = next;
        }
        if (next != nullptr) {
            next->m_Target.first = prev;
            next->m_Target.second = nullptr;
            next->m_Target.isSecond = false;
        }
    }
    party->m_Target.isSecond = false;
    party->m_NextFollower = nullptr;
    party->m_Target.first = nullptr;
    party->m_Target.second = nullptr;
    if (IsContextRunning(party->m_StayEvent)) {
        as::g_Manager->stopContext(party->m_StayEvent, true);
        party->m_StayEvent.reset();
    }
    s32 i = 0;
    for (Party* p : m_PartyList) {
        if (p == party) {
            auto it = m_PartyList.begin();
            std::advance(it, i);
            m_PartyList.erase(it);
            party->m_FollowReset.m_Current = false;
            return;
        }
        i++;
    }
}

// Makes `party` follow Mario directly, ahead of the partner that did.
static inline void FollowMario(Party* party) {
    player::Player* mario = player::g_Manager->find("mario");
    Party* prev = mario->m_Party;
    mario->m_Party = party;
    party->m_Target.isSecond = true;
    party->m_Target.first = nullptr;
    party->m_Target.second = player::g_Manager->find("mario");
    if (prev != nullptr) {
        party->m_NextFollower = prev;
        prev->m_Target.isSecond = false;
        prev->m_Target.first = party;
        prev->m_Target.second = nullptr;
    }
}

// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void AddPartyLast(Manager* mgr, Party* party) {
    (void)std::distance(mgr->m_PartyList.begin(), mgr->m_PartyList.end());
    player::Player* mario = player::g_Manager->find("mario");
    Party* first = mario->m_Party;
    if (first == nullptr) {
        FollowMario(party);
    } else {
        Party* tail = first;
        Party* next = first->m_NextFollower;
        if (next != nullptr) {
            do {
                tail = next;
                next = next->m_NextFollower;
            } while (next != nullptr);
        }
        Target* target = &party->m_Target;
        target->first = tail;
        Party** nextFollowerPtr = &tail->m_NextFollower;
        // FAKE: an empty asm hides `nextFollowerPtr` from the optimiser.
        FAKE_VALUE_VOLATILE(nextFollowerPtr);
        FAKE_USE_VOLATILE(tail);
        target->isSecond = false;
        FAKE_BARRIER_VOLATILE();
        target->second = nullptr;
        *nextFollowerPtr = party;
        party->m_NextFollower = nullptr;
    }
    mgr->m_PartyList.push_back(party);
}

// 0x710055c878
void Manager::addParty(Party* party, bool last) {
    (void)std::distance(m_PartyList.begin(), m_PartyList.end());
    player::Player* mario = player::g_Manager->find("mario");
    if (!last) {
        // The new partner is the one following Mario.
        FollowMario(party);
        m_PartyList.push_front(party);
        m_Following = party;
        return;
    }
    Party* first = mario->m_Party;
    if (first == nullptr) {
        FollowMario(party);
    } else {
        Party* tail = first;
        Party* next = first->m_NextFollower;
        if (next != nullptr) {
            do {
                tail = next;
                next = next->m_NextFollower;
            } while (next != nullptr);
        }
        Party** nextFollowerPtr = &tail->m_NextFollower;
        // FAKE: an empty asm hides `nextFollowerPtr` from the optimiser.
        FAKE_VALUE_VOLATILE(nextFollowerPtr);
        Target* target = &party->m_Target;
        FAKE_VALUE_VOLATILE(target);
        target->isSecond = false;
        target->first = tail;
        target->second = nullptr;
        *nextFollowerPtr = party;
        party->m_NextFollower = nullptr;
    }
    m_PartyList.push_back(party);
}

// 0x710055cbbc
void Manager::removeAll() {
    std::list<Party*> parties = getActivePartyList();
    for (Party* party : parties) {
        removeParty(party);
    }
    m_PartyList.clear();
    player::g_Manager->find("mario")->m_Party = nullptr;
    while (!m_ChrList.empty()) {
        remove(&m_ChrList.front());
    }
}

// 0x710055cd28
PartyHandle Manager::create(const EntryParam& param) {
    Party* party = new (m_PartyAlloc.Alloc()) Party(this);
    party->init(param);
    m_ChrList.push_back(*party);
    party->setup();
    party->m_FollowReset.m_Current = false;
    // A partner placed somewhere starts there, one above the floor.
    if (param.pos.get_x() != 0.0f || param.pos.get_y() != 0.0f || param.pos.get_z() != 0.0f) {
        math::Vec3 pos = param.pos + math::Vec3(0.0f, 1.0f, 0.0f);
        // FAKE: keep the dead read of m_Position.z and the shufflevector chain for m_Position/m_SetPos/m_SetPosPrev.
        math::Vec3 tmp = pos;
        tmp.set_z(party->m_Position.get_z());
        FAKE_VALUE_FP(tmp._v);
        party->m_Position._v = __builtin_shufflevector(tmp._v, pos._v, 0, 1, 6, 3);
        party->m_SetPos._v = __builtin_shufflevector(tmp._v, party->m_Position._v, 0, 1, 6, 3);
        party->m_SetPosPrev._v = __builtin_shufflevector(tmp._v, party->m_SetPos._v, 0, 1, 6, 3);
        // FAKE: inline markPositionChanged() with FAKE_CLOBBER() so g_Counter is reloaded in the merge block.
        bool changed = true;
        if (party->m_PosChangeCount == 0) {
            party->m_PosChangeCount = 1;
        } else if (party->m_PosChangeFrame != sys::g_Counter) {
            if (++party->m_PosChangeCount == 0) {
                party->m_PosChangeCount = 1;
            }
        } else {
            changed = false;
        }
        if (changed) {
            // FAKE: an empty asm that counts as a write to memory, so that values are read again after it.
            FAKE_CLOBBER();
            party->m_PosChangeFrame = sys::g_Counter;
        }
        party->updateAttached();
    }
    return PartyHandle(party);
}

// 0x710055cebc
void Manager::entryPouchParty() {
    EntryParam param;
    param.first = true;
    param.follower = false;

    u32 id = static_cast<u32>(pouch::g_PouchData->followingParty);
    const char* name = id > 7 ? "不明" : g_PartyNames[id];
    const data::PartyData* data = data::FindPartyData(name);
    if (data != nullptr) {
        param.name = name;
        param.data = data;
        Party* party = new (m_PartyAlloc.Alloc()) Party(this);
        party->init(param);
        m_ChrList.push_back(*party);
        party->setup();
        addParty(party, false);
        if (pouch::g_PouchData->entryMode == 2) {
            party->hide();
        }
    }

    param.first = false;
    param.follower = false;
    param.pos = math::Vec3(0.0f, 0.0f, 0.0f);
    param.name = nullptr;
    param.data = nullptr;

    u32 exId = static_cast<u32>(pouch::g_PouchData->exParty - 8);
    const char* exName = exId > 12 ? "不明" : g_ExPartyNames[exId];
    const data::PartyData* exData = data::FindPartyData(exName);
    if (exData != nullptr) {
        param.first = true;
        param.name = exName;
        param.data = exData;
        Party* party = new (m_PartyAlloc.Alloc()) Party(this);
        party->init(param);
        m_ChrList.push_back(*party);
        party->setup();
        AddPartyLast(this, party);
        if (pouch::g_PouchData->entryMode == 2) {
            party->hide();
        }
    }
}

// 0x710055d1d4
void Manager::checkCancelAction() {
    Party* target = nullptr;
    for (Party* party : m_PartyList) {
        if (party == nullptr) {
            break;
        }
        bool cond = party->m_FloatState != nullptr && party->m_FloatState->independent;
        if (cond || target == nullptr) {
            target = party;
        }
    }
    if (target == nullptr) {
        return;
    }
    if (target->m_PartyMemberType == PARTY_MEMBER_WIND) {
        bool running = IsContextRunning(target->m_Command);
        if (IsContextRunning(target->m_CancelAction)) {
            running = true;
        }
        if ((player::g_Manager->find("mario")->m_Flags->action & PLAYER_ACTION_WIND) != 0 || running ||
            IsContextRunning(target->m_SubCommand)) {
            target->forceCancelAction();
            if (target->m_FloatState->actionScript != nullptr && target->m_SubCommand.get() != nullptr) {
                as::g_Manager->stopContext(target->m_SubCommand, true);
            }
            target->changeState(STATE_COMMAND, true);
            return;
        }
    }
    bool landingEffect = target->m_LandingEffect;
    target->m_LandingEffect = false;
    bool landingSE = target->m_LandingSE;
    target->m_LandingSE = false;
    target->m_PrevStateId = target->m_StateManager->m_Current->m_Id;
    target->m_StateManager->change(STATE_COMMAND);
    if (landingEffect) {
        target->m_LandingEffect = true;
    }
    if (landingSE) {
        target->m_LandingSE = true;
    }
}

// 0x710055d4f0
void Manager::startCloudWind() {
    if (!IsBlowingWind()) {
        return;
    }
    Party* party = g_Manager->m_Following;
    collision::hit::ShapeObj* wind = chr::FindPart(party->m_HitShape, "wind_hit");
    f32 power = m_CloudWindPower;
    m_CloudWindTime = 0.0f;
    m_CloudWindPowerMax = power;
    if (wind->m_ShapeKind != 5) {
        return;
    }
    if (wind->m_Owner != nullptr) {
        wind->m_Owner->m_Changed = true;
        power = m_CloudWindPowerMax;
    }
    // The wind's reach shrinks until it no longer hits the map.
    while (true) {
        collision::hit::ShapeObj* unused;
        if (!unused->isHitMap(power, wind)) {
            m_CloudWindPowerMax = power;
            return;
        }
        power -= 0.01f;
        if (power <= 0.0f) {
            break;
        }
    }
    m_CloudWindPowerMax = 0.0f;
}

// 0x710055d680
void Manager::addCloudWindTime(f32 time) {
    if (!IsBlowingWind()) {
        return;
    }
    Party* party = g_Manager->m_Following;
    collision::hit::ShapeObj* wind = chr::FindPart(party->m_HitShape, "wind_hit");
    f32 next = m_CloudWindTime + time;
    f32 power = (next / m_CloudWindTimeMax) * 0.8f + 0.2f;
    if (power > m_CloudWindPowerMax) {
        power = m_CloudWindPowerMax;
    }
    if (!wind->isHitMap(power, wind)) {
        m_CloudWindTime = next > m_CloudWindTimeMax ? m_CloudWindTimeMax : next;
    }
}

// 0x710055d808
bool Manager::isInCloudWind(const math::Vec3& pos) {
    if (!IsBlowingWind()) {
        return false;
    }
    collision::hit::ShapeObj* wind = chr::FindPart(g_Manager->m_Following->m_HitShape, "wind_hit");
    math::Vec3 p = pos;
    player::Player* mario = player::g_Manager->find("mario");
    if (wind->m_Owner != nullptr && !wind->m_Owner->isEnabled()) {
        return false;
    }
    if (!wind->m_Enabled || !wind->m_Active || wind->m_ShapeKind != 5) {
        return false;
    }
    if (wind->m_Owner != nullptr) {
        wind->m_Owner->m_Changed = true;
    }
    math::Vec3 windPos = mario->m_Position;
    f32 scale = (m_CloudWindTime / m_CloudWindTimeMax) * 0.8f + 0.2f;
    if (scale > m_CloudWindPowerMax) {
        scale = m_CloudWindPowerMax;
    }
    math::Vec3 offset = *reinterpret_cast<const math::Vec3*>(reinterpret_cast<const u8*>(wind) + 0x70);
    offset.set_x(scale * offset.get_x());
    windPos.set_y(windPos.get_y() + 0.0f);
    math::Vec3 d = p - (windPos + offset);
    math::Vec3 halfSize = *reinterpret_cast<const math::Vec3*>(reinterpret_cast<const u8*>(wind) + 0x30);
    // The half width is scaled before the depth test (main negates the product there).
    f32 halfX = halfSize.get_x() * scale;
    if (!(d.get_z() > halfSize.get_z()) && !(d.get_z() < -halfSize.get_z())) {
        if (!(d.get_x() > halfX) && !(d.get_x() < -halfX)) {
            return (!(d.get_y() > halfSize.get_y())) & (!(d.get_y() < -halfSize.get_y()));
        }
    }
    return false;
}

// 0x710055da54
bool Manager::isInCloudWindFix(const math::Vec3& pos) {
    if (!IsBlowingWind()) {
        return false;
    }
    collision::hit::ShapeObj* wind = chr::FindPart(g_Manager->m_Following->m_HitShape, "wind_hit");
    math::Vec3 p = pos;
    player::Player* mario = player::g_Manager->find("mario");
    if (wind->m_Owner != nullptr && !wind->m_Owner->isEnabled()) {
        return false;
    }
    if (!wind->m_Enabled || !wind->m_Active || wind->m_ShapeKind != 5) {
        return false;
    }
    if (wind->m_Owner != nullptr) {
        wind->m_Owner->m_Changed = true;
    }
    f32 scale = m_CloudWindPower;
    math::Vec3 windPos = mario->m_Position;
    math::Vec3 offset = *reinterpret_cast<const math::Vec3*>(reinterpret_cast<const u8*>(wind) + 0x70);
    offset.set_x(offset.get_x() * scale);
    windPos.set_y(windPos.get_y() + 0.0f);
    math::Vec3 d = p - (windPos + offset);
    math::Vec3 halfSize = *reinterpret_cast<const math::Vec3*>(reinterpret_cast<const u8*>(wind) + 0x30);
    // The half width is scaled before the depth test (main negates the product there).
    f32 halfX = halfSize.get_x() * scale;
    if (!(d.get_z() > halfSize.get_z()) && !(d.get_z() < -halfSize.get_z())) {
        if (!(d.get_x() > halfX) && !(d.get_x() < -halfX)) {
            return (!(d.get_y() > halfSize.get_y())) & (!(d.get_y() < -halfSize.get_y()));
        }
    }
    return false;
}

// FAKE: `used` keeps the table out of RelLookupTableConverter (one use), so it stays absolute 8-byte entries as main.
__attribute__((used)) static const char* const s_PartyStateNames[] = {
    "Init",
    "Stay",
    "Walk",
    "Dash",
    "Jump",
    "JumpDir",
    "Fall",
    "FallDir",
    "Landing",
    "Return",
    "Stop",
    "Command",
    "CommandHint",
    "BeginSlitMode",
    "EndSlitMode",
};

// 0x710055b87c
void Manager::drawDebugName() {
    if (m_DrawDebugName <= 0) {
        return;
    }
    dbg::g_DrawManager->m_Style2D->m_Mode = 0;
    dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
    std::list<chr::Chr*> chrs = getChrList();
    std::list<std::list<chr::Chr*>> groups;
    for (chr::Chr*& chr : chrs) {
        bool grouped;  // declared before the range test (its lifetime starts first, as in main)
        {
            math::Vec3 pos = chr->m_Position;
            if (!isDebugDrawRange(pos) || !isDebugDrawTarget(chr)) {
                continue;
            }
        }
        grouped = false;
        for (std::list<chr::Chr*>& group : groups) {
            math::Vec3 d = group.front()->m_Position - chr->m_Position;
            if (d.Dot(d) <= 1.0f) {
                group.push_back(chr);
                grouped = true;
                break;
            }
        }
        if (!grouped) {
            std::list<chr::Chr*> group;
            group.push_back(chr);
            groups.push_back(group);
        }
    }
    for (std::list<chr::Chr*>& group : groups) {
        // The group's screen position (the text drawn at it is left out of the release build).
        {
            nn::util::Vector3f screen;  // not zeroed (main stores nothing to it before the call)
            math::Vec3 world = group.front()->m_Position;
            group.front()->m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(static_cast<math::Vec3*>(&screen), world);
        }
        for (chr::Chr*& chr : group) {
            std::string text;
            std::string state = "";
            if (!chr->m_ModelLoads.m_Model->m_Visible) {
                state += "Hide";
            }
            if (chr->isCheckToHitMapLower() && !chr->isDrawn()) {
                if (state != "") {
                    state += ", ";
                }
                state += "Fly";
            }
            if (state != "") {
                state = " - " + state;
            }
            const char* id = chr->getId();
            text = std::string(chr->m_Name) + (id != nullptr ? "  [" + std::string(id) + "]" : "") + state;
            if (m_DrawDebugNameState) {
                text += "\n";
                text += "State[";
                text += s_PartyStateNames[static_cast<u32>(static_cast<Party*>(chr)->m_StateManager->m_Current->m_Id)];
                text += "]";
            }
            (void)text;
        }
    }
}

}  // namespace party
}  // namespace fld
}  // namespace wld
