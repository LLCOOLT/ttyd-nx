#pragma once

// The effects of the units' statuses and the status change messages (unit ui/hud_3, from
// 0x71004bb5c0; the GameCube's battle_status_effect.c). Defined in
// src/wld/btl/status_effect.cpp.

#include "types.h"

namespace wld {
namespace btl {

namespace unit {
class BTLUNIT;
}  // namespace unit

// Creates, places or removes the unit's status effects each frame (the sleep Zs, the sparks,
// the burn flames, the ice block, the shadow, the size change smoke and the attack change
// effects; 0x71004bb5c0).
void BattleStatusEffectMain(unit::BTLUNIT* unit);
// Removes all of them, when the unit is deleted (0x71004bcf20).
void BattleStatusEffectDelete(unit::BTLUNIT* unit);
// Steps the burn damage at the start of a turn; true while its flame shows (0x71004bd5a0).
bool BSE_TurnFirstProcessEffectMain(unit::BTLUNIT* unit);

// Queues a change of the status `type` on the unit, by priority (0x71004bdd90).
void BattleStatusChangeInfoSetAnnouce(unit::BTLUNIT* unit, s32 type, s32 strength, s32 changed);
// Fills the message of the status `index` for the unit (0x71004be7e0).
void BattleStatusChangeMsgSetAnnouce(unit::BTLUNIT* unit, s32 index, s32 changed, s32 strength,
                                     s32 serial);
// Builds the waiting messages again from the units' queues (0x71004be860).
void BattleStatusChangeMsgAdjust();
// Shows the oldest waiting message; true while one waits (0x71004bea40).
bool BattleStatusChangeMsgMain();
// True while a message waits (0x71004bf310).
bool BattleStatusChangeMsgCheck();

}  // namespace btl
}  // namespace wld
