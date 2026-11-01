#pragma once

// gfx::Shader (RTTI name, from std::shared_ptr<gfx::Shader>): a shading model of a shader
// archive and the program variation picked by its options. Only declared so far; the method
// names are invented (NAME_PROVENANCE.md).

#include "types.h"

namespace gfx {

class Shader {
public:
    // Looks up shading model `name` of archive `archive` (0x7100367774).
    Shader(const char* archive, const char* name);

    // Adds a static option value for the variation lookup (0x7100367d3c).
    Shader* addOption(const char* name, s32 value);
    // Picks the program for the options; false when the archive has none for them (0x7100367fc8).
    bool selectProgram();

    u8 pad_00[0xa0];
};

}  // namespace gfx
