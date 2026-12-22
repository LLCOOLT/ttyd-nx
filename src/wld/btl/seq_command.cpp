// The levels of the battle's sequence below the turn, and the tables of the command menu
// (GameCube TTYD's battle_seq.c and battle_seq_command.c). The functions are wld::btl::CommandWork
// members: they read the menu through their first argument (BattleWork::m_Command).
//
// DRAFT (written without a build).

#include <cstring>
#include <random>
#include <string>

#include "fake.h"
#include "gfx/charge_component.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "snd/snd.h"
#include "ui/hud/message_window.h"
#include "ui/hud/monosiri.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/break_slot.h"
#include "wld/btl/camera.h"
#include "wld/btl/command.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/status_effect.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace btl {
namespace unit {
UnitWork FindUnitData(BTLUNIT* unit, s32 index) {
    const data::BATTLEDATA* entry = unit->m_DataTable;
    if (entry != nullptr) {
        for (; entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                return entry->m_Data;
            }
        }
    }
    UnitWork work;
    work.m_Type = UNITWORK_INT;
    work.m_Value.i = 0;
    return work;
}

}  // namespace unit
}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

using unit::BTLUNIT;

// The partners the command menu can show: the kind, the command's message, the icon and the help
// message of the partner change (0x71025b3130; the static initialiser 0x71006c9580 builds it).
static PartyCommandData s_PartyCommands[PARTY_COMMAND_NUM] = {
    {"UNITKIND_NULL", nullptr, "ICON_ID_NONE", nullptr},
    {"UNITKIND_PARTY_CHRISTINE", "btl_cmd_pt_christine", "ICON_ID_BATTLE_KURIBO", "btl_hlp_cmd_operation_party1"},
    {"UNITKIND_PARTY_NOKOTAROU", "btl_cmd_pt_nokotarou", "ICON_ID_BATTLE_KAME", "btl_hlp_cmd_operation_party2"},
    {"UNITKIND_PARTY_CLAUDA", "btl_cmd_pt_clauda", "ICON_ID_BATTLE_CLOUD", "btl_hlp_cmd_operation_party3"},
    {"UNITKIND_PARTY_YOSHI", "btl_cmd_pt_yoshi", "ICON_ID_BATTLE_YOSHI", "btl_hlp_cmd_operation_party4"},
    {"UNITKIND_PARTY_VIVIAN", "btl_cmd_pt_vivian", "ICON_ID_BATTLE_VIVIAN", "btl_hlp_cmd_operation_party5"},
    {"UNITKIND_PARTY_BARREL", "btl_cmd_pt_sanders", "ICON_ID_BATTLE_BOMB", "btl_hlp_cmd_operation_party6"},
    {"UNITKIND_PARTY_CHUCHURINA", "btl_cmd_pt_chuchurina", "ICON_ID_BATTLE_CHUCHU", "btl_hlp_cmd_operation_party7"},
};

// The unit moving now (BattleWork::m_AttackUnitId), or null.
static inline BTLUNIT* GetActUnit() {
    return g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
}

// Starts the unit event `event` running `func` for `unit` and keeps its context in `handle`.
static inline void RunAndKeepEvent(BTLUNIT* unit, as::ContextHandle& handle, const char* event, const char* func) {
    as::ContextHandle context =
        unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, event, func, 0);
    if (context.get() != nullptr) {
        context->m_BattleUnitId = unit->m_Id;
        handle = context;
    }
}

// Clears the action command's guard record (as the GuardOn and GuardOff natives do).
static inline void ResetGuardInput(ACWork* ac) {
    ac->m_ResultACDefence = 0;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
}

// How many units still show a status change: alive and taking part, with their status display up.
static inline s32 CountDispStatusUnits() {
    s32 num = 0;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        s32 turn, power;
        unit->getStatus(STATUS_DEAD, &turn, &power);
        if (turn == 0 && unit->m_Hp > 0 &&
            !(unit->m_Attribute & (unit::UNITATTR_Noncombatant | unit::UNITATTR_Corpse))) {
            num += unit->isDispStatus();
        }
    }
    return num;
}

// Whether a status keeps the unit from taking commands: asleep, stunned, frozen or down.
static inline bool IsStatusStopped(BTLUNIT* unit) {
    s32 turn, power;
    unit->getStatus(STATUS_SLEEP, &turn, &power);
    if (turn != 0) {
        return true;
    }
    unit->getStatus(STATUS_STAN, &turn, &power);
    if (turn != 0) {
        return true;
    }
    unit->getStatus(STATUS_FREEZE, &turn, &power);
    if (turn != 0) {
        return true;
    }
    unit->getStatus(STATUS_DEAD, &turn, &power);
    return turn != 0;
}

// The multi-item state after an item of a Double or Triple Dip, from state 6 on (0x7100d32c84).
static const s32 s_NextMultiItemState[5] = {7, 8, 0, 10, 0};

// The stars still flying to the star power gauge.
// (seqMove reads the object as Manager::getUI<UIElementAP> does, inline as in main.)
static inline s32 CountElementAPStars(ui::UIElementAP* ui) {
    s32 num = 0;
    for (s32 i = 0; i < 100; i++) {
        num += ui->m_Stars[i].m_Active;
    }
    return num;
}

// FAKE: noinline (docs/FAKES.md)
// 0x71006c59c0
__attribute__((noinline)) static bool IsVivian(const std::string& kind) {
    return kind == "UNITKIND_PARTY_VIVIAN";
}

// 0x71006c3290
void CommandWork::seqPhase() {
    BattleWork* wp = g_BattleWork;
    switch (wp->m_Phase) {
    case seq::BTLSEQ_PHASE_INIT:
        wp->m_Phase = seq::BTLSEQ_PHASE_MAPOBJ_PLAYER_BEFORE;
        wp->m_SeqMove = BTLSEQ_MOVE_START;
        break;
    // Each phase runs its moves (a call of its own per case).
    case seq::BTLSEQ_PHASE_MAPOBJ_PLAYER_BEFORE:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_PLAYER:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_MAPOBJ_MONSTER_BEFORE:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_MONSTER:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_MAPOBJ:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_END:
        wp->m_SeqTurn++;
        wp->m_Phase = seq::BTLSEQ_PHASE_INIT;
        break;
    }
}

// 0x71006c32fc
void CommandWork::seqMove() {
    for (;;) {
        BattleWork* wp = g_BattleWork;
        switch (wp->m_SeqMove) {
        case 0x5000000:
            wp->m_BattleFlags &= ~BATTLEFLAG_REACTION_POSE_START;
            if (wp->m_Phase == seq::BTLSEQ_PHASE_MAPOBJ_MONSTER_BEFORE) {
                ::ui::hud::StatusHpDefault();
                AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
                sound->m_Noize = false;
                sound->m_NoizeCount = 0;
                if (sound->m_NoizeVoice.isValid()) {
                    snd::se::SetVolumeEx(sound->m_NoizeVoice, 0.0f, static_cast<f32>(g_AudienceNoizeFadeTime));
                }
                StopCrisisVoices();
            }
            phaseFirstProcess();
            break;
        case 0x5000001:
            wp->m_SeqMove = 0x5000002;
            continue;
        case 0x5000002: {
            BTLUNIT* mario = wp->getMario();
            if ((wp->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) || (wp->m_BattleFlags & BATTLEFLAG_TURN_RESET) ||
                pouch::g_PouchData->majinaiUsed != MAJINAI_DEFENCE_UP || wp->m_Phase != seq::BTLSEQ_PHASE_MONSTER) {
                wp->m_SeqMove = 0x5000004;
                continue;
            }
            RunAndKeepEvent(mario, mario->m_AttackEventContext, "MajinaiDefenceUp", "marioAttackEvent_MajinaiDefenceUp");
            break;
        }
        case 0x5000003:
        case 0x5000005:
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            break;
        case 0x5000004:
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = g_BattleWork->m_Units[i];
                if (unit != nullptr && unit->m_UnisonPhaseEvent.m_Func.getInt() != 0) {
                    unit->startPhaseEvent(true);
                }
            }
            break;
        case 0x5000006: {
            s32 i;
            for (i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = wp->getUnit(wp->m_PhaseEventTable[i]);
                if (unit != nullptr && unit->m_PhaseEvent.m_Func.getInt() != 0) {
                    unit->startPhaseEvent(false);
                    g_BattleWork->m_PhaseEventTable[i] = -1;
                    break;
                }
            }
            if (i < UNIT_MAX) {
                break;
            }
            wp->m_SeqMove = BTLSEQ_MOVE_PHASE_END_CHECK;
            continue;
        }
        case 0x5000007:
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            if (checkConcluded(false)) {
                wp = g_BattleWork;
                wp->m_SeqStage = BATTLE_STAGE_END;
                wp->m_SeqEnd = BTLSEQ_END_START;
                return;
            }
            g_BattleWork->m_SeqMove = 0x5000006;
            continue;
        case BTLSEQ_MOVE_SELECT_UNIT: {
            memset(&wp->m_Audience->m_ApInfoReport, 0, sizeof(wp->m_Audience->m_ApInfoReport));
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = wp->m_Units[i];
                if (unit != nullptr) {
                    unit->m_Token &= UNITTOKEN_KEEP_MASK;
                    unit->m_HpDamageCount = 0;
                    unit->m_TotalHpDamage = 0;
                    unit->m_TotalFpDamage = 0;
                    unit->m_HpDamage = 0;
                    unit->m_FpDamage = 0;
                    unit->m_FpRealDamage = 0;
                }
            }
            // The first unit in the order that can still act; a unit that changed its
            // position (state 1) only loses that state.
            s32 id = -1;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                id = wp->m_UnitOrder[i];
                if (id == -1) {
                    continue;
                }
                BTLUNIT* unit = wp->getUnit(id);
                if (unit == nullptr || unit->m_MoveCount <= 0 || unit->m_MultiItemState == UNIT_MOVE_STATE_DONE) {
                    continue;
                }
                s32 turn, power;
                unit->getStatus(STATUS_DEAD, &turn, &power);
                if (turn == 0 || (unit->m_Attribute & unit::UNITATTR_Undead)) {
                    if (unit->m_MultiItemState != UNIT_MOVE_STATE_POSITION_CHANGE) {
                        break;
                    }
                    unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                }
            }
            wp->m_AttackUnitId = id;
            wp->m_Units[id]->m_Token |= unit::UNITTOKEN_ACT;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = wp->getUnit(wp->m_UnitOrder[i]);
                if (unit != nullptr && unit->m_MultiItemState == UNIT_MOVE_STATE_POSITION_CHANGE) {
                    unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                }
            }
            if (wp->m_Units[wp->m_AttackUnitId]->m_KindId == unit::KIND_ID_MARIO) {
                // Without a jump (hammer) badge or better boots (hammer), the jump (hammer)
                // command needs no list; with the badge switch, when it offers one weapon.
                pouch::PouchData* pouch = pouch::g_PouchData;
                std::string badge;
                wp->m_BattleFlags |= BATTLEFLAG_COMMAND_SHORTCUT_JUMP | BATTLEFLAG_COMMAND_SHORTCUT_HAMMER;
                if (!(wp->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
                    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                        badge = pouch->equipBadges[i];
                        const fld::item::ItemData* item = fld::data::GetItemData(badge.c_str());
                        if (item->kind == fld::item::ITEM_KIND_BADGE_JUMP) {
                            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_JUMP;
                            break;
                        }
                    }
                    if (pouch->bootsLv > 1) {
                        g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_JUMP;
                    }
                } else if (makeSelectWeaponTable(seq::ACTCLASS_JUMP) > 1) {
                    g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_JUMP;
                }
                if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
                    if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_HAMMER)) {
                        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                            badge = pouch->equipBadges[i];
                            const fld::item::ItemData* item = fld::data::GetItemData(badge.c_str());
                            if (item->kind == fld::item::ITEM_KIND_BADGE_HAMMER) {
                                g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_HAMMER;
                                break;
                            }
                        }
                        if (pouch->hammerLv > 1) {
                            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_HAMMER;
                        }
                    }
                } else if (makeSelectWeaponTable(seq::ACTCLASS_HAMMER) > 1) {
                    g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_HAMMER;
                }
            }
            wp = g_BattleWork;
            wp->m_SeqMove++;
            wp->m_SeqAct = BTLSEQ_ACT_START;
            return;
        }
        case BTLSEQ_MOVE_ACT:
            seqAct();
            return;
        case BTLSEQ_MOVE_PHASE_END_CHECK: {
            if (checkConcluded(false)) {
                wp = g_BattleWork;
                wp->m_SeqStage = BATTLE_STAGE_END;
                wp->m_SeqEnd = BTLSEQ_END_START;
                return;
            }
            wp = g_BattleWork;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = wp->m_Units[i];
                if (unit != nullptr) {
                    unit->m_TotalHpDamage = 0;
                    unit->m_Token &= ~unit::UNITTOKEN_ACT;
                }
            }
            wp->m_StatusChangeMsgMask = 0;
            bool end = isPhaseEnd(false);
            wp = g_BattleWork;
            if ((wp->m_BattleFlags & BATTLEFLAG_TURN_RESET) || end) {
                wp->m_Audience->changePhase(wp->m_Phase);
                break;
            }
            wp->m_SeqMove = BTLSEQ_MOVE_SELECT_UNIT;
            continue;
        }
        case 0x500000b: {
            if (wp->m_Audience->checkReactionPerPhase()) {
                return;
            }
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            AudienceWork* audience = g_BattleWork->m_Audience;
            if (audience->m_BaseFlags & AUDIENCE_BASE_FLAG_PUNI_ALL_ESCAPE) {
                audience->m_Event = unit::RunEvent("msg_puni_all_escape", "btlaud_msg_puni_all_escape_with_camera", 0);
                audience->m_BaseFlags &= ~AUDIENCE_BASE_FLAG_PUNI_ALL_ESCAPE;
            }
            break;
        }
        case 0x500000c: {
            AudienceWork* audience = wp->m_Audience;
            if (unit::IsEventRunning(audience->m_Event)) {
                return;
            }
            audience->m_Event = as::ContextHandle();
            BattleStatusChangeMsgAdjust();
            if (BattleStatusChangeMsgMain()) {
                return;
            }
            if (CountElementAPStars(ui::DynamicCast<ui::UIElementAP>(g_BattleWork->m_UIManager->m_UIs[ui::UI_INDEX_ELEMENT_AP].get())) != 0) {
                return;
            }
            g_BattleWork->m_SeqMove++;
            return;
        }
        case 0x500000e:
            wp->m_SeqMove = 0x500000f;
            // fall through
        case 0x500000d:
        case 0x500000f:
            if (CountElementAPStars(ui::DynamicCast<ui::UIElementAP>(g_BattleWork->m_UIManager->m_UIs[ui::UI_INDEX_ELEMENT_AP].get())) == 0) {
                wp = g_BattleWork;
                wp->m_Phase++;
                wp->m_SeqMove = BTLSEQ_MOVE_START;
            }
            return;
        default:
            return;
        }
        g_BattleWork->m_SeqMove++;
    }
}

