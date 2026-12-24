#pragma once

// Which special paper mode a character is in, kept in step with its style flags (the object at
// Chr + 0xc90, 0x10 bytes, made by the player's constructor; the class name is not known). It is
// not a wld::chr::PeraCalculator: that polymorphic class sits at Direction + 0x80.

#include "types.h"

namespace wld {
namespace chr {

class Chr;

// StyleMode::m_Type values the player script functions test.
const s32 PERA_DUCT = 1;        // inside a "BB_Duct" hit shape (StyleMode::update)
const s32 PERA_BACKGROUND = 2;  // player::IsBackGround
const s32 PERA_SLIT = 3;        // player::IsSlitMode
const s32 PERA_ROLL = 4;        // player::IsRollMode
const s32 PERA_SHIP = 5;        // player::IsShipMode
// 6 and 7: STYLE_YOSHI_RIDE and STYLE_BARREL_LIFT.
const s32 PERA_DOT = 8;         // player::IsDotMode

class StyleMode {
public:
    /** Re-reads the character's style flags and switches the mode to match, leaving the old one first. */
    void update();

    Chr* m_Chr;    // 0x0: the owner
    s32 m_Type;    // 0x8 (PERA_*; 0 for none)
};
static_assert(sizeof(StyleMode) == 0x10, "StyleMode layout");
static_assert(offsetof(StyleMode, m_Type) == 0x8, "StyleMode layout");

}  // namespace chr
}  // namespace wld
