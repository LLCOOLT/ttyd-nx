#pragma once

#include "wld/fld/player/state.h"

// The inline definitions of PlaneMode's statics. Main builds their guarded initialisers in two
// units only (wld/curve_editor 0x71003d8b10/0x71003d8b80/0x71003d8bf0, script/player_2
// 0x71008e86a0/0x71008e8710/0x71008e8780); plane_mode.cpp uses them through the class's
// declarations and has no static initialiser. Included only by those two units: a unit that
// built Params here would also emit an available_externally copy of its vtable, and one linked
// after curve_editor makes the vtable lose dso_local (curve_editor's initialiser then loads it
// through the GOT).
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