// 0x71006c3f5c
bool CommandWork::isPhaseEnd(bool kindOneOnly) {
    s32 i = 0;
    if (kindOneOnly) {
        for (; i < UNIT_MAX; i++) {
            BTLUNIT* unit = g_BattleWork->getUnit(g_BattleWork->m_UnitOrder[i]);
            if (unit == nullptr || unit->m_KindId != 1) {
                continue;
            }
            s32 turn, power;
            unit->getStatus(STATUS_DEAD, &turn, &power);
            if (turn != 0 || unit->m_MultiItemState == UNIT_MOVE_STATE_DONE || unit->m_MoveCount <= 0) {
                continue;
            }
            break;
        }
    } else {
        for (; i < UNIT_MAX; i++) {
            BTLUNIT* unit = g_BattleWork->getUnit(g_BattleWork->m_UnitOrder[i]);
            if (unit == nullptr) {
                continue;
            }
            s32 turn, power;
            unit->getStatus(STATUS_DEAD, &turn, &power);
            if (turn != 0 || unit->m_MultiItemState == UNIT_MOVE_STATE_DONE || unit->m_MoveCount <= 0) {
                continue;
            }
            break;
        }
    }
    return i >= UNIT_MAX;
}

// 0x71006c418c
void CommandWork::seqAct() {
    BattleWork* wp = g_BattleWork;
    u32 flags = wp->m_BattleFlags;
    // The countdown of the battle ran out.
    if (!(flags & BATTLEFLAG_NO_TIME_UP) &&
        (pouch::g_PouchData->countDown.flags & (pouch::COUNTDOWN_RUNNING | pouch::COUNTDOWN_ENDED)) ==
            (pouch::COUNTDOWN_RUNNING | pouch::COUNTDOWN_ENDED)) {
        wp->m_SeqStage = BATTLE_STAGE_END;
        wp->m_SeqEnd = BTLSEQ_END_TIME_UP;
        return;
    }
    switch (wp->m_SeqAct) {
    case BTLSEQ_ACT_START: {
        if (wp->m_UIManager->m_EntryStep != -1) {
            return;
        }
        wp->m_BattleFlags = (flags & ~(BATTLEFLAG_FIGHTING_POSE_END | BATTLEFLAG_REACTION_POSE_START)) |
                            BATTLEFLAG_FIGHTING_POSE_END;
        wp->m_BattleFlags2 &= ~BATTLEFLAG2_ACT_END;
        BTLUNIT* unit = GetActUnit();
        wp->m_Audience->refreshVoiceLoops();
        unit->m_SuitoruPoint = 0;
        unit->m_ActWork = 0;
        AudienceWork* audience = g_BattleWork->m_Audience;
        audience->m_BaseFlags &= ~AUDIENCE_BASE_FLAG_ACT_MASK;
        audience->m_ActReactionNum = 0;
        g_BattleWork->m_BattleFlags &= ~BATTLE_FLAG_GUARD;
        ResetGuardInput(g_BattleWork->m_AC);
        if ((unit->m_KindId != unit::KIND_ID_PARTY && unit->m_KindId != unit::KIND_ID_MARIO) ||
            IsStatusStopped(unit)) {
            g_BattleWork->m_SeqAct = 0x6000003;
            return;
        }
        wp = g_BattleWork;
        if ((wp->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) && unit->m_Position.get_x() < -120.0f) {
            unit->m_MoveCount = 0;
            wp->m_SeqAct = 0x600000f;
            return;
        }
        if (unit->m_KindId == unit::KIND_ID_MARIO && (unit->m_Attribute & unit::UNITATTR_Hide)) {
            wp->m_SeqAct = 0x6000004;
            return;
        }
        if (IsVivian(unit->m_Kind) && (g_BattleWork->getMario()->m_Attribute & unit::UNITATTR_Hide)) {
            g_BattleWork->m_SeqAct = 0x6000004;
            return;
        }
        if (unit->m_Status.m_AllergyTurn > 0) {
            g_BattleWork->m_SeqAct = 0x6000005;
            return;
        }
        startCommandInput();
        g_BattleWork->m_SeqAct = 0x6000001;
        return;
    }
    case 0x6000001:
        // Wait for the camera to settle.
        if (wp->m_Camera->m_MoveSpeed.Length() > 0.2f) {
            return;
        }
        g_BattleWork->m_SeqAct = 0x6000002;
        // fall through
    case 0x6000002:
        if (commandInput()) {
            wp = g_BattleWork;
            wp->m_BattleFlags &= ~BATTLEFLAG_COMMAND;
            wp->m_SeqAct = 0x6000006;
        }
        return;
    case 0x6000003: {
        // A unit that cannot be commanded: its own act.
        BTLUNIT* unit = wp->m_Units[static_cast<u32>(wp->m_AttackUnitId)];
        unit->m_AttackEventMode = 1;
        s32 turn, power;
        unit->getStatus(STATUS_FREEZE, &turn, &power);
        if (turn == 0) {
            unit->getStatus(STATUS_STAN, &turn, &power);
            if (turn == 0) {
                unit->getStatus(STATUS_SLEEP, &turn, &power);
                if (turn == 0 && !(unit->m_StatusFlags & unit::STATUSFLAG_TURN)) {
                    unit->m_UnitFlags |= unit::UNITFLAG_Act_ItemNoDisp;
                }
            }
        }
        g_BattleWork->m_SeqAct = 0x6000008;
        return;
    }
    case 0x6000004: {
        // Mario in Vivian's veil: the data event 3.
        BTLUNIT* mario = wp->getMario();
        if (mario->m_MoveCount == 0) {
            mario->m_MoveColorLvTarget = 96.0f;
        }
        BTLUNIT* unit = wp->m_Units[static_cast<u32>(wp->m_AttackUnitId)];
        unit->m_AttackEvent.m_Func = unit::FindUnitData(unit, 3);
        unit->m_AttackEventMode = 0x13;
        wp->m_SeqAct = 0x6000008;
        return;
    }
    case 0x6000005: {
        BTLUNIT* unit = wp->m_Units[static_cast<u32>(wp->m_AttackUnitId)];
        unit->m_AttackEvent.m_Func = unit::FindUnitData(unit, 2);
        unit->m_AttackEventMode = 3;
        wp->m_SeqAct = 0x6000008;
        return;
    }
    case 0x6000006: {
        // An item's weapon with its own sub-script loads it first.
        BTLUNIT* unit = GetActUnit();
        // The attack event holds the weapon's name until then.
        if (unit->m_AttackEvent.m_Func.m_Type == unit::UNITWORK_STRING) {
            data::WEAPON* weapon = data::GetWeapon(unit->m_AttackEvent.m_Func.m_Value.str);
            if (weapon != nullptr && weapon->m_SubScriptFunc != nullptr) {
                unit->m_AttackEvent.m_Func.m_Type = unit::UNITWORK_STRING;
                unit->m_AttackEvent.m_Func.m_Value.str = weapon->m_AttackEvent;
                unit::LoadSubScript(weapon->m_SubScript, weapon->m_SubScriptFunc);
                g_BattleWork->m_SeqAct = 0x6000007;
                return;
            }
        }
        g_BattleWork->m_SeqAct = 0x6000008;
        return;
    }
    case 0x6000007:
        if (unit::g_SubScript.get() != nullptr && !unit::g_SubScript.get()->isLoaded()) {
            return;
        }
        wp->m_SeqAct = 0x6000008;
        return;
    case 0x6000008: {
        BTLUNIT* unit = GetActUnit();
        ui::UIAC* ac = wp->m_UIManager->getUI<ui::UIAC>();
        ac->m_AddAudience = true;
        BattleWork* work = g_BattleWork;
        ResetGuardInput(work->m_AC);
        if (unit->m_KindId == 1) {
            work->m_BattleFlags |= BATTLE_FLAG_GUARD;
            ResetGuardInput(work->m_AC);
        }
        u32 mode = unit->m_AttackEventMode;
        if (!(mode & 1)) {
            work->m_StatusWindowLecture = false;
            work->updateStatusWindow();
            mode = unit->m_AttackEventMode;
        }
        if (!(mode & 0x10) && !(mode & 2)) {
            // Confused or electrified units may act on their own.
            f32 confuseRate = data::GetParamData("CONFUSE_ACT_RATE", 0)->m_Value;
            f32 biribiriRate = data::GetParamData("BIRIBIRI_NOMOVE_RATE", 0)->m_Value;
            s32 turn, power;
            unit->getStatus(STATUS_SLEEP, &turn, &power);
            bool stopped = turn != 0;
            if (!stopped) {
                unit->getStatus(STATUS_STAN, &turn, &power);
                stopped = turn != 0;
            }
            if (!stopped) {
                unit->getStatus(STATUS_FREEZE, &turn, &power);
                stopped = turn != 0;
            }
            if (!stopped) {
                unit->getStatus(STATUS_DEAD, &turn, &power);
                stopped = turn != 0 && !(unit->m_Attribute & unit::UNITATTR_Undead);
            }
            if (!stopped) {
                std::uniform_int_distribution<s32> dist(0, 99);
                if (unit->checkStatus(STATUS_BIRIBIRI) && dist(math::g_RandomEngine) < static_cast<s32>(biribiriRate)) {
                    as::ContextHandle context =
                        unit::RunEvent(unit->m_UnitData->m_ScriptName, unit->m_Id, "btldefaultevt_BiribiriMove", 0);
                    if (context.get() != nullptr) {
                        context->m_BattleUnitId = unit->m_Id;
                        unit->m_AttackEventContext = context;
                    }
                } else {
                    unit->getStatus(STATUS_CONFUSION, &turn, &power);
                    if (turn != 0 && dist(math::g_RandomEngine) < static_cast<s32>(confuseRate)) {
                        unit->m_Token |= unit::UNITTOKEN_CONFUSE_ACT;
                        unit::ReleaseSubScript();
                        if (unit->m_ConfusionEvent.m_Func.m_Type == unit::UNITWORK_STRING) {
                            RunAndKeepEvent(unit, unit->m_AttackEventContext, "attack",
                                            unit->m_ConfusionEvent.m_Func.m_Value.str);
                            unit->m_AttackCount++;
                        }
                    } else if (unit->m_AttackEvent.m_Func.m_Type == unit::UNITWORK_STRING) {
                        RunAndKeepEvent(unit, unit->m_AttackEventContext, "attack",
                                        unit->m_AttackEvent.m_Func.m_Value.str);
                        unit->m_AttackCount++;
                    }
                }
            }
        } else if (unit->m_AttackEvent.m_Func.m_Type == unit::UNITWORK_STRING) {
            RunAndKeepEvent(unit, unit->m_AttackEventContext, "attack", unit->m_AttackEvent.m_Func.m_Value.str);
            unit->m_AttackCount++;
        }
        // The attack event runs: the wait event stops.
        if (unit::IsEventRunning(unit->m_AttackEventContext) && unit::IsEventRunning(unit->m_WaitEventContext)) {
            unit::KillEvent(unit->m_WaitEventContext);
            unit->m_WaitEventContext = as::ContextHandle();
        }
        m_ActWaitTime = 4.0f;
        g_BattleWork->m_SeqAct++;
        return;
    }
    case 0x6000009: {
        if (m_ActWaitTime > 0.0f) {
            m_ActWaitTime -= pouch::g_PouchData->fieldTimeStep;
            if (m_ActWaitTime <= 0.0f) {
                wp->m_BattleFlags2 &= ~(BATTLEFLAG2_STATUS_DISP | BATTLEFLAG2_STATUS_WAIT);
            }
        }
        if (m_ActKind == seq::ACTCLASS_MULTI_ITEM_SELECT && isCommandEventEnd()) {
            // The next item of a Double or Triple Dip.
            g_BattleWork->m_Audience->m_BaseFlags &= ~AUDIENCE_BASE_FLAG_MULTI_ITEM;
            BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(g_BattleWork->m_AttackUnitId)];
            unit->m_DamageWork = 0;
            u32 state = unit->m_MultiItemState - 6;
            if (state < 5) {
                unit->m_MultiItemState = s_NextMultiItemState[state];
            }
            setAttackEvent(unit, this);
            wp = g_BattleWork;
            wp->m_BattleFlags &= ~BATTLEFLAG_COMMAND;
            wp->m_SeqAct = 0x6000006;
            return;
        }
        wp = g_BattleWork;
        bool party;
        if (wp->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
            party = true;
        } else {
            BTLUNIT* unit = wp->getUnit(wp->m_AttackUnitId);
            party = unit != nullptr && (unit->m_KindId | 2) == unit::KIND_ID_PARTY;
        }
        if (!waitAllActiveEvtEndEx(false, party)) {
            return;
        }
        if (g_BattleWork->m_UIManager->getUI<ui::UIMessage>()->isOpen()) {
            return;
        }
        if (CountDispStatusUnits() > 0) {
            g_BattleWork->m_BattleFlags2 |= BATTLEFLAG2_STATUS_DISP | BATTLEFLAG2_STATUS_WAIT;
        }
        g_BattleWork->m_SeqAct++;
    }
        // fall through
    case 0x600000a:
        if (CountDispStatusUnits() > 0) {
            return;
        }
        if (!checkConcluded(false)) {
            BattleStatusChangeMsgAdjust();
        }
        g_BattleWork->m_SeqAct++;
        return;
    case 0x600000b: {
        if (!checkConcluded(false) && BattleStatusChangeMsgMain()) {
            g_BattleWork->m_BattleFlags2 |= BATTLEFLAG2_STATUS_DISP | BATTLEFLAG2_STATUS_WAIT;
            return;
        }
        wp = g_BattleWork;
        wp->m_BattleFlags2 |= BATTLEFLAG2_ACT_END;
        BTLUNIT* unit = wp->getUnit(wp->m_AttackUnitId);
        if (unit != nullptr) {
            unit->m_UnitFlags &= ~unit::UNITFLAG_Act_ItemNoDisp;
            if (unit->m_Token & unit::UNITTOKEN_CHARGE_USED) {
                // The charge is used up.
                unit->setStatus(STATUS_CHARGE, 1, -99);
                unit->m_Token &= ~unit::UNITTOKEN_CHARGE_USED;
                for (s32 i = 0; i < unit::UNIT_PARTS_MAX; i++) {
                    unit::UNITPARTS* parts = unit->m_PartsTable[i];
                    if (parts == nullptr || parts->m_Model.get() == nullptr) {
                        continue;
                    }
                    gfx::models::DefaultObj* obj = parts->m_Model.get()->m_ModelLoads.m_Model->getCurrentObj();
                    if (obj != nullptr) {
                        std::map<u16, gfx::ModelComponent*>::iterator it =
                            obj->m_Components.find(gfx::ChargeComponent::KIND);
                        if (it != obj->m_Components.end()) {
                            gfx::ChargeComponent* charge = static_cast<gfx::ChargeComponent*>(it->second);
                            if (charge != nullptr && charge->m_Enable) {
                                charge->m_Enable = false;
                                if (charge->m_Model != nullptr) {
                                    charge->m_Model->m_DefaultShaderType = static_cast<gfx::ModelShaderType>(0);
                                }
                            }
                        }
                    }
                }
            }
            unit->m_DamageWork = 0;
            switch (unit->m_MultiItemState) {
            case 0:
                break;
            case 3:
            case 4:
            case 5:
                unit->m_MultiItemState = 0;
                goto next;
            case 6:
                unit->m_MultiItemState = 7;
                goto next;
            case 7:
                unit->m_MultiItemState = 8;
                goto next;
            case 8:
            case 10:
                unit->m_MultiItemState = 0;
                break;
            case 9:
                unit->m_MultiItemState = 10;
                goto next;
            default:
                goto next;
            }
            // The act is over: one move less, unless the unit hustles.
            wp = g_BattleWork;
            if (unit->m_StatusFlags & unit::STATUSFLAG_HUSTLE) {
                unit->m_StatusFlags &= ~unit::STATUSFLAG_HUSTLE;
            } else if (!(wp->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) || (unit->m_KindId | 2) != unit::KIND_ID_PARTY ||
                       IsACMasterMoveCounted(wp->m_ACMasterMode)) {
                unit->m_MoveCount--;
            }
            if (wp->m_BattleFlags & BATTLEFLAG_TURN_RESET) {
                unit->m_MoveCount = 0;
            } else if (unit->m_MoveCount > 0) {
                goto next;
            }
            unit->m_MultiItemState = UNIT_MOVE_STATE_DONE;
            if (unit->m_Token & unit::UNITTOKEN_HASTLE_ACT) {
                unit->m_Token &= ~unit::UNITTOKEN_HASTLE_ACT;
            } else {
                unit->m_SlowWaitTurn = 0;
            }
            if (unit->m_Belong == unit::BTL_BELONG_PLAYER && unit->m_MovePhase == seq::BTLSEQ_PHASE_PLAYER) {
                // The party is done: Mario's color goes grey unless he or the partner is held.
                if (!isPhaseEnd(false) && !(g_BattleWork->m_BattleFlags & (BATTLEFLAG_BADGE_SWITCH | BATTLEFLAG_TURN_RESET)) &&
                    !checkConcluded(false)) {
                    BTLUNIT* mario = g_BattleWork->getMario();
                    BTLUNIT* party = mario->canAct() ? nullptr : GetParty();
                    if (mario->canAct() || party == nullptr || party->canAct()) {
                        unit->m_MoveColorLvTarget = 96.0f;
                    }
                }
                if ((isPhaseEnd(false) || (g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET)) && GetParty() != nullptr) {
                    ::ui::hud::StatusHpDefault();
                }
            }
        }
    next:
        g_BattleWork->m_SeqAct++;
        return;
    }
    case 0x600000c:
        if (!waitAllActiveEvtEnd(false)) {
            return;
        }
        if (CountDispStatusUnits() > 0) {
            g_BattleWork->m_BattleFlags2 |= BATTLEFLAG2_STATUS_DISP | BATTLEFLAG2_STATUS_WAIT;
        }
        g_BattleWork->m_SeqAct++;
        // fall through
    case 0x600000d:
        if (CountDispStatusUnits() > 0) {
            return;
        }
        if (!checkConcluded(false)) {
            BattleStatusChangeMsgAdjust();
        }
        wp = g_BattleWork;
        wp->m_BattleFlags2 &= ~BATTLEFLAG2_ACT_END;
        wp->m_SeqAct++;
        return;
    case 0x600000e:
        if (!checkConcluded(false) && BattleStatusChangeMsgMain()) {
            g_BattleWork->m_BattleFlags2 |= BATTLEFLAG2_STATUS_DISP | BATTLEFLAG2_STATUS_WAIT;
            return;
        }
        wp = g_BattleWork;
        wp->m_SeqAct++;
        flags = wp->m_BattleFlags;
        // fall through
    case 0x600000f:
        if (!(flags & (BATTLEFLAG_ESCAPE | BATTLEFLAG_INTERRUPT))) {
            wp->m_StatusWindowLecture = true;
            wp->updateStatusWindow();
        }
        g_BattleWork->consumeReserveItems();
        g_BattleWork->m_Audience->perAct();
        g_BattleWork->m_SeqAct++;
        // fall through
    case 0x6000010: {
        AudienceWork* audience = g_BattleWork->m_Audience;
        if (unit::IsEventRunning(audience->m_Event)) {
            return;
        }
        audience->m_Event = as::ContextHandle();
        if (!checkConcluded(false) && BattleBreakSlot_CheckReaction()) {
            return;
        }
        g_BattleWork->m_SeqAct++;
    }
        // fall through
    case 0x6000011:
        if (!checkConcluded(false) && BattleStatusChangeMsgMain()) {
            return;
        }
        g_BattleWork->m_SeqAct++;
        // fall through
    case 0x6000012: {
        if (!waitAllActiveEvtEnd(false)) {
            return;
        }
        wp = g_BattleWork;
        wp->m_BattleFlags &= ~BATTLE_FLAG_GUARD;
        ResetGuardInput(wp->m_AC);
        // The act-end events of the unit that moved and of the one it attacked last.
        s32 ids[2] = {wp->m_AttackUnitId, wp->m_LectureUnitId};
        for (s32 i = 0; i < 2; i++) {
            BTLUNIT* unit = g_BattleWork->getUnit(ids[i]);
            if (unit == nullptr) {
                continue;
            }
            unit->m_ActEndEventContext = as::ContextHandle();
            if (unit->m_ActEndEvent.m_Func.getInt() == 0) {
                continue;
            }
            as::ContextHandle context = unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id,
                                                           "actEndEvent", unit->m_ActEndEvent.m_Func.m_Value.str, 0);
            if (context.get() != nullptr) {
                unit->m_ActEndEventContext = context;
                context->m_BattleUnitId = unit->m_Id;
                if (unit::IsEventRunning(unit->m_WaitEventContext)) {
                    unit::KillEvent(unit->m_WaitEventContext);
                }
            }
        }
        g_BattleWork->m_SeqAct++;
    }
        // fall through
    case 0x6000013: {
        wp = g_BattleWork;
        s32 ids[2] = {wp->m_AttackUnitId, wp->m_LectureUnitId};
        for (s32 i = 0; i < 2; i++) {
            BTLUNIT* unit = wp->getUnit(ids[i]);
            if (unit == nullptr) {
                continue;
            }
            if (unit::IsEventRunning(unit->m_ActEndEventContext)) {
                return;
            }
            unit->m_ActEndEventContext = as::ContextHandle();
        }
        wp->m_SeqAct++;
    }
        // fall through
    case 0x6000014:
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit != nullptr && unit->m_Belong == unit::BTL_BELONG_MONSTER) {
                s32 turn, power;
                unit->getStatus(STATUS_DEAD, &turn, &power);
            }
        }
        if (waitAllActiveEvtEnd(false)) {
            wp = g_BattleWork;
            wp->m_BattleFlags &= ~BATTLEFLAG_LECTURE_SAC_END;
            wp->m_SeqMove++;
        }
        return;
    }
}

