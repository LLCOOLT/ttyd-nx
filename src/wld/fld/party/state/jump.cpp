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
    // Main copies the collision object and resets the copy (not the object). The copy's scope
    // ends before the sound calls, so its stack slot is shared with their handles.
    {
        chr::HitObj hitObj(*party->m_HitObj);
        hitObj.isResolved = false;
        hitObj.m_Rising = true;
        hitObj.m_Airborne = false;
        for (s32 i = 0; i < 5; i++) {
            hitObj.pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
        }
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
    switch (party->m_PartyMemberType) {
    case 1:
    case 14:
        party->playSE("SE_KURS_Jump", 1.0f, 0.0f);
        break;
    case 2:
        party->playSE("SE_NOKT_Jump", 1.0f, 0.0f);
        break;
    case 3:
    case 16:
        party->playSE("SE_BOMB_Jump", 1.0f, 0.0f);
        break;
    case 4:
        party->playSE("SE_YOSB_Jump", 1.0f, 0.0f);
        break;
    case 5:
        party->playSE("SE_CLDA_Jump", 1.0f, 0.0f);
        break;
    case 6:
        party->playSE("SE_VVA_Jump", 1.0f, 0.0f);
        break;
    case 7:
        party->playSE("SE_TYUR_Jump", 1.0f, 0.0f);
        break;
    case 10:
        party->playSE("SE_MRK_Jump", 1.0f, 0.0f);
        break;
    case 11:
        party->playSE("SE_PNIG_Jump", 1.0f, 0.0f);
        break;
    case 12:
        party->playSE("SE_KURF_Jump", 1.0f, 0.0f);
        break;
    default:
        break;
    }
}

// 0x7100574264
void Jump::update(Party* party) {
    if (!party->isDrawn() && party->m_Following &&
        (party->m_FloatState == nullptr || !party->m_FloatState->floating) &&
        party->m_Jump.falling) {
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
