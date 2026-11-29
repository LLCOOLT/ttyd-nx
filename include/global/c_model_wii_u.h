#pragma once

// The code after CModelWiiU's destructor (0x7100211e4c-0x710021203c).

#include "types.h"

// The angle in degrees (0 at -y, turning towards +x) of the line from (x1, y1) to (x2, y2): the
// GC version's system.c function, with its correction table (0x7100211f30).
f32 angleABf(f32 x1, f32 y1, f32 x2, f32 y2);
