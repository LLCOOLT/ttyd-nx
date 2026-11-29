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

inline u32 MarioActions(BattleWork* wp) {
    return wp->m_MarioJumpMoves + wp->m_MarioHammerMoves + wp->m_MarioSpecialAttacks +
           wp->m_MarioSpecialSupports + wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount +
           wp->m_MarioPartyChanges + wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_MarioEscapes;
}

inline u32 PartyActions(BattleWork* wp) {
    return wp->m_PartyAttackMoves + wp->m_PartySupportMoves + wp->m_PartyAtItemUseCount +
           wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges + wp->m_PartyCharges +
           wp->m_PartySuperCharges + wp->m_PartyEscapes;
}

}  // namespace

// Judges the turn conditions at the start of a turn: the party must not have acted before turn
// m_RuleParam2, and must have by turn m_RuleParam.
// 0x710046e170
void BtlActRec_JudgeTurnRuleKeep() {
    BattleWork* wp = g_BattleWork;
    FieldBattleInfo* rec = wp->m_FieldBattleInfo;
    u32 count;
    switch (rec->m_ArenaMatch) {
    case RULE_WAIT_MARIO_ACT:
        count = MarioActions(wp);
        break;
    case RULE_WAIT_PARTY_ACT:
        count = PartyActions(wp);
        break;
    case RULE_WAIT_ALL_ACT:
        count = MarioActions(wp) + PartyActions(wp);
        break;
    case RULE_WAIT_MARIO_ATTACK:
        count = wp->m_MarioFireDamageCount;
        break;
    case RULE_WAIT_PARTY_ATTACK:
        count = wp->m_PartyFireDamageCount;
        break;
    case RULE_WAIT_ALL_ATTACK:
        count = wp->m_MarioFireDamageCount + wp->m_PartyFireDamageCount;
        break;
    default:
        return;
    }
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

// Judges the match's condition from the action record when the battle ends.
// 0x710046e360
void BtlActRec_JudgeRuleKeep() {
    BattleWork* wp = g_BattleWork;
    FieldBattleInfo* rec = wp->m_FieldBattleInfo;
    // The HP conditions read Mario.
    unit::BTLUNIT* mario = wp->getMario();
    (void)mario;
    switch (rec->m_ArenaMatch) {
    case 0:
        rec->m_RuleKeepResult = RULE_KEEP_KEPT;
        break;
    default:
        // TODO: 1.3 KB. Conditions 1-0x3b and 0x42-0x43 as GameCube TTYD's: an odd condition
        // ("less") checks the count against m_RuleParam and m_RuleParam2 as _check_no_use, an
        // even one ("more") as _check_use (the shared tails at 0x710046e5fc and 0x710046e858).
        break;
    }
}

}  // namespace btl
}  // namespace wld
