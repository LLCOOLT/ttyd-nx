// FAKE: this file holds the destructor of std::basic_regex<char> that Manager::findAttribute
// (src/wld/fld/col/manager.cpp) uses. In the game it comes from another file that is linked before the
// manager's; which one is unknown. data/link_order.txt puts this file ahead of the others for it.

#include <regex>

namespace wld {
namespace fld {
namespace col {

// A static regex: its destructor is registered with __cxa_atexit, which emits (and keeps) the copy.
std::regex g_RegexOwner;

}  // namespace col
}  // namespace fld
}  // namespace wld
