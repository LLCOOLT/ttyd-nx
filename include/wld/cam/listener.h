#pragma once

#include "types.h"

namespace wld {
class Manager;
namespace cam {

// Puts the listener of camera state `level` at a place, for good, and the sound's listener with it.
// FAKE: not in main, which inlines it at the link (fld::StateEnterField::update); see docs/FAKES.md.
__attribute__((visibility("hidden"))) void SetListenerPos(wld::Manager* world, s32 level, f32 x, f32 y, f32 z);

}  // namespace cam
}  // namespace wld
