// wld::btl::unit::PartsHandle: nothing is defined here any more. The destructor is inline in the
// header, so the effect unit (src/wld/btl/effect/effect.cpp) emits the vtable and the deleting
// destructor (0x71007ad810, placed after Effect::setSoundSignalAddName as in main), and the effect
// constructor reaches the vtable with adrp/add as main does.

#include "wld/btl/unit/parts_handle.h"
