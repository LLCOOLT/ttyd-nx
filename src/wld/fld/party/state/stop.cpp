// A partner's Stop state (wld::fld::party::state::Stop).

#include <cstring>

#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Stop::Stop(const char* name, s32 id) : State(name, id), m_SubAnime("") {}

void Stop::postCollision(Party* party) {}

// 0x7100575ec8
void Stop::enter(Party* party) {
    party->m_MoveSpeed = 0.0f;
    party->m_BaseSpeed = 0.0f;
    // FIXME: main copies the collision object here and drops the copy.
    chr::HitObj hitObj(*party->m_HitObj);
    ResetJump(party);
    party->m_Following = false;
    party->m_StepJump = false;
    party->m_StepJumpUp = false;
    party->m_AirTime = 0;
    party->m_SlitModel->setAnime("静止", true);
    if (party->m_PartyMemberType > 8 && std::strcmp(party->m_ModelLoads.m_AnimeNames[0].c_str(), "ダメージ") != 0) {
        party->changeAnime("静止", 0.0f, 0, false, false);
    }
    m_SubAnime = "";
    party->m_NoFollowMove = true;
    party->m_StepEffectWhileStop = false;
}

// 0x7100575fcc
void Stop::update(Party* party) {
    if (party->m_StopFall && party->isCheckToHitMap() && party->isCheckToHitMapLower() &&
        party->isCheckMapAdhere() &&
        (party->m_FloatState == nullptr || !party->m_FloatState->floating ||
         !(player::GetMario()->m_Position.get_y() > party->m_Position.get_y())) &&
        !(party->m_DrawFlags & chr::DRAW_FLAG_DRAWN)) {
        party->m_Position.set_y(party->m_Position.get_y() - 0.1f);
    }
    if (!party->m_StopRequest.get() && !party->m_Action.get()) {
        party->changeState(STATE_STAY);
    }
    if (m_SubAnime == party->m_ModelLoads.m_AnimeNames[0].c_str()) {
        return;
    }
    m_SubAnime = party->m_ModelLoads.m_AnimeNames[0].c_str();
    std::string_view anime = party->m_ModelLoads.m_AnimeNames[0].c_str();
    party->m_SlitModel->setAnime(anime);
}

// 0x7100576210
void Stop::exit(Party* party) {
    party->m_CorrectOverlapPlayer = true;
    party->m_NoFollowMove = false;
    party->m_StepEffectWhileStop = false;
    party->m_StopFall = false;
    party->m_StopResolve = false;
    party->m_StrongStopResolve = false;
    if (party->m_FloatState != nullptr && party->m_FloatState->floating) {
        party->m_StatusFlags = (party->m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL)) |
                               chr::STATUS_GROUND;
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
