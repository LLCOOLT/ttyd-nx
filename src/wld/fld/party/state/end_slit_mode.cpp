// A partner's EndSlitMode state (wld::fld::party::state::EndSlitMode).

#include <string_view>

#include <cstring>

#include "gfx/anim/anim_set.h"
#include "math/interp.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/chr/pera_calculator.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/data.h"
#include "wld/fld/party/state.h"
#include "wld/chr/slit_model_ctrl.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

// The partner type of Vivian (m_PartyMemberType), who trails a tail.
static const s32 PARTY_VIVIAN = 6;

EndSlitMode::EndSlitMode(const char* name, s32 id) : State(name, id), m_FacingLeft(false) {}

EndSlitMode::~EndSlitMode() {}

/** The steps all partner states share after the collision. */
void EndSlitMode::postCollision(Party* party) {
    party->postCollisionCommon();
}

/** The first animation of the partner's model, or null. */
static gfx::AnimFrameCtrl* GetModelFrameCtrl(Party* party) {
    gfx::ModelAnim* anim = party->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    return anim != nullptr ? anim->m_FrameCtrl : nullptr;
}

/** Sets `party`'s motion when it has a motion source and the motion differs (as Chr::changeMotion). */
// FAKE: always_inline, so that it is inlined at every use, as in main.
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

/** Starts the change back from paper. */
void EndSlitMode::enter(Party* party) {
    ChangeMotion(party, "ペーパーモード");
    party->changeAnime("ペーパー解除", 0, 0.0f, false, false);
    party->m_StyleFlags |= chr::STYLE_SLIT_MODE;
    if (party->m_Pera != nullptr) {
        party->m_Pera->update();
    }
    party->m_StatusFlags |= chr::STATUS_GROUND;
    m_FacingLeft = party->m_Direction.isLeft();
}

/** Lets the hit box grow back with the animation, then stands. */
void EndSlitMode::update(Party* party) {
    if (!party->m_ModelLoads.hasAnime("ペーパー解除", party->m_ModelLoads.m_ModelStyle, true)) {
        party->m_StateManager->change(STATE_STAY);
    }
    if (std::string_view(party->m_ModelLoads.m_AnimeNames[0].c_str()) == "ペーパー解除") {
        // The hit box grows back from the slit mode's 0.6 to the model's as the animation plays.
        const data::ModelSet* model = data::FindModelNpc(party->m_Data->model);
        f32 end = 0.0f;
        f32 frame = 0.0f;
        gfx::AnimFrameCtrl* ctrl = GetModelFrameCtrl(party);
        if (ctrl != nullptr) {
            frame = ctrl->m_Frame;
            end = ctrl->m_EndFrame;
        }
        f32 rate = intplGetValue(14, 0.0f, 1.0f, frame, end);
        f32 depth = model->m_HitDepth;
        f32 widthGrow = model->m_HitWidth - 0.6f;
        f32 height = model->m_HitHeight;
        f32 depthGrow = depth - 0.6f;
        party->m_HitHeight = height;
        f32 widthRise = rate * widthGrow;
        f32 depthRise = rate * depthGrow;
        f32 width = widthRise + 0.6f;
        party->m_HitWidth = width;
        party->m_HitDepth = depthRise + 0.6f;
        party->refreshHitShape();
        party->m_StatusFlags = (height * width == 0.0f ? chr::STATUS_NO_HIT_SIZE : 0) |
                               (party->m_StatusFlags & ~chr::STATUS_NO_HIT_SIZE);
        if (party->m_MoveSpeed > 0.0f) {
            party->m_SlitModel->setAnime("歩き", true);
        } else if (party->m_MoveSpeed == 0.0f) {
            party->m_SlitModel->setAnime("静止", true);
        }
        ctrl = GetModelFrameCtrl(party);
        if (ctrl != nullptr && !(ctrl->m_EndFrame <= ctrl->m_Frame)) {
            return;
        }
    }
    party->m_StateManager->change(STATE_STAY);
}

/** Back to the normal model, facing the way the partner did. */
void EndSlitMode::exit(Party* party) {
    if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
        return;
    }
    party->changeAnime("静止", 0, 0.0f, false, false);
    ChangeMotion(party, "通常");
    party->m_StyleFlags &= ~chr::STYLE_SLIT_MODE;
    if (party->m_Pera != nullptr) {
        party->m_Pera->update();
    }
    if (party->m_PartyMemberType == PARTY_VIVIAN && party->m_Tail != nullptr) {
        party->m_Tail->enabled = true;
        party->m_Tail->points.clear();
    }
    // Facing the camera's side it faced as the state started, at once.
    bool left = m_FacingLeft;
    f32 camera = party->m_ModelLoads.m_Model->getCamAngle();
    party->m_Dir = (left ? 270.0f : 90.0f) + camera;
    chr::PeraCalculator* pera = party->m_Direction.m_Pera.get();
    if (pera != nullptr) {
        pera->finish();
    }
    party->m_Direction.m_Angle = party->m_Direction.m_TargetAngle;
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
