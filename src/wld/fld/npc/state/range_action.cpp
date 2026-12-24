// An NPC's RangeAction state (wld::fld::npc::state::RangeAction).

#include "math/angle.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

RangeAction::RangeAction(const char* name, s32 id) : NpcState(name, id), m_Count(0) {}

/** Stops the main script and runs the script for Mario coming into range. */
void RangeAction::enter(Npc* npc) {
    npc->pauseMainAction();
    npc->m_ActionScripts.stop(npc->m_ActionRunCtrl);
    npc->runRangeActionEnter();
    m_Count = 0;
    m_Locked = true;
}

/** The NPC turns to Mario, unless its direction is fixed. */
void RangeAction::update(Npc* npc) {
    if (npc->m_FixDirOnTalk) {
        return;
    }
    player::Player* mario = player::GetMario();
    math::Vec3 from = npc->m_Position;
    math::Vec3 to = mario->m_Position;
    npc->m_Dir = math::AngleABf(from, to);
}

/** Reacts to a hit; back to normal once Mario has been out of range for some frames. */
void RangeAction::postCollision(Npc* npc) {
    player::Player* mario = player::GetMario();
    u32 reaction = npc->m_HitPlaceFlags & npc->m_ReactionFlags;
    if (reaction != 0) {
        m_Locked = false;
        npc->access(reaction, nullptr);
        return;
    }
    if (!npc->m_Direction.isPeraEnd()) {
        return;
    }
    if (IsAccessedByPlayer(npc, mario)) {
        m_Count = 0;
        return;
    }
    if (m_Count++ > 2) {
        m_Locked = false;
        npc->popActionPrev(true, true, true, true);
        npc->changeState(NPC_STATE_NORMAL, false);
    }
}

/** Runs the script for Mario leaving the range; the main script goes on. */
void RangeAction::exit(Npc* npc) {
    npc->runRangeActionLeave();
    npc->resumeMainAction();
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
