// An NPC's Normal state (wld::fld::npc::state::Normal).

#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Normal::Normal(const char* name, s32 id) : State(name, id) {}

void Normal::update(Npc* npc) {
    npc->updateFreeFall();
    if (npc->m_UrouroMoving) {
        player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        if (mario != nullptr) {
            npc->m_FootstepSEVolume = mario->m_StopWait->isStop() ? snd::SND_VOLUME_UROURO_FOOTSTEP : 1.0f;
        }
    }
}

void Normal::exit(Npc* npc) {
    npc->m_UrouroMoving = false;
    npc->m_FootstepSEVolume = 1.0f;
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
