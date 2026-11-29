// The end of the player's ship mode (wld::fld::player::state::EndShipMode): the boat unfolds into
// paper and Mario jumps off it. Its postCollision, exit and destructor are in states.cpp.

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

// The music's low-pass ends, the jump off the boat starts from the jump data's words, and the
// camera's next blend takes over.
// 0x71008f6ddc
void EndShipMode::enter(Player* player) {
    m_Step = 1;
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        snd::slot::SetLPF("BGM", 0.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
    }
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
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    if (blend->m_NextStep != 0.0f) {
        blend->m_Step = blend->m_NextStep;
        blend->m_NextStep = 0.0f;
        blend->m_Target = blend->m_NextTarget;
        blend->m_NextTarget = 0.0f;
    }
}

// The steps: 2 the boat's unfolding (the position moved back off the boat's centre), 3 its
// animation, 4 the paper's end (to the back when m_LandDir is 180 or more), 5 its animation,
// 6 the plain motion again and the stay (or the stop it came from, outside a lecture).
// 0x71008f6ed4
void EndShipMode::update(Player* player) {
    f32 angle = std::fmod(m_LandDir, 360.0f);
    angle = std::fmod(angle + 360.0f, 360.0f);
    switch (m_Step) {
    case 1:
        m_Step = 2;
        return;
    case 2: {
        player->changeAnime("ボート解除", 0.0f, 0, false, false);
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
        player->changeAnime("紙解除", 0.0f, 0, false, false);
        f32 dir;
        if (angle + 0.0f >= 180.0f) {
            player->selectBackModel();
            dir = 270.0f;
        } else {
            player->selectNoBackModel();
            dir = 90.0f;
        }
        m_Step = 5;
        player->m_Dir = dir;
        player->m_ModelDir = dir;
        return;
    }
    case 5:
        if (!IsAnimeAtEnd(player)) {
            return;
        }
        m_Step = 6;
        return;
    case 6: {
        player->changeMotion("通常");
        player->m_StyleFlags &= ~chr::STYLE_SHIP_MODE;
        if (player->m_Pera != nullptr) {
            player->m_Pera->update();
        }
        chr::ModelLoads& loads = player->m_ModelLoads;
        player->m_Direction.setPeraType(player->m_ModelLoads.m_ModelKind == 1 && loads.hasBackModel() ? 2 : 1);
        player->m_Direction.m_CheckFront = loads.hasBackModel();
        player->m_Direction.m_FrontOnly = loads.hasNoBackModel();
        PlayerStateManager* manager = player->m_StateManager;
        if (manager->m_Prev != nullptr && manager->m_Prev->m_Id == STATE_STOP && !player->m_LectureMode) {
            manager->change(STATE_STOP);
        } else {
            manager->change(STATE_STAY);
        }
        return;
    }
    default:
        return;
    }
}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
