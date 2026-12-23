#pragma once

// A handle to a battle unit's part (RTTI wld::btl::unit::PartsHandle).

#include "wld/handle.h"

namespace wld {
namespace btl {
namespace unit {

class UNITPARTS;

/** A handle to a unit's part. */
class PartsHandle : public Handle<UNITPARTS> {
public:
    ~PartsHandle() override {}
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
