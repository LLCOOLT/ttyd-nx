#pragma once

// gfx::ExtraSampler (RTTI: main's __shared_ptr_pointer<gfx::ExtraSampler*, default_delete<...>>): the 0x50-byte record
// gfx::models::DefaultObj's constructor makes for each "_a0", "_d0", "_n0", "_m0", "_l0" and "_p0"
// sampler of a material, labelled with the map's Japanese name ("アルベドマップ", ...). It keeps
// copies of the material's sampler at four anisotropy levels, registered with the manager.

#include <string>

#include "nn/gfx/gfx_Sampler.h"
#include "types.h"

namespace gfx {

class Manager;

struct ExtraSampler {
    // The anisotropy levels the copies are made with (1 to 4; level 3 is not made).
    static const s32 LEVEL_COUNT = 4;

    // Copies `sampler` (the material's) at each anisotropy level; `name` is the sampler's
    // ("_l0" gets point minification) (0x71009d3db4).
    ExtraSampler(const char* label, size_t labelLength, Manager* manager, const nn::gfx::Sampler* sampler,
                 s32 index, const char* name, size_t nameLength);

    // The copy (index into m_Slots) used at each anisotropy setting: {0, 0, 1, 3} (the
    // material's draw reads m_Slots[m_LevelSlots[m_DefaultIndex]]).
    s32 m_LevelSlots[LEVEL_COUNT];  // 0x00
    // The registered copies, by anisotropy level; -1 when not made.
    s64 m_Slots[LEVEL_COUNT] = {-1, -1, -1, -1};  // 0x10
    std::string m_Label;     // 0x30
    s32 m_Index;             // 0x48: the material's sampler index
    u32 m_DefaultIndex;      // 0x4c: the same (read unsigned)
};
static_assert(sizeof(ExtraSampler) == 0x50, "ExtraSampler layout");
static_assert(offsetof(ExtraSampler, m_DefaultIndex) == 0x4c, "ExtraSampler layout");

}  // namespace gfx
