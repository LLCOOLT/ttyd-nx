// The start of the player's ship mode (wld::fld::player::state::BeginShipMode): Mario jumps,
// turns into paper and folds into the boat. Its postCollision, exit and destructor are in
// states.cpp.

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

namespace {

// The first animation of the player's model has reached its end (or there is none).
bool IsAnimeAtEnd(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0];
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return true;
    }
    return anim->m_FrameCtrl->m_EndFrame == anim->m_FrameCtrl->m_Frame;
}

}  // namespace

// The jump into the ship: the music's low-pass, the jump from the jump data's words, the camera
// blend and the partner's goodbye.
// 0x71008f680c
void BeginShipMode::enter(Player* player) {
    m_Step = 1;
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        snd::slot::SetLPF("BGM", snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f,
                          snd::data::GetDefineData("SND_FADE_PAPERMODE_START")->value.f);
    }
    player->changeAnime("ジャンプ", 0.0f, 0, false, false);
    player->playSE("V_MAR_Jump_PaperShip", 1.0f, 0.0f);
    const chr::JumpData* jump = player->m_JumpData;
    // FIXME: the two flags at 0x9a0 (mapped as m_Culled and m_JumpStarted) are the jump's.
    player->m_Culled = false;
    player->m_JumpStarted = false;
    player->m_JumpFrame = 0;
    for (s32 i = 0; i < 4; i++) {
        player->m_JumpParams[i] = jump->params[i];
    }
    chr::HitObj* hit = player->m_HitObj;
    hit->m_Rising = true;
    hit->isResolved = false;
    for (math::Vec3& push : hit->pushes) {
        push = math::Vec3();
    }
    hit->pushCount = 0;
    player->m_HitObj->m_Airborne = false;
    player->m_StatusFlags = (player->m_StatusFlags & ~0x187u) | chr::STATUS_JUMP;
    player->m_StateManager->updateHeight();
    player->m_Direction.m_CorrectAngle = 0.0f;
    if (!player->m_LectureMode) {
        cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
        blend->m_Target = m_CameraRate;
        blend->m_Step = m_CameraRate * m_CameraScale;
    }
    player->startPartyBye();
    // TODO: while the player's handle is valid, notifyEvent with the lambda of the __func
    // vtable 0x7100ef1478 (folded with chr::color::SetGoldTexture's; its body is not mapped).
}

// The steps: 1 the jump up to its peak, 2 the paper's turn (to the back when m_Angle is 180 or
// more), 3 its animation, 4 the boat's turn, 5 its animation, 6 the ship mode set and the stay.
// 0x71008f69f8
void BeginShipMode::update(Player* player) {
    f32 angle = std::fmod(m_Angle, 360.0f);
    angle = std::fmod(angle + 360.0f, 360.0f);
    switch (m_Step) {
    case 1:
        player->m_StateManager->updateHeight();
        // FIXME: the flag at 0x9a0 (mapped as m_Culled) is set once the jump is past its peak.
        if (!player->m_Culled) {
            return;
        }
        m_Step = 2;
        return;
    case 2: {
        player->changeMotion("ボートモード");
        player->changeAnime("紙変身", 0.0f, 0, false, false);
        f32 dir;
        if (angle + 0.0f >= 180.0f) {
            player->selectBackModel();
            dir = 270.0f;
        } else {
            player->selectNoBackModel();
            dir = 90.0f;
        }
        m_Step = 3;
        player->m_Dir = dir;
        player->m_ModelDir = dir;
        return;
    }
    case 3:
        if (!IsAnimeAtEnd(player)) {
            return;
        }
        m_Step = 4;
        return;
    case 4:
        player->changeAnime("ボート変身", 0.0f, 0, false, false);
        m_Step = 5;
        return;
    case 5:
        if (!IsAnimeAtEnd(player)) {
            return;
        }
        m_Step = 6;
        return;
    case 6: {
        gfx::lct::Locator* center = FindLocator(player, "Lct_Center");
        if (center != nullptr) {
            center->m_IsEnabled = true;
            player->updateAttached();
            center->update();
            player->m_Position = player->m_Position + math::Vec3(center->m_LocalPos._v);
        }
        player->changeAnime("静止", 0.0f, 0, false, false);
        cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
        blend->m_NextTarget = 0.0f;
        blend->m_NextStep = m_CameraEndRate * -m_CameraRate;
        player->m_StyleFlags |= chr::STYLE_SHIP_MODE;
        if (player->m_Pera != nullptr) {
            player->m_Pera->update();
        }
        chr::ModelLoads& loads = player->m_ModelLoads;
        if (player->m_ModelLoads.m_ModelKind == 1 && loads.hasBackModel()) {
            player->m_Direction.setPeraType(2);
        } else {
            player->m_Direction.setPeraType(1);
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

BeginShipMode::BeginShipMode(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
