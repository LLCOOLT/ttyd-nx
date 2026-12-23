// The battle's action record: judging the Glitz Pit's battle conditions from it (unit ui/hud by
// the unit table; GameCube TTYD's battle_actrecord.c).

#include "wld/btl/battle.h"

namespace wld {
namespace btl {

namespace {

// FieldBattleInfo::m_ArenaMatch: the conditions judged at the start of each turn (wait N turns
// before Mario's, the partner's or the party's actions or attacks).
const s32 RULE_WAIT_MARIO_ACT = 0x3c;
const s32 RULE_WAIT_PARTY_ACT = 0x3d;
const s32 RULE_WAIT_ALL_ACT = 0x3e;
const s32 RULE_WAIT_MARIO_ATTACK = 0x3f;
const s32 RULE_WAIT_PARTY_ATTACK = 0x40;
const s32 RULE_WAIT_ALL_ATTACK = 0x41;

// FieldBattleInfo::m_RuleKeepResult.
const s32 RULE_KEEP_BROKEN = 1;
const s32 RULE_KEEP_LOOSE = 2;
const s32 RULE_KEEP_KEPT = 6;

// A bound of 0xff and up stands for none.
const u32 RULE_PARAM_NONE = 0xff;

// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline u32 MarioActions(BattleWork* wp) {
    return wp->m_MarioJumpMoves + wp->m_MarioHammerMoves + wp->m_MarioSpecialAttacks +
           wp->m_MarioSpecialSupports + wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount +
           wp->m_MarioPartyChanges + wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_Escapes[0];
}

// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline u32 PartyActions(BattleWork* wp) {
    return wp->m_PartyAttackMoves + wp->m_PartySupportMoves + wp->m_PartyAtItemUseCount +
           wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges + wp->m_PartyCharges +
           wp->m_PartySuperCharges + wp->m_Escapes[1];
}

// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void CheckWaitRule(BattleWork* wp, FieldBattleInfo* rec, u32 count) {
    if (wp->m_TurnCount <= rec->m_RuleParam2 || rec->m_RuleParam2 >= RULE_PARAM_NONE) {
        rec->m_RuleKeepResult = count == 0 ? RULE_KEEP_LOOSE : RULE_KEEP_BROKEN;
    }
    if (wp->m_TurnCount <= rec->m_RuleParam || rec->m_RuleParam >= RULE_PARAM_NONE) {
        if (count == 0) {
            rec->m_RuleKeepResult = RULE_KEEP_KEPT;
        } else if (!(rec->m_RuleKeepResult & RULE_KEEP_LOOSE)) {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        }
    }
}

// Main tests the loose limit first and picks between kept and loose with a select, so the second
// test is a conditional value.
inline void CheckNoUse(FieldBattleInfo* rec, u32 count) {
    if (count >= rec->m_RuleParam2) {
        rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
    } else {
        rec->m_RuleKeepResult = count < rec->m_RuleParam ? RULE_KEEP_KEPT : RULE_KEEP_LOOSE;
    }
}

// The loose/broken choice is a select in main (cinc), so it is a conditional value here.
inline void CheckUse(FieldBattleInfo* rec, u32 count) {
    if (count >= rec->m_RuleParam) {
        rec->m_RuleKeepResult = RULE_KEEP_KEPT;
    } else {
        rec->m_RuleKeepResult = count >= rec->m_RuleParam2 ? RULE_KEEP_LOOSE : RULE_KEEP_BROKEN;
    }
}

}  // namespace

// Judges the turn conditions at the start of a turn: the party must not have acted before turn
// m_RuleParam2, and must have by turn m_RuleParam. The action and the attack conditions each judge
// once after picking their count (main has one copy of the judgement per group); the party's
// actions are added one by one after Mario's, which keeps main's single add chain.
// 0x710046e170
void BtlActRec_JudgeTurnRuleKeep() {
    BattleWork* wp = g_BattleWork;
    FieldBattleInfo* rec = wp->m_FieldBattleInfo;
    switch (rec->m_ArenaMatch) {
    case RULE_WAIT_MARIO_ACT:
    case RULE_WAIT_PARTY_ACT:
    case RULE_WAIT_ALL_ACT: {
        u32 count;
        if (rec->m_ArenaMatch == RULE_WAIT_MARIO_ACT) {
            count = MarioActions(wp);
        } else if (rec->m_ArenaMatch == RULE_WAIT_PARTY_ACT) {
            count = PartyActions(wp);
        } else {
            count = MarioActions(wp) + wp->m_PartyAttackMoves + wp->m_PartySupportMoves +
                    wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges +
                    wp->m_PartyCharges + wp->m_PartySuperCharges + wp->m_Escapes[1];
        }
        CheckWaitRule(wp, rec, count);
        break;
    }
    case RULE_WAIT_MARIO_ATTACK:
    case RULE_WAIT_PARTY_ATTACK:
    case RULE_WAIT_ALL_ATTACK: {
        u32 count;
        if (rec->m_ArenaMatch == RULE_WAIT_MARIO_ATTACK) {
            count = wp->m_MarioFireDamageCount;
        } else if (rec->m_ArenaMatch == RULE_WAIT_PARTY_ATTACK) {
            count = wp->m_PartyFireDamageCount;
        } else {
            count = wp->m_MarioFireDamageCount + wp->m_PartyFireDamageCount;
        }
        CheckWaitRule(wp, rec, count);
        break;
    }
    }
}

