// A partner's Walk state (wld::fld::party::state::Walk).

#include "sys/system.h"
#include "ui/manager.h"
#include "wld/chr/handle.h"
#include "wld/fld/handles.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Walk::Walk(const char* name, s32 id) : State(name, id) {}

void Walk::exit(Party* party) {}

// 0x7100576310
void Walk::enter(Party* party) {
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    party->changeAnime(IsTired(party) ? "歩き(ヘロヘロ)" : "歩き", 4.0f, 0, false, false);
    // The slit mode's slower speed is stored once for both arms (main shares that store).
    f32 slow;
    if (mario->isMoonGravity()) {
        f32 scale = player::g_MoveWork.moonSpeedScale;
        party->m_MoveSpeed = scale * 0.25f;
        party->m_BaseSpeed = scale * 0.25f;
        if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
            goto done;
        }
        party->m_MoveSpeed = scale * 0.1f;
        slow = scale * 0.1f;
    } else {
        party->m_MoveSpeed = 0.25f;
        party->m_BaseSpeed = 0.25f;
        if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
            goto done;
        }
        party->m_MoveSpeed = 0.1f;
        slow = 0.1f;
    }
    party->m_BaseSpeed = slow;
done:
    StopJump(party);
    party->m_FollowJumpCount = 0;
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("歩き", 0.0f, 0, false, false);
        party->m_SlitModel->setAnime("歩き", true);
    }
    if (mario->isMoonGravity()) {
        gfx::ModelAnim* anim = party->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = player::g_MoveWork.moonSpeedScale;
        }
    }
    party->m_StatusFlags |= chr::STATUS_GROUND;
}

// 0x710057656c
void Walk::update(Party* party) {
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    if (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) {
        // FIXME: the HUD's object at 0xd0 (ui::hud::Manager::pad_d0) is not mapped (as in
        // Dash::update).
        if (*reinterpret_cast<s32*>(reinterpret_cast<u8*>(ui::g_Manager->pad_d0) + 0x348) > 1) {
            return;
        }
        party->changeState(STATE_STAY);
    } else if ((mario != nullptr && IsMarioBusy(mario)) || !party->m_FollowReset.get() ||
               party->m_LostLevel == 2) {
        party->changeState(STATE_STAY);
    } else {
        f32 distance = party->m_TargetDistance;
        s32 nextState = -1;
        if (distance > party->m_LostTime) {
            bool near = party->m_NearFollow;
            f32 radius = FollowRadius(party);
            f32 margin;
            if (near) {
                margin = 0.0f;
                // FAKE: keeps main's branch over the two constants (a select otherwise: fcsel); no code
                // (docs/FAKES.md).
                asm("" : "+w"(margin));
            } else {
                margin = 1.5f;
            }
            if (distance >= radius + margin) {
                nextState = STATE_DASH;
            } else if (distance < FollowRadius(party) + 0.0f) {
                nextState = STATE_STAY;
            }
        } else {
            nextState = STATE_STAY;
        }
        if (nextState >= 0) {
            party->changeState(static_cast<PartyStateId>(nextState));
        }
        party->checkStep();
        if (party->m_FollowJump) {
            party->changeState(STATE_JUMP);
        }
    }
    party->checkSlitMode();
}

void Walk::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state

// The script's opImplConv to chr::Handle.
// 0x710057690c
chr::ChrHandle PartyHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

}  // namespace party
}  // namespace fld
}  // namespace wld
