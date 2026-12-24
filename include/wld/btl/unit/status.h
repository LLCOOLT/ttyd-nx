#pragma once

// The statuses of a battle unit: the turns each one lasts and, for those that have one, its
// power. BTLUNIT keeps three of these (the current ones, the ones shown, the previous ones).

#include "types.h"
#include "wld/btl/constants.h"

namespace wld {
namespace btl {
namespace unit {

/** The turns and the strength of a unit's statuses. */
struct UnitStatus {
    /**
     * The turns and the power left of the status `type` (a STATUS_*); the power of a status
     * without one is its turns. The size, attack and defence changes count for the status of
     * their sign only.
     */
    // FAKE: always_inline: the original has its own copy in each of the two BTLUNIT getters.
    __attribute__((always_inline)) void get(s32 type, s32* turn, s32* power) const {
        s32 t = 0;
        s32 p = 0;
        switch (type) {
        case STATUS_ALLERGY:
            t = m_AllergyTurn;
            p = t;
            break;
        case STATUS_SLEEP:
            t = m_SleepTurn;
            p = t;
            break;
        case STATUS_STAN:
            t = m_StopTurn;
            p = t;
            break;
        case STATUS_GURUGURU:
            t = m_GuruguruTurn;
            p = t;
            break;
        case STATUS_POISON:
            t = m_PoisonTurn;
            p = m_PoisonPower;
            break;
        case STATUS_CONFUSION:
            t = m_ConfusionTurn;
            p = t;
            break;
        case STATUS_BIRIBIRI:
            t = m_BiribiriTurn;
            p = t;
            break;
        case STATUS_DODGE:
            t = m_DodgeTurn;
            p = t;
            break;
        case STATUS_FIRE:
            t = m_FireTurn;
            p = t;
            break;
        case STATUS_FREEZE:
            t = m_FreezeTurn;
            p = t;
            break;
        case STATUS_BIG:
            if (m_SizePower > 0) {
                t = m_SizeTurn;
                p = m_SizePower;
            } else {
                t = 0;
                p = 0;
            }
            break;
        case STATUS_SMALL:
            if (m_SizePower < 0) {
                t = m_SizeTurn;
                p = m_SizePower;
            } else {
                t = 0;
                p = 0;
            }
            break;
        case STATUS_TUYOTUYO:
            if (m_AttackPower > 0) {
                t = m_AttackTurn;
                p = m_AttackPower;
            } else {
                t = 0;
                p = 0;
            }
            break;
        case STATUS_YOWAYOWA:
            if (m_AttackPower < 0) {
                t = m_AttackTurn;
                p = m_AttackPower;
            } else {
                t = 0;
                p = 0;
            }
            break;
        case STATUS_HARD:
            if (m_DefencePower > 0) {
                t = m_DefenceTurn;
                p = m_DefencePower;
            } else {
                t = 0;
                p = 0;
            }
            break;
        case STATUS_SOFT:
            if (m_DefencePower < 0) {
                t = m_DefenceTurn;
                p = m_DefencePower;
            } else {
                t = 0;
                p = 0;
            }
            break;
        case STATUS_CHARGE:
            t = m_Charge;
            p = t;
            break;
        case STATUS_OVERTURN:
            t = m_OverTurnCount;
            p = t;
            break;
        case STATUS_TRANS:
            t = m_TransTurn;
            p = t;
            break;
        case STATUS_QUICK:
            t = m_QuickTurn;
            p = t;
            break;
        case STATUS_SLOW:
            t = m_SlowTurn;
            p = t;
            break;
        case STATUS_COUNTER:
            t = m_CounterTurn;
            p = t;
            break;
        case STATUS_BOMB_COUNTER:
            t = m_BombCounterTurn;
            p = t;
            break;
        case STATUS_REGENERATION_HP:
            t = m_RegenerationHpTurn;
            p = m_RegenerationHpPower;
            break;
        case STATUS_REGENERATION_FP:
            t = m_RegenerationFpTurn;
            p = m_RegenerationFpPower;
            break;
        case STATUS_DEAD:
            t = m_KoTurn;
            p = t;
            break;
        }
        if (turn != nullptr) {
            *turn = t;
        }
        if (power != nullptr) {
            *power = p;
        }
    }

    s32 m_SleepTurn;
    s32 m_SleepPower;
    s32 m_StopTurn;
    s32 m_GuruguruTurn;
    s32 m_PoisonTurn;
    s32 m_PoisonPower;
    s32 m_ConfusionTurn;
    s32 m_BiribiriTurn;
    s32 m_DodgeTurn;
    s32 m_FireTurn;
    s32 m_FreezeTurn;
    // Positive power: STATUS_BIG, TUYOTUYO, HARD; negative: STATUS_SMALL, YOWAYOWA, SOFT.
    s32 m_SizeTurn;
    s32 m_SizePower;
    s32 m_AttackTurn;
    s32 m_AttackPower;
    s32 m_DefenceTurn;
    s32 m_DefencePower;
    s32 m_Charge;
    s32 m_AllergyTurn;
    s32 m_OverTurnCount;
    s32 m_TransTurn;
    s32 m_CounterTurn;
    s32 m_BombCounterTurn;
    s32 m_QuickTurn;
    s32 m_SlowTurn;
    s32 m_RegenerationHpTurn;
    s32 m_RegenerationHpPower;
    s32 m_RegenerationFpTurn;
    s32 m_RegenerationFpPower;
    s32 m_KoTurn;
    s32 m_MajinaiPowerUpTurn;
    s32 m_MajinaiDefenseUpTurn;
    // UNITKIND_*: the status effects pick the vibration by it.
    s32 m_KindId;  // 0x80
    // The attacker's UNITKIND_*, kept when it gives STATUS_FREEZE (BattleSetStatusDamage).
    s32 m_FreezeKindId;  // 0x84
};
static_assert(sizeof(UnitStatus) == 0x88, "UnitStatus layout");
static_assert(offsetof(UnitStatus, m_FreezeKindId) == 0x84, "UnitStatus layout");

}  // namespace unit
}  // namespace btl
}  // namespace wld