// Judges the match's condition from the action record when the battle ends.
// 0x710046e360
void BtlActRec_JudgeRuleKeep() {
    BattleWork* wp = g_BattleWork;
    FieldBattleInfo* rec = wp->m_FieldBattleInfo;
    unit::BTLUNIT* mario = wp->getMario();
    // The rule is read once into a local: main's inner tests on it fold into the one jump table,
    // which needs the same value as the switch before the party lookup is inlined.
    s32 match = rec->m_ArenaMatch;
    switch (match) {
    case 0:
        rec->m_RuleKeepResult = RULE_KEEP_KEPT;
        break;
    case 1:
        CheckNoUse(rec, wp->m_MarioJumpMoves);
        break;
    case 2:
        CheckUse(rec, wp->m_MarioJumpMoves);
        break;
    case 3:
        CheckNoUse(rec, wp->m_MarioHammerMoves);
        break;
    case 4:
        CheckUse(rec, wp->m_MarioHammerMoves);
        break;
    case 5:
        CheckNoUse(rec, wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports);
        break;
    case 6:
        CheckUse(rec, wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports);
        break;
    case 7:
        CheckNoUse(rec, wp->m_MarioDamageTaken);
        break;
    case 8:
        CheckUse(rec, wp->m_MarioDamageTaken);
        break;
    case 9:
        CheckNoUse(rec, wp->m_PartyDamageTaken);
        break;
    case 10:
        CheckUse(rec, wp->m_PartyDamageTaken);
        break;
    case 11:
        CheckNoUse(rec, wp->m_MarioDamageTaken + wp->m_PartyDamageTaken);
        break;
    case 12:
        CheckUse(rec, wp->m_MarioDamageTaken + wp->m_PartyDamageTaken);
        break;
    case 13:
        CheckNoUse(rec, wp->m_MarioHitsTaken);
        break;
    case 14:
        CheckUse(rec, wp->m_MarioHitsTaken);
        break;
    case 15:
        CheckNoUse(rec, wp->m_PartyHitsTaken);
        break;
    case 16:
        CheckUse(rec, wp->m_PartyHitsTaken);
        break;
    case 17:
        CheckNoUse(rec, wp->m_MarioHitsTaken + wp->m_PartyHitsTaken);
        break;
    case 18:
        CheckUse(rec, wp->m_MarioHitsTaken + wp->m_PartyHitsTaken);
        break;
    case 19:
        if (mario == nullptr) {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        } else {
            CheckUse(rec, mario->m_Hp);
        }
        break;
    case 20:
        if (mario == nullptr) {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        } else {
            CheckNoUse(rec, mario->m_Hp);
        }
        break;
    case 21:
        CheckUse(rec, wp->m_RenzokuJumpCount);
        break;
    case 22:
        CheckNoUse(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount);
        break;
    case 23:
        CheckUse(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount);
        break;
    case 24:
        CheckNoUse(rec, wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount);
        break;
    case 25:
        CheckUse(rec, wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount);
        break;
    case 26:
        CheckNoUse(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_PartyAtItemUseCount +
                            wp->m_PartySpItemUseCount);
        break;
    case 27:
        CheckUse(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_PartyAtItemUseCount +
                          wp->m_PartySpItemUseCount);
        break;
    case 28:
        CheckNoUse(rec, wp->m_MarioPartyChanges);
        break;
    case 29:
        CheckUse(rec, wp->m_MarioPartyChanges);
        break;
    case 30:
        CheckNoUse(rec, wp->m_PartyPartyChanges);
        break;
    case 31:
        CheckUse(rec, wp->m_PartyPartyChanges);
        break;
    case 32:
        CheckNoUse(rec, wp->m_MarioPartyChanges + wp->m_PartyPartyChanges);
        break;
    case 33:
        CheckUse(rec, wp->m_MarioPartyChanges + wp->m_PartyPartyChanges);
        break;
    case 34:
        CheckNoUse(rec, wp->m_MarioAudienceAttacks);
        break;
    case 35:
        CheckUse(rec, wp->m_MarioAudienceAttacks);
        break;
    case 36:
        CheckNoUse(rec, wp->m_PartyAudienceAttacks);
        break;
    case 37:
        CheckUse(rec, wp->m_PartyAudienceAttacks);
        break;
    case 38:
        CheckNoUse(rec, wp->m_MarioAppeals);
        break;
    case 39:
        CheckUse(rec, wp->m_MarioAppeals);
        break;
    case 40:
        CheckNoUse(rec, wp->m_PartyAppeals);
        break;
    case 41:
        CheckUse(rec, wp->m_PartyAppeals);
        break;
    case 42:
        CheckNoUse(rec, wp->m_MarioAppeals + wp->m_PartyAppeals);
        break;
    case 43:
        CheckUse(rec, wp->m_MarioAppeals + wp->m_PartyAppeals);
        break;
    case 44:
        CheckNoUse(rec, wp->m_MarioFpSpent);
        break;
    case 45:
        CheckUse(rec, wp->m_MarioFpSpent);
        break;
    case 46:
        CheckNoUse(rec, wp->m_PartyFpSpent);
        break;
    case 47:
        CheckUse(rec, wp->m_PartyFpSpent);
        break;
    case 48:
    case 54:
        CheckNoUse(rec, wp->m_MarioFpSpent + wp->m_PartyFpSpent);
        break;
    case 49:
    case 55:
        CheckUse(rec, wp->m_MarioFpSpent + wp->m_PartyFpSpent);
        break;
    case 50:
        CheckNoUse(rec, wp->m_MarioFpMoves);
        break;
    case 51:
        CheckUse(rec, wp->m_MarioFpMoves);
        break;
    case 52:
        CheckNoUse(rec, wp->m_PartyFpMoves);
        break;
    case 53:
        CheckUse(rec, wp->m_PartyFpMoves);
        break;
    case 56:
        CheckNoUse(rec, wp->m_MarioFpMoves + wp->m_PartyFpMoves);
        break;
    case 57:
        CheckUse(rec, wp->m_MarioFpMoves + wp->m_PartyFpMoves);
        break;
    case 58:
        if (wp->m_TurnCount > rec->m_RuleParam) {
            rec->m_RuleKeepResult = RULE_KEEP_KEPT;
        } else if (wp->m_TurnCount <= rec->m_RuleParam2) {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        } else {
            rec->m_RuleKeepResult = RULE_KEEP_LOOSE;
        }
        break;
    case 59:
        if (wp->m_TurnCount <= rec->m_RuleParam) {
            rec->m_RuleKeepResult = RULE_KEEP_KEPT;
        } else if (wp->m_TurnCount > rec->m_RuleParam2) {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        } else {
            rec->m_RuleKeepResult = RULE_KEEP_LOOSE;
        }
        break;
    case RULE_WAIT_MARIO_ACT:
    case RULE_WAIT_PARTY_ACT:
    case RULE_WAIT_ALL_ACT: {
        u32 count;
        if (match == RULE_WAIT_MARIO_ACT) {
            count = MarioActions(wp);
        } else if (match == RULE_WAIT_PARTY_ACT) {
            count = PartyActions(wp);
        } else {
            count = MarioActions(wp) + wp->m_PartyAttackMoves + wp->m_PartySupportMoves +
                    wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges +
                    wp->m_PartyCharges + wp->m_PartySuperCharges + wp->m_Escapes[1];
        }
        CheckWaitRule(wp, rec, count);
        break;
    }
    case RULE_WAIT_MARIO_ATTACK:
    case RULE_WAIT_PARTY_ATTACK:
    case RULE_WAIT_ALL_ATTACK: {
        u32 count;
        if (match == RULE_WAIT_MARIO_ATTACK) {
            count = wp->m_MarioFireDamageCount;
        } else if (match == RULE_WAIT_PARTY_ATTACK) {
            count = wp->m_PartyFireDamageCount;
        } else {
            count = wp->m_MarioFireDamageCount + wp->m_PartyFireDamageCount;
        }
        CheckWaitRule(wp, rec, count);
        break;
    }
    case 66: {
        u32 count = wp->m_MarioHammerMoves + wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports +
                    wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_MarioPartyChanges +
                    wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_MarioAppeals + wp->m_Escapes[0];
        if (count == 0) {
            rec->m_RuleKeepResult = RULE_KEEP_KEPT;
        } else {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        }
        break;
    }
    case 67: {
        u32 count = wp->m_MarioJumpMoves + wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports +
                    wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_MarioPartyChanges +
                    wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_MarioAppeals + wp->m_Escapes[0];
        if (count == 0) {
            rec->m_RuleKeepResult = RULE_KEEP_KEPT;
        } else {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        }
        break;
    }
    case 68:
        CheckUse(rec, wp->m_PartyAttackMoves + wp->m_PartySupportMoves);
        break;
    }
}

}  // namespace btl
}  // namespace wld