// 0x71006c8e90
static const char* GetPartyIcon(const std::string& kind) {
    // `<=`, as in main: the last turn reads one entry past the table's end (0x71025b32b0).
    for (s32 i = 1; i <= PARTY_COMMAND_NUM; i++) {
        const PartyCommandData& party = s_PartyCommands[i];
        // `==`, not `!=`: main calls libc++'s operator== out of line for the last two entries.
        if (!(party.m_Kind == kind)) {
            continue;
        }
        if (party.m_Kind == "UNITKIND_PARTY_YOSHI") {
            // The Yoshi's icon by its colour. A switch: main's table at 0x7100edd340 is the
            // compiler's lookup table for it (indexed by the i8 colour minus one).
            switch (pouch::g_PouchData->party[pouch::PARTY_YOSHI].color) {
            case 1: return "ICON_ID_BATTLE_YOSHI_RED";
            case 2: return "ICON_ID_BATTLE_YOSHI_BLUE";
            case 3: return "ICON_ID_BATTLE_YOSHI_ORANGE";
            case 4: return "ICON_ID_BATTLE_YOSHI_PINK";
            case 5: return "ICON_ID_BATTLE_YOSHI_BLACK";
            case 6: return "ICON_ID_BATTLE_YOSHI_WHITE";
            default: return "ICON_ID_BATTLE_YOSHI";
            }
        }
        return party.m_Icon;
    }
    return "ICON_ID_NONE";
}

// Mario's plain weapons by the level of his hammer and his boots (0x7100ecc218-0x7100ecc250;
// names invented): "MARIO_WEAPON_NORMAL_HAMMER", "_KAITEN_HAMMER", "_ULTRA_HAMMER",
// "MARIO_WEAPON_NORMAL_JUMP" and on.
extern const char* g_MarioWeaponHammer0;
extern const char* g_MarioWeaponHammer1;
extern const char* g_MarioWeaponHammer2;
extern const char* g_MarioWeaponJump0;
extern const char* g_MarioWeaponJump1;
extern const char* g_MarioWeaponJump2;
extern const char* g_ItemWeaponCookingItem;
extern const char* g_SuperActionWeapons[16];
// The badges that add a hammer move (9, from "ITEM_BADGE_GATSUN_NAGURI") and a jump move (8, from
// "ITEM_BADGE_GATSUN_JUMP") to the menus (0x7100edd2f8, 0x7100edd2b8; names invented).
static const char* const g_HammerBadges[9] = {
    "ITEM_BADGE_GATSUN_NAGURI",
    "ITEM_BADGE_TSURANUKI_NAGURI",
    "ITEM_BADGE_HAMMER_NAGERU",
    "ITEM_BADGE_CONFUSE_HAMMER",
    "ITEM_BADGE_ICE_NAGURI",
    "ITEM_BADGE_FIRE_NAGURI",
    "ITEM_BADGE_JISHIN_HAMMER",
    "ITEM_BADGE_DOKAN_NAGURI",
    "ITEM_BADGE_ULTRA_JISHIN_HAMMER",
};
static const char* const g_JumpBadges[8] = {
    "ITEM_BADGE_GATSUN_JUMP",
    "ITEM_BADGE_TUGITUGI_JUMP",
    "ITEM_BADGE_MINIMINI_FUMI",
    "ITEM_BADGE_NEMURASE_FUMI",
    "ITEM_BADGE_FUNYAFUNYA_JUMP",
    "ITEM_BADGE_TATSUMAKI_JUMP",
    "ITEM_BADGE_RENZOKU_JUMP",
    "ITEM_BADGE_DOKAN_JUMP",
};
// The unit data entries of the weapons a lecture's teacher hands Mario's jump and hammer.
const s32 UNIT_DATA_LECTURE_JUMP_WEAPON = 0x4b;
const s32 UNIT_DATA_LECTURE_HAMMER_WEAPON = 0x4c;

// The icons of Mario's equipment by its level.
static inline const char* GetEquipHammerIcon(s32 lv) {
    return lv == 3 ? "ICON_ID_EQUIP_ULTRA_HAMMER" : lv == 2 ? "ICON_ID_EQUIP_SUPER_HAMMER" : "ICON_ID_EQUIP_HAMMER";
}
static inline const char* GetEquipBootsIcon(s32 lv) {
    return lv == 3 ? "ICON_ID_EQUIP_ULTRA_BOOTS" : lv == 2 ? "ICON_ID_EQUIP_SUPER_BOOTS" : "ICON_ID_EQUIP_BOOTS";
}

// How many of badge `badge` count: the ones equipped, or with the badge switch one when it was
// ever taken.
// FAKE: always_inline, as the game has it inlined at each badge.
__attribute__((always_inline)) static inline s32 CountMenuBadge(const char* badge) {
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        return pouch::g_Switch->getGswf(("GSWF_" + std::string(badge)).c_str()) ? 1 : 0;
    }
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch::g_PouchData->equipBadges[i] == badge) {
            count++;
        }
    }
    return count;
}

// Starts weapon entry `entry` as the plain weapon `weaponId`: no item, not enabled yet.
static inline void SetPlainWeapon(CommandWeapon* entry, const char* weaponId) {
    entry->m_ItemIndex = -1;
    std::strcpy(entry->m_ItemId, "ITEM_NULL");
    entry->m_Weapon = data::GetWeapon(weaponId);
    entry->m_Enable = false;
    entry->m_Disable = 0;
}

// Names weapon entry `entry` after its weapon (its item's name when it has none).
// FAKE: always_inline, as the game has it inlined at each entry.
__attribute__((always_inline)) static inline void SetWeaponName(CommandWeapon* entry) {
    if (entry->m_Weapon->m_MsgName != nullptr) {
        std::strcpy(entry->m_Name, entry->m_Weapon->m_MsgName);
    } else {
        std::strcpy(entry->m_Name, fld::data::GetItemData(entry->m_Weapon->m_ItemId)->labelName);
    }
}

// Fills weapon entry `num` of `weapons` with the move of badge `badge` (the `index`th of its
// table); `num` is reread at each access, as the game's count lives in memory.
// FAKE: always_inline, as the game has it inlined at each badge.
__attribute__((always_inline)) static inline void SetBadgeWeaponAt(CommandWeapon* weapons, s32& num, s32 index, const char* badge) {
    weapons[num].m_ItemIndex = index;
    std::strcpy(weapons[num].m_ItemId, badge);
    weapons[num].m_Weapon = data::GetWeapon(fld::data::GetItemData(badge)->weapon);
    weapons[num].m_Enable = false;
    weapons[num].m_Disable = 0;
    weapons[num].m_Icon = std::strcmp(weapons[num].m_Weapon->m_ItemId, "ITEM_NULL") == 0
                              ? weapons[num].m_Weapon->m_Icon
                              : fld::data::GetItemData(badge)->icon;
    s32 cur = num;
    CommandWeapon* entry = &weapons[cur];
    if (entry->m_Weapon->m_MsgName != nullptr) {
        std::strcpy(entry->m_Name, entry->m_Weapon->m_MsgName);
        num = cur + 1;
    } else {
        std::strcpy(entry->m_Name, fld::data::GetItemData(entry->m_Weapon->m_ItemId)->labelName);
        num++;
    }
}

