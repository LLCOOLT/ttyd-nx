// An NPC's Talking state (wld::fld::npc::state::Talking).

#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Talking::Talking(const char* name, s32 id) : NpcState(name, id) {}

void Talking::postCollision(Npc* npc) {}

/** Starts the talk script if Mario can still move freely. */
void Talking::enter(Npc* npc) {
    npc->m_TalkCanceled = false;
    player::Player* mario = player::GetMario();
    if (!mario->isFreeMove()) {
        npc->m_TalkCanceled = true;
        return;
    }
    npc->pauseMainAction();
    npc->m_StatusFlags |= chr::STATUS_TALKING;
    npc->runAction(ACTION_TYPE_TALK, ACTION_RUN_CTRL_DEFAULT);
    npc->m_TalkStarted = true;
    mario->m_TalkNpc.assign(npc);
}

/** After the talk Mario can talk to the NPC again. */
void Talking::update(Npc* npc) {
    if (!npc->m_TalkCanceled && npc->m_ActionScripts.isBusy()) {
        return;
    }
    player::Player* mario = player::GetMario();
    if (npc->m_Access != nullptr) {
        npc->m_Access->update(mario);
    }
    npc->changeState(NPC_STATE_TALKABLE, false);
}

/** Ends the talk script; the main script goes on. */
void Talking::exit(Npc* npc) {
    if (npc->m_TalkCanceled) {
        npc->m_TalkCanceled = false;
        return;
    }
    npc->endAction(ACTION_TYPE_TALK);
    npc->resumeMainAction();
    npc->m_StatusFlags &= ~chr::STATUS_TALKING;
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
