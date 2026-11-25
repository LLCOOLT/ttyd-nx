#pragma once

// Parts of NintendoWare g3d's shader resources (statically linked into main). Only what game code
// uses is here.

#include "nn/gfx/gfx_CommandBuffer.h"
#include "types.h"

namespace nn {
namespace g3d {

// One program of a shading model: the shaders built for a set of option values.
class ResShaderProgram {
public:
    // Makes the program's shaders the ones `commandBuffer` draws with (0x71001fd44c).
    void Load(nn::gfx::CommandBuffer* commandBuffer) const;
};

}  // namespace g3d
}  // namespace nn
