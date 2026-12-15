#pragma once

// A handle to a battle unit's part (RTTI wld::btl::unit::PartsHandle). Its destructor is inline:
// main's deleting destructor (0x71007ad810) sits among the effect unit's functions, and the effect
// constructor reaches the vtable with adrp/add, so the effect unit holds the prevailing copy.

#include "wld/handle.h"

namespace wld {
namespace btl {
namespace unit {

class UNITPARTS;

class PartsHandle : public Handle<UNITPARTS> {
public:
    ~PartsHandle() override {}
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
