// The field's partner manager (wld::fld::party::Manager).

#include <string.h>

#include <list>
#include <new>

#include "as/manager.h"
#include "wld/chr/chr.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {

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

// The partner the wind comes from: the following one, when it is the wind partner and its
// command runs or Mario uses the wind; null otherwise.
static inline Party* GetBlowingParty() {
    player::Player* mario = player::g_Manager->find("mario");
    Party* party = g_Manager->m_Following;
    if (mario == nullptr || party == nullptr || party->m_PartyMemberType != PARTY_MEMBER_WIND) {
        return nullptr;
    }
    bool running = IsContextRunning(party->m_Command) || IsContextRunning(party->m_CancelAction);
    if ((player::g_Manager->find("mario")->m_Flags->action & PLAYER_ACTION_WIND) == 0 && !running) {
        return nullptr;
    }
    return party;
}

// 0x710055c3d0
Party* Manager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        if (strcmp(chr.m_Name, name) == 0) {
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            return type->isKindOf(Party::GetStaticType()) ? static_cast<Party*>(&chr) : nullptr;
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
    Party* party = chr::DynamicCast<Party>(chr);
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
    Party* next = party->m_NextFollower;
    if (party->m_Target.isSecond) {
        player::Player* mario = player::g_Manager->find("mario");
        mario->m_Party = next;
        mario->m_PartyNoFollowArea = false;
        if (next != nullptr) {
            next->m_Target.first = nullptr;
            next->m_Target.isSecond = true;
            next->m_Target.second = player::g_Manager->find("mario");
        }
    } else {
        Party* prev = static_cast<Party*>(party->m_Target.first);
        if (prev != nullptr) {
            prev->m_NextFollower = next;
        }
        if (next != nullptr) {
            next->m_Target.isSecond = false;
            next->m_Target.first = prev;
            next->m_Target.second = nullptr;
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
    for (auto it = m_PartyList.begin(); it != m_PartyList.end(); ++it) {
        if (*it == party) {
            m_PartyList.erase(it);
            party->m_FollowReset.m_Current = false;
            return;
        }
    }
}

// Makes `party` follow Mario directly, ahead of the partner that did.
static inline void FollowMario(Party* party) {
    player::Player* mario = player::g_Manager->find("mario");
    Party* first = mario->m_Party;
    mario->m_Party = party;
    party->m_Target.isSecond = true;
    party->m_Target.first = nullptr;
    party->m_Target.second = player::g_Manager->find("mario");
    if (first != nullptr) {
        party->m_NextFollower = first;
        first->m_Target.isSecond = false;
        first->m_Target.first = party;
        first->m_Target.second = nullptr;
    }
}

// 0x710055c878
void Manager::addParty(Party* party, bool last) {
    if (!last) {
        // The new partner is the one following Mario.
        FollowMario(party);
        m_PartyList.push_front(party);
        m_Following = party;
        return;
    }
    Party* first = player::g_Manager->find("mario")->m_Party;
    if (first == nullptr) {
        FollowMario(party);
    } else {
        Party* tail = first;
        while (tail->m_NextFollower != nullptr) {
            tail = tail->m_NextFollower;
        }
        party->m_Target.isSecond = false;
        party->m_Target.first = tail;
        party->m_Target.second = nullptr;
        tail->m_NextFollower = party;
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
    m_ChrList.push_front(*party);
    party->setup();
    party->m_FollowReset.m_Current = false;
    // A partner placed somewhere starts there, one above the floor.
    if (param.pos[0] != 0.0f || param.pos[1] != 0.0f || param.pos[2] != 0.0f) {
        party->setPos(param.pos[0] + 0.0f, param.pos[1] + 1.0f, param.pos[2] + 0.0f);
        party->updateAttached();
    }
    return PartyHandle(party);
}

// 0x710055cebc
void Manager::entryPouchParty() {
    // TODO: makes the partner the pouch has out (pouch party index 0-7, by the name table at
    // 0x7100ebe850) and the follower (index 8-20, table 0x7100ebe8d0) when FindPartyData knows
    // them, adds the first ahead of Mario and the second at the end, and hides both on a map
    // entered in mode 2 (pouch + 0x4862).
}

// 0x710055d1d4
void Manager::checkCancelAction() {
    // TODO: takes the last partner that does not float; a wind partner whose action or command
    // runs is force-cancelled (Party::forceCancelAction, stopping its sub-command) and the
    // others go to state 11, keeping their state before it at 0x2420 (796 bytes).
}

// 0x710055d4f0
void Manager::startCloudWind() {
    Party* party = GetBlowingParty();
    if (party == nullptr) {
        return;
    }
    chr::HitShape::Part* wind = party->m_HitShape->findPart("wind_hit");
    f32 power = m_CloudWindPower;
    m_CloudWindTime = 0.0f;
    m_CloudWindPowerMax = power;
    if (wind->group != PART_GROUP_WIND) {
        return;
    }
    if (wind->shape != nullptr) {
        wind->shape->sizeRead = true;
        power = m_CloudWindPowerMax;
    }
    // The wind's reach shrinks until it no longer hits the map.
    do {
        if (!wind->isHitMap(power, wind)) {
            m_CloudWindPowerMax = power;
            return;
        }
        power -= 0.01f;
    } while (power > 0.0f);
    m_CloudWindPowerMax = 0.0f;
}

// 0x710055d680
void Manager::addCloudWindTime(f32 time) {
    Party* party = GetBlowingParty();
    if (party == nullptr) {
        return;
    }
    chr::HitShape::Part* wind = party->m_HitShape->findPart("wind_hit");
    f32 next = m_CloudWindTime + time;
    f32 power = (next / m_CloudWindTimeMax) * 0.8f + 0.2f;
    if (m_CloudWindPowerMax < power) {
        power = m_CloudWindPowerMax;
    }
    if (!wind->isHitMap(power, wind)) {
        m_CloudWindTime = next <= m_CloudWindTimeMax ? next : m_CloudWindTimeMax;
    }
}

// Whether `pos` is inside the box of the wind part `wind`, scaled along its length by `scale`.
static inline bool IsInWind(chr::HitShape::Part* wind, f32 scale, const math::Vec3& pos) {
    if (wind->shape != nullptr && !(wind->shape->enabled && wind->shape->active)) {
        return false;
    }
    if (!wind->enabled || !wind->reactionActive || wind->group != PART_GROUP_WIND) {
        return false;
    }
    if (wind->shape != nullptr) {
        wind->shape->sizeRead = true;
    }
    player::Player* mario = player::g_Manager->find("mario");
    // TODO: the part's half size (Part + 0x30) and offset (Part + 0x70) by name.
    math::Vec3 d = pos - mario->m_Position;
    (void)d;
    (void)scale;
    return false;
}

// 0x710055d808
bool Manager::isInCloudWind(const math::Vec3& pos) {
    Party* party = GetBlowingParty();
    if (party == nullptr) {
        return false;
    }
    f32 scale = (m_CloudWindTime / m_CloudWindTimeMax) * 0.8f + 0.2f;
    if (m_CloudWindPowerMax < scale) {
        scale = m_CloudWindPowerMax;
    }
    return IsInWind(party->m_HitShape->findPart("wind_hit"), scale, pos);
}

// 0x710055da54
bool Manager::isInCloudWindFix(const math::Vec3& pos) {
    Party* party = GetBlowingParty();
    if (party == nullptr) {
        return false;
    }
    return IsInWind(party->m_HitShape->findPart("wind_hit"), m_CloudWindPower, pos);
}

// 0x710055b87c
void Manager::drawDebugName() {
    if (m_DrawDebugName <= 0) {
        return;
    }
    // TODO: the partners' labels with their state and follow target (2544 bytes; the release
    // build draws nothing).
}

}  // namespace party
}  // namespace fld
}  // namespace wld
