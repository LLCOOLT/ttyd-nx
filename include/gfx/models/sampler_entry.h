#pragma once

// gfx::models::SamplerEntry (invented name, NAME_PROVENANCE.md): the 0x50-byte record
// gfx::models::DefaultObj's constructor makes for each "_a0", "_d0", "_n0", "_m0", "_l0" and "_p0"
// sampler of a material, labelled with the map's Japanese name ("アルベドマップ", ...). It keeps
// copies of the material's sampler at four anisotropy levels, registered with the manager.

#include <string>

#include "nn/gfx/gfx_Sampler.h"
#include "types.h"

namespace gfx {

class Manager;

namespace models {

struct SamplerEntry {
    // The anisotropy levels the copies are made with (1 to 4; level 3 is not made).
    static const s32 LEVEL_COUNT = 4;

    // Copies `sampler` (the material's) at each anisotropy level; `name` is the sampler's
    // ("_l0" gets point minification) (0x71009d3db4).
    SamplerEntry(const char* label, size_t labelLength, Manager* manager, const nn::gfx::Sampler* sampler,
                 s32 index, const char* name, size_t nameLength);

    s64 m_Selected = 0;      // 0x00: not traced
    s32 m_Level = 1;         // 0x08: not traced
    s32 m_LevelMax = 3;      // 0x0c: not traced
    // The registered copies, by anisotropy level; -1 when not made.
    s64 m_Slots[LEVEL_COUNT] = {-1, -1, -1, -1};  // 0x10
    std::string m_Label;     // 0x30
    s32 m_Index;             // 0x48: the material's sampler index
    s32 m_DefaultIndex;      // 0x4c: the same
};

}  // namespace models
}  // namespace gfx
