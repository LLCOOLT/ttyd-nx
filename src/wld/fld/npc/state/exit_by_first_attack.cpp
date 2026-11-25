// An NPC's ExitByFirstAttack state (wld::fld::npc::state::ExitByFirstAttack).

#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

ExitByFirstAttack::ExitByFirstAttack(const char* name, s32 id)
    : Exit(name, id, ACTION_TYPE_EXIT_BY_FIRST_ATTACK) {}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
