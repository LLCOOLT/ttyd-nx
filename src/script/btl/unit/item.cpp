// The script namespace `btl::unit::item`. main registers no natives in it; the file holds only
// the namespace record, and its static initialiser is all its code.

#include "as/register.h"

// 0x71008260c0 is this file's static initialiser.
static as::RegisterNamespace s_Namespace("btl::unit::item");