// The cursor of the menu of kind `kind` (ACTCLASS_* or ACTKIND_*), or null.
static inline CommandCursor* GetMenuCursor(CommandWork* command, BTLUNIT* unit, s32 kind) {
    if (kind == seq::ACTCLASS_HAMMER) return &command->m_Cursors[COMMAND_CURSOR_HAMMER];
    if (kind == seq::ACTCLASS_JUMP) return &command->m_Cursors[COMMAND_CURSOR_JUMP];
    if (kind == seq::ACTCLASS_ITEM) return &command->m_Cursors[COMMAND_CURSOR_ITEM];
    if (kind == seq::ACTCLASS_MULTI_ITEM) return &command->m_Cursors[COMMAND_CURSOR_MULTI_ITEM];
    if (kind == seq::ACTCLASS_SUPER_ACTION) return &command->m_Cursors[COMMAND_CURSOR_SUPER_ACTION];
    if (kind == seq::ACTCLASS_OPERATION)
        return unit->m_KindId == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    if (kind == seq::ACTCLASS_PARTY_TECH) return &command->m_Cursors[COMMAND_CURSOR_PARTY_TECH];
    if (kind == seq::ACTCLASS_CHANGE_PARTY) return &command->m_Cursors[COMMAND_CURSOR_CHANGE_PARTY];
    if (kind == ACTKIND_SPECIAL) return &command->m_Cursors[COMMAND_CURSOR_SPECIAL];
    if (kind == ACTKIND_SELECT_ACT_CLASS)
        return unit->m_KindId == unit::KIND_ID_MARIO ? &command->m_MarioActClass : &command->m_PartyActClass;
    return nullptr;
}

// 0x71006c6df8
s32 CommandWork::makeSelectWeaponTable(s32 kind) {
    BTLUNIT* unit = GetActUnit();
    pouch::PouchData* pouch = pouch::g_PouchData;
    CommandCursor* cursor = GetMenuCursor(this, unit, kind);
    s32 num = 0;
    if (cursor == nullptr) {
        return 0;
    }
    if (kind == seq::ACTCLASS_HAMMER) {
        // The hammers of the level reached.
        if (pouch->hammerLv > 0) {
            m_Weapons[0].m_ItemIndex = -1;
            std::strcpy(m_Weapons[0].m_ItemId, "ITEM_NULL");
            m_Weapons[0].m_Weapon = data::GetWeapon(g_MarioWeaponHammer0);
            m_Weapons[0].m_Enable = false;
            m_Weapons[0].m_Disable = 0;
            m_Weapons[0].m_Icon = GetEquipHammerIcon(pouch::g_PouchData->hammerLv);
            if (m_Weapons[0].m_Weapon->m_MsgName != nullptr) {
                std::strcpy(m_Weapons[0].m_Name, m_Weapons[0].m_Weapon->m_MsgName);
            } else {
                std::strcpy(m_Weapons[0].m_Name, fld::data::GetItemData(m_Weapons[0].m_Weapon->m_ItemId)->labelName);
            }
            BattleWork* wp = g_BattleWork;
            if ((wp->m_BattleFlags & (BATTLEFLAG_LECTURE_HAMMER | BATTLEFLAG_LECTURE_FREE)) &&
                !(wp->m_BattleFlags & BATTLEFLAG_LECTURE_NORMAL_HAMMER) && wp->m_LectureUnitId != -1) {
                // The lecture's teacher hands its own hammer.
                BTLUNIT* teacher = wp->m_Units[static_cast<u32>(wp->m_LectureUnitId)];
                m_Weapons[0].m_Weapon =
                    data::GetWeapon(reinterpret_cast<const char*>(teacher->getData(UNIT_DATA_LECTURE_HAMMER_WEAPON)));
            }
            num = 1;
            if (pouch->hammerLv >= 2) {
                m_Weapons[1].m_ItemIndex = -1;
            std::strcpy(m_Weapons[1].m_ItemId, "ITEM_NULL");
            m_Weapons[1].m_Weapon = data::GetWeapon(g_MarioWeaponHammer1);
            m_Weapons[1].m_Enable = false;
            m_Weapons[1].m_Disable = 0;
                m_Weapons[1].m_Icon = GetEquipHammerIcon(pouch::g_PouchData->hammerLv);
                if (m_Weapons[1].m_Weapon->m_MsgName != nullptr) {
                std::strcpy(m_Weapons[1].m_Name, m_Weapons[1].m_Weapon->m_MsgName);
            } else {
                std::strcpy(m_Weapons[1].m_Name, fld::data::GetItemData(m_Weapons[1].m_Weapon->m_ItemId)->labelName);
            }
                num = 2;
                if (pouch->hammerLv >= 3) {
                    m_Weapons[2].m_ItemIndex = -1;
            std::strcpy(m_Weapons[2].m_ItemId, "ITEM_NULL");
            m_Weapons[2].m_Weapon = data::GetWeapon(g_MarioWeaponHammer2);
            m_Weapons[2].m_Enable = false;
            m_Weapons[2].m_Disable = 0;
                    m_Weapons[2].m_Icon = GetEquipHammerIcon(pouch::g_PouchData->hammerLv);
                    if (m_Weapons[2].m_Weapon->m_MsgName != nullptr) {
                std::strcpy(m_Weapons[2].m_Name, m_Weapons[2].m_Weapon->m_MsgName);
            } else {
                std::strcpy(m_Weapons[2].m_Name, fld::data::GetItemData(m_Weapons[2].m_Weapon->m_ItemId)->labelName);
            }
                    num = 3;
                }
            }
        }
        // The moves of the hammer badges.
        for (s32 i = 0; i < 9; i++) {
            const char* badge = g_HammerBadges[i];
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                if (!pouch::g_Switch->getGswf(("GSWF_" + std::string(badge)).c_str())) {
                    continue;
                }
            } else {
                s32 count = 0;
                pouch::PouchData* badgePouch = pouch::g_PouchData;
                for (s32 j = 0; j < pouch::BADGE_COUNT; j++) {
                    if (badgePouch->equipBadges[j] == badge) {
                        count++;
                    }
                }
                if (count <= 0) {
                    continue;
                }
            }
            m_Weapons[num].m_ItemIndex = i;
            std::strcpy(m_Weapons[num].m_ItemId, badge);
            m_Weapons[num].m_Weapon = data::GetWeapon(fld::data::GetItemData(badge)->weapon);
            m_Weapons[num].m_Enable = false;
            m_Weapons[num].m_Disable = 0;
            if (std::strcmp(m_Weapons[num].m_Weapon->m_ItemId, "ITEM_NULL") == 0) {
                m_Weapons[num].m_Icon = m_Weapons[num].m_Weapon->m_Icon;
            } else {
                m_Weapons[num].m_Icon = fld::data::GetItemData(badge)->icon;
            }
            s32 cur = num;
            CommandWeapon* entry = &m_Weapons[cur];
            if (entry->m_Weapon->m_MsgName != nullptr) {
                std::strcpy(entry->m_Name, entry->m_Weapon->m_MsgName);
                num = cur + 1;
            } else {
                std::strcpy(entry->m_Name, fld::data::GetItemData(entry->m_Weapon->m_ItemId)->labelName);
                num++;
            }
        }
    } else if (kind == seq::ACTCLASS_JUMP) {
        if (pouch->bootsLv > 0) {
            m_Weapons[0].m_ItemIndex = -1;
            std::strcpy(m_Weapons[0].m_ItemId, "ITEM_NULL");
            m_Weapons[0].m_Weapon = data::GetWeapon(g_MarioWeaponJump0);
            m_Weapons[0].m_Enable = false;
            m_Weapons[0].m_Disable = 0;
            m_Weapons[0].m_Icon = GetEquipBootsIcon(pouch::g_PouchData->bootsLv);
            if (m_Weapons[0].m_Weapon->m_MsgName != nullptr) {
                std::strcpy(m_Weapons[0].m_Name, m_Weapons[0].m_Weapon->m_MsgName);
            } else {
                std::strcpy(m_Weapons[0].m_Name, fld::data::GetItemData(m_Weapons[0].m_Weapon->m_ItemId)->labelName);
            }
            BattleWork* wp = g_BattleWork;
            if ((wp->m_BattleFlags & (BATTLEFLAG_LECTURE_JUMP | BATTLEFLAG_LECTURE_FREE)) &&
                wp->m_LectureUnitId != -1) {
                BTLUNIT* teacher = wp->m_Units[static_cast<u32>(wp->m_LectureUnitId)];
                m_Weapons[0].m_Weapon =
                    data::GetWeapon(reinterpret_cast<const char*>(teacher->getData(UNIT_DATA_LECTURE_JUMP_WEAPON)));
            }
            num = 1;
            if (pouch->bootsLv >= 2) {
                m_Weapons[1].m_ItemIndex = -1;
            std::strcpy(m_Weapons[1].m_ItemId, "ITEM_NULL");
            m_Weapons[1].m_Weapon = data::GetWeapon(g_MarioWeaponJump1);
            m_Weapons[1].m_Enable = false;
            m_Weapons[1].m_Disable = 0;
                m_Weapons[1].m_Icon = GetEquipBootsIcon(pouch::g_PouchData->bootsLv);
                if (m_Weapons[1].m_Weapon->m_MsgName != nullptr) {
                std::strcpy(m_Weapons[1].m_Name, m_Weapons[1].m_Weapon->m_MsgName);
            } else {
                std::strcpy(m_Weapons[1].m_Name, fld::data::GetItemData(m_Weapons[1].m_Weapon->m_ItemId)->labelName);
            }
                num = 2;
                if (pouch->bootsLv >= 3) {
                    m_Weapons[2].m_ItemIndex = -1;
            std::strcpy(m_Weapons[2].m_ItemId, "ITEM_NULL");
            m_Weapons[2].m_Weapon = data::GetWeapon(g_MarioWeaponJump2);
            m_Weapons[2].m_Enable = false;
            m_Weapons[2].m_Disable = 0;
                    m_Weapons[2].m_Icon = GetEquipBootsIcon(pouch::g_PouchData->bootsLv);
                    if (m_Weapons[2].m_Weapon->m_MsgName != nullptr) {
                std::strcpy(m_Weapons[2].m_Name, m_Weapons[2].m_Weapon->m_MsgName);
            } else {
                std::strcpy(m_Weapons[2].m_Name, fld::data::GetItemData(m_Weapons[2].m_Weapon->m_ItemId)->labelName);
            }
                    num = 3;
                }
            }
        }
        for (s32 i = 0; i < 8; i++) {
            const char* badge = g_JumpBadges[i];
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                if (!pouch::g_Switch->getGswf(("GSWF_" + std::string(badge)).c_str())) {
                    continue;
                }
            } else {
                s32 count = 0;
                pouch::PouchData* badgePouch = pouch::g_PouchData;
                for (s32 j = 0; j < pouch::BADGE_COUNT; j++) {
                    if (badgePouch->equipBadges[j] == badge) {
                        count++;
                    }
                }
                if (count <= 0) {
                    continue;
                }
            }
            m_Weapons[num].m_ItemIndex = i;
            std::strcpy(m_Weapons[num].m_ItemId, badge);
            m_Weapons[num].m_Weapon = data::GetWeapon(fld::data::GetItemData(badge)->weapon);
            m_Weapons[num].m_Enable = false;
            m_Weapons[num].m_Disable = 0;
            if (std::strcmp(m_Weapons[num].m_Weapon->m_ItemId, "ITEM_NULL") == 0) {
                m_Weapons[num].m_Icon = m_Weapons[num].m_Weapon->m_Icon;
            } else {
                m_Weapons[num].m_Icon = fld::data::GetItemData(badge)->icon;
            }
            s32 cur = num;
            CommandWeapon* entry = &m_Weapons[cur];
            if (entry->m_Weapon->m_MsgName != nullptr) {
                std::strcpy(entry->m_Name, entry->m_Weapon->m_MsgName);
                num = cur + 1;
            } else {
                std::strcpy(entry->m_Name, fld::data::GetItemData(entry->m_Weapon->m_ItemId)->labelName);
                num++;
            }
        }
    }
    if (kind == seq::ACTCLASS_PARTY_TECH) {
        const data::BATTLEDATA* entry = unit->m_DataTable;
        while (entry->m_Index != 1) {
            entry++;
        }
        auto makeWeaponTable = reinterpret_cast<void (*)(CommandWork*, s32*)>(entry->m_Data.getPointer());
        makeWeaponTable(this, &num);
    } else if (kind == seq::ACTCLASS_ITEM) {
        for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
            const char* itemId = pouch->haveItems[i].c_str();
            const fld::item::ItemData* itemData = fld::data::GetItemData(itemId);
            if (itemId != nullptr && std::strcmp(itemId, "ITEM_NULL") != 0 && itemData->statBattle) {
                m_Weapons[num].m_ItemIndex = i;
                std::strcpy(m_Weapons[num].m_ItemId, itemId);
                m_Weapons[num].m_Weapon = data::GetWeapon(fld::data::GetItemData(itemId)->weapon);
                m_Weapons[num].m_Enable = false;
                m_Weapons[num].m_Disable = 0;
                if (m_Weapons[num].m_Weapon == nullptr) {
                    m_Weapons[num].m_Weapon = data::GetWeapon(g_ItemWeaponCookingItem);
                    std::strcpy(m_Weapons[num].m_Name, fld::data::GetItemData(itemId)->labelName);
                    m_Weapons[num].m_Icon = fld::data::GetItemData(itemId)->icon;
                    num++;
                } else {
                    m_Weapons[num].m_Icon = fld::data::GetItemData(itemId)->icon;
                    s32 cur = num;
                    CommandWeapon* entry = &m_Weapons[cur];
                    if (entry->m_Weapon->m_MsgName != nullptr) {
                        std::strcpy(entry->m_Name, entry->m_Weapon->m_MsgName);
                        num = cur + 1;
                    } else {
                        std::strcpy(entry->m_Name, fld::data::GetItemData(entry->m_Weapon->m_ItemId)->labelName);
                        num++;
                    }
                }
                if (num > 20) {
                    break;
                }
            }
        }
        if (num == 0) {
            m_Weapons[0].m_ItemIndex = -1;
            std::strcpy(m_Weapons[0].m_ItemId, "ITEM_NULL");
            m_Weapons[num].m_Weapon = data::GetWeapon("OTHER_WEAPON_DUMMY_NOITEM");
            m_Weapons[num].m_Enable = false;
            m_Weapons[num].m_Icon = "ICON_ID_BATTLE_NONE";
            m_Weapons[num].m_Disable = 0;
            s32 cur = num;
            CommandWeapon* entry = &m_Weapons[cur];
            if (entry->m_Weapon->m_MsgName != nullptr) {
                std::strcpy(entry->m_Name, entry->m_Weapon->m_MsgName);
                num = cur + 1;
            } else {
                std::strcpy(entry->m_Name, fld::data::GetItemData(entry->m_Weapon->m_ItemId)->labelName);
                num++;
            }
        }
    } else if (kind == seq::ACTCLASS_SUPER_ACTION) {
        u16 stones = pouch->starStones;
        for (s32 i = 0; i < 16; i++) {
            if (((stones >> i) & 1) != 0 && g_SuperActionWeapons[i] != nullptr) {
                m_Weapons[num].m_ItemIndex = -1;
                std::strcpy(m_Weapons[num].m_ItemId, "ITEM_NULL");
                m_Weapons[num].m_Weapon = data::GetWeapon(g_SuperActionWeapons[i]);
                m_Weapons[num].m_Enable = false;
                m_Weapons[num].m_Icon = data::GetWeapon(g_SuperActionWeapons[i])->m_Icon;
                m_Weapons[num].m_Disable = 0;
                if (m_Weapons[num].m_Weapon->m_MsgName != nullptr) {
                    std::strcpy(m_Weapons[num].m_Name, m_Weapons[num].m_Weapon->m_MsgName);
                    num++;
                } else {
                    std::strcpy(m_Weapons[num].m_Name, fld::data::GetItemData(m_Weapons[num].m_Weapon->m_ItemId)->labelName);
                    num++;
                }
                if (num > 20) {
                    break;
                }
            }
        }
    }
    if (num <= 0) {
        return 0;
    }
    cursor->m_Num = num;
    if (cursor->m_Index >= num) {
        cursor->m_Index = num - 1;
    }
    if (cursor->m_Top > 0 && num < cursor->m_Top + 6) {
        u32 rem = static_cast<u32>(cursor->m_Top - 1);
        u32 sub = static_cast<u32>(cursor->m_Top - num + 5);
        cursor->m_Top = rem < sub ? 0 : static_cast<s32>(rem - sub);
    }
    updateSelectWeaponTable(kind);
    return num;
}

