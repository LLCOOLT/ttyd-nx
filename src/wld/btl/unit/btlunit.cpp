// wld::btl::unit::BTLUNIT: the members decompiled so far.

#include "wld/btl/unit/btlunit.h"

#include "wld/btl/battle.h"

namespace wld {
namespace btl {
namespace unit {

void BTLUNIT::getStatus(s32 type, s32* turn, s32* power) { m_Status.get(type, turn, power); }

s32 BTLUNIT::getDispStatus(s32 type) {
    s32 turn = 0;
    switch (type) {
    case STATUS_ALLERGY:
        turn = m_DispStatus.m_AllergyTurn;
        break;
    case STATUS_SLEEP:
        turn = m_DispStatus.m_SleepTurn;
        break;
    case STATUS_STAN:
        turn = m_DispStatus.m_StopTurn;
        break;
    case STATUS_GURUGURU:
        turn = m_DispStatus.m_GuruguruTurn;
        break;
    case STATUS_POISON:
        turn = m_DispStatus.m_PoisonTurn;
        break;
    case STATUS_CONFUSION:
        turn = m_DispStatus.m_ConfusionTurn;
        break;
    case STATUS_BIRIBIRI:
        turn = m_DispStatus.m_BiribiriTurn;
        break;
    case STATUS_DODGE:
        turn = m_DispStatus.m_DodgeTurn;
        break;
    case STATUS_FIRE:
        turn = m_DispStatus.m_FireTurn;
        break;
    case STATUS_FREEZE:
        turn = m_DispStatus.m_FreezeTurn;
        break;
    case STATUS_BIG:
        turn = m_DispStatus.m_SizeTurn > 0 ? m_DispStatus.m_SizeTurn : 0;
        break;
    case STATUS_SMALL:
        if (m_DispStatus.m_SizePower < 0) {
            turn = m_DispStatus.m_SizeTurn;
        }
        break;
    case STATUS_TUYOTUYO:
        if (m_DispStatus.m_AttackPower > 0) {
            turn = m_DispStatus.m_AttackTurn;
        }
        break;
    case STATUS_YOWAYOWA:
        if (m_DispStatus.m_AttackPower < 0) {
            turn = m_DispStatus.m_AttackTurn;
        }
        break;
    case STATUS_HARD:
        if (m_DispStatus.m_DefencePower > 0) {
            turn = m_DispStatus.m_DefenceTurn;
        }
        break;
    case STATUS_SOFT:
        if (m_DispStatus.m_DefencePower < 0) {
            turn = m_DispStatus.m_DefenceTurn;
        }
        break;
    case STATUS_CHARGE:
        turn = m_DispStatus.m_Charge;
        break;
    case STATUS_OVERTURN:
        turn = m_DispStatus.m_OverTurnCount;
        break;
    case STATUS_TRANS:
        turn = m_DispStatus.m_TransTurn;
        break;
    case STATUS_QUICK:
        turn = m_DispStatus.m_QuickTurn;
        break;
    case STATUS_SLOW:
        turn = m_DispStatus.m_SlowTurn;
        break;
    case STATUS_COUNTER:
        turn = m_DispStatus.m_CounterTurn;
        break;
    case STATUS_BOMB_COUNTER:
        turn = m_DispStatus.m_BombCounterTurn;
        break;
    case STATUS_REGENERATION_HP:
        turn = m_DispStatus.m_RegenerationHpTurn;
        break;
    case STATUS_REGENERATION_FP:
        turn = m_DispStatus.m_RegenerationFpTurn;
        break;
    case STATUS_NO_JUMP:
        if (m_KindId == KIND_ID_MARIO) {
            turn = g_BattleWork->m_MarioJumpDisableDisp;
        }
        break;
    case STATUS_NO_HAMMER:
        if (m_KindId == KIND_ID_MARIO) {
            turn = g_BattleWork->m_MarioHammerDisableDisp;
        }
        break;
    case STATUS_NO_WAZA:
        if (m_KindId == KIND_ID_PARTY) {
            turn = m_SkillDisableDisp;
        }
        break;
    case STATUS_MAJINAI_POWERUP:
        turn = m_DispStatus.m_MajinaiPowerUpTurn;
        break;
    case STATUS_MAJINAI_DEFENSEUP:
        if (m_KindId == KIND_ID_MARIO) {
            turn = m_DispStatus.m_MajinaiDefenseUpTurn;
        }
        break;
    case STATUS_DEAD:
        if (m_KindId == KIND_ID_MARIO) {
            turn = m_DispStatus.m_KoTurn;
        }
        break;
    }
    return turn;
}

void BTLUNIT::getPrevStatus(s32 type, s32* turn, s32* power) { m_PrevStatus.get(type, turn, power); }

void BTLUNIT::calcMoveCount() {
    if (m_Token & UNITTOKEN_ACT) {
        return;
    }
    if (m_ThisTurnMaxMoveCount <= 0 || m_ThisTurnMaxMoveCount != m_MoveCount) {
        return;
    }
    m_MultiItemState = 0;
    m_MoveCount = m_MaxMoveCount;
    if (m_Status.m_QuickTurn != 0) {
        m_MoveCount = m_MaxMoveCount << 1;
    }
    if (m_Status.m_SlowTurn != 0) {
        if (m_MoveCount > 1) {
            m_MoveCount = static_cast<u32>(m_MoveCount) >> 1;
        } else {
            s32 wait = m_MaxMoveCount < 1 ? 4 : 2;
            if (m_SlowWaitTurn >= wait) {
                m_MoveCount = 1;
                m_MultiItemState = 0;
            } else {
                m_MoveCount = 0;
                m_MultiItemState = 11;
            }
        }
    }
    m_ThisTurnMaxMoveCount = m_MoveCount;
    if (m_MoveCount == 0) {
        m_MoveCount = 0;
        m_MultiItemState = 11;
    }
}

bool BTLUNIT::setStatus(s32 type, s32 turn, s32 power) {
    switch (type) {
    case STATUS_ALLERGY:
        if (turn > 0) {
            m_Status.m_AllergyTurn = turn;
            break;
        }
        m_Status.m_AllergyTurn = 0;
        return false;
    case STATUS_SLEEP:
        m_Status.m_SleepTurn = turn;
        m_Status.m_SleepPower = 0;
        break;
    case STATUS_STAN:
        m_Status.m_StopTurn = turn;
        break;
    case STATUS_GURUGURU:
        m_Status.m_GuruguruTurn = turn;
        break;
    case STATUS_POISON:
        m_Status.m_PoisonTurn = turn;
        m_Status.m_PoisonPower = power;
        break;
    case STATUS_CONFUSION:
        m_Status.m_ConfusionTurn = turn;
        break;
    case STATUS_BIRIBIRI:
        m_Status.m_BiribiriTurn = turn;
        break;
    case STATUS_DODGE:
        m_Status.m_DodgeTurn = turn;
        break;
    case STATUS_FIRE:
        if (m_Status.m_FreezeTurn != 0) {
            m_Status.m_FreezeTurn = 0;
            return false;
        }
        m_Status.m_FireTurn = turn;
        break;
    case STATUS_FREEZE:
        if (m_Status.m_FireTurn != 0) {
            m_Status.m_FireTurn = 0;
            return false;
        }
        m_Status.m_FreezeTurn = turn;
        break;
    case STATUS_BIG:
    case STATUS_SMALL:
        if (power != 0) {
            m_Status.m_SizeTurn = turn;
            m_Status.m_SizePower = power;
            break;
        }
        if (type == STATUS_BIG) {
            if (m_Status.m_SizePower < 0) {
                return false;
            }
        } else if (m_Status.m_SizePower > 0) {
            return false;
        }
        m_Status.m_SizeTurn = 0;
        m_Status.m_SizePower = 0;
        return false;
    case STATUS_TUYOTUYO:
        if (power != 0) {
            m_Status.m_AttackTurn = turn;
            m_Status.m_AttackPower = power;
            break;
        }
        if (m_Status.m_AttackPower < 0) {
            return false;
        }
        m_Status.m_AttackTurn = 0;
        m_Status.m_AttackPower = 0;
        return false;
    case STATUS_YOWAYOWA:
        if (power != 0) {
            m_Status.m_AttackTurn = turn;
            m_Status.m_AttackPower = power;
            break;
        }
        if (m_Status.m_AttackPower > 0) {
            return false;
        }
        m_Status.m_AttackTurn = 0;
        m_Status.m_AttackPower = 0;
        return false;
    case STATUS_HARD:
    case STATUS_SOFT:
        if (power > 0) {
            if (m_Status.m_DefencePower >= 0) {
                m_Status.m_DefenceTurn = turn;
                m_Status.m_DefencePower = power;
                break;
            }
        } else if (power != 0) {
            if (m_Status.m_DefencePower >= 1) {
                m_Status.m_DefenceTurn = 0;
                m_Status.m_DefencePower = 0;
                return false;
            }
            m_Status.m_DefenceTurn = turn;
            m_Status.m_DefencePower = power;
            break;
        } else if (type == STATUS_SOFT) {
            if (m_Status.m_DefencePower > 0) {
                return false;
            }
        } else if (m_Status.m_DefencePower < 0) {
            return false;
        }
        m_Status.m_DefenceTurn = 0;
        m_Status.m_DefencePower = 0;
        return false;
    case STATUS_CHARGE:
        m_Status.m_Charge += power;
        if (m_Status.m_Charge < 0) {
            m_Status.m_Charge = 0;
            return false;
        }
        if (m_Status.m_Charge > 99) {
            m_Status.m_Charge = 99;
        }
        break;
    case STATUS_OVERTURN:
        m_Status.m_OverTurnCount = turn;
        break;
    case STATUS_TRANS:
        m_Status.m_TransTurn = turn;
        break;
    case STATUS_QUICK:
        if (m_Status.m_SlowTurn > 0 && turn > 0) {
            m_Status.m_SlowTurn = 0;
            resetMoveCount();
            return false;
        }
        m_Status.m_QuickTurn = turn;
        calcMoveCount();
        break;
    case STATUS_SLOW:
        if (m_Status.m_QuickTurn > 0 && turn > 0) {
            m_Status.m_QuickTurn = 0;
            resetMoveCount();
            return false;
        }
        m_Status.m_SlowTurn = turn;
        calcMoveCount();
        break;
    case STATUS_COUNTER:
        if (turn > 0) {
            m_Status.m_CounterTurn = turn;
            break;
        }
        m_Status.m_CounterTurn = 0;
        return false;
    case STATUS_BOMB_COUNTER:
        m_Status.m_BombCounterTurn = turn;
        break;
    case STATUS_REGENERATION_HP:
        m_Status.m_RegenerationHpTurn = turn;
        m_Status.m_RegenerationHpPower = power;
        break;
    case STATUS_REGENERATION_FP:
        m_Status.m_RegenerationFpTurn = turn;
        m_Status.m_RegenerationFpPower = power;
        break;
    case STATUS_DEAD:
        m_Status.m_KoTurn = turn;
        break;
    }
    return true;
}

void BTLUNIT::resetMoveCount() { calcMoveCount(); }

void BTLUNIT::setDispStatus(s32 type, bool keep) {
    s32 turn = keep ? 99 : 1;
    s32 kind = m_KindId;
    switch (type) {
    case STATUS_ALLERGY:
        m_DispStatus.m_AllergyTurn = turn;
        break;
    case STATUS_SLEEP:
        m_DispStatus.m_SleepTurn = turn;
        break;
    case STATUS_STAN:
        m_DispStatus.m_StopTurn = turn;
        break;
    case STATUS_GURUGURU:
        m_DispStatus.m_GuruguruTurn = turn;
        break;
    case STATUS_POISON:
        m_DispStatus.m_PoisonTurn = turn;
        break;
    case STATUS_CONFUSION:
        m_DispStatus.m_ConfusionTurn = turn;
        break;
    case STATUS_BIRIBIRI:
        m_DispStatus.m_BiribiriTurn = turn;
        break;
    case STATUS_DODGE:
        m_DispStatus.m_DodgeTurn = turn;
        break;
    case STATUS_FIRE:
        m_DispStatus.m_FireTurn = turn;
        break;
    case STATUS_FREEZE:
        m_DispStatus.m_FreezeTurn = turn;
        break;
    case STATUS_BIG:
        m_DispStatus.m_SizeTurn = turn;
        break;
    case STATUS_SMALL:
        m_DispStatus.m_SizeTurn = -turn;
        break;
    case STATUS_TUYOTUYO:
        m_DispStatus.m_AttackTurn = turn;
        break;
    case STATUS_YOWAYOWA:
        m_DispStatus.m_AttackTurn = -turn;
        break;
    case STATUS_HARD:
        m_DispStatus.m_DefenceTurn = turn;
        break;
    case STATUS_SOFT:
        m_DispStatus.m_DefenceTurn = -turn;
        break;
    case STATUS_TRANS:
        m_DispStatus.m_TransTurn = turn;
        break;
    case STATUS_QUICK:
        m_DispStatus.m_QuickTurn = turn;
        break;
    case STATUS_SLOW:
        m_DispStatus.m_SlowTurn = turn;
        break;
    case STATUS_COUNTER:
        m_DispStatus.m_CounterTurn = turn;
        break;
    case STATUS_REGENERATION_HP:
        m_DispStatus.m_RegenerationHpTurn = turn;
        break;
    case STATUS_REGENERATION_FP:
        m_DispStatus.m_RegenerationFpTurn = turn;
        break;
    case STATUS_NO_JUMP:
        if (kind == KIND_ID_MARIO) {
            g_BattleWork->m_MarioJumpDisableDisp = turn;
        }
        break;
    case STATUS_NO_HAMMER:
        if (kind == KIND_ID_MARIO) {
            g_BattleWork->m_MarioHammerDisableDisp = turn;
        }
        break;
    case STATUS_NO_WAZA:
        if (kind == KIND_ID_PARTY) {
            m_SkillDisableDisp = turn;
        }
        break;
    case STATUS_MAJINAI_POWERUP:
        if (kind == KIND_ID_MARIO) {
            m_DispStatus.m_MajinaiPowerUpTurn = turn;
        }
        break;
    case STATUS_MAJINAI_DEFENSEUP:
        if (kind == KIND_ID_MARIO) {
            m_DispStatus.m_MajinaiDefenseUpTurn = turn;
        }
        break;
    }
}

void BTLUNIT::clearDispStatus(s32 type) {
    switch (type) {
    case STATUS_ALLERGY:
        m_DispStatus.m_AllergyTurn = 0;
        break;
    case STATUS_SLEEP:
        m_DispStatus.m_SleepTurn = 0;
        break;
    case STATUS_STAN:
        m_DispStatus.m_StopTurn = 0;
        break;
    case STATUS_GURUGURU:
        m_DispStatus.m_GuruguruTurn = 0;
        break;
    case STATUS_POISON:
        m_DispStatus.m_PoisonTurn = 0;
        break;
    case STATUS_CONFUSION:
        m_DispStatus.m_ConfusionTurn = 0;
        break;
    case STATUS_BIRIBIRI:
        m_DispStatus.m_BiribiriTurn = 0;
        break;
    case STATUS_DODGE:
        m_DispStatus.m_DodgeTurn = 0;
        break;
    case STATUS_FIRE:
        m_DispStatus.m_FireTurn = 0;
        break;
    case STATUS_FREEZE:
        m_DispStatus.m_FreezeTurn = 0;
        break;
    case STATUS_BIG:
    case STATUS_SMALL:
        m_DispStatus.m_SizeTurn = 0;
        break;
    case STATUS_TUYOTUYO:
    case STATUS_YOWAYOWA:
        m_DispStatus.m_AttackTurn = 0;
        break;
    case STATUS_HARD:
    case STATUS_SOFT:
        m_DispStatus.m_DefenceTurn = 0;
        break;
    case STATUS_CHARGE:
        m_DispStatus.m_Charge = 0;
        break;
    case STATUS_OVERTURN:
        m_DispStatus.m_OverTurnCount = 0;
        break;
    case STATUS_TRANS:
        m_DispStatus.m_TransTurn = 0;
        break;
    case STATUS_QUICK:
        m_DispStatus.m_QuickTurn = 0;
        break;
    case STATUS_SLOW:
        m_DispStatus.m_SlowTurn = 0;
        break;
    case STATUS_COUNTER:
        m_DispStatus.m_CounterTurn = 0;
        break;
    case STATUS_BOMB_COUNTER:
        m_DispStatus.m_BombCounterTurn = 0;
        break;
    case STATUS_REGENERATION_HP:
        m_DispStatus.m_RegenerationHpTurn = 0;
        break;
    case STATUS_REGENERATION_FP:
        m_DispStatus.m_RegenerationFpTurn = 0;
        break;
    case STATUS_NO_JUMP:
        if (m_KindId == KIND_ID_MARIO) {
            g_BattleWork->m_MarioJumpDisableDisp = 0;
        }
        break;
    case STATUS_NO_HAMMER:
        if (m_KindId == KIND_ID_MARIO) {
            g_BattleWork->m_MarioHammerDisableDisp = 0;
        }
        break;
    case STATUS_NO_WAZA:
        if (m_KindId == KIND_ID_PARTY) {
            m_SkillDisableDisp = 0;
        }
        break;
    case STATUS_MAJINAI_POWERUP:
        if (m_KindId == KIND_ID_MARIO) {
            m_DispStatus.m_MajinaiPowerUpTurn = 0;
        }
        break;
    case STATUS_MAJINAI_DEFENSEUP:
        if (m_KindId == KIND_ID_MARIO) {
            m_DispStatus.m_MajinaiDefenseUpTurn = 0;
        }
        break;
    case STATUS_DEAD:
        m_DispStatus.m_KoTurn = 0;
        break;
    }
}

bool BTLUNIT::checkStatus(s32 type) {
    s32 turn;
    s32 power;
    getStatus(type, &turn, &power);
    if (turn != 0) {
        return true;
    }
    if (type == STATUS_BIRIBIRI && m_BadgeBiribiri != 0) {
        return true;
    }
    return false;
}

bool BTLUNIT::isDispStatus() {
    s32 count = 0;
    count += m_DispStatus.m_SleepTurn;
    count += m_DispStatus.m_StopTurn;
    count += m_DispStatus.m_GuruguruTurn;
    count += m_DispStatus.m_PoisonTurn;
    count += m_DispStatus.m_ConfusionTurn;
    count += m_DispStatus.m_BiribiriTurn;
    count += m_DispStatus.m_DodgeTurn;
    count += m_DispStatus.m_FireTurn;
    count += m_DispStatus.m_FreezeTurn;
    count += m_DispStatus.m_SizeTurn > 0 ? m_DispStatus.m_SizeTurn : 0;
    count -= m_DispStatus.m_SizePower < 0 ? m_DispStatus.m_SizeTurn : 0;
    count += m_DispStatus.m_AttackPower > 0 ? m_DispStatus.m_AttackTurn : 0;
    count -= m_DispStatus.m_AttackPower < 0 ? m_DispStatus.m_AttackTurn : 0;
    count += m_DispStatus.m_DefencePower > 0 ? m_DispStatus.m_DefenceTurn : 0;
    count -= m_DispStatus.m_DefencePower < 0 ? m_DispStatus.m_DefenceTurn : 0;
    count += m_DispStatus.m_QuickTurn;
    count += m_DispStatus.m_SlowTurn;
    count += m_DispStatus.m_Charge;
    count += m_DispStatus.m_AllergyTurn;
    count += m_DispStatus.m_OverTurnCount;
    count += m_DispStatus.m_TransTurn;
    count += m_DispStatus.m_CounterTurn;
    count += m_DispStatus.m_BombCounterTurn;
    count += m_DispStatus.m_RegenerationHpTurn;
    count += m_DispStatus.m_RegenerationFpTurn;
    if (m_KindId == KIND_ID_MARIO) {
        count += g_BattleWork->m_MarioJumpDisableDisp;
        count += g_BattleWork->m_MarioHammerDisableDisp;
    }
    if (m_KindId == KIND_ID_PARTY) {
        count += m_SkillDisableDisp;
    }
    count += m_DispStatus.m_KoTurn;
    return count != 0;
}

s64 BTLUNIT::getData(s32 index) {
    const data::BATTLEDATA* entry = m_DataTable;
    if (entry != nullptr) {
        for (; entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                return entry->m_Data.getPointer();
            }
        }
    }
    return 0;
}

void BTLUNIT::changePose(const char* pose) { ChangePose(getBodyParts(), pose, 0.0f, 3, false); }

void BTLUNIT::enableSoundSignal() { getBodyParts()->m_SoundSignalDisabled = false; }

void BTLUNIT::disableSoundSignal() { getBodyParts()->m_SoundSignalDisabled = true; }

// FindPose with the walk of the table written as the members of this file have it.
static inline const char* FindPoseEntry(UNITPARTS* p, s32 type) {
    const data::BATTLEPOSE* entry = p->m_PoseTable;
    s32 fallback;
    if (type < POSETYPE_DMG_START) {
        fallback = STATUS_NORMAL;
    } else if (type <= POSETYPE_DMG_DEFAULT) {
        fallback = POSETYPE_DMG_DEFAULT;
    } else if (type <= POSETYPE_DEFAULT) {
        fallback = POSETYPE_DEFAULT;
    } else {
        return nullptr;
    }
    if (entry == nullptr) {
        return nullptr;
    }
    for (;;) {
        if (entry->m_Type > POSETYPE_DEFAULT) {
            return nullptr;
        }
        if (entry->m_Type == type || entry->m_Type == fallback) {
            return entry->m_Pose;
        }
        entry++;
    }
}

void BTLUNIT::changePoseType(s32 type) {
    UNITPARTS* p = getBodyParts();
    const char* pose = FindPoseEntry(p, type);
    if (pose == nullptr) {
        return;
    }
    strcpy(p->m_PoseName, pose);
    p->m_Unit->m_AnimeAutoBlend = false;
    p->m_Unit->m_AnimeAutoBlendCount = 0;
    p->m_PoseBlend = 0.0f;
    p->m_PoseSpeedRate = 1.0f;
    p->m_PoseFrameRate = 1.0f;
    p->m_MotionSpeed = 1.0f;
    p->m_MotionFrame = 0.0f;
    bool damage = type >= POSETYPE_DMG_START && type <= POSETYPE_DMG_DEFAULT;
    p->m_AnimeFlags = (p->m_AnimeFlags & ~0x69b) | (damage ? 0xb : 3);
    if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
        p->m_AnimeFlags |= 0x10;
    }
}

void ChangeStayPose(u32 id) {
    BTLUNIT* unit = g_BattleWork->m_Units[id];
    UNITPARTS* p = unit->getParts(unit->m_TalkBodyId);
    const char* pose = unit->m_StayPose;
    if (pose != nullptr && pose[0] != '\0') {
        if (unit->m_AnimeAutoBlendEnabled) {
            p->changePoseAutoBlend(pose, false);
            return;
        }
        ChangePose(p, pose, 0.0f, 3, false);
    }
}

s32 BTLUNIT::getFp() {
    BTLUNIT* unit = this;
    if (m_KindId == KIND_ID_PARTY) {
        unit = g_BattleWork->getMario();
    }
    return unit->m_Fp;
}

s32 BTLUNIT::getMaxFp() {
    BTLUNIT* unit = this;
    if (m_KindId == KIND_ID_PARTY) {
        unit = g_BattleWork->getMario();
    }
    return unit->m_MaxFp;
}

void BTLUNIT::changeDefaultPose() {
    UNITPARTS* p = findBodyParts();
    if (!(m_StatusFlags & (STATUSFLAG_PINCH | STATUSFLAG_DANGER)) && !(m_Attribute & UNITATTR_Corpse) &&
        m_Status.m_KoTurn == 0 && m_Status.m_StopTurn == 0 && m_Status.m_FreezeTurn == 0 &&
        m_Status.m_SleepTurn == 0 && m_Status.m_PoisonTurn == 0 && m_Status.m_ConfusionTurn == 0 &&
        m_Status.m_GuruguruTurn == 0) {
        const char* pose = FindPoseEntry(p, POSETYPE_COMMAND);
        if (pose != nullptr) {
            strcpy(p->m_PoseName, pose);
            p->m_Unit->m_AnimeAutoBlend = false;
            p->m_Unit->m_AnimeAutoBlendCount = 0;
            p->m_PoseBlend = 0.0f;
            p->m_PoseSpeedRate = 1.0f;
            p->m_PoseFrameRate = 1.0f;
            p->m_MotionSpeed = 1.0f;
            p->m_MotionFrame = 0.0f;
            p->m_AnimeFlags = (p->m_AnimeFlags & ~0x69b) | 3;
        }
        p->m_AnimeFlags |= 0x80;
    } else {
        p->m_AnimeFlags = (p->m_AnimeFlags & ~0x497) | 1;
        p->m_MotionSpeed = 1.0f;
    }
}

void UNITPARTS::getPosition(f32* x, f32* y, f32* z) {
    if (m_Attribute & PARTSATTR_Independence) {
        *x = m_Position.get_x();
        *y = m_Position.get_y();
        *z = m_Position.get_z();
        return;
    }
    BTLUNIT* unit = m_Unit;
    f32 ux = unit->m_Position.get_x();
    f32 uy = unit->m_Position.get_y();
    f32 uz = unit->m_Position.get_z();
    f32 ox = m_OffsetPos.get_x();
    f32 oy = m_OffsetPos.get_y();
    f32 oz = m_OffsetPos.get_z();
    *x = ux + ox * unit->m_FaceDirection;
    *y = uy + oy;
    *z = uz + oz;
}

void UNITPARTS::setBakeFadeSrcTexture(const char* material, const char* texture) {
    Model* model = m_Model.get();
    if (model != nullptr) {
        model->setBakeFadeSrcTexture(material, texture);
    }
}

void UNITPARTS::setBakeFadeDstTexture(const char* material, const char* texture) {
    Model* model = m_Model.get();
    if (model != nullptr) {
        model->setBakeFadeDstTexture(material, texture);
    }
}

BTLUNIT::~BTLUNIT() {}

void BTLUNIT::phaseEventStartDeclare() {
    StopEvent(m_DamageEventContext);
    StopEvent(m_WaitEventContext);
    StopEvent(m_AttackEventContext);
}

as::ContextHandle BTLUNIT::startWaitEvent() {
    StopEvent(m_WaitEventContext);
    as::ContextHandle handle =
        RunUnitEvent(m_ScriptRes, m_UnitData->m_ScriptName, m_Id, "wait",
                     reinterpret_cast<const char*>(m_WaitEvent.m_Func.getEventFunc()), 0);
    handle->m_BattleUnitId = m_Id;
    m_WaitEventContext = handle;
    as::ContextHandle result;
    result = handle;
    return result;
}

as::ContextHandle BTLUNIT::startWaitSubEvent(const char* func) {
    StopEvent(m_WaitSubEventContext);
    as::ContextHandle handle = RunUnitEvent(m_ScriptRes, m_UnitData->m_ScriptName, m_Id, "wait_sub", func, 0);
    handle->m_BattleUnitId = m_Id;
    m_WaitSubEventContext = handle;
    as::ContextHandle result;
    result = handle;
    return result;
}

const char* BTLUNIT::getTalkSound() const { return m_TalkSound[0] != '\0' ? m_TalkSound : ""; }

const char* BTLUNIT::getDeadSound() const {
    return m_UnitData->m_DeadSound != nullptr ? m_UnitData->m_DeadSound : "";
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
