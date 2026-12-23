#pragma once

// CModelWiiU: the meshes of a map's collision model.

#include "types.h"

/**
 * The angle in degrees (0 at -y, turning towards +x) of the line from (x1, y1) to (x2, y2): the GC
 * version's system.c function, with its correction table.
 */
f32 angleABf(f32 x1, f32 y1, f32 x2, f32 y2);
