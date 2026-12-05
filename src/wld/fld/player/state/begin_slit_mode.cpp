// The start of the player's slit mode (wld::fld::player::state::BeginSlitMode): Mario turns into
// thin paper, his hit size shrinking meanwhile. Its destructor is in states.cpp.

#include <cstring>

#include "collision/dbg/debug_flag.h"
#include "gfx/anim/anim_set.h"
#include "math/interp.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "wld/base/model.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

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

// The collision object takes `size` (its radii from x and z).
void SetHitSize(Player* player, const math::Vec3& size) {
    chr::HitObj* hit = player->m_HitObj;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x >= z ? x : z;
    hit->baseSize = size;
    hit->size = size;
    hit->minRadius = z >= x ? x : z;
}

// Sets the player's motion when it has a motion source and the motion differs (Chr::changeMotion
// inlined).
inline __attribute__((always_inline)) void ChangeMotion(Player* player, const char* name) {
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

// 0x71008f72dc
void BeginSlitMode::enter(Player* player) {
    player->setDirFromCamera(true);
    ChangeMotion(player, "ペーパーモード");
    player->changeAnime("ペーパー変身", 0.0f, 0, false, false);
    player->m_SubModel->setMode(0);
    player->m_SubModel->setAnime("静止", true);
    player->playSE("SE_MAR_Thin_Mode", 1.0f, 0.0f);
    if (!player->m_LectureMode) {
        f32 fade = snd::data::GetDefineData("SND_FADE_PERAMODE_IN")->value.f;
        snd::g_GogoS->SetMonoPeraEffectParam(0.5f, 0.0f, fade);
    }
    player->m_StyleFlags = (player->m_StyleFlags & ~(chr::STYLE_SLIT_MODE | chr::STYLE_SLIT_NARROW)) |
                           chr::STYLE_SLIT_MODE;
    if (player->m_Pera != nullptr) {
        player->m_Pera->update();
    }
    player->m_StatusFlags &= ~0x186u;
    // FIXME: the action bit 0x40 is set while the slit mode changes (not named).
    player->m_Flags->action |= 0x40;
    player->m_Direction.m_CorrectAngle = 0.0f;
    // FIXME: bit 0 of m_ModeMask is set while the slit mode starts (not named).
    player->m_ModeMask |= 1;
    m_Finished = false;
    if (collision::dbg::g_DebugFlag.m_ResetSlopeAfterRoll) {
        player->m_HitObj->slopeSet = false;
    }
}

// While the animation "ペーパー変身" plays, the hit size shrinks from the plain style to the
// slit mode's with it; at its end the stay. Without room (canBeginSlitMode fails) after
// MoveWork::slitBeginCancelFrame it turns back (EndSlitMode, the animation played backwards from
// where it is). With the roll key and MoveWork::rollByButton, B starts the roll mode.
// 0x71008f745c
void BeginSlitMode::update(Player* player) {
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
    // TODO: SystemCtrl's move towards the position at 0x230 (as in EndSlitMode::update).
    if (!(player->m_ModelLoads.m_AnimeNames[0] == "ペーパー変身")) {
        player->m_StateManager->change(STATE_STAY);
    } else {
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
        f32 rate = intplGetValue(6, 0.0f, 1.0f, frame, end);
        SetHitSize(player, normal->m_HitSize + (slit->m_HitSize - normal->m_HitSize) * rate);
        gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player);
        if (ctrl == nullptr || ctrl->m_EndFrame <= ctrl->m_Frame) {
            m_Finished = true;
            player->m_StateManager->change(STATE_STAY);
        } else if (!player->m_StateManager->canBeginSlitMode()) {
            ctrl = GetModelFrameCtrl(player);
            frame = ctrl != nullptr ? ctrl->m_Frame : 0.0f;
            end = ctrl != nullptr ? ctrl->m_EndFrame : 0.0f;
            if (g_MoveWork.slitBeginCancelFrame < frame) {
                m_Finished = true;
                player->m_StateManager->change(STATE_SLIT_MODE_END);
                player->m_ModelLoads.m_Model->setAnimeFrame(end - frame, 0);
            }
        }
    }
    if (pouch::g_PouchData->checkItem("ITEM_KEY_ROLL") > 0 && g_MoveWork.rollByButton &&
        (hid::g_Manager->m_PadTrigger & hid::PAD_B)) {
        m_Finished = true;
        player->m_StateManager->change(STATE_ROLL_MODE_START);
    }
}

// Off the ground the fall (the slit mode stays set).
// 0x71008f7b64
void BeginSlitMode::postCollision(Player* player) {
    player->m_StateManager->checkGroundChange();
    if (!player->isOnGround()) {
        m_Finished = true;
        player->m_StateManager->change(STATE_FALL);
    }
    player->m_StateManager->postCollisionCommon();
}

// Finished: the slit mode's hit size and motion set for good; else the slit mode undone at once.
// 0x71008f7c10
void BeginSlitMode::exit(Player* player) {
    player->m_ModeMask &= ~1u;
    if (!m_Finished) {
        player->m_StateManager->endSlitModeImmediate();
        return;
    }
    const PlayerStyle* slit = FindPlayerData("MarioSlitMode");
    SetHitSize(player, slit->m_HitSize);
    player->changeMotion("ペーパーモード");
    StickSpin& spin = player->m_StateManager->m_RollSpin;
    spin.turned = 0.0f;
    spin.active = false;
    spin.done = false;
    spin.frames = 0.0f;
    player->changeAnime("静止", 0.0f, 0, false, false);
    g_MoveWork.slitStopCount = 2;
}

BeginSlitMode::BeginSlitMode(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
