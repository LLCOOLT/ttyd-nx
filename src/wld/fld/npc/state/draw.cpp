// An NPC's Draw state (wld::fld::npc::state::Draw).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Draw::Draw(const char* name, s32 id) : NpcState(name, id) {}

void Draw::postCollision(Npc* npc) {}

/** Runs the script for a battle that ended in a draw. */
void Draw::enter(Npc* npc) {
    npc->m_StatusFlags &= ~chr::STATUS_EXIT;
    npc->runAction(ACTION_TYPE_DRAW, npc->m_ActionRunCtrl);
}

/** Back to normal once the script is over. */
void Draw::update(Npc* npc) {
    if (npc->m_ActionScripts.isBusy()) {
        return;
    }
    npc->m_StatusFlags &= ~chr::STATUS_NO_TOUCH;
    m_Locked = false;
    npc->changeState(NPC_STATE_NORMAL, false);
}

/** Ends the draw script. */
void Draw::exit(Npc* npc) {
    npc->endAction(ACTION_TYPE_DRAW);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
