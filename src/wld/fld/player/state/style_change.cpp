// The style change (wld::fld::player::state::StyleChange), and the swing of the characters'
// "Lct_PrBase" bones (wld::chr::PrBase), which the link placed after it.

#include <cmath>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "math/interp.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "sys/time/manager.h"
#include "wld/chr/chr.h"
#include "wld/chr/pr_base.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

namespace {

// The first animation of the player's model has reached its end (or there is none).
bool IsAnimeAtEnd(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return true;
    }
    return anim->m_FrameCtrl->m_EndFrame == anim->m_FrameCtrl->m_Frame;
}

// Sets the player's motion when it has a motion source and the motion differs (Chr::changeMotion
// inlined).
// FAKE: always_inline, so that it is inlined at every use, as in main.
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

StyleChange::StyleChange(const char* name, s32 id) : StyleChangeState(name, id) {}

// 0x71008df4ac
StyleChange::~StyleChange() {}

// 0x71008df6a0
void StyleChange::enter(Player* player) {
    ChangeMotion(player, m_StartStyle.c_str());
    player->changeAnime(m_Anime.c_str(), 0, 0.0f, false, false);
}

// 0x71008df748
void StyleChange::update(Player* player) {
    if (!IsAnimeAtEnd(player)) {
        return;
    }
    ChangeMotion(player, m_EndStyle.c_str());
    m_OnEnd();
    player->changeAnime("静止", 0, 0.0f, false, false);
    player->m_StateManager->change(static_cast<PlayerStateId>(getNextId()));
}

// 0x71008df8cc
void StyleChange::postCollision(Player* player) {}

// 0x71008df8d0
void StyleChange::exit(Player* player) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
