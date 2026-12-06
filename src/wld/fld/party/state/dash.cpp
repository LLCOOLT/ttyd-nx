// A partner's Dash state (wld::fld::party::state::Dash).

#include "sys/system.h"
#include "ui/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Dash::Dash(const char* name, s32 id) : State(name, id) {}

void Dash::exit(Party* party) {}

// 0x7100572fac
void Dash::enter(Party* party) {
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    party->changeAnime(IsTired(party) ? "走り(ヘロヘロ)" : "走り", 4.0f, 0, false, false);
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
    // FIXME: main copies the collision object here and drops the copy.
    chr::HitObj hitObj(*party->m_HitObj);
    ResetJump(party);
    party->m_Following = false;
    party->m_StepJump = false;
    party->m_StepJumpUp = false;
    party->m_AirTime = 0;
    party->m_FollowJumpCount = 0;
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("走り", 0.0f, 0, false, false);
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

// 0x7100573214
void Dash::update(Party* party) {
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    if (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) {
        // FIXME: the HUD's object at 0xd0 (ui::hud::Manager::pad_d0) is not mapped; past its
        // stage 1 the partner keeps its state.
        if (*reinterpret_cast<s32*>(reinterpret_cast<u8*>(ui::g_Manager->pad_d0) + 0x348) > 1) {
            return;
        }
        party->changeState(STATE_STAY);
    } else if ((mario != nullptr && IsMarioBusy(mario)) || !party->m_FollowReset.get() ||
               party->m_LostLevel == 2) {
        party->changeState(STATE_STAY);
    } else {
        f32 distance = party->m_TargetDistance;
        if (distance > party->m_LostTime) {
            if (party->m_NearFollow) {
                if (distance < FollowRadius(party) + 0.0f) {
                    party->changeState(STATE_STAY, false);
                }
            } else if (distance < FollowRadius(party) + 0.0f) {
                party->changeState(STATE_STAY, false);
            } else if (FollowRadius(party) + 1.0f <= distance) {
                // The dash speed: slower when nearer.
                if (distance <= FollowRadius(party) * 1.5f + 1.0f) {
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
                } else {
                    party->m_MoveSpeed = 0.585f;
                    party->m_BaseSpeed = 0.585f;
                    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
                        party->m_MoveSpeed = 0.26f;
                        party->m_BaseSpeed = 0.26f;
                    }
                }
            } else {
                party->changeState(STATE_WALK, false);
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

void Dash::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
