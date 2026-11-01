#pragma once

// The field's item manager (RTTI wld::fld::item::Manager, a wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"

namespace wld {
namespace fld {
namespace item {

class Manager : public chr::Manager {};

}  // namespace item
}  // namespace fld
}  // namespace wld
