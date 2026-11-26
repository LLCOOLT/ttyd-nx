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

void Normal::enter(Npc* npc) {
    npc->m_ExitReason = 0;
    if (!npc->keepMainAction() && npc->m_StateReady) {
        npc->m_ActionType = ACTION_TYPE_MAIN;
        npc->m_ActionScripts.run(ACTION_TYPE_MAIN, npc->m_ActionStopMode);
    }
    npc->m_FallSpeed = 0.0f;
    npc->m_FoundReturn = false;
    npc->m_ChaseWaitFrames = 0;
}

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
