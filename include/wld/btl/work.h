#pragma once

// Accessors of the battle's work.
// FAKE: src/wld/btl/work.cpp defines them out of line, so that they are inlined only when the program is
// linked.

#include "types.h"

namespace wld {
namespace btl {

class AudienceWork;
class BattleWork;

namespace ui {
class UIElementAP;
}  // namespace ui
namespace unit {
class BTLUNIT;
}  // namespace unit

/** The unit with index `id`, or null (GameCube TTYD's BattleGetUnitPtr). */
unit::BTLUNIT* BattleGetUnitPtr(BattleWork* work, s32 id);
/** Mario (GameCube TTYD's BattleGetMarioPtr). */
unit::BTLUNIT* BattleGetMarioPtr(BattleWork* work);
/** Whether the unit is dead (its STATUS_DEAD turns are not 0). Name invented. */
bool IsUnitDead(unit::BTLUNIT* unit);

/** The battle's sequences (the `type` of BattleGetSeq and BattleSetSeq). */
enum {
    SEQ_STAGE = 0,
    SEQ_INIT = 1,
    SEQ_FIRST_ACT = 2,
    SEQ_TURN = 3,
    SEQ_PHASE = 4,
    SEQ_MOVE = 5,
    SEQ_ACT = 6,
    SEQ_END = 7,
};

/** The state of sequence `type` of the battle, and its setter (GameCube TTYD's BattleGetSeq and BattleSetSeq). */
s32 BattleGetSeq(BattleWork* work, s32 type);
void BattleSetSeq(BattleWork* work, s32 type, s32 seq);

/** Starts the event of the Punies leaving the audience when it is due (CommandWork::seqMove). */
void RunPuniEscapeEvent(AudienceWork* audience);
/** How many stars still fly to the star power gauge (CommandWork::seqMove). */
s32 CountElementAPStars(ui::UIElementAP& ui);

}  // namespace btl
}  // namespace wld
