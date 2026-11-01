#pragma once

// gfx::LightBase (RTTI name) and the lights deriving from it (AmbientLight, DirectionalLight,
// PointLight, SpotLight), with the helpers of their unit. Only what other code calls is declared
// so far; the names are invented (NAME_PROVENANCE.md).

#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

// The unit vector a directional light shines along, from its azimuth and altitude in degrees
// (0x7100375230).
nn::util::Vector3fType CalcLightDirection(f32 azimuth, f32 altitude);

}  // namespace gfx
