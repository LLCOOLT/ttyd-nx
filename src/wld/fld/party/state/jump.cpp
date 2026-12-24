// A partner's Jump state (wld::fld::party::state::Jump).

#include <cstring>

#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Jump::Jump(const char* name, s32 id) : PartyState(name, id) {}

void Jump::exit(Party* party) {}

/** Jumps after Mario. */
void Jump::enter(Party* party) {
    f32 dir = party->m_Dir;
    party->changeAnime("ジャンプ", 0, 0.0f, false, false);
    party->m_Dir = dir;
    {
        chr::HitObj hitObj(*party->m_HitObj);
        hitObj.isResolved = false;
        hitObj.m_Rising = true;
        hitObj.m_Airborne = false;
        hitObj.clearPushes();
        hitObj.pushCount = 0;
        const chr::JumpData* data = party->m_Jump.data;
        std::memcpy(party->m_Jump.params, data->params, sizeof(party->m_Jump.params));
        party->m_Jump.falling = false;
        party->m_Jump.started = false;
        party->m_Jump.step = 0;
        party->m_Following = true;
        party->m_FollowJump = false;
        party->m_AirTime = 0;
    }
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("ジャンプ", 0, 0.0f, false, false);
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
    switch (party->m_PartyMemberType) {
    case pouch::PARTY_CHRISTINE:
    case EXPARTY_CHRISTINE:
        party->playSE("SE_KURS_Jump", 1.0f, 0.0f);
        break;
    case pouch::PARTY_NOKOTARO:
        party->playSE("SE_NOKT_Jump", 1.0f, 0.0f);
        break;
    case pouch::PARTY_BARREL:
    case EXPARTY_BARREL:
        party->playSE("SE_BOMB_Jump", 1.0f, 0.0f);
        break;
    case pouch::PARTY_YOSHI:
        party->playSE("SE_YOSB_Jump", 1.0f, 0.0f);
        break;
    case pouch::PARTY_CLOUD:
        party->playSE("SE_CLDA_Jump", 1.0f, 0.0f);
        break;
    case pouch::PARTY_VIVIAN:
        party->playSE("SE_VVA_Jump", 1.0f, 0.0f);
        break;
    case pouch::PARTY_CHUCHULINA:
        party->playSE("SE_TYUR_Jump", 1.0f, 0.0f);
        break;
    case EXPARTY_MARCO:
        party->playSE("SE_MRK_Jump", 1.0f, 0.0f);
        break;
    case EXPARTY_GUIDE:
        party->playSE("SE_PNIG_Jump", 1.0f, 0.0f);
        break;
    case EXPARTY_FRANKLI:
        party->playSE("SE_KURF_Jump", 1.0f, 0.0f);
        break;
    default:
        break;
    }
}

/** Falls once the jump has passed its top. */
void Jump::update(Party* party) {
    if (!party->isGrounded() && party->m_Following &&
        (party->m_Data == nullptr || !party->m_Data->floating) &&
        party->m_Jump.falling) {
        party->changeState(STATE_FALL);
    }
    ApplyMoonAnimeSpeed(party);
}

/** On the ground again it stands; only a partner called "P_KPAO" plays the landing first. */
void Jump::postCollision(Party* party) {
    if (!party->isGrounded()) {
        return;
    }
    party->changeState(std::strcmp(party->m_Name, "P_KPAO") == 0 ? STATE_LANDING : STATE_STAY);
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
