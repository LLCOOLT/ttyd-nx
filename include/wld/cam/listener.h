#pragma once

#include "types.h"

namespace wld {
class Manager;
namespace cam {

/** Puts the sound listener of the camera state `level` at a point, at once. */
// FAKE: hidden: the game has no copy of it, only the one inside fld::StateEnterField::update.
__attribute__((visibility("hidden"))) void SetListenerPos(wld::Manager* world, s32 level, f32 x, f32 y, f32 z);

}  // namespace cam
}  // namespace wld
