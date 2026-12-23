// The end of the player's roll mode (wld::fld::player::state::EndRollMode).

#include <cstring>

#include "collision/dbg/debug_flag.h"
#include "gfx/anim/anim_set.h"
#include "math/interp.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/chr/pera_calculator.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

EndRollMode::~EndRollMode() {}

void EndRollMode::postCollision(Player* player) {}

namespace {

/** Sets the player's motion when it has a motion source and the motion differs (as Chr::changeMotion). */
// FAKE: always_inline, so that it is inlined at every use, as in main.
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

/** The entry `name` of the player's style table (as player.cpp's). */
static const PlayerStyle* FindPlayerData(const char* name) {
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
static gfx::AnimFrameCtrl* GetModelFrameCtrl(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    return anim != nullptr ? anim->m_FrameCtrl : nullptr;
}

/** Starts the change back from the paper tube, with the music as before. */
void EndRollMode::enter(Player* player) {
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        f32 fade = snd::data::GetDefineData("SND_FADE_PERAMODE_OUT")->value.f;
        snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade);
        snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_ROLLMODE_OUT")->value.f);
        snd::slot::SetLPFEx("AMB_Master", 0.0f, snd::data::GetDefineData("SND_FADE_ROLLMODE_OUT")->value.f);
    }
    player->getStateManager()->m_Roll.finish(player);
    ChangeMotionInline(player, "ロールモード");
    player->changeAnime("ロール解除", 0, 0.0f, false, false);
    player->m_Direction.setPeraType(chr::PeraType_PaperMode);
    player->applyDir(false, false);
    player->applyDir(true, true);
    chr::PeraCalculator* pera = player->m_Direction.m_Pera.get();
    if (pera != nullptr) {
        pera->finish();
    }
    player->m_Direction.m_Angle = player->m_Direction.m_TargetAngle;
    player->getStateManager()->m_Roll.setDir(player, player->m_Rot.get_y());
    player->getStateManager()->m_Roll.updateLct(player);
    bool left = player->getStateManager()->m_Roll.isLeft(player);
    f32 camera = player->m_ModelLoads.m_Model->getCamAngle();
    f32 side = left ? 270.0f : 90.0f;
    player->m_StatusFlags &= ~(chr::STATUS_JUMP | chr::STATUS_FALL | chr::STATUS_AIRBORNE | 0x100);
    player->m_Dir = side + camera;
    player->m_ModelDir = side + camera;
    player->m_Direction.m_CorrectAngle = 0.0f;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    if (blend->m_NextStep != 0.0f) {
        blend->m_Target = blend->m_NextTarget;
        blend->m_Step = blend->m_NextStep;
        blend->m_NextStep = 0.0f;
        blend->m_NextTarget = 0.0f;
    }
}

/** Lets the hit size grow back with the animation, then stands. */
void EndRollMode::update(Player* player) {
    player->getStateManager()->m_Roll.updateEnd(player);
    // The collision object grows from the roll mode's size back to the plain one as the
    // animation plays.
    const PlayerStyle* roll = FindPlayerData("MarioRollMode");
    const PlayerStyle* normal = FindPlayerData("NormalMario");
    f32 end = 0.0f;
    f32 frame = 0.0f;
    gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player);
    if (ctrl != nullptr) {
        frame = ctrl->m_Frame;
        end = ctrl->m_EndFrame;
    }
    f32 rate = intplGetValue(0, 1.0f, 0.0f, frame, end);
    math::Vec3 base = normal->m_HitSize;
    math::Vec3 size = base + (roll->m_HitSize - base) * rate;
    size.set_y(base.get_y());
    chr::HitObj* hit = player->m_HitObj;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    hit->baseSize = size;
    hit->size = size;
    ctrl = GetModelFrameCtrl(player);
    if (ctrl != nullptr && ctrl->m_EndFrame != ctrl->m_Frame) {
        return;
    }
    ChangeMotionInline(player, "通常");
    player->changeAnime("静止", 0, 0.0f, false, false);
    // Back to the stop state when the roll mode began from it, else to Stay.
    State* prev = player->m_StateManager->m_Prev;
    if (prev != nullptr && prev->m_Id == STATE_STOP) {
        player->m_StateManager->change(STATE_STOP);
    } else {
        player->m_StateManager->change(STATE_STAY);
    }
}

/** Mario is himself again, at once when the change was not finished. */
void EndRollMode::exit(Player* player) {
    player->getStateManager()->m_Roll.finish(player);
    player->m_StyleFlags &= ~(chr::STYLE_SLIT_MODE | chr::STYLE_SLIT_NARROW);
    if (player->m_Pera != nullptr) {
        player->m_Pera->update();
    }
    // Left before its end: the plain motion at once.
    gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player);
    if (ctrl != nullptr && ctrl->m_EndFrame > ctrl->m_Frame) {
        ChangeMotionInline(player, "通常");
        player->changeAnime("静止", 0, 0.0f, false, false);
    }
    player->updateDispModel(true);
    s32 type;
    if (player->m_ModelLoads.m_ModelKind == 1 && player->m_ModelLoads.hasBackModel()) {
        type = chr::PeraType_HaveBackModel;
    } else {
        type = chr::PeraType_Normal;
    }
    player->m_Direction.setPeraType(type);
    player->m_Direction.m_CheckFront = player->m_ModelLoads.hasBackModel();
    player->m_Direction.m_FrontOnly = player->m_ModelLoads.hasNoBackModel();
    player->m_SystemCtrl->shipModeEnded = true;
    if (collision::dbg::g_DebugFlag.m_EllipseTest) {
        player->m_HitObj->slopeTime = 0.0f;
        player->m_HitObj->slopeSet = false;
    }
}

EndRollMode::EndRollMode(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
