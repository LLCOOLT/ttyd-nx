#pragma once

// The field's map object manager (RTTI wld::fld::mobj::Manager, a wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"

namespace wld {
namespace fld {
namespace mobj {

class Manager : public chr::Manager {};

}  // namespace mobj
}  // namespace fld
}  // namespace wld
