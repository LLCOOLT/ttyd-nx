// The end of the player's slit mode (wld::fld::player::state::EndSlitMode): Mario turns back
// from the thin paper, his hit size growing back meanwhile. Its destructor is in states.cpp.

#include <cstring>
#include <string_view>

#include "collision/dbg/debug_flag.h"
#include "gfx/anim/anim_set.h"
#include "math/interp.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "sys/time/manager.h"
#include "snd/snd.h"
#include "wld/base/model.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

EndSlitMode::~EndSlitMode() {}

namespace {

/** Sets the player's motion when it has a motion source and the motion differs (as Chr::changeMotion). */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
inline __attribute__((always_inline)) void ChangeMotionInline(Player* player, const char* name) {
    if (player->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (std::strcmp(player->m_ModelLoads.m_MotionName.c_str(), name) == 0) {
        return;
    }
    player->m_ModelLoads.m_MotionName.assign(name);
    player->m_ModelLoads.reload();
}

}  // namespace

namespace {

/** The entry `name` of the player's style table (as player.cpp's). */
const PlayerStyle* FindPlayerData(const char* name) {
    const PlayerStyle* data = static_cast<const PlayerStyle*>(
        g_Wld->m_PlayerData.getAs<res::ResElf>()->getSymbol("wld::fld::player::s_playerData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->m_Name != nullptr; data++) {
        if (std::strcmp(data->m_Name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

/** The frame control of the first animation of the player's model, or null. */
gfx::AnimFrameCtrl* GetModelFrameCtrl(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    return anim != nullptr ? anim->m_FrameCtrl : nullptr;
}

}  // namespace

/** Starts the turn back from Paper Mode, with its sound. */
void EndSlitMode::enter(Player* player) {
    ChangeMotionInline(player, "ペーパーモード");
    player->changeAnime("ペーパー解除", 0, 0.0f, false, false);
    player->playSE("SE_MAR_Thin_Return", 1.0f, 0.0f);
    f32 fade = snd::data::GetDefineData("SND_FADE_PERAMODE_OUT")->value.f;
    snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade);
    player->m_StatusFlags &= ~STATUS_IN_AIR_MASK;
    player->m_Flags->action |= ACTION_MODE_CHANGE;
}

/**
 * While the animation "ペーパー解除" plays, the hit size grows from the slit mode's style to the
 * plain one with it; then the stay (or back to the stop it came from).
 */
void EndSlitMode::update(Player* player) {
    if (player->m_SystemCtrl->downDokanWait >= 0.0f) {
        player->m_SystemCtrl->downDokanWait -=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    }
    PlayerStateManager* manager = player->getStateManager();
    Player* owner = manager->m_Player;
    if (!manager->m_Changed && !owner->m_InDamageEvent && !Player::isRunning(owner->m_DamageEvent) &&
        !Player::isRunning(owner->m_SystemCtrlEvent)) {
        manager->updateMoveSpeed();
        manager->updateGroundMove();
        manager = player->getStateManager();
        player->m_SlitFrame++;
    }
    manager->checkArea(player);
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
    if (ctrl->onDownDokan && ctrl->downDokanWait > 0.0f) {
        math::Vec3 pos = player->m_Position;
        math::Vec3 diff = ctrl->downDokanPos - pos;
        diff.set_y(0.0f);
        f32 step = collision::dbg::g_DebugFlag.m_DownDokanStep;
        if (diff.LengthSquared() > step) {
            diff.Normalize();
            diff *= step;
        }
        player->m_Position = pos + diff;
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->noStepWalls = true;
        }
    } else if (player->m_HitObj != nullptr) {
        player->m_HitObj->noStepWalls = false;
    }
    if (std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "ペーパー解除") {
        if (player->m_MoveSpeed > 0.0f) {
            player->m_SubModel->setMode(SubModel::MODE_SLIT);
            player->m_SubModel->setAnime("歩き", true);
        } else if (player->m_MoveSpeed == 0.0f) {
            player->m_SubModel->setMode(SubModel::MODE_SLIT);
            player->m_SubModel->setAnime("静止", true);
        }
        const PlayerStyle* slit = FindPlayerData("MarioSlitMode");
        const PlayerStyle* normal = FindPlayerData("NormalMario");
        f32 end = 0.0f;
        f32 frame = 0.0f;
        if (gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player)) {
            frame = ctrl->m_Frame;
            end = ctrl->m_EndFrame;
        }
        f32 rate = intplGetValue(math::MOVE_TYPE_TRIPLE_DECEL, 1.0f, 0.0f, frame, end);
        math::Vec3 base = normal->m_HitSize;
        math::Vec3 size = base + (slit->m_HitSize - base) * rate;
        chr::HitObj* hit = player->m_HitObj;
        f32 x = size.get_x();
        f32 z = size.get_z();
        hit->maxRadius = x < z ? z : x;
        hit->baseSize = size;
        hit->size = size;
        hit->minRadius = z < x ? z : x;
        gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player);
        if (ctrl != nullptr && !(ctrl->m_EndFrame <= ctrl->m_Frame)) {
            return;
        }
    }
    manager = player->getStateManager();
    if (manager->m_Prev != nullptr && manager->m_Prev->m_Id == STATE_STOP) {
        manager->change(STATE_STOP);
    } else {
        manager->change(STATE_STAY);
    }
}

/** Off the ground (unless stopped) the fall. */
void EndSlitMode::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && !player->m_StopWait->isStop()) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->getStateManager()->postCollisionCommon();
}

/** Mario is himself again. */
void EndSlitMode::exit(Player* player) {
    player->setDirFromCamera(true);
    player->getStateManager()->endSlitModeImmediate();
    if (collision::dbg::g_DebugFlag.m_EllipseTest) {
        player->m_HitObj->slopeSet = false;
    }
}

EndSlitMode::EndSlitMode(const char* name, s32 id) : PlayerState(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
