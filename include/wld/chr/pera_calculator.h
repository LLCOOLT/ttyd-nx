#pragma once

// How a character's paper model turns and folds (RTTI wld::chr::PeraCalculator, with one derived
// class per kind: _Normal, _HaveBackModel, _NoFlip, _PaperMode, _Hammer, _DotMode, ...). Only the
// member the natives read is mapped.

#include "types.h"

namespace wld {
namespace chr {

// PeraCalculator::m_Type values the player natives test.
const s32 PERA_BACKGROUND = 2;  // player::IsBackGround
const s32 PERA_SLIT = 3;        // player::IsSlitMode
const s32 PERA_ROLL = 4;        // player::IsRollMode
const s32 PERA_SHIP = 5;        // player::IsShipMode
const s32 PERA_DOT = 8;         // player::IsDotMode

class PeraCalculator {
public:
    virtual ~PeraCalculator();

    // Re-reads the character's style flags (0x71004215f8).
    void update();

    s32 m_Type;
};

}  // namespace chr
}  // namespace wld
