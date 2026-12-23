// The battle's action record: judging the Glitz Pit's battle conditions from it (after GameCube TTYD's
// battle_actrecord.c).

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

/** How many actions of Mario the record counts. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline u32 MarioActions(BattleWork* wp) {
    return wp->m_MarioJumpMoves + wp->m_MarioHammerMoves + wp->m_MarioSpecialAttacks +
           wp->m_MarioSpecialSupports + wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount +
           wp->m_MarioPartyChanges + wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_Escapes[0];
}

/** The same for the partner. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline u32 PartyActions(BattleWork* wp) {
    return wp->m_PartyAttackMoves + wp->m_PartySupportMoves + wp->m_PartyAtItemUseCount +
           wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges + wp->m_PartyCharges +
           wp->m_PartySuperCharges + wp->m_Escapes[1];
}

/** Judges a condition to do nothing for some turns: `count` actions so far. */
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

/** Judges a condition not to do something: broken from `m_RuleParam2` uses on, loose from `m_RuleParam` on. */
inline void CheckNoUse(FieldBattleInfo* rec, u32 count) {
    if (count >= rec->m_RuleParam2) {
        rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
    } else {
        rec->m_RuleKeepResult = count < rec->m_RuleParam ? RULE_KEEP_KEPT : RULE_KEEP_LOOSE;
    }
}

/** Judges a condition on a count of uses: kept from `m_RuleParam` uses on, loose from `m_RuleParam2` on. */
inline void CheckUse(FieldBattleInfo* rec, u32 count) {
    if (count >= rec->m_RuleParam) {
        rec->m_RuleKeepResult = RULE_KEEP_KEPT;
    } else {
        rec->m_RuleKeepResult = count >= rec->m_RuleParam2 ? RULE_KEEP_LOOSE : RULE_KEEP_BROKEN;
    }
}

}  // namespace

/**
 * Judges the turn conditions at the start of a turn: the party must not have acted before turn m_RuleParam2,
 * and must have by turn m_RuleParam.
 */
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

/** Judges the match's condition from the action record when the battle ends. */
void BtlActRec_JudgeRuleKeep() {
    BattleWork* wp = g_BattleWork;
    FieldBattleInfo* rec = wp->m_FieldBattleInfo;
    unit::BTLUNIT* mario = wp->getMario();
    s32 match = rec->m_ArenaMatch;
    switch (match) {
    case 0:
        rec->m_RuleKeepResult = RULE_KEEP_KEPT;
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
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        } else {
            CheckUse(rec, mario->m_Hp);
        }
        break;
    case BATTLERULETYPE_MARIO_HP_LESS:
        if (mario == nullptr) {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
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
            rec->m_RuleKeepResult = RULE_KEEP_KEPT;
        } else if (wp->m_TurnCount <= rec->m_RuleParam2) {
            rec->m_RuleKeepResult = RULE_KEEP_BROKEN;
        } else {
            rec->m_RuleKeepResult = RULE_KEEP_LOOSE;
        }
        break;
    case BATTLERULETYPE_WIN_AT_TURN:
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
    case BATTLERULETYPE_JUMP_ONLY: {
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
    case BATTLERULETYPE_HAMMER_ONLY: {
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
    case BATTLERULETYPE_PARTY_ABILITY_COUNT:
        CheckUse(rec, wp->m_PartyAttackMoves + wp->m_PartySupportMoves);
        break;
    }
}

}  // namespace btl
}  // namespace wld
