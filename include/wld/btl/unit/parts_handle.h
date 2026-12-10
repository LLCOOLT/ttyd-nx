#pragma once

// A handle to a battle unit's part (RTTI wld::btl::unit::PartsHandle). Its destructor is out of
// line in its own unit, which keeps the vtable (deleting destructor 0x71007ace20).

#include "wld/handle.h"

namespace wld {
namespace btl {
namespace unit {

class UNITPARTS;

class PartsHandle : public Handle<UNITPARTS> {
public:
    ~PartsHandle() override;
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