// The player's Mario, or null.
static inline BTLUNIT* FindPlayerMario(BattleWork* work = g_BattleWork) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = work->m_Units[i];
        if (unit != nullptr && unit->m_KindId == unit::KIND_ID_MARIO && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

// The player's partner out now (not a stand-in), or null.
static inline BTLUNIT* FindPlayerParty(BattleWork* work = g_BattleWork) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = work->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == unit::KIND_ID_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

// Whether `unit` can pay for `weapon` now: the FP (Mario's for the partner) and the star power.
static inline bool CanPayWeapon(BTLUNIT* unit, data::WEAPON* weapon) {
    BTLUNIT* payer = unit->m_KindId == unit::KIND_ID_PARTY ? FindPlayerMario() : unit;
    if (payer->m_Fp < (s32)unit->getWeaponCost(weapon)) {
        return false;
    }
    s32 ap = pouch::g_PouchData->ap;
    return weapon->m_SpCost * 100 <= ap;
}

// 0x71006c8298
void CommandWork::makeOperationTable() {
    BTLUNIT* act = g_BattleWork->m_Units[static_cast<u32>(g_BattleWork->m_AttackUnitId)];
    BattleSetData* setData = g_BattleWork->m_FieldBattleInfo->m_SetData;
    pouch::PouchData* pouch = pouch::g_PouchData;
    CommandCursor* cursor = act->m_KindId != unit::KIND_ID_MARIO ? &m_PartyOperation : &m_MarioOperation;
    u32 num = 0;
    if (makePartyTable() >= 2) {
        // The partner change, when there is a partner to change to.
        CommandOperation* entry = &m_Operations[0];
        entry->m_Kind = seq::ACT_OPERATION_CHANGE;
        entry->m_Enable = act->m_Status.m_OverTurnCount == 0;
        entry->m_Disable = entry->m_Enable ? 0 : OPERATION_DISABLE_NOW;
        std::strcpy(entry->m_Name, "btl_cmd_op_chg_party");
        BTLUNIT* party = act;
        if (act->m_KindId != unit::KIND_ID_PARTY) {
            BattleWork* work = g_BattleWork;
            party = act->m_KindId == unit::KIND_ID_MARIO ? FindPlayerParty(work) : FindPlayerMario(work);
        }
        entry->m_Icon = GetPartyIcon(party->m_Kind);
        entry->m_Help = "btl_hlp_cmd_operation_changeparty";
        if (act->m_Attribute & unit::UNITATTR_Hide) {
            entry->m_Enable = false;
            entry->m_Disable = OPERATION_DISABLE_NOW;
        }
        if (setData->m_Flags & BATTLESET_FLAG_NO_CHANGE_PARTY) {
            entry->m_Enable = false;
            entry->m_Disable = OPERATION_DISABLE_NOW;
        }
        num = 1;
        entry->m_Cost = 0;
    }
    if (pouch->starStones != 0) {
        // The appeal, once a crystal star is in hand.
        CommandOperation* entry = &m_Operations[num];
        entry->m_Kind = seq::ACT_OPERATION_APPEAL;
        entry->m_Enable = true;
        entry->m_Icon = "ICON_ID_BATTLE_APPEAL";
        std::strcpy(entry->m_Name, "btl_cmd_op_appeal");
        entry->m_Disable = 0;
        entry->m_Cost = 0;
        num++;
        entry->m_Help = "btl_hlp_cmd_operation_appeal";
    }
    if (act->m_BadgeCharge != 0) {
        data::WEAPON* weapon =
            data::GetWeapon(act->m_KindId == unit::KIND_ID_MARIO ? g_WeaponNormalCharge : g_WeaponNormalChargeP);
        CommandOperation* entry = &m_Operations[num];
        entry->m_Kind = seq::ACT_OPERATION_CHARGE;
        entry->m_Enable = CanPayWeapon(act, weapon);
        entry->m_Cost = act->getWeaponCost(weapon);
        entry->m_Disable = !entry->m_Enable;
        std::strcpy(entry->m_Name, weapon->m_MsgName);
        entry->m_Icon = "ICON_ID_BATTLE_CHARGE";
        entry->m_Help = weapon->m_MsgExplain;
        if (act->m_Attribute & unit::UNITATTR_Hide) {
            entry->m_Enable = false;
            entry->m_Disable = OPERATION_DISABLE_NOW;
        }
        num++;
    }
    if (act->m_BadgeSuperCharge != 0) {
        data::WEAPON* weapon =
            data::GetWeapon(act->m_KindId == unit::KIND_ID_MARIO ? g_WeaponSuperCharge : g_WeaponSuperChargeP);
        CommandOperation* entry = &m_Operations[num];
        entry->m_Kind = seq::ACT_OPERATION_SUPER_CHARGE;
        entry->m_Enable = CanPayWeapon(act, weapon);
        entry->m_Cost = act->getWeaponCost(weapon);
        entry->m_Disable = !entry->m_Enable;
        std::strcpy(entry->m_Name, weapon->m_MsgName);
        entry->m_Icon = "ICON_ID_BATTLE_S_CHARGE";
        entry->m_Help = weapon->m_MsgExplain;
        if (act->m_Attribute & unit::UNITATTR_Hide) {
            entry->m_Enable = false;
            entry->m_Disable = OPERATION_DISABLE_NOW;
        }
        num++;
    }
    // The defence, always there.
    CommandOperation* defend = &m_Operations[num];
    defend->m_Kind = seq::ACT_OPERATION_DEFEND;
    defend->m_Enable = true;
    std::strcpy(defend->m_Name, "btl_cmd_op_defend");
    defend->m_Disable = 0;
    defend->m_Icon = "ICON_ID_BATTLE_DEFENSE";
    defend->m_Cost = 0;
    defend->m_Help = "btl_hlp_cmd_operation_defend";
    if (act->m_Attribute & unit::UNITATTR_Hide) {
        defend->m_Enable = false;
        defend->m_Disable = OPERATION_DISABLE_NOW;
    }
    // The escape, last: not while asleep, stopped, frozen or knocked out.
    u32 last = num + 1;
    CommandOperation* escape = &m_Operations[last];
    escape->m_Kind = seq::ACT_OPERATION_ESCAPE;
    const unit::UnitStatus& status = act->m_Status;
    bool enable = status.m_SleepTurn == 0 && status.m_StopTurn == 0 && status.m_FreezeTurn == 0 &&
                  status.m_KoTurn == 0 && !(act->m_StatusFlags & unit::STATUSFLAG_TURN);
    escape->m_Enable = enable;
    std::strcpy(escape->m_Name, "btl_cmd_op_escape");
    escape->m_Cost = 0;
    escape->m_Icon = "ICON_ID_BATTLE_NIGERU";
    escape->m_Help = "btl_hlp_cmd_operation_escape";
    escape->m_Disable = !enable;
    if (act->m_Attribute & unit::UNITATTR_Hide) {
        escape->m_Enable = false;
        escape->m_Disable = OPERATION_DISABLE_NOW;
    }
    if (g_BattleWork->m_FieldBattleInfo->m_SetData->m_Flags & BATTLESET_FLAG_NO_ESCAPE) {
        escape->m_Enable = false;
        escape->m_Disable = OPERATION_DISABLE_NOW;
    }
    cursor->m_Num = num + 2;
    if (cursor->m_Index >= static_cast<s32>(num + 2)) {
        cursor->m_Index = last;
    }
}

// The other of Mario and the partner of `act` (looked up anew at each call).
static inline BTLUNIT* OtherPlayer(BTLUNIT* act) {
    return act->m_KindId == unit::KIND_ID_MARIO ? FindPlayerParty() : FindPlayerMario();
}

// As OtherPlayer, for a unit known to be there: the walk has no end test.
static inline BTLUNIT* OtherPlayerUnchecked(BTLUNIT* act) {
    BTLUNIT** units = g_BattleWork->m_Units;
    if (act->m_KindId == unit::KIND_ID_MARIO) {
        for (s32 i = 0;; i++) {
            BTLUNIT* unit = units[i];
            if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
                unit->m_KindId == unit::KIND_ID_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
                return unit;
            }
        }
    }
    for (s32 i = 0;; i++) {
        BTLUNIT* unit = units[i];
        if (unit != nullptr && unit->m_KindId == unit::KIND_ID_MARIO && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            return unit;
        }
    }
}

// 0x71006c8918
s32 CommandWork::makePartyTable() {
    BTLUNIT* act = GetActUnit();
    // The other of Mario and the partner.
    BTLUNIT* other = OtherPlayer(act);
    if (other == nullptr) {
        return 0;
    }
    s32 num = 0;
    s32 select = 0;
    for (s32 i = 0; i < PARTY_COMMAND_NUM; i++) {
        std::string kind = s_PartyCommands[i].m_Kind;
        if (kind == "UNITKIND_NULL") {
            continue;
        }
        s32 id = g_BattleWork->getPartyId(kind);
        const pouch::PouchParty& party = pouch::g_PouchData->party[id];
        if (!party.joined) {
            continue;
        }
        CommandParty& entry = m_ChangeParty[num];
        entry.m_Kind = kind;
        entry.m_Enable = true;
        entry.m_Name = kind == "UNITKIND_PARTY_YOSHI" ? pouch::g_PouchData->getYoshiName() : s_PartyCommands[i].m_Command;
        entry.m_Icon = GetPartyIcon(kind);
        entry.m_Help = s_PartyCommands[i].m_Help;
        entry.m_Cost = party.hp;
        entry.m_Count = party.maxHp;
        if (act->m_Kind == kind || OtherPlayerUnchecked(act)->m_Kind == kind) {
            // Out now: it cannot be chosen, the list shows its unit's HP and starts on it.
            entry.m_Enable = false;
            select = num;
            if (act->m_Kind == kind) {
                entry.m_Cost = act->m_Hp;
            } else {
                entry.m_Cost = other->m_Hp;
            }
        } else if (party.hp < 1) {
            entry.m_Enable = false;
        }
        if (party.away) {
            entry.m_Enable = false;
        }
        num++;
    }
    m_Cursors[COMMAND_CURSOR_CHANGE_PARTY].m_Num = num;
    m_Cursors[COMMAND_CURSOR_CHANGE_PARTY].m_Index = select;
    return num;
}

// FAKE: always_inline (docs/FAKES.md): main inlines the target count into updateSelectWeaponTable and keeps the
// function for its other callers.
__attribute__((always_inline)) static inline s32 CountWeaponTargets(BTLUNIT* unit, data::WEAPON* weapon) {
    if (weapon == nullptr || weapon->m_AttackEvent == nullptr || strcmp(weapon->m_AttackEvent, "NULL") == 0) {
        return 0;
    }
    // The partner pays with Mario's FP.
    BTLUNIT* payer = unit->m_KindId == unit::KIND_ID_PARTY ? g_BattleWork->getMario() : unit;
    if (payer->m_Fp < unit->getWeaponCost(weapon) || pouch::g_PouchData->ap < weapon->m_SpCost * 100) {
        return -1;
    }
    s32 belong = unit->m_Belong;
    switch (belong) {
    case unit::BTL_BELONG_PLAYER:
        belong = unit::BTL_BELONG_MONSTER;
        break;
    case unit::BTL_BELONG_MONSTER:
        belong = unit::BTL_BELONG_PLAYER;
        break;
    default:
        break;
    }
    WeaponTargetWork work;
    memset(&work, 0, sizeof(work));
    // Everything is read before the work is filled in.
    s32 attackUnitId = unit->m_Id;
    s32 targetBelong = static_cast<s8>(belong);
    u32 targetFlags = weapon->m_TargetFlags;
    u32 attackFlags = weapon->m_AttackFlags;
    s32 face = g_BattleWork->m_Alliances[belong].m_FaceDirection;
    work.m_AttackUnitId = attackUnitId;
    work.m_Weapon = weapon;
    s32 dir = static_cast<s8>(-face);
    work.m_TargetBelong = targetBelong;
    work.m_TargetFlags = targetFlags;
    work.m_AttackFlags = attackFlags;
    work.m_Dir = dir;
    // A confused unit aims at the other side.
    if (g_BattleWork->m_Units[static_cast<u32>(work.m_AttackUnitId)]->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
        u32 side = work.m_TargetFlags & WEAPON_TARGET_FLAG_SIDE_MASK;
        if (side == WEAPON_TARGET_FLAG_SIDE_OWN) {
            work.m_TargetFlags = (work.m_TargetFlags & ~WEAPON_TARGET_FLAG_SIDE_MASK) | WEAPON_TARGET_FLAG_SIDE_OTHER;
        } else if (side == WEAPON_TARGET_FLAG_SIDE_OTHER) {
            work.m_TargetFlags = (work.m_TargetFlags & ~WEAPON_TARGET_FLAG_SIDE_MASK) | WEAPON_TARGET_FLAG_SIDE_OWN;
        }
    }
    SamplingEnemy(&work);
    return work.m_TargetCount;
}

