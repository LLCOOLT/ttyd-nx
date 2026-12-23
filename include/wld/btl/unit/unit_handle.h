#pragma once

// A handle to a battle unit (RTTI wld::btl::unit::UnitHandle). BTLUNIT is only declared here: btlunit.h
// reaches msg/message.h (through script/game.h), which holds a UnitHandle, so including btlunit.h from here
// closes an include cycle. Include wld/btl/unit/btlunit.h to call get().

#include "wld/handle.h"

namespace wld {
namespace btl {
namespace unit {

class BTLUNIT;

/** A handle to a battle unit. */
class UnitHandle : public Handle<BTLUNIT> {
public:
    virtual ~UnitHandle() {}
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
