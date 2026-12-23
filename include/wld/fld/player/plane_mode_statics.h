#pragma once

#include "wld/fld/player/state.h"

// The definitions of PlaneMode's statics, included only by the two files that build them (wld/curve_editor and
// script/player_paper_mode).
namespace wld {
namespace fld {
namespace player {
namespace state {

inline std::vector<void*> PlaneMode::s_Touched;
inline std::vector<void*> PlaneMode::s_TouchedPrev;
inline PlaneMode::Params PlaneMode::s_Params;

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
