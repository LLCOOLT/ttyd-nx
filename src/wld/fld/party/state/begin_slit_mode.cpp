// A partner's BeginSlitMode state (wld::fld::party::state::BeginSlitMode).

#include <cstring>

#include "gfx/anim/anim_set.h"
#include "sys/system.h"
#include "wld/base/model.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

BeginSlitMode::BeginSlitMode(const char* name, s32 id) : PartyState(name, id), m_Finished(false) {}

BeginSlitMode::~BeginSlitMode() {}

/** The first animation of the partner's model has played to its end (or there is none). */
static bool IsModelAnimeEnd(Party* party) {
    gfx::ModelAnim* anim = party->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    return anim == nullptr || anim->m_FrameCtrl == nullptr ||
           anim->m_FrameCtrl->m_EndFrame <= anim->m_FrameCtrl->m_Frame;
}

/** Sets `party`'s motion when it has a motion source and the motion differs (as Chr::changeMotion). */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
static inline __attribute__((always_inline)) void ChangeMotion(Party* party, const char* name) {
    if (party->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (std::strcmp(party->m_ModelLoads.m_MotionName.c_str(), name) == 0) {
        return;
    }
    party->m_ModelLoads.m_MotionName.assign(name);
    party->m_ModelLoads.reload();
}

/** Starts the change into paper, slowed down, with its sound. */
void BeginSlitMode::enter(Party* party) {
    party->setDirFromCamera(true);
    player::Player* mario = player::g_Manager->find("mario");
    if (mario != nullptr && !mario->isState(player::STATE_SLIT_MODE_START) &&
        mario->m_Pera->m_Type == chr::PERA_SLIT) {
        party->playSE("SE_CMN_Party_Thin_Mode", 1.0f, 0.0f);
    }
    ChangeMotion(party, "ペーパーモード");
    party->changeAnime("ペーパー変身", 0, 0.0f, false, false);
    party->m_SlitModel->setAnime("静止", true);
    party->m_StyleFlags |= chr::STYLE_SLIT_MODE;
    if (party->m_Pera != nullptr) {
        party->m_Pera->update();
    }
    f32 moveSpeed = party->m_MoveSpeed * 0.45f;
    f32 baseSpeed = party->m_BaseSpeed * 0.45f;
    party->m_StatusFlags |= chr::STATUS_GROUND;
    party->m_MoveSpeed = moveSpeed;
    party->m_BaseSpeed = baseSpeed;
    m_Finished = false;
}

/** Waits for the animation of the change. */
void BeginSlitMode::update(Party* party) {
    if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
        m_Finished = false;
        party->m_StateManager->change(STATE_STAY);
        return;
    }
    if (!party->m_ModelLoads.hasAnime("ペーパー変身", party->m_ModelLoads.m_ModelStyle, true)) {
        m_Finished = true;
        party->m_StateManager->change(STATE_STAY);
        return;
    }
    if (std::string_view(party->m_ModelLoads.m_AnimeNames[0].c_str()) != "ペーパー変身") {
        party->m_StateManager->change(STATE_STAY);
        return;
    }
    if (party->m_MoveSpeed > 0.0f) {
        party->m_SlitModel->setAnime("歩き", true);
    } else if (party->m_MoveSpeed == 0.0f) {
        party->m_SlitModel->setAnime("静止", true);
    }
    player::Player* mario = player::g_Manager->find("mario");
    if (IsModelAnimeEnd(party)) {
        m_Finished = true;
        party->m_StateManager->change(STATE_STAY);
        return;
    }
    // While Mario's own slit mode has not begun, the partner holds the transformation's last
    // frames back.
    if (mario->getStateManager()->canBeginSlitMode()) {
        return;
    }
    if (mario->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        if (!mario->isState(player::STATE_SLIT_MODE_END)) {
            return;
        }
    }
    f32 frame = party->getAnimeFrame(0);
    f32 remain = party->getAnimeEndFrame(0) - frame;
    m_Finished = true;
    party->m_StateManager->change(STATE_END_SLIT_MODE);
    party->setAnimeFrame(remain, 0);
}

/** A partner without a floor falls, and jumps after Mario. */
void BeginSlitMode::postCollision(Party* party) {
    if (!(party->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) &&
        (!party->m_StepJump || party->m_StepJumpUp) &&
        party->m_JumpWait == 0 && !(party->m_StatusFlags & chr::STATUS_NO_HIT_MAP) &&
        !(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_BERO)) &&
        (party->m_Data == nullptr || !party->m_Data->floating)) {
        m_Finished = true;
        party->m_PrevStateId = party->m_StateManager->m_Current->m_Id;
        party->m_StateManager->change(STATE_FALL);
    }
    if (static_cast<u32>(party->m_StateTime) > 7 && party->checkFollowJump() && m_Finished) {
        party->m_FollowJumpCount++;
        party->changeState(STATE_JUMP);
    }
}

/** Leaves the paper model in place, or takes it back when the change was not finished. */
void BeginSlitMode::exit(Party* party) {
    if (m_Finished) {
        // FAKE: keeps the two cases apart; they begin with the same reads.
        FAKE_BARRIER_VOLATILE();
        ChangeMotion(party, "ペーパーモード");
        party->changeAnime("静止", 0, 0.0f, false, false);
        return;
    }
    ChangeMotion(party, "通常");
    party->m_StyleFlags &= ~chr::STYLE_SLIT_MODE;
    if (party->m_Pera != nullptr) {
        party->m_Pera->update();
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
