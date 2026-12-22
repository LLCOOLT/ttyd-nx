// A partner's Landing state (wld::fld::party::state::Landing).

#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Landing::Landing(const char* name, s32 id) : State(name, id) {}

void Landing::exit(Party* party) {}

// 0x7100574848
void Landing::enter(Party* party) {
    party->changeAnime("ジャンプ着地", 0, 0.0f, false, false);
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("ジャンプ着地", 0, 0.0f, false, false);
        party->m_SlitModel->setAnime("ジャンプ着地", true);
    }
    // Landing from a fall squashes the model.
    base::State<Party>* prev = party->m_StateManager->m_Prev;
    if (prev != nullptr && (prev->m_Id == STATE_FALL || prev->m_Id == STATE_FALL_DIR) && party->m_BounceEnabled) {
        party->m_Bouncing = true;
        party->m_BounceFrame = 0.0f;
        party->m_BounceTime = 0.0f;
        party->m_BounceLoop = player::g_MoveWork.landBounceLoop;
        party->m_BounceScaleX = player::g_MoveWork.landBounceScaleX;
        party->m_BounceScaleY = player::g_MoveWork.landBounceScaleY;
        party->m_BounceSpeed = player::g_MoveWork.landBounceSpeed;
    }
}

// 0x7100574920
void Landing::update(Party* party) {
    gfx::ModelAnim* anim = party->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr || anim->m_IsLooped) {
        party->changeState(STATE_STAY);
    }
    ApplyMoonAnimeSpeed(party);
}

void Landing::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
