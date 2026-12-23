// FAKE: main's std::basic_regex<char> destructor is a libc++ linkonce_odr copy kept by a
// module linked before the field collision manager's, so Manager::findAttribute registers its static regex's destructor through
// the GOT. Under ThinLTO the first module with a copy prevails (data/link_order.txt lists this unit
// ahead of the others); the manager's copy then becomes available_externally and is reached through
// the GOT. Unknown: the unit that really owns the copy.

#include <regex>

namespace wld {
namespace fld {
namespace col {

// A static regex: its destructor is registered with __cxa_atexit, which emits (and keeps) the copy.
std::regex g_RegexOwner;

}  // namespace col
}  // namespace fld
}  // namespace wld
