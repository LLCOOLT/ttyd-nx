// A partner's Jump state (wld::fld::party::state::Jump).

#include <cstring>

#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Jump::Jump(const char* name, s32 id) : State(name, id) {}

void Jump::exit(Party* party) {}

// 0x710057405c
void Jump::enter(Party* party) {
    f32 dir = party->m_Dir;
    party->changeAnime("ジャンプ", 0.0f, 0, false, false);
    party->m_Dir = dir;
    // FIXME: main copies the collision object and resets the copy (as Fall::enter).
    chr::HitObj hitObj(*party->m_HitObj);
    const chr::JumpData* data = party->m_JumpData;
    party->m_Culled = false;  // FIXME: chr::Jump::falling (0x9a0)
    party->m_JumpStarted = false;
    for (s32 i = 0; i < 4; i++) {
        party->m_JumpParams[i] = data->params[i];
    }
    party->m_JumpFrame = 0;
    party->m_AirTime = 0;
    party->m_Following = true;
    party->m_FollowJump = false;
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("ジャンプ", 0.0f, 0, false, false);
        party->m_SlitModel->setAnime("ジャンプ", true);
    }
    party->m_StatusFlags = (party->m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL)) |
                           chr::STATUS_JUMP;
    if (!party->isVisible()) {
        return;
    }
    if (party->m_JumpSE && party->m_JumpSELabel[0] != '\0') {
        party->playSE(party->m_JumpSELabel, 1.0f, 0.0f);
    }
    const char* se;
    switch (party->m_PartyMemberType) {
    case 1:
    case 14:
        se = "SE_KURS_Jump";
        break;
    case 2:
        se = "SE_NOKT_Jump";
        break;
    case 3:
    case 16:
        se = "SE_BOMB_Jump";
        break;
    case 4:
        se = "SE_YOSB_Jump";
        break;
    case 5:
        se = "SE_CLDA_Jump";
        break;
    case 6:
        se = "SE_VVA_Jump";
        break;
    case 7:
        se = "SE_TYUR_Jump";
        break;
    case 10:
        se = "SE_MRK_Jump";
        break;
    case 11:
        se = "SE_PNIG_Jump";
        break;
    case 12:
        se = "SE_KURF_Jump";
        break;
    default:
        return;
    }
    party->playSE(se, 1.0f, 0.0f);
}

// 0x7100574264
void Jump::update(Party* party) {
    if (!party->isDrawn() && party->m_Following &&
        (party->m_FloatState == nullptr || !party->m_FloatState->floating) &&
        party->m_Culled /* FIXME: chr::Jump::falling */) {
        party->changeState(STATE_FALL);
    }
    ApplyMoonAnimeSpeed(party);
}

void Jump::postCollision(Party* party) {
    if (!party->isDrawn()) {
        return;
    }
    party->changeState(std::strcmp(party->m_Name, "P_KPAO") == 0 ? STATE_LANDING : STATE_STAY);
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