// 0x71006c79fc
s32 CommandWork::checkWeaponTargetNum(BTLUNIT* unit, data::WEAPON* weapon) { return CountWeaponTargets(unit, weapon); }

// Starts ring entry `item` for class `kind` (ACTCLASS_*), enabled; the caller copies its button layout
// and sets its icon after (main reads the jump and hammer levels after the layout copy).
static inline void SetRingItem(CommandRingItem* item, s32 kind) {
    item->m_Kind = kind;
    item->m_Enable = true;
    item->m_Disable = 0;
}

// The icons of the jump and the hammer by their level (PouchData::bootsLv, hammerLv).
static inline const char* GetJumpIcon(s32 lv) {
    return lv == 1 ? "ICON_ID_BATTLE_JUMP" : lv == 2 ? "ICON_ID_BATTLE_JUMP_LV2" : "ICON_ID_BATTLE_JUMP_LV3";
}
static inline const char* GetHammerIcon(s32 lv) {
    return lv == 1 ? "ICON_ID_BATTLE_HAMMER" : lv == 2 ? "ICON_ID_BATTLE_HAMMER_LV2" : "ICON_ID_BATTLE_HAMMER_LV3";
}

// BattleWork::m_ACMasterSelectAction: the classes the action command master mode offers.
const u32 ACMASTER_SELECT_HAMMER = 1;
const u32 ACMASTER_SELECT_JUMP = 2;
const u32 ACMASTER_SELECT_SUPER_ACTION = 4;
const u32 ACMASTER_SELECT_PARTY_TECH = 8;
const u32 ACMASTER_SELECT_GUARD = 0x10;
const u32 ACMASTER_SELECT_SUPER_GUARD = 0x20;
// BTLUNIT::m_Attribute bit and BattleWork::m_BattleFlags bits that keep the special moves off
// (meaning not traced).
const u32 UNIT_ATTRIBUTE_NO_SUPER_ACTION = 0x10;
const u32 BATTLEFLAG_NO_SUPER_ACTION_MASK = 0x1b8000;

// CommandRingItem::m_Disable: the unit cannot do it now; the jump's and the hammer's shortcut
// has no target.
const s32 RING_DISABLE_NOW = 3;
const s32 RING_DISABLE_NO_JUMP_TARGET = 4;
const s32 RING_DISABLE_NO_HAMMER_TARGET = 5;
// The lectures that keep each class of the ring off (BATTLEFLAG_LECTURE_*).
const u32 BATTLEFLAG_LECTURE_NO_JUMP =
    BATTLEFLAG_LECTURE_ATTACK_AUDIENCE | BATTLEFLAG_LECTURE_HAMMER | BATTLEFLAG_LECTURE_SAC;
const u32 BATTLEFLAG_LECTURE_NO_HAMMER =
    BATTLEFLAG_LECTURE_ATTACK_AUDIENCE | BATTLEFLAG_LECTURE_JUMP | BATTLEFLAG_LECTURE_SAC;
const u32 BATTLEFLAG_LECTURE_NO_PARTY_TECH = BATTLEFLAG_LECTURE_ATTACK_AUDIENCE | BATTLEFLAG_LECTURE_SAC;
const u32 BATTLEFLAG_LECTURE_ALL = BATTLEFLAG_LECTURE_ATTACK_AUDIENCE | BATTLEFLAG_LECTURE_JUMP |
                                   BATTLEFLAG_LECTURE_HAMMER | BATTLEFLAG_LECTURE_SAC | BATTLEFLAG_LECTURE_FREE |
                                   BATTLEFLAG_LECTURE_ETERNAL;
const u32 BATTLEFLAG_LECTURE_NO_END = BATTLEFLAG_LECTURE_ATTACK_AUDIENCE | BATTLEFLAG_LECTURE_ETERNAL;

// Turns ring entry `item` off for reason `disable`.
static inline void DisableRingItem(CommandRingItem* item, s32 disable) {
    item->m_Enable = false;
    item->m_Disable = disable;
}

// 0x71006c5b1c
// Each item's flags are written enable, kind, disable: main stores them disable first (the
// pre-indexed m_Disable store), the order the back end gives this source.
// Stays U (2284 bytes): CountWeaponTargets' target side is spilled once after its if-chain in main
// (once per arm here), and two registers are exchanged in the operations' item.
void CommandWork::makeActClassTable() {
    BTLUNIT* unit = GetActUnit();
    pouch::PouchData* pouch = pouch::g_PouchData;
    BattleSetData* setData = g_BattleWork->m_FieldBattleInfo->m_SetData;
    CommandCursor* cursor = unit->m_KindId == unit::KIND_ID_MARIO ? &m_MarioActClass : &m_PartyActClass;
    s32 num = 0;
    if (unit->m_KindId == unit::KIND_ID_MARIO) {
        // The jump.
        CommandRingItem* item = &m_Ring[0];
        item->m_Enable = true;
        item->m_Kind = seq::ACTCLASS_JUMP;
        item->m_Disable = 0;
        if (unit->m_Attribute & unit::UNITATTR_Hide) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (pouch->bootsLv < 1) {
            item->m_Enable = false;
        }
        if (unit->m_BadgeHammerOnly != 0) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_MarioJumpDisableTurn > 0) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (setData->m_Flags & BATTLESET_FLAG_NO_JUMP) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_NO_JUMP) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND_SHORTCUT_JUMP) {
            // The shortcut takes the first jump at once: it needs a target.
            makeSelectWeaponTable(seq::ACTCLASS_JUMP);
            if (CountWeaponTargets(unit, m_Weapons[0].m_Weapon) < 1) {
                DisableRingItem(item, RING_DISABLE_NO_JUMP_TARGET);
            }
        }
        strcpy(item->m_Layout, "Battle_Btn_Main_01");
        item->m_Icon = GetJumpIcon(pouch->bootsLv);
        num = 1;
    }
    if (unit->m_KindId == unit::KIND_ID_PARTY) {
        // The partner's moves.
        CommandRingItem* item = &m_Ring[num];
        item->m_Kind = seq::ACTCLASS_PARTY_TECH;
        item->m_Enable = unit->m_Status.m_OverTurnCount == 0;
        item->m_Disable = item->m_Enable ? 0 : RING_DISABLE_NOW;
        if (unit->m_SkillDisableTurn != 0) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_NO_PARTY_TECH) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        strcpy(item->m_Layout, "Battle_Btn_Main_06");
        item->m_Icon = "ICON_ID_BATTLE_WAZA";
        num++;
    }
    if (unit->m_KindId == unit::KIND_ID_MARIO && pouch->hammerLv > 0) {
        // The hammer.
        CommandRingItem* item = &m_Ring[num];
        item->m_Enable = true;
        item->m_Kind = seq::ACTCLASS_HAMMER;
        item->m_Disable = 0;
        if (unit->m_Attribute & unit::UNITATTR_Hide) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (pouch->hammerLv < 1) {
            item->m_Enable = false;
        }
        if (unit->m_BadgeJumpOnly != 0) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_MarioHammerDisableTurn > 0) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (setData->m_Flags & BATTLESET_FLAG_NO_HAMMER) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_NO_HAMMER) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND_SHORTCUT_HAMMER) {
            makeSelectWeaponTable(seq::ACTCLASS_HAMMER);
            if (CountWeaponTargets(unit, m_Weapons[0].m_Weapon) < 1) {
                DisableRingItem(item, RING_DISABLE_NO_HAMMER_TARGET);
            }
        }
        strcpy(item->m_Layout, "Battle_Btn_Main_02");
        item->m_Icon = GetHammerIcon(pouch->hammerLv);
        num++;
    }
    if (unit->m_KindId == unit::KIND_ID_MARIO || unit->m_KindId == unit::KIND_ID_PARTY) {
        // The items.
        CommandRingItem* item = &m_Ring[num];
        item->m_Kind = seq::ACTCLASS_ITEM;
        item->m_Enable = unit->m_Status.m_OverTurnCount == 0;
        item->m_Disable = item->m_Enable ? 0 : RING_DISABLE_NOW;
        if (unit->m_KindId == unit::KIND_ID_MARIO ? g_BattleWork->m_MarioItemDisableTurn > 0 : unit->m_ItemDisableTurn != 0) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_ALL) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        strcpy(item->m_Layout, "Battle_Btn_Main_03");
        item->m_Icon = "ICON_ID_BATTLE_ITEM";
        num++;
    }
    if (unit->m_KindId == unit::KIND_ID_MARIO && pouch->starStones != 0) {
        // The special moves, once a crystal star is in hand.
        CommandRingItem* item = &m_Ring[num];
        item->m_Enable = true;
        item->m_Kind = seq::ACTCLASS_SUPER_ACTION;
        item->m_Disable = 0;
        if (unit->m_Attribute & UNIT_ATTRIBUTE_NO_SUPER_ACTION) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_NO_SUPER_ACTION_MASK) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        strcpy(item->m_Layout, "Battle_Btn_Main_04");
        item->m_Icon = "ICON_ID_BATTLE_SAC";
        num++;
    }
    if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_FREE)) {
        // The operations.
        CommandRingItem* item = &m_Ring[num];
        item->m_Kind = seq::ACTCLASS_OPERATION;
        item->m_Enable = true;
        item->m_Disable = 0;
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_ALL) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        strcpy(item->m_Layout, "Battle_Btn_Main_05");
        item->m_Icon = "ICON_ID_BATTLE_SAKUSEN";
        num++;
    }
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_FREE) {
        // The free lecture ends from the ring.
        CommandRingItem* item = &m_Ring[num];
        item->m_Kind = seq::ACTCLASS_LECTURE_END;
        item->m_Enable = true;
        item->m_Disable = 0;
        strcpy(item->m_Layout, "btl_cmd_act_lecture_end");
        item->m_Icon = "ICON_ID_BATTLE_END";
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_NO_END) {
            DisableRingItem(item, RING_DISABLE_NOW);
        }
        num++;
    }
    cursor->m_Num = num;
    if (cursor->m_Index >= num) {
        cursor->m_Index = num - 1;
    }
}

// 0x71006c7b94
void CommandWork::makeACMasterActClassTable() {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* unit = wp->m_Units[static_cast<u32>(wp->m_AttackUnitId)];
    pouch::PouchData* pouch = pouch::g_PouchData;
    CommandCursor* cursor = unit->m_KindId == unit::KIND_ID_MARIO ? &m_MarioActClass : &m_PartyActClass;
    s32 num = 0;
    if (unit->m_KindId == unit::KIND_ID_MARIO && IsACMasterSelectAction(wp, ACMASTER_SELECT_JUMP)) {
        CommandRingItem* item = &m_Ring[num];
        SetRingItem(item, seq::ACTCLASS_JUMP);
        strcpy(item->m_Layout, "Battle_Btn_Main_01");
        item->m_Icon = GetJumpIcon(pouch->bootsLv);
        num++;
    }
    if (unit->m_KindId == unit::KIND_ID_PARTY && IsACMasterSelectAction(wp, ACMASTER_SELECT_PARTY_TECH)) {
        CommandRingItem* item = &m_Ring[num];
        SetRingItem(item, seq::ACTCLASS_PARTY_TECH);
        strcpy(item->m_Layout, "Battle_Btn_Main_06");
        item->m_Icon = "ICON_ID_BATTLE_WAZA";
        num++;
    }
    // From here the tests read g_BattleWork again (main reloads it after the ring stores).
    if (unit->m_KindId == unit::KIND_ID_MARIO && (g_BattleWork->m_ACMasterSelectAction & ACMASTER_SELECT_HAMMER)) {
        CommandRingItem* item = &m_Ring[num];
        SetRingItem(item, seq::ACTCLASS_HAMMER);
        strcpy(item->m_Layout, "Battle_Btn_Main_02");
        item->m_Icon = GetHammerIcon(pouch->hammerLv);
        num++;
    }
    if (unit->m_KindId == unit::KIND_ID_MARIO && (g_BattleWork->m_ACMasterSelectAction & ACMASTER_SELECT_SUPER_ACTION)) {
        CommandRingItem* item = &m_Ring[num];
        SetRingItem(item, seq::ACTCLASS_SUPER_ACTION);
        if (unit->m_Attribute & UNIT_ATTRIBUTE_NO_SUPER_ACTION) {
            item->m_Enable = false;
            item->m_Disable = 3;
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_NO_SUPER_ACTION_MASK) {
            item->m_Enable = false;
            item->m_Disable = 3;
        }
        strcpy(item->m_Layout, "Battle_Btn_Main_04");
        item->m_Icon = "ICON_ID_BATTLE_SAC";
        num++;
    }
    if (g_BattleWork->m_ACMasterSelectAction & ACMASTER_SELECT_GUARD) {
        CommandRingItem* item = &m_Ring[num];
        SetRingItem(item, seq::ACTCLASS_GUARD);
        strcpy(item->m_Layout, "Battle_Btn_Main_07");
        item->m_Icon = "ICON_ID_BATTLE_GUARD";
        num++;
    }
    if (g_BattleWork->m_ACMasterSelectAction & ACMASTER_SELECT_SUPER_GUARD) {
        CommandRingItem* item = &m_Ring[num];
        SetRingItem(item, seq::ACTCLASS_SUPER_GUARD);
        strcpy(item->m_Layout, "Battle_Btn_Main_08");
        item->m_Icon = "ICON_ID_BATTLE_SUPER_GUARD";
        num++;
    }
    if (g_BattleWork->getParty() != nullptr) {
        CommandRingItem* item = &m_Ring[num];
        SetRingItem(item, seq::ACTCLASS_CHANGE_PARTY);
        strcpy(item->m_Layout, "Battle_Btn_Main_09");
        item->m_Icon = "ICON_ID_BATTLE_PARTY_CHANGE";
        num++;
    }
    CommandRingItem* item = &m_Ring[num];
    SetRingItem(item, seq::ACTCLASS_LECTURE_END);
    strcpy(item->m_Layout, "Battle_Btn_Main_10");
    item->m_Icon = "ICON_ID_BATTLE_END";
    cursor->m_Num = num + 1;
    if (cursor->m_Index >= num + 1) {
        cursor->m_Index = num;
    }
}

