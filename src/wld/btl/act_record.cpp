// The battle's action record: judging the Glitz Pit's battle conditions from it (after GameCube TTYD's
// battle_actrecord.c).

#include "wld/btl/battle.h"

namespace wld {
namespace btl {

namespace {

// FieldBattleInfo::m_RuleKeepResult is a BATTLERULE_*. A condition kept in full is kept in the loose sense
// too.
const s32 RULE_KEEP_FULL = BATTLERULE_KEEP | BATTLERULE_PERFECT_KEEP;

// A bound of 0xff and up stands for none.
const u32 RULE_PARAM_NONE = 0xff;

/** How many actions of Mario the record counts. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline u32 MarioActions(BattleWork* wp) {
    return wp->m_MarioJumpMoves + wp->m_MarioHammerMoves + wp->m_MarioSpecialAttacks +
           wp->m_MarioSpecialSupports + wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount +
           wp->m_MarioPartyChanges + wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_Escapes[0];
}

/** How many actions of the partner the record counts. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline u32 PartyActions(BattleWork* wp) {
    return wp->m_PartyAttackMoves + wp->m_PartySupportMoves + wp->m_PartyAtItemUseCount +
           wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges + wp->m_PartyCharges +
           wp->m_PartySuperCharges + wp->m_Escapes[1];
}

/** Judges a condition to do nothing (or not to attack) until some turn has passed: `count` acts so far. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void CheckWaitRule(BattleWork* wp, FieldBattleInfo* rec, u32 count) {
    if (wp->m_TurnCount <= rec->m_RuleParam2 || rec->m_RuleParam2 >= RULE_PARAM_NONE) {
        rec->m_RuleKeepResult = count == 0 ? BATTLERULE_KEEP : BATTLERULE_BREAK;
    }
    if (wp->m_TurnCount <= rec->m_RuleParam || rec->m_RuleParam >= RULE_PARAM_NONE) {
        if (count == 0) {
            rec->m_RuleKeepResult = RULE_KEEP_FULL;
        } else if (!(rec->m_RuleKeepResult & BATTLERULE_KEEP)) {
            rec->m_RuleKeepResult = BATTLERULE_BREAK;
        }
    }
}

/**
 * Judges a condition not to do something: broken from `m_RuleParam2` uses on, loose from `m_RuleParam` on.
 */
inline void CheckNoUse(FieldBattleInfo* rec, u32 count) {
    if (count >= rec->m_RuleParam2) {
        rec->m_RuleKeepResult = BATTLERULE_BREAK;
    } else {
        rec->m_RuleKeepResult = count < rec->m_RuleParam ? RULE_KEEP_FULL : BATTLERULE_KEEP;
    }
}

/** Judges a condition on a count of uses: kept from `m_RuleParam` uses on, loose from `m_RuleParam2` on. */
inline void CheckUse(FieldBattleInfo* rec, u32 count) {
    if (count >= rec->m_RuleParam) {
        rec->m_RuleKeepResult = RULE_KEEP_FULL;
    } else {
        rec->m_RuleKeepResult = count >= rec->m_RuleParam2 ? BATTLERULE_KEEP : BATTLERULE_BREAK;
    }
}

}  // namespace

/**
 * Judges at the start of a turn the conditions that forbid acts or attacks for some turns: until turn
 * m_RuleParam to keep it in full, until turn m_RuleParam2 to keep it at all.
 */
void BtlActRec_JudgeTurnRuleKeep() {
    BattleWork* wp = g_BattleWork;
    FieldBattleInfo* rec = wp->m_FieldBattleInfo;
    switch (rec->m_ArenaMatch) {
    case BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN:
    case BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN:
    case BATTLERULETYPE_ALL_APPEAL_ONLY_AT_TURN: {
        u32 count;
        if (rec->m_ArenaMatch == BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN) {
            count = MarioActions(wp);
        } else if (rec->m_ArenaMatch == BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN) {
            count = PartyActions(wp);
        } else {
            count = MarioActions(wp) + wp->m_PartyAttackMoves + wp->m_PartySupportMoves +
                    wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges +
                    wp->m_PartyCharges + wp->m_PartySuperCharges + wp->m_Escapes[1];
        }
        CheckWaitRule(wp, rec, count);
        break;
    }
    case BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN:
    case BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN:
    case BATTLERULETYPE_ALL_DONT_ATTACK_AT_TURN: {
        u32 count;
        if (rec->m_ArenaMatch == BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN) {
            count = wp->m_MarioFireDamageCount;
        } else if (rec->m_ArenaMatch == BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN) {
            count = wp->m_PartyFireDamageCount;
        } else {
            count = wp->m_MarioFireDamageCount + wp->m_PartyFireDamageCount;
        }
        CheckWaitRule(wp, rec, count);
        break;
    }
    }
}

/** Judges the match's condition from the action record when the battle ends. */
void BtlActRec_JudgeRuleKeep() {
    BattleWork* wp = g_BattleWork;
    FieldBattleInfo* rec = wp->m_FieldBattleInfo;
    unit::BTLUNIT* mario = wp->getMario();
    s32 match = rec->m_ArenaMatch;
    switch (match) {
    case BATTLERULETYPE_NO_RULE:
        rec->m_RuleKeepResult = RULE_KEEP_FULL;
        break;
    case BATTLERULETYPE_DONT_USE_JUMP:
        CheckNoUse(rec, wp->m_MarioJumpMoves);
        break;
    case BATTLERULETYPE_USE_JUMP:
        CheckUse(rec, wp->m_MarioJumpMoves);
        break;
    case BATTLERULETYPE_DONT_USE_HAMMER:
        CheckNoUse(rec, wp->m_MarioHammerMoves);
        break;
    case BATTLERULETYPE_USE_HAMMER:
        CheckUse(rec, wp->m_MarioHammerMoves);
        break;
    case BATTLERULETYPE_DONT_USE_SAC:
        CheckNoUse(rec, wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports);
        break;
    case BATTLERULETYPE_USE_SAC:
        CheckUse(rec, wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports);
        break;
    case BATTLERULETYPE_MARIO_DONT_GET_DAMAGE:
        CheckNoUse(rec, wp->m_MarioDamageTaken);
        break;
    case BATTLERULETYPE_MARIO_GET_DAMAGE:
        CheckUse(rec, wp->m_MarioDamageTaken);
        break;
    case BATTLERULETYPE_PARTY_DONT_GET_DAMAGE:
        CheckNoUse(rec, wp->m_PartyDamageTaken);
        break;
    case BATTLERULETYPE_PARTY_GET_DAMAGE:
        CheckUse(rec, wp->m_PartyDamageTaken);
        break;
    case BATTLERULETYPE_ALL_DONT_GET_DAMAGE:
        CheckNoUse(rec, wp->m_MarioDamageTaken + wp->m_PartyDamageTaken);
        break;
    case BATTLERULETYPE_ALL_GET_DAMAGE:
        CheckUse(rec, wp->m_MarioDamageTaken + wp->m_PartyDamageTaken);
        break;
    case BATTLERULETYPE_MARIO_DONT_GET_DAMAGE_COUNT:
        CheckNoUse(rec, wp->m_MarioHitsTaken);
        break;
    case BATTLERULETYPE_MARIO_GET_DAMAGE_COUNT:
        CheckUse(rec, wp->m_MarioHitsTaken);
        break;
    case BATTLERULETYPE_PARTY_DONT_GET_DAMAGE_COUNT:
        CheckNoUse(rec, wp->m_PartyHitsTaken);
        break;
    case BATTLERULETYPE_PARTY_GET_DAMAGE_COUNT:
        CheckUse(rec, wp->m_PartyHitsTaken);
        break;
    case BATTLERULETYPE_ALL_DONT_GET_DAMAGE_COUNT:
        CheckNoUse(rec, wp->m_MarioHitsTaken + wp->m_PartyHitsTaken);
        break;
    case BATTLERULETYPE_ALL_GET_DAMAGE_COUNT:
        CheckUse(rec, wp->m_MarioHitsTaken + wp->m_PartyHitsTaken);
        break;
    case BATTLERULETYPE_MARIO_HP_MORE:
        if (mario == nullptr) {
            rec->m_RuleKeepResult = BATTLERULE_BREAK;
        } else {
            CheckUse(rec, mario->m_Hp);
        }
        break;
    case BATTLERULETYPE_MARIO_HP_LESS:
        if (mario == nullptr) {
            rec->m_RuleKeepResult = BATTLERULE_BREAK;
        } else {
            CheckNoUse(rec, mario->m_Hp);
        }
        break;
    case BATTLERULETYPE_RENZOKU_JUMP_SUCCESS_RECORD:
        CheckUse(rec, wp->m_RenzokuJumpCount);
        break;
    case BATTLERULETYPE_MARIO_DONT_USE_ITEM:
        CheckNoUse(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount);
        break;
    case BATTLERULETYPE_MARIO_USE_ITEM:
        CheckUse(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount);
        break;
    case BATTLERULETYPE_PARTY_DONT_USE_ITEM:
        CheckNoUse(rec, wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount);
        break;
    case BATTLERULETYPE_PARTY_USE_ITEM:
        CheckUse(rec, wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount);
        break;
    case BATTLERULETYPE_ALL_DONT_USE_ITEM:
        CheckNoUse(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_PartyAtItemUseCount +
                            wp->m_PartySpItemUseCount);
        break;
    case BATTLERULETYPE_ALL_USE_ITEM:
        CheckUse(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_PartyAtItemUseCount +
                          wp->m_PartySpItemUseCount);
        break;
    case BATTLERULETYPE_MARIO_DONT_CHANGE_PARTY:
        CheckNoUse(rec, wp->m_MarioPartyChanges);
        break;
    case BATTLERULETYPE_MARIO_CHANGE_PARTY:
        CheckUse(rec, wp->m_MarioPartyChanges);
        break;
    case BATTLERULETYPE_PARTY_DONT_CHANGE_PARTY:
        CheckNoUse(rec, wp->m_PartyPartyChanges);
        break;
    case BATTLERULETYPE_PARTY_CHANGE_PARTY:
        CheckUse(rec, wp->m_PartyPartyChanges);
        break;
    case BATTLERULETYPE_ALL_DONT_CHANGE_PARTY:
        CheckNoUse(rec, wp->m_MarioPartyChanges + wp->m_PartyPartyChanges);
        break;
    case BATTLERULETYPE_ALL_CHANGE_PARTY:
        CheckUse(rec, wp->m_MarioPartyChanges + wp->m_PartyPartyChanges);
        break;
    case BATTLERULETYPE_MARIO_DONT_ATTACK_AUDIENCE:
        CheckNoUse(rec, wp->m_MarioAudienceAttacks);
        break;
    case BATTLERULETYPE_MARIO_ATTACK_AUDIENCE:
        CheckUse(rec, wp->m_MarioAudienceAttacks);
        break;
    case BATTLERULETYPE_PARTY_DONT_ATTACK_AUDIENCE:
        CheckNoUse(rec, wp->m_PartyAudienceAttacks);
        break;
    case BATTLERULETYPE_PARTY_ATTACK_AUDIENCE:
        CheckUse(rec, wp->m_PartyAudienceAttacks);
        break;
    case BATTLERULETYPE_MARIO_DONT_APPEAL:
        CheckNoUse(rec, wp->m_MarioAppeals);
        break;
    case BATTLERULETYPE_MARIO_APPEAL:
        CheckUse(rec, wp->m_MarioAppeals);
        break;
    case BATTLERULETYPE_PARTY_DONT_APPEAL:
        CheckNoUse(rec, wp->m_PartyAppeals);
        break;
    case BATTLERULETYPE_PARTY_APPEAL:
        CheckUse(rec, wp->m_PartyAppeals);
        break;
    case BATTLERULETYPE_ALL_DONT_APPEAL:
        CheckNoUse(rec, wp->m_MarioAppeals + wp->m_PartyAppeals);
        break;
    case BATTLERULETYPE_ALL_APPEAL:
        CheckUse(rec, wp->m_MarioAppeals + wp->m_PartyAppeals);
        break;
    case BATTLERULETYPE_MARIO_DONT_USE_FP:
        CheckNoUse(rec, wp->m_MarioFpSpent);
        break;
    case BATTLERULETYPE_MARIO_USE_FP:
        CheckUse(rec, wp->m_MarioFpSpent);
        break;
    case BATTLERULETYPE_PARTY_DONT_USE_FP:
        CheckNoUse(rec, wp->m_PartyFpSpent);
        break;
    case BATTLERULETYPE_PARTY_USE_FP:
        CheckUse(rec, wp->m_PartyFpSpent);
        break;
    case BATTLERULETYPE_ALL_DONT_USE_FP:
    case BATTLERULETYPE_DONT_USE_FP:
        CheckNoUse(rec, wp->m_MarioFpSpent + wp->m_PartyFpSpent);
        break;
    case BATTLERULETYPE_ALL_USE_FP:
    case BATTLERULETYPE_USE_FP:
        CheckUse(rec, wp->m_MarioFpSpent + wp->m_PartyFpSpent);
        break;
    case BATTLERULETYPE_MARIO_DONT_USE_FP_COUNT:
        CheckNoUse(rec, wp->m_MarioFpMoves);
        break;
    case BATTLERULETYPE_MARIO_USE_FP_COUNT:
        CheckUse(rec, wp->m_MarioFpMoves);
        break;
    case BATTLERULETYPE_PARTY_DONT_USE_FP_COUNT:
        CheckNoUse(rec, wp->m_PartyFpMoves);
        break;
    case BATTLERULETYPE_PARTY_USE_FP_COUNT:
        CheckUse(rec, wp->m_PartyFpMoves);
        break;
    case BATTLERULETYPE_DONT_USE_FP_COUNT:
        CheckNoUse(rec, wp->m_MarioFpMoves + wp->m_PartyFpMoves);
        break;
    case BATTLERULETYPE_USE_FP_COUNT:
        CheckUse(rec, wp->m_MarioFpMoves + wp->m_PartyFpMoves);
        break;
    case BATTLERULETYPE_DONT_WIN_AT_TURN:
        if (wp->m_TurnCount > rec->m_RuleParam) {
            rec->m_RuleKeepResult = RULE_KEEP_FULL;
        } else if (wp->m_TurnCount <= rec->m_RuleParam2) {
            rec->m_RuleKeepResult = BATTLERULE_BREAK;
        } else {
            rec->m_RuleKeepResult = BATTLERULE_KEEP;
        }
        break;
    case BATTLERULETYPE_WIN_AT_TURN:
        if (wp->m_TurnCount <= rec->m_RuleParam) {
            rec->m_RuleKeepResult = RULE_KEEP_FULL;
        } else if (wp->m_TurnCount > rec->m_RuleParam2) {
            rec->m_RuleKeepResult = BATTLERULE_BREAK;
        } else {
            rec->m_RuleKeepResult = BATTLERULE_KEEP;
        }
        break;
    case BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN:
    case BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN:
    case BATTLERULETYPE_ALL_APPEAL_ONLY_AT_TURN: {
        u32 count;
        if (match == BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN) {
            count = MarioActions(wp);
        } else if (match == BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN) {
            count = PartyActions(wp);
        } else {
            count = MarioActions(wp) + wp->m_PartyAttackMoves + wp->m_PartySupportMoves +
                    wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges +
                    wp->m_PartyCharges + wp->m_PartySuperCharges + wp->m_Escapes[1];
        }
        CheckWaitRule(wp, rec, count);
        break;
    }
    case BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN:
    case BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN:
    case BATTLERULETYPE_ALL_DONT_ATTACK_AT_TURN: {
        u32 count;
        if (match == BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN) {
            count = wp->m_MarioFireDamageCount;
        } else if (match == BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN) {
            count = wp->m_PartyFireDamageCount;
        } else {
            count = wp->m_MarioFireDamageCount + wp->m_PartyFireDamageCount;
        }
        CheckWaitRule(wp, rec, count);
        break;
    }
    case BATTLERULETYPE_JUMP_ONLY: {
        u32 count = wp->m_MarioHammerMoves + wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports +
                    wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_MarioPartyChanges +
                    wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_MarioAppeals + wp->m_Escapes[0];
        if (count == 0) {
            rec->m_RuleKeepResult = RULE_KEEP_FULL;
        } else {
            rec->m_RuleKeepResult = BATTLERULE_BREAK;
        }
        break;
    }
    case BATTLERULETYPE_HAMMER_ONLY: {
        u32 count = wp->m_MarioJumpMoves + wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports +
                    wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_MarioPartyChanges +
                    wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_MarioAppeals + wp->m_Escapes[0];
        if (count == 0) {
            rec->m_RuleKeepResult = RULE_KEEP_FULL;
        } else {
            rec->m_RuleKeepResult = BATTLERULE_BREAK;
        }
        break;
    }
    case BATTLERULETYPE_PARTY_ABILITY_COUNT:
        CheckUse(rec, wp->m_PartyAttackMoves + wp->m_PartySupportMoves);
        break;
    }
}

}  // namespace btl
}  // namespace wld
