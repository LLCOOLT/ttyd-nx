// wld::btl::unit::BTLUNIT: the members decompiled so far.

#include "wld/btl/unit/btlunit.h"

#include <cstring>

#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"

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

void BTLUNIT::changePoseType(s32 type) { getBodyParts()->changePoseType(type); }

void UNITPARTS::changePoseType(s32 type) {
    const char* pose = FindPoseEntry(this, type);
    if (pose == nullptr) {
        return;
    }
    ChangePose(this, pose, 0.0f, 3, false, IsDamagePose(type));
    if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
        m_AnimeFlags |= 0x10;
    }
}

void UNITPARTS::changePoseTypeForce(s32 type) {
    const char* pose = FindPoseUnchecked(this, type);
    ChangePose(this, pose, 0.0f, 0x203, true, IsDamagePose(type));
    if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
        m_AnimeFlags |= 0x10;
    }
}

void UNITPARTS::changePoseTypeForceHold(s32 type) {
    const char* pose = FindPoseUnchecked(this, type);
    ChangePose(this, pose, 0.0f, 0x203, true, IsDamagePose(type));
    if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
        m_AnimeFlags |= 0x10;
    }
    m_AnimeFlags |= 0x800;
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

void BTLUNIT::stopAllEvents() {
    StopEvent(m_InitEventContext);
    StopEvent(m_WaitEventContext);
    StopEvent(m_WaitSubEventContext);
    StopEvent(m_PhaseEventContext);
    StopEvent(m_AttackEventContext);
    StopEvent(m_AttackSubEventContext);
    StopEvent(m_ConfusionEventContext);
    StopEvent(m_DamageEventContext);
    StopEvent(m_EntryEventContext);
    StopEvent(m_CeilFallEventContext);
    StopEvent(m_ActEndEventContext);
    StopEvent(m_DataEventChildContext);
}

void BTLUNIT::equipItems(u32 flags, const char* item, bool fromPouch) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (flags & 1) {
        for (s32* count = &m_BadgePinchDeLucky; count != reinterpret_cast<s32*>(&m_PossessionItem); count++) {
            *count = 0;
        }
    }
    if (m_Kind == "UNITKIND_NPC_SYSTEM") {
        return;
    }
    if (flags & 6) {
        flags &= ~1;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            equipItem(flags, pouch->equipBadges[i].c_str());
        }
    } else {
        equipItem(flags, item);
    }
    reviseHpFp(fromPouch);
}

