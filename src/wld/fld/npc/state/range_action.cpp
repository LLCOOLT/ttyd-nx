// An NPC's RangeAction state (wld::fld::npc::state::RangeAction).

#include "math/angle.h"
#include "wld/fld/npc/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

RangeAction::RangeAction(const char* name, s32 id) : State(name, id) {}

void RangeAction::update(Npc* npc) {
    if (npc->m_FixDirOnTalk) {
        return;
    }
    player::Player* mario = player::GetMario();
    math::Vec3 from = npc->m_Position;
    math::Vec3 to = mario->m_Position;
    npc->m_Dir = math::AngleABf(from, to);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
