// The start of the player's ship mode (wld::fld::player::state::BeginShipMode): Mario jumps,
// turns into paper and folds into the boat. Its postCollision, exit and destructor are in
// states.cpp.

#include <cmath>
#include <cstring>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "snd/data/data.h"
#include "snd/snd.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/player/gold_texture.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

BeginShipMode::~BeginShipMode() {}

void BeginShipMode::postCollision(Player* player) {}

/** Mario's effects may show again. */
void BeginShipMode::exit(Player* player) {
    player->m_EraseEffectForPlaceShip = false;
}

namespace {

/** The first animation of the player's model has reached its end (or there is none). */
bool IsAnimeAtEnd(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return true;
    }
    return anim->m_FrameCtrl->m_EndFrame == anim->m_FrameCtrl->m_Frame;
}

}  // namespace

/**
 * The jump into the ship: the music's low-pass, the jump from the jump data's words, the camera
 * blend and the partner's goodbye.
 */
void BeginShipMode::enter(Player* player) {
    m_Step = BEGIN_SHIP_STEP_JUMP;
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        snd::slot::SetLPF("BGM", snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f,
                          snd::data::GetDefineData("SND_FADE_PAPERMODE_START")->value.f);
    }
    player->changeAnime("ジャンプ", 0, 0.0f, false, false);
    player->playSE("V_MAR_Jump_PaperShip", 1.0f, 0.0f);
    const chr::JumpData* jump = player->m_Jump.data;
    memcpy(player->m_Jump.params, jump->params, sizeof(player->m_Jump.params));
    player->m_Jump.falling = false;
    player->m_Jump.started = false;
    player->m_Jump.step = 0;
    chr::HitObj* hit = player->m_HitObj;
    hit->m_Rising = true;
    hit->isResolved = false;
    hit->clearPushes();
    hit->pushCount = 0;
    player->m_HitObj->m_Airborne = false;
    player->m_StatusFlags = (player->m_StatusFlags & ~(STATUS_IN_AIR_MASK | chr::STATUS_GROUND)) | chr::STATUS_JUMP;
    player->getStateManager()->updateHeight();
    player->m_Direction.m_CorrectAngle = 0.0f;
    if (!player->m_LectureMode) {
        cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
        f32 rate = m_CameraRate;
        f32 scale = m_CameraScale;
        blend->m_Target = rate;
        blend->m_Step = rate * scale;
    }
    player->startPartyBye();
    SetGoldTextureInline(player);
}

/** Sets the character's motion when it has a motion source and the motion differs (as Chr::changeMotion). */
// FAKE: always_inline (Chr::changeMotion is noinline for its other callers).
__attribute__((always_inline)) static inline void ChangeMotionInline(wld::chr::Chr* chr, const char* name) {
    if (chr->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (std::strcmp(chr->m_ModelLoads.m_MotionName.c_str(), name) == 0) {
        return;
    }
    chr->m_ModelLoads.m_MotionName.assign(name);
    chr->m_ModelLoads.reload();
}

/**
 * Mario jumps, turns into a sheet of paper at the top (seen from the back when m_Angle is 180 or more), folds into
 * the boat, and the ship mode is on.
 */
void BeginShipMode::update(Player* player) {
    f32 angle = std::fmod(m_Angle, 360.0f);
    angle = std::fmod(angle + 360.0f, 360.0f);
    switch (m_Step) {
    case BEGIN_SHIP_STEP_JUMP:
        player->getStateManager()->updateHeight();
        if (!player->m_Jump.falling) {
            return;
        }
        m_Step = BEGIN_SHIP_STEP_PAPER;
        return;
    case BEGIN_SHIP_STEP_PAPER: {
        f32 turned = angle + 0.0f;
        ChangeMotionInline(player, "ボートモード");
        player->changeAnime("紙変身", 0, 0.0f, false, false);
        f32 dir;
        if (turned < 180.0f) {
            player->selectNoBackModel();
            dir = 90.0f;
        } else {
            player->selectBackModel();
            dir = 270.0f;
        }
        player->m_Dir = dir;
        player->m_ModelDir = dir;
        m_Step = BEGIN_SHIP_STEP_PAPER_ANIME;
        return;
    }
    case BEGIN_SHIP_STEP_PAPER_ANIME:
        if (!IsAnimeAtEnd(player)) {
            return;
        }
        m_Step = BEGIN_SHIP_STEP_FOLD;
        return;
    case BEGIN_SHIP_STEP_FOLD:
        player->changeAnime("ボート変身", 0, 0.0f, false, false);
        m_Step = BEGIN_SHIP_STEP_FOLD_ANIME;
        return;
    case BEGIN_SHIP_STEP_FOLD_ANIME:
        if (!IsAnimeAtEnd(player)) {
            return;
        }
        m_Step = BEGIN_SHIP_STEP_SHIP;
        return;
    case BEGIN_SHIP_STEP_SHIP: {
        gfx::lct::Locator* center = FindLocator(player, "Lct_Center");
        if (center != nullptr) {
            center->m_IsEnabled = true;
            player->updateAttached();
            center->update();
            player->m_Position = player->m_Position + math::Vec3(center->m_LocalPos._v);
        }
        player->changeAnime("静止", 0, 0.0f, false, false);
        cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
        f32 step = -m_CameraRate * m_CameraEndRate;
        blend->m_NextTarget = 0.0f;
        blend->m_NextStep = step;
        player->m_StyleFlags |= chr::STYLE_SHIP_MODE;
        if (player->m_Pera != nullptr) {
            player->m_Pera->update();
        }
        chr::ModelCtrl& loads = player->m_ModelLoads;
        if (player->m_ModelLoads.m_ModelKind == MODEL_KIND_PAPER && loads.hasBackModel()) {
            player->m_Direction.setPeraType(chr::PeraType_HaveBackModel);
        } else {
            player->m_Direction.setPeraType(chr::PeraType_Normal);
        }
        player->m_Direction.m_CheckFront = loads.hasBackModel();
        player->m_Direction.m_FrontOnly = loads.hasNoBackModel();
        player->m_StateManager->change(STATE_STAY);
        return;
    }
    default:
        return;
    }
}

BeginShipMode::BeginShipMode(const char* name, s32 id) : PlayerState(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
