// The unit of pouch::GswEvent (include/pouch/gsw_event.h), which also defines the pouch copy the
// script's pouch::Push takes; its static initializer (0x71002afed0) constructs it.

#include "pouch/gsw_event.h"
#include "pouch/pouch.h"

namespace pouch {

PouchData g_PushedPouch;

}  // namespace pouch
