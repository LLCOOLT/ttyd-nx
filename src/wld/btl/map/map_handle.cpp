// wld::btl::map::MapHandle's destructor: the unit that keeps the handle's vtable (its complete
// destructor is folded with ChrHandle's in main, the deleting one is 0x71007a81e8).

#include "wld/btl/map/map.h"

namespace wld {
namespace btl {
namespace map {

MapHandle::~MapHandle() {}

}  // namespace map
}  // namespace btl
}  // namespace wld