void BTLUNIT::equipItem(u32 flags, std::string item) {
    if (item == "ITEM_NULL") {
        return;
    }
    if (item == "ITEM_BADGE_COIN_MODORU") {
        m_BadgeCoinModoru++;
        return;
    }
    if (item == "ITEM_BADGE_AC_EASY") {
        m_BadgeAcEasy++;
        return;
    }
    if (item == "ITEM_BADGE_AC_DIFFICULT") {
        m_BadgeAcDifficult++;
        return;
    }
    if (!(flags & 4)) {
        if (item == "ITEM_BADGE_TOGE_WO_GUARD") {
            m_BadgeTogeWoGuard++;
            return;
        }
        if (item == "ITEM_BADGE_ICENO_CHIKARA") {
            m_BadgeIcenoChikara++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_LUCKY") {
            m_BadgePinchDeLucky++;
            return;
        }
        if (item == "ITEM_BADGE_TAMA_NI_LUCKY") {
            m_BadgeTamaNiLucky++;
            return;
        }
        if (item == "ITEM_BADGE_KEKKOU_LUCKY") {
            m_BadgeKekkouLucky++;
            return;
        }
        if (item == "ITEM_BADGE_NICE_DE_BOUGYO") {
            m_BadgeNiceDeBougyo++;
            return;
        }
        if (item == "ITEM_BADGE_POWER_PLUS") {
            m_BadgePowerPlus++;
            return;
        }
        if (item == "ITEM_BADGE_MOROHA_NO_YAIBA") {
            m_BadgeMorohaNoYaiba++;
            return;
        }
        if (item == "ITEM_BADGE_ITI_KA_BATI_KA") {
            m_BadgeIchikaBachika++;
            return;
        }
        if (item == "ITEM_BADGE_KIKEN_DE_POWER") {
            m_BadgeKikenDePower++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_GANBARU") {
            m_BadgePinchDeGanbaru++;
            return;
        }
        if (item == "ITEM_BADGE_NAMAKURA_YAIBA") {
            m_BadgeNamakuraYaiba++;
            return;
        }
        if (item == "ITEM_BADGE_2BAI_DAMAGE") {
            m_Badge2baiDamage++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_MAMORU") {
            m_BadgePinchDeMamoru++;
            return;
        }
        if (item == "ITEM_BADGE_BOUGYO_PLUS") {
            m_BadgeBougyoPlus++;
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_HEART") {
            m_BadgeHappyHeart++;
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_FLOWER") {
            m_BadgeHappyFlower++;
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_GAESHI") {
            m_BadgeDamageGaeshi++;
            return;
        }
        if (item == "ITEM_BADGE_HEART_FUERU") {
            m_BadgeHeartFueru++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_FUERU") {
            m_BadgeFlowerFueru++;
            return;
        }
        if (item == "ITEM_BADGE_ITUMO_GENKI") {
            m_BadgeItumoGenki++;
            return;
        }
        if (item == "ITEM_BADGE_BIRIBIRI") {
            m_BadgeBiribiri++;
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_FLOWER") {
            m_BadgeDamageFlower++;
            return;
        }
        if (item == "ITEM_BADGE_HEART_SUITORU") {
            m_HeartSuitoruPoint++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SUITORU") {
            m_FlowerSuitoruPoint++;
            return;
        }
        if (item == "ITEM_BADGE_CHARGE") {
            m_BadgeCharge++;
            return;
        }
        if (item == "ITEM_BADGE_SUPER_CHARGE") {
            m_BadgeSuperCharge++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SETUYAKU") {
            m_BadgeFlowerSetuyaku++;
            return;
        }
        if (item == "ITEM_BADGE_SUPER_APPEAL") {
            m_BadgeSuperAppeal++;
            return;
        }
        if (item == "ITEM_BADGE_NANIKA_LUCKY") {
            m_BadgeNanikaLucky++;
            return;
        }
    }
    if (!(flags & 2)) {
        if (item == "ITEM_BADGE_PINCH_DE_LUCKY_P") {
            m_BadgePinchDeLucky++;
            return;
        }
        if (item == "ITEM_BADGE_TAMA_NI_LUCKY_P") {
            m_BadgeTamaNiLucky++;
            return;
        }
        if (item == "ITEM_BADGE_KEKKOU_LUCKY_P") {
            m_BadgeKekkouLucky++;
            return;
        }
        if (item == "ITEM_BADGE_NICE_DE_BOUGYO_P") {
            m_BadgeNiceDeBougyo++;
            return;
        }
        if (item == "ITEM_BADGE_ITI_KA_BATI_KA_P") {
            m_BadgeIchikaBachika++;
            return;
        }
        if (item == "ITEM_BADGE_POWER_PLUS_P") {
            m_BadgePowerPlus++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_GANBARU_P") {
            m_BadgePinchDeGanbaru++;
            return;
        }
        if (item == "ITEM_BADGE_BOUGYO_PLUS_P") {
            m_BadgeBougyoPlus++;
            return;
        }
        if (item == "ITEM_BADGE_NAMAKURA_YAIBA_P") {
            m_BadgeNamakuraYaiba++;
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_FLOWER_P") {
            m_BadgeDamageFlower++;
            return;
        }
        if (item == "ITEM_BADGE_HEART_SUITORU_P") {
            m_HeartSuitoruPoint++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SUITORU_P") {
            m_FlowerSuitoruPoint++;
            return;
        }
        if (item == "ITEM_BADGE_CHARGE_P") {
            m_BadgeCharge++;
            return;
        }
        if (item == "ITEM_BADGE_SUPER_CHARGE_P") {
            m_BadgeSuperCharge++;
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_HEART_P") {
            m_BadgeHappyHeart++;
            return;
        }
        if (item == "ITEM_BADGE_HEART_FUERU_P") {
            m_BadgeHeartFueru++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_MAMORU_P") {
            m_BadgePinchDeMamoru++;
            return;
        }
        if (item == "ITEM_BADGE_KIKEN_DE_POWER_P") {
            m_BadgeKikenDePower++;
            return;
        }
        if (item == "ITEM_BADGE_MOROHA_NO_YAIBA_P") {
            m_BadgeMorohaNoYaiba++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SETUYAKU_P") {
            m_BadgeFlowerSetuyaku++;
            return;
        }
        if (item == "ITEM_BADGE_ITUMO_GENKI_P") {
            m_BadgeItumoGenki++;
            return;
        }
        if (item == "ITEM_BADGE_SUPER_APPEAL_P") {
            m_BadgeSuperAppeal++;
            return;
        }
        if (item == "ITEM_BADGE_NANIKA_LUCKY_P") {
            m_BadgeNanikaLucky++;
            return;
        }
    } else {
        if (item == "ITEM_BADGE_2KAI_ITEM") {
            m_Badge2kaiItem++;
            if (m_Badge2kaiItem >= 2 && m_Badge3kaiItem == 0) {
                m_Badge3kaiItem = 1;
            }
            return;
        }
        if (item == "ITEM_BADGE_3KAI_ITEM") {
            m_Badge3kaiItem++;
            return;
        }
        if (item == "ITEM_BADGE_JUMP_ONLY") {
            m_BadgeJumpOnly++;
            return;
        }
        if (item == "ITEM_BADGE_HAMMER_ONLY") {
            m_BadgeHammerOnly++;
            return;
        }
    }
    if (flags & 4) {
        if (item == "ITEM_BADGE_2KAI_ITEM_P") {
            m_Badge2kaiItem++;
            if (m_Badge2kaiItem >= 2 && m_Badge3kaiItem == 0) {
                m_Badge3kaiItem = 1;
            }
        }
    }
}

