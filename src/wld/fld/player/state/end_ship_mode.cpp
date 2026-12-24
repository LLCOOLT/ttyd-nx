// The end of the player's ship mode (wld::fld::player::state::EndShipMode): the boat unfolds into
// paper and Mario jumps off it. Its postCollision, exit and destructor are in states.cpp.

#include <cstring>
#include <cmath>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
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

EndShipMode::~EndShipMode() {}

void EndShipMode::postCollision(Player* player) {}

/** The boat is over; Mario's effects may show again. */
void EndShipMode::exit(Player* player) {
    player->m_SystemCtrl->shipModeEnded = true;
    player->m_EraseEffectForPlaceShip = false;
}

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
 * The music's low-pass ends, the jump off the boat starts from the jump data's words, and the
 * camera's next blend takes over.
 */
void EndShipMode::enter(Player* player) {
    m_Step = 1;
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        snd::slot::SetLPF("BGM", 0.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
    }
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
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    if (blend->m_NextStep != 0.0f) {
        blend->m_Target = blend->m_NextTarget;
        blend->m_Step = blend->m_NextStep;
        blend->m_NextStep = 0.0f;
        blend->m_NextTarget = 0.0f;
    }
}

/** Back to the stop state when the ship mode began from it (outside a lecture), else to Stay. */
static void ReturnToStop(Player* player) {
    PlayerStateManager* manager = player->getStateManager();
    if (manager->m_Prev != nullptr && manager->m_Prev->m_Id == STATE_STOP) {
        if (!player->m_LectureMode) {
            manager->change(STATE_STOP);
        } else {
            manager->change(STATE_STAY);
        }
    } else {
        manager->change(STATE_STAY);
    }
}

/**
 * The steps: 2 the boat's unfolding (the position moved back off the boat's centre), 3 its
 * animation, 4 the paper's end (to the back when m_LandDir is 180 or more), 5 its animation,
 * 6 the plain motion again and the stay (or the stop it came from, outside a lecture).
 */
void EndShipMode::update(Player* player) {
    f32 angle = std::fmod(m_LandDir, 360.0f);
    angle = std::fmod(angle + 360.0f, 360.0f);
    switch (m_Step) {
    case 1:
        m_Step = 2;
        return;
    case 2: {
        player->changeAnime("ボート解除", 0, 0.0f, false, false);
        gfx::lct::Locator* center = FindLocator(player, "Lct_Center");
        if (center != nullptr) {
            center->m_IsEnabled = true;
            player->updateAttached();
            center->update();
            player->m_Position = player->m_Position - math::Vec3(center->m_LocalPos._v);
            center->m_IsEnabled = false;
        }
        m_Step = 3;
        return;
    }
    case 3:
        if (!IsAnimeAtEnd(player)) {
            return;
        }
        m_Step = 4;
        return;
    case 4: {
        f32 land = angle + 0.0f;
        player->changeAnime("紙解除", 0, 0.0f, false, false);
        f32 dir;
        if (land < 180.0f) {
            player->selectNoBackModel();
            dir = 90.0f;
        } else {
            player->selectBackModel();
            dir = 270.0f;
        }
        player->m_Dir = dir;
        player->m_ModelDir = dir;
        m_Step = 5;
        return;
    }
    case 5:
        if (!IsAnimeAtEnd(player)) {
            return;
        }
        m_Step = 6;
        return;
    case 6: {
        ChangeMotionInline(player, "通常");
        player->m_StyleFlags &= ~chr::STYLE_SHIP_MODE;
        if (player->m_Pera != nullptr) {
            player->m_Pera->update();
        }
        chr::ModelCtrl& loads = player->m_ModelLoads;
        if (player->m_ModelLoads.m_ModelKind == 1 && loads.hasBackModel()) {
            player->m_Direction.setPeraType(chr::PeraType_HaveBackModel);
        } else {
            player->m_Direction.setPeraType(chr::PeraType_Normal);
        }
        player->m_Direction.m_CheckFront = loads.hasBackModel();
        player->m_Direction.m_FrontOnly = loads.hasNoBackModel();
        ReturnToStop(player);
        return;
    }
    default:
        return;
    }
}

EndShipMode::EndShipMode(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