// The cursor of the menu of class or kind `kind` (ACTCLASS_*, ACTKIND_SPECIAL,
// ACTKIND_SELECT_ACT_CLASS) for `unit`, or null.
// FAKE: __builtin_annotation on each plain case's offset keeps SimplifyCFG from folding an empty
// case into the switch block (which would place `mov w8, #0x1ce0` before `br` and push `cursor`
// to `x9`), while avoiding INLINEASM so AArch64 keeps `ldrb` jump-table compression.
static inline CommandCursor* GetCommandCursorForTable(CommandWork* command, BTLUNIT* unit, s32 kind) {
    u64 offset = 0;
    switch (kind) {
    default:
        return nullptr;
    case seq::ACTCLASS_JUMP:
        offset = offsetof(CommandWork, m_Cursors[COMMAND_CURSOR_JUMP]);
#if MATCHING
        offset = __builtin_annotation(offset, "fake");
#endif
        break;
    case seq::ACTCLASS_HAMMER:
        offset = offsetof(CommandWork, m_Cursors[COMMAND_CURSOR_HAMMER]);
#if MATCHING
        offset = __builtin_annotation(offset, "fake");
#endif
        break;
    case seq::ACTCLASS_ITEM:
        offset = offsetof(CommandWork, m_Cursors[COMMAND_CURSOR_ITEM]);
#if MATCHING
        offset = __builtin_annotation(offset, "fake");
#endif
        break;
    case seq::ACTCLASS_MULTI_ITEM:
        offset = offsetof(CommandWork, m_Cursors[COMMAND_CURSOR_MULTI_ITEM]);
#if MATCHING
        offset = __builtin_annotation(offset, "fake");
#endif
        break;
    case seq::ACTCLASS_SUPER_ACTION:
        offset = offsetof(CommandWork, m_Cursors[COMMAND_CURSOR_SUPER_ACTION]);
#if MATCHING
        offset = __builtin_annotation(offset, "fake");
#endif
        break;
    case seq::ACTCLASS_OPERATION:
        if (unit->m_KindId == unit::KIND_ID_MARIO) {
            return &command->m_MarioOperation;
        }
        return &command->m_PartyOperation;
    case seq::ACTCLASS_PARTY_TECH:
        offset = offsetof(CommandWork, m_Cursors[COMMAND_CURSOR_PARTY_TECH]);
#if MATCHING
        offset = __builtin_annotation(offset, "fake");
#endif
        break;
    case seq::ACTCLASS_CHANGE_PARTY:
        offset = offsetof(CommandWork, m_Cursors[COMMAND_CURSOR_CHANGE_PARTY]);
#if MATCHING
        offset = __builtin_annotation(offset, "fake");
#endif
        break;
    case ACTKIND_SPECIAL:
        offset = offsetof(CommandWork, m_Cursors[COMMAND_CURSOR_SPECIAL]);
#if MATCHING
        offset = __builtin_annotation(offset, "fake");
#endif
        break;
    case ACTKIND_SELECT_ACT_CLASS:
        if (unit->m_KindId == unit::KIND_ID_MARIO) {
            return &command->m_MarioActClass;
        }
        return &command->m_PartyActClass;
    }
    return reinterpret_cast<CommandCursor*>(reinterpret_cast<u8*>(command) + offset);
}

// 0x71006c8988
// Main has no null test on the cursor (a kind past the table reads through null).
void CommandWork::updateSelectWeaponTable(s32 kind) {
    BTLUNIT* unit = GetActUnit();
    CommandCursor* cursor = GetCommandCursorForTable(this, unit, kind);
    s32 count = cursor->m_Num;
    if (count < 1) {
        return;
    }
    // Why an entry is off: its FP or star power is short (2 for the special moves), or it has
    // no event or no target (4 for the jumps, 5 for the hammers, 3 for the rest).
    s32 shortReason = kind == seq::ACTCLASS_SUPER_ACTION ? 2 : 1;
    s32 noTargetReason = kind == seq::ACTCLASS_JUMP ? 4 : kind == seq::ACTCLASS_HAMMER ? 5 : 3;
    for (s32 i = 0; i < count; i++) {
        CommandWeapon* entry = &m_Weapons[i];
        entry->m_Enable = false;
        entry->m_Disable = 0;
        if (entry->m_Weapon == nullptr) {
            continue;
        }
        // checkWeaponTargetNum inlined: 0 without an event, -1 when the FP or the star power is short.
        s32 num = CountWeaponTargets(unit, entry->m_Weapon);
        if (num <= 0) {
            if (__builtin_expect(num == 0, 1)) {
                entry->m_Disable = noTargetReason;
            } else {
                entry->m_Disable = shortReason;
            }
        } else {
            entry->m_Enable = true;
            entry->m_Disable = 0;
        }
    }
}

// src/wld/btl/work.cpp: out of line, so selectWeaponDecide's target loop is not unswitched on
// the weapon's flag before the link (main keeps the flag test in the loop).
BTLUNIT* BattleGetUnitPtr(BattleWork* work, s32 id);

// 0x71006c98fc
s32 CommandWork::selectWeaponDecide(s32 kind, s32 index) {
    BTLUNIT* unit = GetActUnit();
    makeSelectWeaponTable(kind);
    data::WEAPON* weapon = m_Weapons[index].m_Weapon;
    BattleWork* wp = g_BattleWork;
    u32 attackUnitId = wp->m_AttackUnitId;
    s32 target = unit->m_Belong;
    if (unit->m_Belong == unit::BTL_BELONG_MONSTER) {
        target = unit::BTL_BELONG_PLAYER;
    } else if (unit->m_Belong == unit::BTL_BELONG_PLAYER) {
        target = unit::BTL_BELONG_MONSTER;
    }
    // FAKE: a second use of the target belong (it is a side, 0 to 2) keeps the s8 conversion
    // after the merge of the three cases, where main has it (as in enemy_item.cpp).
    if (target > unit::BTL_BELONG_NEUTRAL) {
        __builtin_unreachable();
    }
    s32 targetBelong = static_cast<s8>(target);
    u32 targetFlags = weapon->m_TargetFlags;
    u32 attackFlags = weapon->m_AttackFlags;
    s8 dir = static_cast<s8>(wp->m_Alliances[unit->m_Belong].m_FaceDirection);
    WeaponTargetWork& work = g_WeaponTargetWork;
    work.m_Weapon = weapon;
    work.m_AttackUnitId = attackUnitId;
    work.m_TargetBelong = targetBelong;
    work.m_TargetFlags = targetFlags;
    work.m_AttackFlags = attackFlags;
    work.m_Dir = dir;
    if (wp->m_Units[attackUnitId]->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
        u32 side = targetFlags & WEAPON_TARGET_FLAG_SIDE_MASK;
        if (side == WEAPON_TARGET_FLAG_SIDE_OWN) {
            work.m_TargetFlags = (targetFlags & ~WEAPON_TARGET_FLAG_SIDE_MASK) | WEAPON_TARGET_FLAG_SIDE_OTHER;
        } else if (side == WEAPON_TARGET_FLAG_SIDE_OTHER) {
            work.m_TargetFlags = (targetFlags & ~WEAPON_TARGET_FLAG_SIDE_MASK) | WEAPON_TARGET_FLAG_SIDE_OWN;
        }
    }
    SamplingEnemy(&work);
    // A weapon that can aim at both sides starts the cursor on the first target of the other
    // side, or on the last of the unit's own. The belong is read before the loop (not with the
    // target count test), so the count keeps its own address load as in main.
    work.m_Current = 0;
    if (weapon->m_AttackFlags & WEAPON_ATTACK_FLAG_SELECT_SIDE_MASK) {
        s32 found = -1;
        s32 ownBelong = unit->m_Belong;
        for (s32 i = 0; i < work.m_TargetCount; i++) {
            BTLUNIT* target = BattleGetUnitPtr(g_BattleWork, work.m_Targets[work.m_Order[i]].m_UnitId);
            bool other = target->m_Belong != ownBelong;
            if (weapon->m_AttackFlags & WEAPON_ATTACK_FLAG_SELECT_OWN_LAST) {
                if (!other) {
                    found = i;
                }
            } else if (other) {
                found = i;
                break;
            }
        }
        if (found >= 0) {
            work.m_Current = found;
        }
    }
    return 0;
}

// 0x71006ca4b0
static bool CheckWeaponTypeAttack(const data::WEAPON* weapon) {
    if (weapon == nullptr) {
        return false;
    }
    if (data::GetDamageFunction(weapon->m_DamageFunction) != nullptr) {
        return true;
    }
    if (weapon->m_SleepRate > 0 && weapon->m_SleepTurn > 0) {
        return true;
    }
    if (weapon->m_StopRate > 0 && weapon->m_StopTurn > 0) {
        return true;
    }
    if (weapon->m_GuruguruRate > 0 && weapon->m_GuruguruTurn > 0) {
        return true;
    }
    if (weapon->m_PoisonRate > 0 && weapon->m_PoisonTurn > 0) {
        return true;
    }
    if (weapon->m_KonranRate > 0 && weapon->m_KonranTurn > 0) {
        return true;
    }
    if (weapon->m_FireRate > 0 && weapon->m_FireTurn > 0) {
        return true;
    }
    if (weapon->m_FreezeRate > 0 && weapon->m_FreezeTurn > 0) {
        return true;
    }
    if (weapon->m_SizeChangeRate > 0 && weapon->m_SizeChangeTurn > 0 && weapon->m_SizeChangeStrength < 0) {
        return true;
    }
    if (weapon->m_AttackChangeRate > 0 && weapon->m_AttackChangeTurn > 0 && weapon->m_AttackChangeStrength < 0) {
        return true;
    }
    if (weapon->m_DefenceChangeRate > 0 && weapon->m_DefenceChangeTurn > 0 && weapon->m_DefenceChangeStrength < 0) {
        return true;
    }
    if (weapon->m_KillRate > 0) {
        return true;
    }
    if (weapon->m_BikkuriRate > 0 || weapon->m_BlowRate > 0) {
        return true;
    }
    if (weapon->m_SlowRate > 0 && weapon->m_SlowTurn > 0) {
        return true;
    }
    return false;
}

// CommandWork::m_ActKind beyond the ring's classes are declared in wld/btl/command.h.
// BTLUNIT::m_AttackEventMode: keep the status window, skip the confusion check, the tattle list.
const u32 ATTACK_EVENT_MODE_KEEP_STATUS = 1;
const u32 ATTACK_EVENT_MODE_DATA = 3;
const u32 ATTACK_EVENT_MODE_MONOSIRI = 2;
const u32 ATTACK_EVENT_MODE_CHANGE_POSITION = 7;
// The unit data entries of the wake-up event and of the audience's attack.
const s32 UNIT_DATA_WAKEUP_EVENT = 2;
const s32 UNIT_DATA_AUDIENCE_ATTACK_EVENT = 6;
// BTLUNIT::m_MultiItemState while it changes places, changes partners at once, and reads the
// tattle list.
const s32 UNIT_MOVE_STATE_QUICK_CHANGE = 3;
const s32 UNIT_MOVE_STATE_MONOSIRI = 5;

// Counts one more of an act in the action record (at most 100; GameCube TTYD's
// BtlActRec_AddCount).
static inline void AddActRecord(u32& count) {
    if (count < 100) {
        count++;
    }
}

// The attack event of `unit` becomes the script function `func`.
static inline void SetAttackFunc(BTLUNIT* unit, const char* func) {
    unit->m_AttackEvent.m_Func.m_Type = unit::UNITWORK_STRING;
    unit->m_AttackEvent.m_Func.m_Value.str = func;
}

// Whether a unit work holds nothing (an empty string or pointer, a zero number).
static inline bool IsUnitWorkEmpty(const unit::UnitWork& work) {
    switch (work.m_Type) {
    case unit::UNITWORK_STRING:
        return work.m_Value.str == nullptr;
    case unit::UNITWORK_INT:
        return (s32)work.m_Value.i == 0;
    case unit::UNITWORK_POINTER:
        return work.m_Value.pointer == nullptr;
    case unit::UNITWORK_FLOAT:
        return (s32)work.m_Value.f == 0;
    }
    return false;
}

// The move state after an audience act (states 7 to 10 give 6, 7, 4, 9; main's table is 0x7100c37630).
static inline void NextAudienceActMoveState(BTLUNIT* unit) {
    s32 state = 4;
    switch (unit->m_MultiItemState) {
    case 7:
        state = 6;
        break;
    case 8:
        state = 7;
        break;
    case 10:
        state = 9;
        break;
    }
    unit->m_MultiItemState = state;
}

// The action-command master mode's action as each class was chosen (with the badge switch).
static inline void SetACMasterAction(s32 action) {
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        // FIXME: main writes 0x2558, which battle.h maps as m_ACMasterMode.
        g_BattleWork->m_ACMasterMode = action;
    }
}

// The attack event of `unit` becomes the one of `weapon`, chosen in the menu of `kind`; true when
// it is left empty.
static inline bool SetWeaponAttackFunc(BTLUNIT* unit, const data::WEAPON* weapon, s32 kind) {
    const char* func;
    if (weapon->m_SubScriptFunc != nullptr) {
        // A weapon borrowing a sub script keeps its name until seqAct loads it (a partner move's too).
        func = weapon->m_Name;
    } else if (kind == seq::ACTCLASS_PARTY_TECH) {
        func = weapon->m_AttackEvent;
    } else {
        unit->m_AttackEventMode = 0;
        return IsUnitWorkEmpty(unit->m_AttackEvent.m_Func);
    }
    SetAttackFunc(unit, func);
    unit->m_AttackEventMode = 0;
    return unit->m_AttackEvent.m_Func.m_Value.str == nullptr;
}

