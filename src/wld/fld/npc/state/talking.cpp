// An NPC's Talking state (wld::fld::npc::state::Talking).

#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Talking::Talking(const char* name, s32 id) : State(name, id) {}

void Talking::postCollision(Npc* npc) {}

// 0x71005487b0
void Talking::enter(Npc* npc) {
    npc->m_TalkCanceled = false;
    player::Player* mario = player::GetMario();
    if (!mario->isFreeMove()) {
        npc->m_TalkCanceled = true;
        return;
    }
    npc->pauseMainAction();
    npc->m_StatusFlags |= NPC_STATUS_TALKING;
    npc->runAction(ACTION_TYPE_TALK, 0x10);
    npc->m_TalkStarted = true;
    // TODO: set the player's handle at 0x2b8 (the NPC he talks to; in Chr's pad_2b0, not mapped)
    // to `npc`.
}

// 0x71005488e0
void Talking::update(Npc* npc) {
    if (!npc->m_TalkCanceled && npc->m_ActionScripts.isBusy()) {
        return;
    }
    player::GetMario();
    if (npc->m_Access != nullptr) {
        npc->m_Access->update();
    }
    npc->changeState(NPC_STATE_TALKABLE, false);
}

void Talking::exit(Npc* npc) {
    if (npc->m_TalkCanceled) {
        npc->m_TalkCanceled = false;
        return;
    }
    npc->endAction(ACTION_TYPE_TALK);
    npc->resumeMainAction();
    npc->m_StatusFlags &= ~NPC_STATUS_TALKING;
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
