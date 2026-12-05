// The end of the player's slit mode (wld::fld::player::state::EndSlitMode): Mario turns back
// from the thin paper, his hit size growing back meanwhile. Its destructor is in states.cpp.

#include <cstring>

#include "collision/dbg/debug_flag.h"
#include "gfx/anim/anim_set.h"
#include "math/interp.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "wld/base/model.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

namespace {

// Sets the player's motion when it has a motion source and the motion differs (Chr::changeMotion
// inlined).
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

// The entry `name` of the player's style table (as player.cpp's).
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

// The frame control of the first animation of the player's model, or null.
gfx::AnimFrameCtrl* GetModelFrameCtrl(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0];
    return anim != nullptr ? anim->m_FrameCtrl : nullptr;
}

}  // namespace

// 0x71008f7d8c
void EndSlitMode::enter(Player* player) {
    ChangeMotionInline(player, "ペーパーモード");
    player->changeAnime("ペーパー解除", 0.0f, 0, false, false);
    player->playSE("SE_MAR_Thin_Return", 1.0f, 0.0f);
    f32 fade = snd::data::GetDefineData("SND_FADE_PERAMODE_OUT")->value.f;
    snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade);
    player->m_StatusFlags &= ~0x186u;
    // FIXME: the action bit 0x40 is set while the slit mode changes (not named).
    player->m_Flags->action |= 0x40;
}

// While the animation "ペーパー解除" plays, the hit size grows from the slit mode's style to the
// plain one with it; then the stay (or back to the stop it came from).
// 0x71008f7e80
void EndSlitMode::update(Player* player) {
    // TODO: SystemCtrl's timer at 0x22c runs down by the field timer's rate while positive.
    PlayerStateManager* manager = player->m_StateManager;
    Player* owner = manager->m_Player;
    if (!manager->m_Changed && !owner->m_InDamageEvent && !Player::isRunning(owner->m_DamageEvent) &&
        !Player::isRunning(owner->m_SystemCtrlEvent)) {
        manager->updateMoveSpeed();
        manager->updateGroundMove();
        manager = player->m_StateManager;
        player->m_SlitFrame++;
    }
    manager->checkArea(player);
    // TODO: while SystemCtrl's byte 0x228 is set and its timer (0x22c) is positive, the player
    // moves towards the position at 0x230 by at most the tuning value at
    // collision::dbg::g_DebugFlag + 0xa0 a frame; the hit object's byte 0x17f65 tells whether it
    // moved (as in Walk::update).
    if (player->m_ModelLoads.m_AnimeNames[0] == "ペーパー解除") {
        if (player->m_MoveSpeed > 0.0f) {
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("歩き");
        } else if (player->m_MoveSpeed == 0.0f) {
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("静止");
        }
        const PlayerStyle* slit = FindPlayerData("MarioSlitMode");
        const PlayerStyle* normal = FindPlayerData("NormalMario");
        f32 frame = 0.0f;
        f32 end = 0.0f;
        if (gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player)) {
            frame = ctrl->m_Frame;
            end = ctrl->m_EndFrame;
        }
        f32 rate = intplGetValue(6, 1.0f, 0.0f, frame, end);
        math::Vec3 size = normal->m_HitSize + (slit->m_HitSize - normal->m_HitSize) * rate;
        chr::HitObj* hit = player->m_HitObj;
        f32 x = size.get_x();
        f32 z = size.get_z();
        hit->maxRadius = x >= z ? x : z;
        hit->baseSize = size;
        hit->size = size;
        hit->minRadius = z >= x ? x : z;
        gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player);
        if (ctrl != nullptr && ctrl->m_Frame < ctrl->m_EndFrame) {
            return;
        }
    }
    manager = player->m_StateManager;
    if (manager->m_Prev != nullptr && manager->m_Prev->m_Id == STATE_STOP) {
        manager->change(STATE_STOP);
    } else {
        manager->change(STATE_STAY);
    }
}

// Off the ground (unless stopped) the fall.
// 0x71008f838c
void EndSlitMode::postCollision(Player* player) {
    player->m_StateManager->checkGroundChange();
    if (!player->isOnGround() && !player->m_StopWait->isStop()) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->m_StateManager->postCollisionCommon();
}

// 0x71008f8440
void EndSlitMode::exit(Player* player) {
    player->setDirFromCamera(true);
    player->m_StateManager->endSlitModeImmediate();
    if (collision::dbg::g_DebugFlag.m_ResetSlopeAfterRoll) {
        player->m_HitObj->slopeSet = false;
    }
}

EndSlitMode::EndSlitMode(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
