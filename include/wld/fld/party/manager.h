#pragma once

// The field's partner manager (RTTI wld::fld::party::Manager, a wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"

namespace wld {
namespace fld {
namespace party {

class Manager : public chr::Manager {};

}  // namespace party
}  // namespace fld
}  // namespace wld