// The badge `item` taken off again (see BTLUNIT::equipItem).
static void UnequipItem(BTLUNIT* unit, u32 flags, std::string item) {
    if (item == "ITEM_NULL") {
        return;
    }
    if (item == "ITEM_BADGE_COIN_MODORU") {
        if (unit->m_BadgeCoinModoru != 0) {
            unit->m_BadgeCoinModoru--;
        }
        return;
    }
    if (item == "ITEM_BADGE_AC_EASY") {
        if (unit->m_BadgeAcEasy != 0) {
            unit->m_BadgeAcEasy--;
        }
        return;
    }
    if (item == "ITEM_BADGE_AC_DIFFICULT") {
        if (unit->m_BadgeAcDifficult != 0) {
            unit->m_BadgeAcDifficult--;
        }
        return;
    }
    if (!(flags & 4)) {
        if (item == "ITEM_BADGE_TOGE_WO_GUARD") {
            if (unit->m_BadgeTogeWoGuard != 0) {
                unit->m_BadgeTogeWoGuard--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ICENO_CHIKARA") {
            if (unit->m_BadgeIcenoChikara != 0) {
                unit->m_BadgeIcenoChikara--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_LUCKY") {
            if (unit->m_BadgePinchDeLucky != 0) {
                unit->m_BadgePinchDeLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_TAMA_NI_LUCKY") {
            if (unit->m_BadgeTamaNiLucky != 0) {
                unit->m_BadgeTamaNiLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_KEKKOU_LUCKY") {
            if (unit->m_BadgeKekkouLucky != 0) {
                unit->m_BadgeKekkouLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NICE_DE_BOUGYO") {
            if (unit->m_BadgeNiceDeBougyo != 0) {
                unit->m_BadgeNiceDeBougyo--;
            }
            return;
        }
        if (item == "ITEM_BADGE_POWER_PLUS") {
            if (unit->m_BadgePowerPlus != 0) {
                unit->m_BadgePowerPlus--;
            }
            return;
        }
        if (item == "ITEM_BADGE_MOROHA_NO_YAIBA") {
            if (unit->m_BadgeMorohaNoYaiba != 0) {
                unit->m_BadgeMorohaNoYaiba--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ITI_KA_BATI_KA") {
            if (unit->m_BadgeIchikaBachika != 0) {
                unit->m_BadgeIchikaBachika--;
            }
            return;
        }
        if (item == "ITEM_BADGE_KIKEN_DE_POWER") {
            if (unit->m_BadgeKikenDePower != 0) {
                unit->m_BadgeKikenDePower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_GANBARU") {
            if (unit->m_BadgePinchDeGanbaru != 0) {
                unit->m_BadgePinchDeGanbaru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NAMAKURA_YAIBA") {
            if (unit->m_BadgeNamakuraYaiba != 0) {
                unit->m_BadgeNamakuraYaiba--;
            }
            return;
        }
        if (item == "ITEM_BADGE_2BAI_DAMAGE") {
            if (unit->m_Badge2baiDamage != 0) {
                unit->m_Badge2baiDamage--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_MAMORU") {
            if (unit->m_BadgePinchDeMamoru != 0) {
                unit->m_BadgePinchDeMamoru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_BOUGYO_PLUS") {
            if (unit->m_BadgeBougyoPlus != 0) {
                unit->m_BadgeBougyoPlus--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_HEART") {
            if (unit->m_BadgeHappyHeart != 0) {
                unit->m_BadgeHappyHeart--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_FLOWER") {
            if (unit->m_BadgeHappyFlower != 0) {
                unit->m_BadgeHappyFlower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_GAESHI") {
            if (unit->m_BadgeDamageGaeshi != 0) {
                unit->m_BadgeDamageGaeshi--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HEART_FUERU") {
            if (unit->m_BadgeHeartFueru != 0) {
                unit->m_BadgeHeartFueru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_FUERU") {
            if (unit->m_BadgeFlowerFueru != 0) {
                unit->m_BadgeFlowerFueru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ITUMO_GENKI") {
            if (unit->m_BadgeItumoGenki != 0) {
                unit->m_BadgeItumoGenki--;
            }
            return;
        }
        if (item == "ITEM_BADGE_BIRIBIRI") {
            if (unit->m_BadgeBiribiri != 0) {
                unit->m_BadgeBiribiri--;
            }
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_FLOWER") {
            if (unit->m_BadgeDamageFlower != 0) {
                unit->m_BadgeDamageFlower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HEART_SUITORU") {
            if (unit->m_HeartSuitoruPoint != 0) {
                unit->m_HeartSuitoruPoint--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SUITORU") {
            if (unit->m_FlowerSuitoruPoint != 0) {
                unit->m_FlowerSuitoruPoint--;
            }
            return;
        }
        if (item == "ITEM_BADGE_CHARGE") {
            if (unit->m_BadgeCharge != 0) {
                unit->m_BadgeCharge--;
            }
            return;
        }
        if (item == "ITEM_BADGE_SUPER_CHARGE") {
            if (unit->m_BadgeSuperCharge != 0) {
                unit->m_BadgeSuperCharge--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SETUYAKU") {
            if (unit->m_BadgeFlowerSetuyaku != 0) {
                unit->m_BadgeFlowerSetuyaku--;
            }
            return;
        }
        if (item == "ITEM_BADGE_SUPER_APPEAL") {
            if (unit->m_BadgeSuperAppeal != 0) {
                unit->m_BadgeSuperAppeal--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NANIKA_LUCKY") {
            if (unit->m_BadgeNanikaLucky != 0) {
                unit->m_BadgeNanikaLucky--;
            }
            return;
        }
    }
    if (!(flags & 2)) {
        if (item == "ITEM_BADGE_PINCH_DE_LUCKY_P") {
            if (unit->m_BadgePinchDeLucky != 0) {
                unit->m_BadgePinchDeLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_TAMA_NI_LUCKY_P") {
            if (unit->m_BadgeTamaNiLucky != 0) {
                unit->m_BadgeTamaNiLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_KEKKOU_LUCKY_P") {
            if (unit->m_BadgeKekkouLucky != 0) {
                unit->m_BadgeKekkouLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NICE_DE_BOUGYO_P") {
            if (unit->m_BadgeNiceDeBougyo != 0) {
                unit->m_BadgeNiceDeBougyo--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ITI_KA_BATI_KA_P") {
            if (unit->m_BadgeIchikaBachika != 0) {
                unit->m_BadgeIchikaBachika--;
            }
            return;
        }
        if (item == "ITEM_BADGE_POWER_PLUS_P") {
            if (unit->m_BadgePowerPlus != 0) {
                unit->m_BadgePowerPlus--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_GANBARU_P") {
            if (unit->m_BadgePinchDeGanbaru != 0) {
                unit->m_BadgePinchDeGanbaru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_BOUGYO_PLUS_P") {
            if (unit->m_BadgeBougyoPlus != 0) {
                unit->m_BadgeBougyoPlus--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NAMAKURA_YAIBA_P") {
            if (unit->m_BadgeNamakuraYaiba != 0) {
                unit->m_BadgeNamakuraYaiba--;
            }
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_FLOWER_P") {
            if (unit->m_BadgeDamageFlower != 0) {
                unit->m_BadgeDamageFlower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HEART_SUITORU_P") {
            if (unit->m_HeartSuitoruPoint != 0) {
                unit->m_HeartSuitoruPoint--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SUITORU_P") {
            if (unit->m_FlowerSuitoruPoint != 0) {
                unit->m_FlowerSuitoruPoint--;
            }
            return;
        }
        if (item == "ITEM_BADGE_CHARGE_P") {
            if (unit->m_BadgeCharge != 0) {
                unit->m_BadgeCharge--;
            }
            return;
        }
        if (item == "ITEM_BADGE_SUPER_CHARGE_P") {
            if (unit->m_BadgeSuperCharge != 0) {
                unit->m_BadgeSuperCharge--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_HEART_P") {
            if (unit->m_BadgeHappyHeart != 0) {
                unit->m_BadgeHappyHeart--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HEART_FUERU_P") {
            if (unit->m_BadgeHeartFueru != 0) {
                unit->m_BadgeHeartFueru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_MAMORU_P") {
            if (unit->m_BadgePinchDeMamoru != 0) {
                unit->m_BadgePinchDeMamoru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_KIKEN_DE_POWER_P") {
            if (unit->m_BadgeKikenDePower != 0) {
                unit->m_BadgeKikenDePower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_MOROHA_NO_YAIBA_P") {
            if (unit->m_BadgeMorohaNoYaiba != 0) {
                unit->m_BadgeMorohaNoYaiba--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SETUYAKU_P") {
            if (unit->m_BadgeFlowerSetuyaku != 0) {
                unit->m_BadgeFlowerSetuyaku--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ITUMO_GENKI_P") {
            if (unit->m_BadgeItumoGenki != 0) {
                unit->m_BadgeItumoGenki--;
            }
            return;
        }
        if (item == "ITEM_BADGE_SUPER_APPEAL_P") {
            if (unit->m_BadgeSuperAppeal != 0) {
                unit->m_BadgeSuperAppeal--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NANIKA_LUCKY_P") {
            if (unit->m_BadgeNanikaLucky != 0) {
                unit->m_BadgeNanikaLucky--;
            }
            return;
        }
    } else {
        if (item == "ITEM_BADGE_2KAI_ITEM") {
            if (unit->m_Badge2kaiItem == 0 || --unit->m_Badge2kaiItem < 2) {
                if (unit->m_Badge3kaiItem != 0) {
                    unit->m_Badge3kaiItem--;
                }
            }
            return;
        }
        if (item == "ITEM_BADGE_3KAI_ITEM") {
            if (unit->m_Badge3kaiItem != 0) {
                unit->m_Badge3kaiItem--;
            }
            return;
        }
        if (item == "ITEM_BADGE_JUMP_ONLY") {
            if (unit->m_BadgeJumpOnly != 0) {
                unit->m_BadgeJumpOnly--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HAMMER_ONLY") {
            if (unit->m_BadgeHammerOnly != 0) {
                unit->m_BadgeHammerOnly--;
            }
            return;
        }
    }
    if (flags & 4) {
        if (item == "ITEM_BADGE_2KAI_ITEM_P") {
            if (unit->m_Badge2kaiItem == 0 || --unit->m_Badge2kaiItem < 2) {
                if (unit->m_Badge3kaiItem != 0) {
                    unit->m_Badge3kaiItem--;
                }
            }
        }
    }
}

void BTLUNIT::unequipItem(u32 flags, const char* item) {
    if (m_Kind == "UNITKIND_NPC_SYSTEM") {
        return;
    }
    UnequipItem(this, flags, item);
    g_BattleWork->m_PoseStayFlags = 0;
    std::string id;
    pouch::PouchData* pouch = pouch::g_PouchData;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        id = pouch->equipBadges[i];
        if (id == "ITEM_BADGE_QUICK_CHANGE") {
            g_BattleWork->m_PoseStayFlags |= 0x1;
        } else if (id == "ITEM_BADGE_HP_MIERU") {
            g_BattleWork->m_PoseStayFlags |= 0x2;
        } else if (id == "ITEM_BADGE_TIMING_OSHIEERU") {
            g_BattleWork->m_PoseStayFlags |= 0x4;
        } else if (id == "ITEM_BADGE_HEART_DERU") {
            g_BattleWork->m_PoseStayFlags |= 0x8;
        } else if (id == "ITEM_BADGE_FLOWER_DERU") {
            g_BattleWork->m_PoseStayFlags |= 0x10;
        } else if (id == "ITEM_BADGE_COIN_COIN") {
            g_BattleWork->m_PoseStayFlags |= 0x80;
        } else if (id == "ITEM_BADGE_PIKKYORO_R") {
            g_BattleWork->m_PoseStayFlags |= 0x100;
        } else if (id == "ITEM_BADGE_PIKKYORO_B") {
            g_BattleWork->m_PoseStayFlags |= 0x400;
        } else if (id == "ITEM_BADGE_PIKKYORO_G") {
            g_BattleWork->m_PoseStayFlags |= 0x800;
        } else if (id == "ITEM_BADGE_PIKKYORO_Y") {
            g_BattleWork->m_PoseStayFlags |= 0x200;
        } else if (id == "ITEM_BADGE_PIKKYORO_P") {
            g_BattleWork->m_PoseStayFlags |= 0x1000;
        }
    }
    reviseHpFp(false);
}

// The HP and FP each ITEM_BADGE_HEART_FUERU and ITEM_BADGE_FLOWER_FUERU add.
static inline s32 GetHeartFueruValue() { return static_cast<s32>(data::GetParamData("HEART_FUERU_VALUE", 0)->m_Value); }
static inline s32 GetFlowerFueruValue() { return static_cast<s32>(data::GetParamData("FLOWER_FUERU_VALUE", 0)->m_Value); }

void BTLUNIT::reviseHpFp(bool fromPouch) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (m_KindId != KIND_ID_PARTY) {
        if (m_KindId == KIND_ID_MARIO) {
            m_BaseMaxHp = pouch->maxHpBase;
            s32 heart = GetHeartFueruValue();
            m_MaxHp = static_cast<s16>(pouch->maxHpBase + m_BadgeHeartFueru * heart);
            m_BaseMaxFp = pouch->maxFpBase;
            s32 flower = GetFlowerFueruValue();
            m_MaxFp = static_cast<s16>(pouch->maxFpBase + m_BadgeFlowerFueru * flower);
            if (m_Hp > m_MaxHp) {
                m_Hp = m_MaxHp;
            }
        } else {
            s32 heart = GetHeartFueruValue();
            m_MaxHp = static_cast<s16>(m_BaseMaxHp + m_BadgeHeartFueru * heart);
            if (m_Hp > m_MaxHp) {
                m_Hp = m_MaxHp;
            }
            s32 flower = GetFlowerFueruValue();
            m_MaxFp = static_cast<s16>(m_BaseMaxFp + m_BadgeFlowerFueru * flower);
        }
        if (m_Fp > m_MaxFp) {
            m_Fp = m_MaxFp;
        }
    } else {
        s32 id = g_BattleWork->getPartyId(m_Kind);
        pouch::PouchParty& party = pouch::g_PouchData->party[id];
        m_BaseMaxHp = party.maxHpBase;
        s32 heart = GetHeartFueruValue();
        m_MaxHp = static_cast<s16>(party.maxHpBase + m_BadgeHeartFueru * heart);
        if (fromPouch) {
            m_Hp = party.hp;
        }
        if (m_Hp > m_MaxHp) {
            m_Hp = m_MaxHp;
        }
    }
}

const char* BTLUNIT::getTalkSound() const { return m_TalkSound[0] != '\0' ? m_TalkSound : ""; }

const char* BTLUNIT::getDeadSound() const {
    return m_UnitData->m_DeadSound != nullptr ? m_UnitData->m_DeadSound : "";
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
