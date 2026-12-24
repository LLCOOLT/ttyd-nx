// A partner's Dash state (wld::fld::party::state::Dash).

#include "sys/system.h"
#include "ui/hud/items.h"
#include "ui/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Dash::Dash(const char* name, s32 id) : PartyState(name, id) {}

void Dash::exit(Party* party) {}

/** Starts to run, slower in Paper Mode and in the moon's gravity. */
void Dash::enter(Party* party) {
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    party->changeAnime(IsTired(party) ? "走り(ヘロヘロ)" : "走り", 0, 4.0f, false, false);
    f32 slow;
    if (mario->isMoonGravity()) {
        f32 scale = player::g_MoveWork.moonSpeedScale;
        party->m_MoveSpeed = scale * 0.45f;
        party->m_BaseSpeed = scale * 0.45f;
        if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
            goto done;
        }
        party->m_MoveSpeed = scale * 0.2f;
        slow = scale * 0.2f;
    } else {
        party->m_MoveSpeed = 0.45f;
        party->m_BaseSpeed = 0.45f;
        if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
            goto done;
        }
        party->m_MoveSpeed = 0.2f;
        slow = 0.2f;
    }
    party->m_BaseSpeed = slow;
done:
    StopJump(party);
    party->m_FollowJumpCount = 0;
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("走り", 0, 0.0f, false, false);
        party->m_SlitModel->setAnime("走り", true);
    }
    if (mario->isMoonGravity()) {
        gfx::ModelAnim* anim = party->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = player::g_MoveWork.moonSpeedScale;
        }
    }
    party->m_StatusFlags |= chr::STATUS_GROUND;
}

/** Runs after Mario; changes to walking or standing by the distance. */
void Dash::update(Party* party) {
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
        if (distance > party->m_FollowMinDistance) {
            bool nearFollow = party->m_NearFollow;
            f32 radius = FollowRadius(party);
            if (nearFollow) {
                if (distance < radius + 0.0f) {
                    party->changeState(STATE_STAY, false);
                }
            } else if (distance < radius + 0.0f) {
                party->changeState(STATE_STAY, false);
            } else if (distance < FollowRadius(party) + 1.0f) {
                party->changeState(STATE_WALK, false);
            } else {
                // The dash speed: slower when nearer.
                if (distance > FollowRadius(party) * 1.5f + 1.0f) {
                    party->m_MoveSpeed = 0.585f;
                    party->m_BaseSpeed = 0.585f;
                    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
                        party->m_MoveSpeed = 0.26f;
                        party->m_BaseSpeed = 0.26f;
                    }
                } else {
                    if (mario->isMoonGravity()) {
                        f32 scale = player::g_MoveWork.moonSpeedScale;
                        party->m_MoveSpeed = scale * 0.45f;
                        party->m_BaseSpeed = scale * 0.45f;
                        if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
                            party->m_MoveSpeed = scale * 0.2f;
                            party->m_BaseSpeed = scale * 0.2f;
                        }
                    } else {
                        party->m_MoveSpeed = 0.45f;
                        party->m_BaseSpeed = 0.45f;
                        if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
                            party->m_MoveSpeed = 0.2f;
                            party->m_BaseSpeed = 0.2f;
                        }
                    }
                }
            }
        } else {
            party->changeState(STATE_STAY);
        }
        party->checkStep();
        if (party->m_FollowJump) {
            party->changeState(STATE_JUMP);
        }
    }
    party->checkSlitMode();
}

/** The steps all partner states share after the collision. */
void Dash::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
