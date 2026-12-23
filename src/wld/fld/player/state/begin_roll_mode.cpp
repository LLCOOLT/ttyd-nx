// The start of the player's roll mode (wld::fld::player::state::BeginRollMode).

#include <cstring>

#include "gfx/anim/anim_set.h"
#include "math/interp.h"
#include "snd/data/data.h"
#include "snd/snd.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

BeginRollMode::~BeginRollMode() {}

void BeginRollMode::postCollision(Player* player) {}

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

/** Turns the player to the camera's side and works the roll's angles out from there. */
static void ResetRollDir(Player* player) {
    player->m_Direction.setPeraType(chr::PeraType_Nothing);
    f32 camera = player->m_ModelLoads.m_Model->getCamAngle();
    player->m_Rot.set_y(0.0f);
    player->m_Dir = camera + 270.0f;
    RollWork& roll = player->getStateManager()->m_Roll;
    roll.lctAngleX = 0.0f;
    roll.lctAngleZ = 0.0f;
    roll.dirLeft = false;
    roll.dir = player->m_Dir;
    roll.reset(player);
    player->getStateManager()->m_Roll.updateLct(player);
}

/** Starts the change into the paper tube, with the muffled music. */
void BeginRollMode::enter(Player* player) {
    ChangeMotionInline(player, "ロールモード");
    player->changeAnime("ロール変身", 0, 0.0f, false, false);
    player->m_MoveSpeed = 0.0f;
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        snd::slot::SetVolume("BGM", 0.7f, snd::data::GetDefineData("SND_FADE_ROLLMODE_IN")->value.f);
        f32 lpf = snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f;
        snd::slot::SetLPFEx("AMB_Master", lpf, snd::data::GetDefineData("SND_FADE_ROLLMODE_IN")->value.f);
    }
    player->m_StyleFlags = (player->m_StyleFlags & ~(chr::STYLE_SLIT_MODE | chr::STYLE_SLIT_NARROW)) |
                           chr::STYLE_ROLL_MODE;
    if (player->m_Pera != nullptr) {
        player->m_Pera->update();
    }
    player->m_Direction.m_CorrectAngle = 0.0f;
    player->m_StatusFlags &= ~(chr::STATUS_JUMP | chr::STATUS_FALL | chr::STATUS_AIRBORNE | 0x100);
    ResetRollDir(player);
    m_AnimeChanged = false;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    f32 rate = m_CameraRate;
    f32 step = rate * m_CameraScale;
    blend->m_Step = step;
    blend->m_Target = rate;
    player->startPartyBye();
}

/** Waits for the animation; the tube's model comes in after frame 42. */
void BeginRollMode::update(Player* player) {
    // Restarted unless the roll's transformation is already playing in the roll motion.
    if (std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) != "ロール変身" ||
        std::string_view(player->getMotionName()) != "ロールモード") {
        ChangeMotionInline(player, "ロールモード");
        player->changeAnime("ロール変身", 0, 0.0f, false, false);
        ResetRollDir(player);
    }
    if (!m_AnimeChanged && std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "ロール変身") {
        gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player);
        if (ctrl != nullptr && ctrl->m_Frame > 42.0f) {
            player->updateDispModel(true);
            m_AnimeChanged = true;
        }
    }
    // The collision object shrinks from the slit mode's size to the roll mode's as the
    // transformation plays.
    const PlayerStyle* roll = FindPlayerData("MarioRollMode");
    const PlayerStyle* slit = FindPlayerData("MarioSlitMode");
    f32 end = 0.0f;
    f32 frame = 0.0f;
    gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(player);
    if (ctrl != nullptr) {
        frame = ctrl->m_Frame;
        end = ctrl->m_EndFrame;
    }
    f32 rate = intplGetValue(0, 0.0f, 1.0f, frame, end);
    math::Vec3 slitSize = slit->m_HitSize;
    math::Vec3 size = slitSize + (roll->m_HitSize - slitSize) * rate;
    size.set_y(roll->m_HitSize.get_y());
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
    if (std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "ロール変身") {
        player->m_StateManager->change(STATE_STAY);
    }
}

/** Mario is the tube: the plain animation, and the camera goes back. */
void BeginRollMode::exit(Player* player) {
    ChangeMotionInline(player, "ロールモード");
    player->changeAnime("静止", 0, 0.0f, false, false);
    ResetRollDir(player);
    StickSpin& spin = player->getStateManager()->m_RollSpin;
    spin.turned = 0.0f;
    spin.active = false;
    spin.done = false;
    spin.frames = 0.0f;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    f32 step = -m_CameraRate * m_CameraEndRate;
    blend->m_NextTarget = 0.0f;
    blend->m_NextStep = step;
    // The collision object takes the roll mode's size.
    const PlayerStyle* roll = FindPlayerData("MarioRollMode");
    chr::HitObj* hit = player->m_HitObj;
    math::Vec3 size = roll->m_HitSize;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->baseSize = size;
    hit->size = size;
    hit->minRadius = z < x ? z : x;
}

BeginRollMode::BeginRollMode(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
