#pragma once

// Reads of the map's light probes that main has only inlined, at the link: each is called on a copy of the manager's
// shared pointer, and that copy is split on its null control block around the call (src/unknown/71003b9134.cpp).
// gfx::GridLightProbe itself is declared in gfx/manager.h. The names are invented (NAME_PROVENANCE.md).

#include <string>

#include "gfx/manager.h"

namespace gfx {

// Whether the probes have a header loaded.
bool IsProbeHeaderLoaded(const GridLightProbe& probes);
// Whether the probes have their header and textures loaded.
bool AreProbesLoaded(const GridLightProbe& probes);
// The grid's origin, moved by m_BaseOffset, and its cell size: of the sub probe set in use, else of the probes.
nn::util::Vector3fType GetProbeOrigin(const GridLightProbe& probes);
nn::util::Vector3fType GetProbeSpacing(const GridLightProbe& probes);
// The name of the sub probe set in use, empty without one.
std::string GetSubProbeName(const GridLightProbe& probes);
// Whether the probes carry the baked shadow of the sun ("shadowLight").
bool HasProbeShadowLight(const GridLightProbe& probes);

}  // namespace gfx
