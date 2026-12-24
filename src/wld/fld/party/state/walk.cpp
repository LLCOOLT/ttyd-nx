// A partner's Walk state (wld::fld::party::state::Walk).

#include "sys/system.h"
#include "ui/hud/items.h"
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

Walk::Walk(const char* name, s32 id) : PartyState(name, id) {}

void Walk::exit(Party* party) {}

/** Starts to walk, slower in Paper Mode and in the moon's gravity. */
void Walk::enter(Party* party) {
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    party->changeAnime(IsTired(party) ? "歩き(ヘロヘロ)" : "歩き", 0, 4.0f, false, false);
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
        party->changeAnime("歩き", 0, 0.0f, false, false);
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

/** Walks after Mario; changes to running or standing by the distance. */
void Walk::update(Party* party) {
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    if (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) {
        // While the partner selection window is past its first step, the partner keeps its state.
        if (ui::g_Manager->m_PartySelect->m_State > 1) {
            return;
        }
        party->changeState(STATE_STAY);
    } else if ((mario != nullptr && IsMarioBusy(mario)) || !party->m_FollowReset.get() ||
               party->m_LostLevel == LOST_LEVEL_LOST) {
        party->changeState(STATE_STAY);
    } else {
        f32 distance = party->m_TargetDistance;
        s32 nextState = -1;
        if (distance > party->m_FollowMinDistance) {
            bool near = party->m_NearFollow;
            f32 radius = FollowRadius(party);
            if (near) {
                if (distance >= radius + 0.0f) {
                    nextState = STATE_DASH;
                } else if (distance < FollowRadius(party) + 0.0f) {
                    nextState = STATE_STAY;
                }
            } else {
                if (distance >= radius + 1.5f) {
                    nextState = STATE_DASH;
                } else if (distance < FollowRadius(party) + 0.0f) {
                    nextState = STATE_STAY;
                }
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

/** The steps all partner states share after the collision. */
void Walk::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state

/** The script's opImplConv to chr::Handle. */
chr::ChrHandle PartyHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

}  // namespace party
}  // namespace fld
}  // namespace wld