// 0x71006c9a8c
void CommandWork::setAttackEvent(BTLUNIT* unit, CommandWork* command) {
    s32 kind = command->m_ActKind;
    if (command->m_EventEnded) {
        // The menu's event ended the act.
        unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
        SetAttackFunc(unit, "btldefaultevt_Wait");
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
        return;
    }
    switch (kind) {
    case seq::ACTCLASS_JUMP:
    case seq::ACTCLASS_HAMMER:
    case seq::ACTCLASS_ITEM:
    case seq::ACTCLASS_SUPER_ACTION:
    case seq::ACTCLASS_PARTY_TECH: {
        CommandCursor* cursor = GetCommandCursorForTable(command, g_BattleWork->m_Units[(u32)g_BattleWork->m_AttackUnitId], kind);
        data::WEAPON* weapon = command->m_Weapons[cursor->m_Index].m_Weapon;
        if (SetWeaponAttackFunc(unit, weapon, kind)) {
            SetAttackFunc(unit, "btldefaultevt_Wait");
        }
        // FAKE: main reads g_BattleWork again in each case below, not the value the cursor's unit came from.
        FAKE_CLOBBER();
        switch (kind) {
        case seq::ACTCLASS_JUMP:
            SetACMasterAction(ACMASTER_SELECT_JUMP);
            AddActRecord(g_BattleWork->m_MarioJumpMoves);
            break;
        case seq::ACTCLASS_HAMMER:
            SetACMasterAction(ACMASTER_SELECT_HAMMER);
            AddActRecord(g_BattleWork->m_MarioHammerMoves);
            break;
        case seq::ACTCLASS_ITEM:
            // The Mystery counts as no item.
            if (weapon != data::GetWeapon("ITEM_WEAPON_NANIGA_OKORUKANA")) {
                s32 unitKind = unit->m_KindId;
                bool attack = CheckWeaponTypeAttack(weapon);
                if (unitKind == unit::KIND_ID_MARIO) {
                    if (attack) {
                        AddActRecord(g_BattleWork->m_MarioAtItemUseCount);
                    } else {
                        AddActRecord(g_BattleWork->m_MarioSpItemUseCount);
                    }
                } else {
                    if (attack) {
                        AddActRecord(g_BattleWork->m_PartyAtItemUseCount);
                    } else {
                        AddActRecord(g_BattleWork->m_PartySpItemUseCount);
                    }
                }
            }
            break;
        case seq::ACTCLASS_SUPER_ACTION:
            SetACMasterAction(ACMASTER_SELECT_SUPER_ACTION);
            if (CheckWeaponTypeAttack(weapon)) {
                AddActRecord(g_BattleWork->m_MarioSpecialAttacks);
            } else {
                AddActRecord(g_BattleWork->m_MarioSpecialSupports);
            }
            break;
        case seq::ACTCLASS_PARTY_TECH:
            SetACMasterAction(ACMASTER_SELECT_PARTY_TECH);
            if (CheckWeaponTypeAttack(weapon)) {
                AddActRecord(g_BattleWork->m_PartyAttackMoves);
            } else {
                AddActRecord(g_BattleWork->m_PartySupportMoves);
            }
            break;
        }
        return;
    }
    case seq::ACTCLASS_OPERATION:
        switch (command->m_OperationKind) {
        case seq::ACT_OPERATION_CHANGE:
            SetAttackFunc(unit, "btldefaultevt_ChangeParty");
            unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
            command->m_PartyActClass.m_Index = 0;
            if (g_BattleWork->m_PoseStayFlags & 1) {
                unit->m_MultiItemState = UNIT_MOVE_STATE_QUICK_CHANGE;
            }
            if (unit->m_KindId == unit::KIND_ID_MARIO) {
                AddActRecord(g_BattleWork->m_MarioPartyChanges);
            } else {
                AddActRecord(g_BattleWork->m_PartyPartyChanges);
            }
            return;
        case seq::ACT_OPERATION_CHARGE:
            unit->m_AttackEventMode = 0;
            if (unit->m_KindId == unit::KIND_ID_MARIO) {
                SetAttackFunc(unit, g_WeaponNormalCharge);
                AddActRecord(g_BattleWork->m_MarioCharges);
            } else {
                SetAttackFunc(unit, g_WeaponNormalChargeP);
                AddActRecord(g_BattleWork->m_PartyCharges);
            }
            return;
        case seq::ACT_OPERATION_SUPER_CHARGE:
            unit->m_AttackEventMode = 0;
            if (unit->m_KindId == unit::KIND_ID_MARIO) {
                SetAttackFunc(unit, g_WeaponSuperCharge);
                AddActRecord(g_BattleWork->m_MarioSuperCharges);
            } else {
                SetAttackFunc(unit, g_WeaponSuperChargeP);
                AddActRecord(g_BattleWork->m_PartySuperCharges);
            }
            return;
        case seq::ACT_OPERATION_ESCAPE:
            SetAttackFunc(unit, "btldefaultevt_Escape");
            unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
            if (unit->m_KindId == unit::KIND_ID_MARIO) {
                AddActRecord(g_BattleWork->m_Escapes[0]);
            } else {
                AddActRecord(g_BattleWork->m_Escapes[1]);
            }
            return;
        case seq::ACT_OPERATION_APPEAL:
            SetAttackFunc(unit, "btldefaultevt_Appeal");
            unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
            if (unit->m_KindId == unit::KIND_ID_MARIO) {
                AddActRecord(g_BattleWork->m_MarioAppeals);
            } else {
                AddActRecord(g_BattleWork->m_PartyAppeals);
            }
            return;
        case seq::ACT_OPERATION_NO_ACT:
            SetAttackFunc(unit, "btldefaultevt_Wait");
            unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
            if (unit->m_KindId == unit::KIND_ID_MARIO) {
                AddActRecord(g_BattleWork->m_MarioAppeals);
            } else {
                AddActRecord(g_BattleWork->m_PartyAppeals);
            }
            return;
        case seq::ACT_OPERATION_DEFEND:
            unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
            if (unit->m_KindId == unit::KIND_ID_MARIO) {
                SetAttackFunc(unit, "btldefaultevt_Defend");
            } else {
                SetAttackFunc(unit, "btldefaultevt_DefendParty");
            }
            return;
        case seq::ACT_OPERATION_WAKEUP:
            unit->m_AttackEvent.m_Func = unit::FindUnitData(unit, UNIT_DATA_WAKEUP_EVENT);
            // FAKE: main writes the event, then forms the mode in a scheduling region of its own.
            FAKE_NEW_BLOCK();
            unit->m_AttackEventMode = ATTACK_EVENT_MODE_DATA;
            return;
        }
        break;
    case seq::ACTCLASS_CHANGE_POSITION:
        SetACMasterAction(0);
        unit->m_MultiItemState = UNIT_MOVE_STATE_POSITION_CHANGE;
        SetAttackFunc(unit, "btldefaultevt_ChangePosition");
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_CHANGE_POSITION;
        return;
    case seq::ACTCLASS_CHANGE_PARTY:
        SetACMasterAction(0);
        SetAttackFunc(unit, "btldefaultevt_ChangeParty");
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
        command->m_PartyActClass.m_Index = 0;
        if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) || (g_BattleWork->m_PoseStayFlags & 1)) {
            unit->m_MultiItemState = UNIT_MOVE_STATE_QUICK_CHANGE;
        }
        if (unit->m_KindId == unit::KIND_ID_MARIO) {
            AddActRecord(g_BattleWork->m_MarioPartyChanges);
        } else {
            AddActRecord(g_BattleWork->m_PartyPartyChanges);
        }
        return;
    case ACTKIND_AUDIENCE_ATTACK: {
        NextAudienceActMoveState(unit);
        // The attacker's own audience attack event, else a dummy.
        u32 id = unit->m_Id;
        unit::UnitWork event = unit::FindUnitData(g_BattleWork->m_Units[id], UNIT_DATA_AUDIENCE_ATTACK_EVENT);
        if (IsUnitWorkEmpty(event)) {
            event.m_Type = unit::UNITWORK_STRING;
            event.m_Value.str = "btlataudevtDummy";
        }
        unit->m_AttackEvent.m_Func = event;
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_DATA;
        AddActRecord(unit->m_KindId == unit::KIND_ID_MARIO ? g_BattleWork->m_MarioAudienceAttacks
                                                           : g_BattleWork->m_PartyAudienceAttacks);
        if (g_BattleWork->m_LectureFlags & 1) {
            // FIXME: the window is the word at 0x2550, which battle.h leaves as padding.
            ::ui::hud::ContinueMessage(*reinterpret_cast<s32*>(g_BattleWork->pad_2550));
        }
        return;
    }
    case ACTKIND_PRESENT_ITEM:
        NextAudienceActMoveState(unit);
        if (g_BattleWork->m_Audience->m_PresentResult == 1) {
            SetAttackFunc(unit, "btlataudevtPresentItem_Damage");
        } else {
            SetAttackFunc(unit, "btlataudevtPresentItem_Get");
        }
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_DATA;
        return;
    case ACTKIND_PRESENT_LOOK:
        NextAudienceActMoveState(unit);
        SetAttackFunc(unit, "btlataudevtPresentItem_Look");
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_DATA;
        return;
    case seq::ACTCLASS_LECTURE_END:
        SetACMasterAction(0);
        SetAttackFunc(unit, "btldefaultevt_LectureEnd");
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_DATA;
        return;
    case seq::ACTCLASS_GUARD:
        SetACMasterAction(ACMASTER_SELECT_GUARD);
        break;
    case seq::ACTCLASS_SUPER_GUARD:
        SetACMasterAction(ACMASTER_SELECT_SUPER_GUARD);
        break;
    case ACTKIND_SPECIAL:
        unit->m_MultiItemState = UNIT_MOVE_STATE_MONOSIRI;
        SetAttackFunc(unit, "btldefaultevt_CheckMonosiriList");
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_MONOSIRI;
        return;
    default:
        // Any other kind waits with no event mode.
        SetAttackFunc(unit, "btldefaultevt_Wait");
        unit->m_AttackEventMode = 0;
        return;
    }
    SetAttackFunc(unit, "btldefaultevt_Wait");
    unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
}

// The units the tattle list leaves out: the parts of a boss that are units of their own.
static const char* const s_MonosiriSkipKinds[] = {
    "UNITKIND_ENEMY_ROCKET_PUNCH",
    "UNITKIND_ENEMY_ROCKET_PUNCH_MKII",
    "UNITKIND_ENEMY_MOAMOA_TENTACLE_A",
    "UNITKIND_ENEMY_MOAMOA_TENTACLE_B",
    "UNITKIND_ENEMY_MOAMOA_TENTACLE_C",
    "UNITKIND_ENEMY_MOAMOA_MOUTH",
    "UNITKIND_ENEMY_CORTEZ_CLAW",
    "UNITKIND_ENEMY_CORTEZ_RAPIER",
    "UNITKIND_ENEMY_CORTEZ_SWORD",
    "UNITKIND_ENEMY_CORTEZ_SABER",
    "UNITKIND_ENEMY_SHADOW_HAND_BIG1",
    "UNITKIND_ENEMY_SHADOW_HAND_BIG2",
    "UNITKIND_ENEMY_SHADOW_HAND_SMALL",
    "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI",
    "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI",
    "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI",
};

// The unit data kind of the units the tattle list takes.
const s32 MONOSIRI_DATA_KIND_ENEMY = 1;

// 0x71006ca62c
void CommandWork::makeMonosiriTable() {
    s32 num = 0;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || unit->m_DataKindId != MONOSIRI_DATA_KIND_ENEMY) {
            continue;
        }
        // Main compares the kind with each name in turn (the table above, unrolled).
        bool skip = false;
        const std::string& kind = unit->m_KindBase;
        if (kind == "UNITKIND_ENEMY_ROCKET_PUNCH" || kind == "UNITKIND_ENEMY_ROCKET_PUNCH_MKII" ||
            kind == "UNITKIND_ENEMY_MOAMOA_TENTACLE_A" || kind == "UNITKIND_ENEMY_MOAMOA_TENTACLE_B" ||
            kind == "UNITKIND_ENEMY_MOAMOA_TENTACLE_C" || kind == "UNITKIND_ENEMY_MOAMOA_MOUTH" ||
            kind == "UNITKIND_ENEMY_CORTEZ_CLAW" || kind == "UNITKIND_ENEMY_CORTEZ_RAPIER" ||
            kind == "UNITKIND_ENEMY_CORTEZ_SWORD" || kind == "UNITKIND_ENEMY_CORTEZ_SABER" ||
            kind == "UNITKIND_ENEMY_SHADOW_HAND_BIG1" || kind == "UNITKIND_ENEMY_SHADOW_HAND_BIG2" ||
            kind == "UNITKIND_ENEMY_SHADOW_HAND_SMALL" || kind == "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI" ||
            kind == "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI" || kind == "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI") {
            skip = true;
        }
        if (skip) {
            continue;
        }
        unit::UNITPARTS* body = unit->getBodyParts();
        if (body->m_Attribute & (unit::PARTSATTR_ResearchScopeOff | unit::PARTSATTR_MirageBody)) {
            continue;
        }
        // One entry for each name; the Shadow Queen takes over the entry of Peach's body.
        for (s32 j = 0; j < num; j++) {
            CommandMonosiri& entry = m_MonosiriList[j];
            if (std::strcmp(entry.m_Name, body->m_Name) == 0) {
                skip = true;
                break;
            }
            if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN" && std::strcmp(entry.m_Name, "btl_un_black_peach") == 0) {
                std::strcpy(entry.m_Name, body->m_Name);
                entry.m_Id = unit->m_Id;
                skip = true;
                break;
            }
        }
        if (skip) {
            continue;
        }
        CommandMonosiri& entry = m_MonosiriList[num];
        std::strcpy(entry.m_Name, body->m_Name);
        s32 id;
        s32 disable;
        if (::ui::hud::IsMonosiriDone(unit)) {
            entry.m_Enable = true;
            entry.m_Icon = "ICON_ID_BATTLE_MONOSIRI_OPEN";
            disable = 0;
            id = unit->m_Id;
        } else {
            id = 0;
            entry.m_Enable = false;
            entry.m_Icon = "ICON_ID_BATTLE_MONOSIRI_UNKNOWN";
            disable = 6;
        }
        num++;
        entry.m_Id = id;
        entry.m_Disable = disable;
    }
    CommandCursor* cursor = &m_Cursors[COMMAND_CURSOR_SPECIAL];
    cursor->m_Num = num;
    if (cursor->m_Index >= num) {
        cursor->m_Index = num - 1;
    }
}

}  // namespace btl
}  // namespace wld
