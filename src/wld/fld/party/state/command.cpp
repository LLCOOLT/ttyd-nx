// A partner's Command state (wld::fld::party::state::Command).

#include <string.h>

#include <list>

#include "as/context.h"
#include "as/manager.h"
#include "pouch/pouch.h"
#include "sys/system.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

namespace {

// The last partner of the party manager's list (a copy of the list is made), or null.
inline Party* LastParty() {
    std::list<Party*> list = g_Wld->m_FldManager->m_PartyManager->m_PartyList;
    return list.empty() ? nullptr : list.back();
}

}  // namespace

Command::Command(const char* name, s32 id) : State(name, id) {}

// The partner stops where it is and runs its field ability; the other partner turns to Mario.
// 0x7100571f28
void Command::enter(Party* party) {
    player::Player* mario = player::g_Manager->find("mario");
    as::Context* hello = mario->m_PartyEvent.get();
    if (hello != nullptr && hello->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(mario->m_PartyEvent, true);
        mario->m_PartyEvent.reset();
        mario->startPartyHelloImmediate();
    }
    party->changeAnime("静止", 0.0f, 0, false, false);
    party->m_MoveSpeed = 0.0f;
    // TODO: a copy of the partner's hit object is made here (chr::HitObj's copy constructor,
    // 0x710042d100) and not used.
    party->m_JumpFrame = 0;
    for (f32& param : party->m_JumpParams) {
        param = 0.0f;
    }
    party->m_Culled = false;
    // TODO: the byte after m_Culled (0x9a1) is cleared with it.
    party->m_Following = false;
    party->m_StepJump = false;
    // TODO: the byte after m_StepJump (0x2431) is cleared with it.
    party->m_AirTime = 0;
    if ((party->m_StatusFlags & 0x200) != 0) {
        party->changeAnime("静止", 0.0f, 0, false, false);
        party->m_SlitModel->setAnime("静止");
    }
    party->m_StayTime = 0;
    party->m_StatusFlags |= 1;
    party->m_HitCheckFlags |= 0x800000;
    party->callParty();
    Party* last = LastParty();
    u32 type = static_cast<u32>(party->m_PartyMemberType);
    if (last != nullptr && last != party && type < 8 && ((1u << type) & 0x8c) != 0) {
        last->m_Target.isSecond = true;
        last->m_Target.first = nullptr;
        last->m_Target.second = player::g_Manager->find("mario");
    }
    m_StartPos = party->m_Position;
    // TODO: m_HitShapeActive (0x60) is whether two flags of the partner's HitShape (+0x108 and
    // +0x10c) are both set.
    m_HitShapeActive = false;
    m_OnJin10 = false;
    if (strcmp(pouch::g_PouchData->mapName.c_str(), "jin_10") == 0) {
        m_OnJin10 = true;
    }
}

// 0x7100572414
void Command::postCollision(Party* party) {
    // TODO: the 2.5 KB body (the partner's movement and hit checks while its ability runs).
}

// The other partner targets this one again, unless the system's flag 2 is set.
// 0x7100572e0c
void Command::exit(Party* party) {
    party->m_HitCheckFlags &= ~0x800000u;
    Party* last = LastParty();
    if (last != nullptr && last != party && (sys::GetActiveSystemFlags() & 2) == 0) {
        last->m_Target.isSecond = false;
        last->m_Target.first = party;
        last->m_Target.second = nullptr;
    }
}

void Command::update(Party* party) {
    if (party->m_HitFootFlag & (1ull << 53)) {
        party->forceCancelAction();
    }
    bool running = player::Player::isRunning(party->m_Command);
    if (player::Player::isRunning(party->m_CancelAction)) {
        running = true;
    }
    if (!(player::GetMario()->m_Flags->action & (player::ACTION_NO_ACT | player::ACTION_PARTY_NO_CALL)) && !running &&
        !player::Player::isRunning(party->m_SubCommand)) {
        party->changeState(STATE_STAY);
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
