// The script namespace `btl::unit::object`. main registers no natives in it; the file holds
// only the namespace record, and its static initialiser is all its code (it follows the
// functions of UIKeyAssign).

#include "as/register.h"

// 0x71008268b0 is this file's static initialiser.
static as::RegisterNamespace s_Namespace("btl::unit::object");
