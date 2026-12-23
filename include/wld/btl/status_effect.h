#pragma once

// The effects of the units' statuses and the status change messages (after GameCube TTYD's
// battle_status_effect.c).

#include "types.h"

namespace wld {
namespace btl {

namespace unit {
class BTLUNIT;
}  // namespace unit

/**
 * Creates, places or removes the unit's status effects each frame (the sleep Zs, the sparks, the burn flames,
 * the ice block, the shadow, the size change smoke and the attack change effects).
 */
void BattleStatusEffectMain(unit::BTLUNIT* unit);
/** Removes all of them, when the unit is deleted. */
void BattleStatusEffectDelete(unit::BTLUNIT* unit);
/** Steps the burn damage at the start of a turn; true while its flame shows. */
bool BSE_TurnFirstProcessEffectMain(unit::BTLUNIT* unit);

/** Queues a change of the status `type` on the unit, by priority. */
void BattleStatusChangeInfoSetAnnouce(unit::BTLUNIT* unit, s32 type, s32 strength, s32 changed);
/** Fills the message of the status `index` for the unit. */
void BattleStatusChangeMsgSetAnnouce(unit::BTLUNIT* unit, s32 index, s32 changed, s32 strength,
                                     s32 serial);
/** Builds the waiting messages again from the units' queues. */
void BattleStatusChangeMsgAdjust();
/** Shows the oldest waiting message; true while one waits. */
bool BattleStatusChangeMsgMain();
/** True while a message waits. */
bool BattleStatusChangeMsgCheck();

}  // namespace btl
}  // namespace wld
