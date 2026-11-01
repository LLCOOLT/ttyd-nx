#pragma once

// The field's NPC manager (RTTI wld::fld::npc::Manager, a wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"

namespace wld {
namespace fld {
namespace npc {

class Manager : public chr::Manager {};

}  // namespace npc
}  // namespace fld
}  // namespace wld
