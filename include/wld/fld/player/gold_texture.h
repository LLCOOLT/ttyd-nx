// The paper model's "_gold" textures, set the way the player's state code does (chr::color::SetGoldTexture
// inlined at its call sites).

#pragma once

#include "wld/chr/chr.h"
#include "wld/chr/color.h"

namespace wld {
namespace fld {
namespace player {

// Gives the paper model's plane, ship and transform objects the "_gold" textures.
// FAKE: always_inline (docs/FAKES.md): main inlines it; the real one lives in color.cpp.
__attribute__((always_inline)) static inline void SetGoldTextureInline(chr::Chr* chr) {
    chr::color::SetGoldTexture(chr::ChrHandle(chr));
}

}  // namespace player
}  // namespace fld
}  // namespace wld
