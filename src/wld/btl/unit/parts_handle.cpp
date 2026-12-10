// wld::btl::unit::PartsHandle's destructor: the unit that keeps the handle's vtable (its complete
// destructor is folded with ChrHandle's in main, the deleting one is 0x71007ace20).

#include "wld/btl/unit/parts_handle.h"

namespace wld {
namespace btl {
namespace unit {

PartsHandle::~PartsHandle() {}

}  // namespace unit
}  // namespace btl
}  // namespace wld
