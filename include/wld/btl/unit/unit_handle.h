#pragma once

// A handle to a battle unit (RTTI wld::btl::unit::UnitHandle). Its destructor is inline: main
// keeps a copy of the deleting destructor (0x71002a589c) and the vtable with msg::Message, which
// holds one.

#include "wld/btl/unit/btlunit.h"
#include "wld/handle.h"

namespace wld {
namespace btl {
namespace unit {

class UnitHandle : public Handle<BTLUNIT> {
public:
    virtual ~UnitHandle() {}
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
