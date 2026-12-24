// The Glitz Pit's battle UI.

#include <cstring>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {
namespace ui {

namespace {

/** The manager's work (Manager::m_Works) that holds the match's condition message. */
const s32 ARENA_WORK = 8;
/** The text panes' flags and the size of the text buffer. */
const u32 REQUEST_TEXT_FLAGS = TEXT_FLAG_BLACK | TEXT_FLAG_CENTER;
const s32 REQUEST_TEXT_SIZE = 0x100;
/** The window's place while it opens. */
const f32 WINDOW_OPEN_Z = 20.0f;

/** BattleWork::m_SeqEnd: past the end's first step the record's own judgement is shown. */
const s32 SEQ_END_JUDGED = 0x7000001;

/** The value of the battle parameter called `name` (the search has no end: the name must exist). */
inline f32 FindParamValue(const char* name) {
    data::ParamData* param =
        static_cast<data::ParamData*>(data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

/** The number the message's argument gives (a float is truncated; unknown types give 0). */
inline s32 GetArgValue(const Manager::WorkValue& arg) {
    switch (arg.m_Type) {
    case unit::UNITWORK_POINTER:
    case unit::UNITWORK_STRING:
    case unit::UNITWORK_INT:
        return static_cast<s32>(arg.m_Value);
    case unit::UNITWORK_FLOAT:
        // The value holds the float's bits.
        return static_cast<s32>(*reinterpret_cast<const f32*>(&arg.m_Value));
    default:
        return 0;
    }
}

/** Plays the window's sound `flag` under `name`. */
// FAKE: always_inline: the original has it inlined at each use.
inline __attribute__((always_inline)) void PlaySe(const char* name, const char* flag) {
    snd::se::Play(name, flag, snd::Fade(0.0f), 0.0f, 1.0f);
}

/** How a condition stands while the battle runs (UIArena::m_RuleResult). */
const s32 RULE_OPEN = 0;
const s32 RULE_BROKEN = 1;
const s32 RULE_LOOSE = 2;
const s32 RULE_KEPT_TURN = 4;
const s32 RULE_KEPT = 6;
/** The bit of m_RuleResult that shows the success. */
const s32 RULE_KEPT_BIT = 4;

/** A "fewer than" condition: broken once `n` reached m_RuleParam2, loose once it reached m_RuleParam. */
inline s32 CheckLess(FieldBattleInfo* rec, s32 n) {
    if (n < static_cast<s32>(rec->m_RuleParam2)) {
        return n >= static_cast<s32>(rec->m_RuleParam) ? RULE_LOOSE : RULE_OPEN;
    }
    return RULE_BROKEN;
}

/** An "at least" condition: kept once `n` reached m_RuleParam, loose once it reached m_RuleParam2. */
inline s32 CheckMore(FieldBattleInfo* rec, s32 n) {
    if (n < static_cast<s32>(rec->m_RuleParam)) {
        return n >= static_cast<s32>(rec->m_RuleParam2) ? RULE_LOOSE : RULE_OPEN;
    }
    return RULE_KEPT;
}

/**
 * A "wait N turns" condition at turn `turn` with `n` actions so far (`last` is m_RuleParam2, `first`
 * m_RuleParam).
 */
inline s32 CheckWaitTurn(u32 turn, u32 last, u32 first, s32 n) {
    bool late = turn <= last || last > 0xfe;
    bool acted = n != 0;
    bool early = turn <= first || first > 0xfe;
    if (turn > last && turn > first) {
        return RULE_KEPT_TURN;
    }
    return (early || late) && acted ? RULE_BROKEN : RULE_OPEN;
}

/** How many actions Mario has taken in this battle. */
// FAKE: always_inline: the original has it inlined at each use (as in act_record.cpp).
__attribute__((always_inline)) inline s32 MarioActions(BattleWork* wp) {
    return wp->m_MarioJumpMoves + wp->m_MarioHammerMoves + wp->m_MarioSpecialAttacks +
           wp->m_MarioSpecialSupports + wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount +
           wp->m_MarioPartyChanges + wp->m_MarioCharges + wp->m_MarioSuperCharges + wp->m_Escapes[0];
}

/** How many actions the partner has taken in this battle. */
// FAKE: always_inline: the original has it inlined at each use (as in act_record.cpp).
__attribute__((always_inline)) inline s32 PartyActions(BattleWork* wp) {
    return wp->m_PartyAttackMoves + wp->m_PartySupportMoves + wp->m_PartyAtItemUseCount +
           wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges + wp->m_PartyCharges +
           wp->m_PartySuperCharges + wp->m_Escapes[1];
}

/**
 * How the match's condition stands from the action record so far (BtlActRec_JudgeRuleKeep's conditions,
 * leaving the record alone; `arena` holds the result shown).
 */
s32 JudgeRule(BattleWork* wp, UIArena* arena) {
    FieldBattleInfo* rec = wp->m_FieldBattleInfo;
    unit::BTLUNIT* mario = wp->getMario();
    s32 match = rec->m_ArenaMatch;
    switch (match) {
    case BATTLERULETYPE_NO_RULE:
        return RULE_KEPT;
    case BATTLERULETYPE_DONT_USE_JUMP:
        return CheckLess(rec, wp->m_MarioJumpMoves);
    case BATTLERULETYPE_USE_JUMP:
        return CheckMore(rec, wp->m_MarioJumpMoves);
    case BATTLERULETYPE_DONT_USE_HAMMER:
        return CheckLess(rec, wp->m_MarioHammerMoves);
    case BATTLERULETYPE_USE_HAMMER:
        return CheckMore(rec, wp->m_MarioHammerMoves);
    case BATTLERULETYPE_DONT_USE_SAC:
        return CheckLess(rec, wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports);
    case BATTLERULETYPE_USE_SAC:
        return CheckMore(rec, wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports);
    case BATTLERULETYPE_MARIO_DONT_GET_DAMAGE:
        return CheckLess(rec, wp->m_MarioDamageTaken);
    case BATTLERULETYPE_MARIO_GET_DAMAGE:
        return CheckMore(rec, wp->m_MarioDamageTaken);
    case BATTLERULETYPE_PARTY_DONT_GET_DAMAGE:
        return CheckLess(rec, wp->m_PartyDamageTaken);
    case BATTLERULETYPE_PARTY_GET_DAMAGE:
        return CheckMore(rec, wp->m_PartyDamageTaken);
    case BATTLERULETYPE_ALL_DONT_GET_DAMAGE:
        return CheckLess(rec, wp->m_MarioDamageTaken + wp->m_PartyDamageTaken);
    case BATTLERULETYPE_ALL_GET_DAMAGE:
        return CheckMore(rec, wp->m_MarioDamageTaken + wp->m_PartyDamageTaken);
    case BATTLERULETYPE_MARIO_DONT_GET_DAMAGE_COUNT:
        return CheckLess(rec, wp->m_MarioHitsTaken);
    case BATTLERULETYPE_MARIO_GET_DAMAGE_COUNT:
        return CheckMore(rec, wp->m_MarioHitsTaken);
    case BATTLERULETYPE_PARTY_DONT_GET_DAMAGE_COUNT:
        return CheckLess(rec, wp->m_PartyHitsTaken);
    case BATTLERULETYPE_PARTY_GET_DAMAGE_COUNT:
        return CheckMore(rec, wp->m_PartyHitsTaken);
    case BATTLERULETYPE_ALL_DONT_GET_DAMAGE_COUNT:
        return CheckLess(rec, wp->m_MarioHitsTaken + wp->m_PartyHitsTaken);
    case BATTLERULETYPE_ALL_GET_DAMAGE_COUNT:
        return CheckMore(rec, wp->m_MarioHitsTaken + wp->m_PartyHitsTaken);
    case BATTLERULETYPE_MARIO_HP_MORE:
        return mario != nullptr ? CheckMore(rec, mario->m_Hp) : RULE_BROKEN;
    case BATTLERULETYPE_MARIO_HP_LESS:
        return mario != nullptr ? CheckLess(rec, mario->m_Hp) : RULE_BROKEN;
    case BATTLERULETYPE_RENZOKU_JUMP_SUCCESS_RECORD:
        return CheckMore(rec, wp->m_RenzokuJumpCount);
    case BATTLERULETYPE_MARIO_DONT_USE_ITEM:
        return CheckLess(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount);
    case BATTLERULETYPE_MARIO_USE_ITEM:
        return CheckMore(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount);
    case BATTLERULETYPE_PARTY_DONT_USE_ITEM:
        return CheckLess(rec, wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount);
    case BATTLERULETYPE_PARTY_USE_ITEM:
        return CheckMore(rec, wp->m_PartyAtItemUseCount + wp->m_PartySpItemUseCount);
    case BATTLERULETYPE_ALL_DONT_USE_ITEM:
        return CheckLess(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_PartyAtItemUseCount +
                                  wp->m_PartySpItemUseCount);
    case BATTLERULETYPE_ALL_USE_ITEM:
        return CheckMore(rec, wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_PartyAtItemUseCount +
                                  wp->m_PartySpItemUseCount);
    case BATTLERULETYPE_MARIO_DONT_CHANGE_PARTY:
        return CheckLess(rec, wp->m_MarioPartyChanges);
    case BATTLERULETYPE_MARIO_CHANGE_PARTY:
        return CheckMore(rec, wp->m_MarioPartyChanges);
    case BATTLERULETYPE_PARTY_DONT_CHANGE_PARTY:
        return CheckLess(rec, wp->m_PartyPartyChanges);
    case BATTLERULETYPE_PARTY_CHANGE_PARTY:
        return CheckMore(rec, wp->m_PartyPartyChanges);
    case BATTLERULETYPE_ALL_DONT_CHANGE_PARTY:
        return CheckLess(rec, wp->m_MarioPartyChanges + wp->m_PartyPartyChanges);
    case BATTLERULETYPE_ALL_CHANGE_PARTY:
        return CheckMore(rec, wp->m_MarioPartyChanges + wp->m_PartyPartyChanges);
    case BATTLERULETYPE_MARIO_DONT_ATTACK_AUDIENCE:
        return CheckLess(rec, wp->m_MarioAudienceAttacks);
    case BATTLERULETYPE_MARIO_ATTACK_AUDIENCE:
        return CheckMore(rec, wp->m_MarioAudienceAttacks);
    case BATTLERULETYPE_PARTY_DONT_ATTACK_AUDIENCE:
        return CheckLess(rec, wp->m_PartyAudienceAttacks);
    case BATTLERULETYPE_PARTY_ATTACK_AUDIENCE:
        return CheckMore(rec, wp->m_PartyAudienceAttacks);
    case BATTLERULETYPE_MARIO_DONT_APPEAL:
        return CheckLess(rec, wp->m_MarioAppeals);
    case BATTLERULETYPE_MARIO_APPEAL:
        return CheckMore(rec, wp->m_MarioAppeals);
    case BATTLERULETYPE_PARTY_DONT_APPEAL:
        return CheckLess(rec, wp->m_PartyAppeals);
    case BATTLERULETYPE_PARTY_APPEAL:
        return CheckMore(rec, wp->m_PartyAppeals);
    case BATTLERULETYPE_ALL_DONT_APPEAL:
        return CheckLess(rec, wp->m_MarioAppeals + wp->m_PartyAppeals);
    case BATTLERULETYPE_ALL_APPEAL:
        return CheckMore(rec, wp->m_MarioAppeals + wp->m_PartyAppeals);
    case BATTLERULETYPE_MARIO_DONT_USE_FP:
        return CheckLess(rec, wp->m_MarioFpSpent);
    case BATTLERULETYPE_MARIO_USE_FP:
        return CheckMore(rec, wp->m_MarioFpSpent);
    case BATTLERULETYPE_PARTY_DONT_USE_FP:
        return CheckLess(rec, wp->m_PartyFpSpent);
    case BATTLERULETYPE_PARTY_USE_FP:
        return CheckMore(rec, wp->m_PartyFpSpent);
    case BATTLERULETYPE_ALL_DONT_USE_FP:
    case BATTLERULETYPE_DONT_USE_FP:
        return CheckLess(rec, wp->m_MarioFpSpent + wp->m_PartyFpSpent);
    case BATTLERULETYPE_ALL_USE_FP:
    case BATTLERULETYPE_USE_FP:
        return CheckMore(rec, wp->m_MarioFpSpent + wp->m_PartyFpSpent);
    case BATTLERULETYPE_MARIO_DONT_USE_FP_COUNT:
        return CheckLess(rec, wp->m_MarioFpMoves);
    case BATTLERULETYPE_MARIO_USE_FP_COUNT:
        return CheckMore(rec, wp->m_MarioFpMoves);
    case BATTLERULETYPE_PARTY_DONT_USE_FP_COUNT:
        return CheckLess(rec, wp->m_PartyFpMoves);
    case BATTLERULETYPE_PARTY_USE_FP_COUNT:
        return CheckMore(rec, wp->m_PartyFpMoves);
    case BATTLERULETYPE_DONT_USE_FP_COUNT:
        return CheckLess(rec, wp->m_MarioFpMoves + wp->m_PartyFpMoves);
    case BATTLERULETYPE_USE_FP_COUNT:
        return CheckMore(rec, wp->m_MarioFpMoves + wp->m_PartyFpMoves);
    case BATTLERULETYPE_DONT_WIN_AT_TURN:
        if (wp->m_TurnCount > rec->m_RuleParam) {
            return RULE_KEPT;
        }
        return wp->m_TurnCount > rec->m_RuleParam2 ? RULE_LOOSE : RULE_OPEN;
    case BATTLERULETYPE_WIN_AT_TURN:
        if (wp->m_TurnCount <= rec->m_RuleParam) {
            return RULE_OPEN;
        }
        return wp->m_TurnCount <= rec->m_RuleParam2 ? RULE_LOOSE : RULE_BROKEN;
    case BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN:
    case BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN:
    case BATTLERULETYPE_ALL_APPEAL_ONLY_AT_TURN: {
        s32 n;
        if (match == BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN) {
            n = MarioActions(wp);
        } else if (match == BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN) {
            n = PartyActions(wp);
        } else {
            n = MarioActions(wp) + wp->m_PartyAttackMoves + wp->m_PartySupportMoves + wp->m_PartyAtItemUseCount +
                wp->m_PartySpItemUseCount + wp->m_PartyPartyChanges + wp->m_PartyCharges + wp->m_PartySuperCharges +
                wp->m_Escapes[1];
        }
        return CheckWaitTurn(wp->m_TurnCount, rec->m_RuleParam2, rec->m_RuleParam, n);
    }
    case BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN:
    case BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN:
    case BATTLERULETYPE_ALL_DONT_ATTACK_AT_TURN: {
        // Once broken it stays broken.
        if (arena->m_RuleResult == RULE_BROKEN) {
            return RULE_BROKEN;
        }
        s32 n;
        if (match == BATTLERULETYPE_ALL_DONT_ATTACK_AT_TURN) {
            n = wp->m_MarioFireDamageCount + wp->m_PartyFireDamageCount;
        } else if (match == BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN) {
            n = wp->m_MarioFireDamageCount;
        } else {
            n = wp->m_PartyFireDamageCount;
        }
        return CheckWaitTurn(wp->m_TurnCount, rec->m_RuleParam2, rec->m_RuleParam, n);
    }
    case BATTLERULETYPE_JUMP_ONLY: {
        s32 n = wp->m_MarioHammerMoves + wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports +
                wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_MarioPartyChanges + wp->m_MarioCharges +
                wp->m_MarioSuperCharges + wp->m_MarioAppeals + wp->m_Escapes[0];
        return n != 0 ? RULE_BROKEN : RULE_KEPT;
    }
    case BATTLERULETYPE_HAMMER_ONLY: {
        s32 n = wp->m_MarioJumpMoves + wp->m_MarioSpecialAttacks + wp->m_MarioSpecialSupports +
                wp->m_MarioAtItemUseCount + wp->m_MarioSpItemUseCount + wp->m_MarioPartyChanges + wp->m_MarioCharges +
                wp->m_MarioSuperCharges + wp->m_MarioAppeals + wp->m_Escapes[0];
        return n != 0 ? RULE_BROKEN : RULE_KEPT;
    }
    case BATTLERULETYPE_PARTY_ABILITY_COUNT:
        return CheckMore(rec, wp->m_PartyAttackMoves + wp->m_PartySupportMoves);
    default:
        return RULE_OPEN;
    }
}

}  // namespace

UIArena::~UIArena() {}

/** Creates the window and its check mark. */
void UIArena::entry() {
    m_State = UI_STATE_NONE;
    m_WindowState = ARENA_WINDOW_NONE;
    m_Window = new UILayer(m_Manager);
    addChild(m_Window);
    m_Window->load("Wdw_Arena", "ui/battle", "Wdw_Arena");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    if (!m_Entried) {
        m_Entried = true;
    }
}

/** Frees the window. */
void UIArena::release() {
    UIBase::release();
}

/**
 * Shows the condition's message until its frames run out (or until A or B, once it has been up
 * SYS_MSG_MIN_DISP_FRAME), then keeps the window standing with how the condition stands, and closes it at the
 * battle's end.
 */
void UIArena::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    // No code sets a state above UI_STATE_READY, here and in draw.
    if (m_State != UI_STATE_READY && m_State != 2) {
        return;
    }
    switch (m_WindowState) {
    case ARENA_WINDOW_MESSAGE: {
        Manager::Work& work = m_Manager->m_Works[ARENA_WORK];
        work.m_Frames -= pouch::g_PouchData->fieldTimeStep;
        if (!(work.m_Frames <= 0.0f)) {
            f32 minFrames = FindParamValue("SYS_MSG_MIN_DISP_FRAME");
            f32 shown = work.m_FramesTotal - work.m_Frames;
            if (g_BtlPads[0].m_Trigger[0] & (BTLPAD_A | BTLPAD_B)) {
                m_Skipped = true;
            }
            if (!(shown >= minFrames) || !m_Skipped) {
                return;
            }
            work.m_Frames = 0.0f;
        }
        m_Window->changeAnime("Wdw_Arena_Out", 0, 0, 0.0f);
        m_WindowState = ARENA_WINDOW_STAND;
        return;
    }
    case ARENA_WINDOW_END:
        if (m_Window->isAnimeLooped(0)) {
            m_Window->hide();
            m_Check->hide();
            m_WindowState = ARENA_WINDOW_NONE;
        }
        return;
    case ARENA_WINDOW_STAND:
        if (!m_Window->isAnimeLoopTiming(0)) {
            return;
        }
        if (m_Visible) {
            m_Window->changeAnime("Wdw_Arena_In", 0, 0, 0.0f);
        } else {
            m_Window->changeAnime("Wdw_Arena_Out", 0, 0, 0.0f);
        }
        m_Window->changeAnime("Wdw_Arena_Pos_Default", 1, 0, 0.0f);
        if (strcmp(m_Window->getAnimeName(0), "Wdw_Arena_In") == 0 && m_Window->isShow()) {
            if (m_RuleResult & RULE_KEPT_BIT) {
                if (strcmp(m_Window->getAnimeName(2), "Wdw_Arena_State_Success") != 0) {
                    m_Window->changeAnime("Wdw_Arena_State_Success", 2, 0, 0.0f);
                    m_Check->changeAnime("AC_Parts_Check_Maru", 2, 0, 0.0f);
                    PlaySe("Arena_Success", "SE_BTL_SYS_Instruction_Success");
                }
                if (m_Window->getAnimeFrame(0) >= m_Window->getAnimeEndFrame(0)) {
                    m_Window->changeAnime("Wdw_Arena_Reaction", 3, 0, 0.0f);
                }
            } else if (m_RuleResult & (RULE_BROKEN | RULE_LOOSE)) {
                if (strcmp(m_Window->getAnimeName(2), "Wdw_Arena_State_Fail") != 0) {
                    m_Window->changeAnime("Wdw_Arena_State_Fail", 2, 0, 0.0f);
                    m_Check->changeAnime("AC_Parts_Check_Batsu", 2, 0, 0.0f);
                    PlaySe("Arena_Fail", "SE_BTL_SYS_Instruction_Miss");
                }
                if (m_Window->isAnimeLoopTiming(0)) {
                    m_Window->changeAnime("Wdw_Arena_Reaction", 3, 0, 0.0f);
                }
            }
        }
        break;
    default:
        return;
    }

    // Judge the condition again: once the battle is ending by the record's own judgement (while
    // it was still open), before that from the record so far. A change slides the window out to
    // show it.
    BattleWork* wp = g_BattleWork;
    s32 result = RULE_OPEN;
    bool changed = false;
    if (wp->m_SeqEnd > SEQ_END_JUDGED) {
        if (m_RuleResult == RULE_OPEN) {
            BtlActRec_JudgeRuleKeep();
            result = g_BattleWork->m_FieldBattleInfo->m_RuleKeepResult;
            changed = true;
        }
    } else {
        result = JudgeRule(wp, this);
        changed = m_RuleResult != result;
    }
    if (changed) {
        m_RuleResult = result;
        if (result != RULE_OPEN) {
            m_Window->changeAnime("Wdw_Arena_Out", 0, 0, 0.0f);
        }
    }

    // The window closes at the end's later steps.
    s32 seqEnd = g_BattleWork->m_SeqEnd;
    if ((seqEnd > 0x7000024 || seqEnd == 0x7000016 || seqEnd == 0x7000002) &&
        (m_WindowState == ARENA_WINDOW_MESSAGE || m_WindowState == ARENA_WINDOW_STAND)) {
        m_Window->changeAnime("Wdw_Arena_Out", 0, 0, 0.0f);
        m_WindowState = ARENA_WINDOW_END;
    }
}

/** Writes the condition's message (with its number) in the window while it is open. */
void UIArena::draw() {
    if (m_State >= UI_STATE_READY && m_State <= 3 && m_WindowState != ARENA_WINDOW_NONE) {
        Manager::Work& work = m_Manager->m_Works[ARENA_WORK];
        m_Window->setText(work.m_Text, GetArgValue(work.m_Values[0]),
                          work.m_ExpandBuffer, REQUEST_TEXT_SIZE, "Txt_Request",
                          REQUEST_TEXT_FLAGS, 1.0f);
        m_Window->setText(work.m_Text, GetArgValue(work.m_Values[0]),
                          work.m_ExpandBuffer, REQUEST_TEXT_SIZE, "Txt_Request_Sdw",
                          REQUEST_TEXT_FLAGS, 1.0f);
        m_Window->show();
        m_Check->show();
    }
    UIBase::draw();
}

/** Does nothing: start opens the window. */
void UIArena::show() {}

/** Hides the window and its check mark. */
void UIArena::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Window->hide();
    m_Check->hide();
}

/** Opens the window with the condition's message, when the message has frames to stay. */
void UIArena::start() {
    Manager::Work& work = m_Manager->m_Works[ARENA_WORK];
    m_Position = math::Vec3();
    m_WindowState = ARENA_WINDOW_NONE;
    if (work.m_Frames == 0.0f) {
        return;
    }
    m_RuleResult = RULE_OPEN;
    work.m_FramesTotal = work.m_Frames;
    m_Window->m_Position = math::Vec3(0.0f, 0.0f, WINDOW_OPEN_Z);
    m_Window->show();
    m_Window->changeAnime("Wdw_Arena_In", 0, 0, 0.0f);
    m_Window->changeAnime("Wdw_Arena_Pos_First", 1, 0, 0.0f);
    m_Window->changeAnime("Wdw_Arena_State_Default", 2, 0, 0.0f);
    m_Check->changeAnime("AC_Parts_Check_Off", 2, 0, 0.0f);
    snd::se::Play("Arena_Open", "SE_BTL_SYS_Instruction_Appear", snd::Fade(0.0f), 0.0f, 1.0f);
    m_Window->setFollow("Lct_Check", m_Check, false);
    m_Skipped = false;
    m_WindowState = ARENA_WINDOW_MESSAGE;
}

/** Once the layouts are loaded, readies the object. */
void UIArena::setup() {
    if (m_Window->isReady()) {
        m_Window->hide();
        m_Check->hide();
        m_State = UI_STATE_READY;
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIArena::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
