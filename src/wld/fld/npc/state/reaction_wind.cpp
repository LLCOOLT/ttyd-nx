// An NPC's ReactionWind state (wld::fld::npc::state::ReactionWind).

#include "wld/fld/npc/npc.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

ReactionWind::ReactionWind(const char* name, s32 id) : NpcState(name, id) {}

void ReactionWind::enter(Npc* npc) {}

void ReactionWind::update(Npc* npc) {}

/** The NPC can be hit by something else while the wind blows it. */
void ReactionWind::postCollision(Npc* npc) {
    player::Player* mario = player::GetMario();
    if (!npc->m_IsEnemy || npc->m_StateLocked || !mario->canAct()) {
        return;
    }
    u32 hitPlaces = npc->m_HitPlaceFlags;
    u32 hit = npc->m_ReactionFlags & hitPlaces;
    if ((hitPlaces & collision::hit::HIT_PLACE_FLAG_WINDHIT) == 0 && hit != 0) {
        npc->access(hitPlaces, nullptr);
    }
}

void ReactionWind::exit(Npc* npc) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
