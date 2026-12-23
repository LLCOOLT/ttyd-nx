// The battle's sequence around the phases (after GameCube TTYD's battle_seq.c): the set-up and
// the end of the battle, the first process of a phase, the waits for the units' events and the
// start and the frame of the command input. Inside the code the unit list calls
// wld/btl/ui/ui_model.

#include <math.h>

#include <cstring>
#include <string>
#include <string_view>

#include "as/handle.h"
#include "as/manager.h"
#include "fake.h"
#include "pouch/pouch.h"
#include "snd/data/data.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
#include "snd/snd.h"
#include "ui/hud/hud.h"
#include "snd/battle.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/battle_set_data.h"
#include "wld/btl/camera.h"
#include "version.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/event.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/stage.h"
#include "wld/btl/status_effect.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/system.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
#include "math/random.h"
#include <random>

#include "as/string.h"
#include "fade/fade.h"
#include "pouch/gsw_event.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "ui/hud/win_mario_rank.h"
#include "wld/btl/break_slot.h"
#include "wld/btl/camera.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/work.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/res/res_script.h"

namespace pouch {
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> s_GswEventTable;
}  // namespace pouch

namespace ui {
namespace hud {

/** Mario's rank from each level on: its name and stage. */
extern __attribute__((visibility("hidden"))) const WinMarioRank g_WinMarioRanks[5] = {
    {1, 0, "msg_menu_mario_name_0", "butai_01"},
    {10, 1, "msg_menu_mario_name_1", "butai_01"},
    {20, 2, "msg_menu_mario_name_2", "butai_02"},
    {30, 3, "msg_menu_mario_name_3", "butai_03"},
    {-1, 0, nullptr, nullptr},
};

/** The status bar shows Mario's HP, or the partner's. */
void StatusHpMario();
void StatusHpParty();

}  // namespace hud
}  // namespace ui

namespace wld {
namespace btl {

namespace {

// FAKE: __attribute__((used)) retains 24-byte ItemHandle globals so coin stores keep per-handle writes.
__attribute__((used)) static item::ItemHandle s_FirstBonusCoin;
__attribute__((used)) static item::ItemHandle s_LastBonusCoin;
static bool s_BonusCoinSoundLowered = false;
static bool s_LvupMarioHpRecovered = false;
static bool s_LvupMarioFpRecovered = false;
static bool s_LvupPartyHpRecovered = false;
static bool s_LvupSpRecovered = false;
static as::ContextHandle s_HaikeiEntryEvent;

/** Forgets the guard input and its result, ready for the next attack. */
inline void ResetGuardInput(ACWork* ac) {
    ac->m_ResultACDefence = 0;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    std::memset(&ac->m_GuardInput, 0, sizeof(ACGuardInput));
}

}  // namespace

static data::WEAPON* GetFirstAttackWeapon(s32 kind);

using unit::BTLUNIT;

namespace unit {
// The battle's script next to g_CommonScript that runs the win events (name invented).
extern __attribute__((visibility("hidden"))) res::ResHandle g_WinScript;
}  // namespace unit

/** The names of the weapons of the first strikes (kinds 1-8 pick one each: GetFirstAttackWeapon). */
extern const char* g_MarioWeaponJump[3];
extern const char* g_MarioWeaponHammer[3];
extern const char* PARTY_WEAPON_PNK_FIRST_ATTACK;
extern const char* PARTY_WEAPON_PBM_FIRST;

// BattleWork::m_SeqInit's steps (GameCube TTYD's SEQ_INIT values).
const s32 BTLSEQ_INIT_START = 0x1000000;
const s32 BTLSEQ_INIT_UNIT_SETUP = 0x1000001;
const s32 BTLSEQ_INIT_WAIT_INIT_EVENT = 0x1000002;
const s32 BTLSEQ_INIT_3 = 0x1000003;
const s32 BTLSEQ_INIT_4 = 0x1000004;
const s32 BTLSEQ_INIT_END = 0x1000005;
// BattleWork::m_SeqFirstAct's first step, and m_SeqStage's after the set-up.
const s32 BTLSEQ_FIRST_ACT_START = 0x2000000;
const s32 BATTLE_STAGE_FIRST_ACT = 1;

// The frames between two pinch sounds.
const f32 PINCH_SOUND_INTERVAL = 60.0f;



// AudienceWork::m_BaseFlags bit of the lecture on the X button. Guess: named after its one use.
const u32 AUDIENCE_BASE_FLAG_LECTURE_X = 0x400000;

static void MakePhaseEventTable();

namespace {

/** Whether the event `handle` names still runs; a handle whose context has gone is emptied. */
inline bool IsEventRunning(as::ContextHandle& handle) {
    if (!unit::IsEventBusy(handle)) {
        return false;
    }
    if (!unit::IsRunningEvent(handle)) {
        handle.reset();
        return false;
    }
    return true;
}

/** Whether `unit` is one of the player's that can act: alive and not knocked out. */
inline bool IsPlayerUnitAlive(BTLUNIT* unit) {
    return !unit->checkStatus(STATUS_DEAD) && unit->m_Belong == unit::BTL_BELONG_PLAYER;
}

/** The first unit of the player whose status flags have `flag` and that can act, or null. */
inline BTLUNIT* FindPinchUnit(u32 flag) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: the original reads g_BattleWork at the top of every pass.
        BTLUNIT* unit = (*static_cast<BattleWork* volatile*>(&g_BattleWork))->m_Units[i];
        if (unit != nullptr && (unit->m_StatusFlags & flag) && IsPlayerUnitAlive(unit)) {
            return unit;
        }
    }
    return nullptr;
}

/**
 * AudienceWork::addTargetNum(num, 0): the extra members take up what they can, one step is taken, and the
 * counts are kept in their bounds.
 */
inline void AddAudienceTarget(AudienceWork* audience, f32 num) {
    f32 extra = audience->m_TargetExtraNum + 0.0f;
    audience->m_TargetExtraNum = extra;
    f32 step = num;
    if (extra > 0.0f && num < 0.0f) {
        step = 0.0f;
        audience->m_TargetExtraNum = num + extra;
        if (num + extra < 0.0f) {
            audience->m_TargetExtraNum = 0.0f;
            step = num + extra;
        }
    } else if (extra < 0.0f && num > 0.0f) {
        step = 0.0f;
        audience->m_TargetExtraNum = num + extra;
        if (num + extra > 0.0f) {
            audience->m_TargetExtraNum = 0.0f;
            step = num + extra;
        }
    }
    audience->stepTargetNum(step);
    if (audience->m_TargetNum < 0.0f) {
        audience->m_TargetNum = 0.0f;
    }
    if (audience->m_TargetNum > static_cast<f32>(audience->m_Max)) {
        audience->m_TargetNum = static_cast<f32>(audience->m_Max);
    }
    if (audience->m_TargetExtraNum < -1000.0f) {
        audience->m_TargetExtraNum = -1000.0f;
    } else if (audience->m_TargetExtraNum > 1000.0f) {
        audience->m_TargetExtraNum = 1000.0f;
    }
}

const u32 PAD_KEY_LEFT = BTLPAD_STICK_LEFT | BTLPAD_PAD_LEFT;
const u32 PAD_KEY_RIGHT = BTLPAD_STICK_RIGHT | BTLPAD_PAD_RIGHT;
const u32 BTLPAD_HOLD_INTERRUPT_WAIT =
    BTLPAD_STICK_RIGHT | BTLPAD_STICK_LEFT | BTLPAD_A | BTLPAD_PAD_RIGHT | BTLPAD_PAD_LEFT;
const u32 BATTLEFLAG_COMMAND_SHORTCUT_DIRECT = 0x1000;

/** Opens or closes the action command's help window, unless it is already in `state`. */
inline void SetACHelpDisp(s32 state, bool closing) {
    if (g_ACHelpDisp.m_State != state) {
        g_ACHelpDisp.m_State = state;
        g_ACHelpDisp.m_Closing = closing;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
}

/** Shows the button guide of the command menu, with page `page`. */
inline void StartKeyAssign(ui::UIKeyAssign* keyAssign, s32 page) {
    keyAssign->m_Page = page;
    if (keyAssign->m_State != ui::KEY_ASSIGN_STATE_SHOWN) {
        keyAssign->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        keyAssign->m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        keyAssign->m_Layout->show();
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_On", 1, 0, 0.0f);
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_L", 0, 0, 0.0f);
        keyAssign->m_Layout->hideLocator("Num_Audience");
        keyAssign->m_State = ui::KEY_ASSIGN_STATE_SHOWN;
    }
}

/** Slides the button guide out if it is shown. */
inline void EndKeyAssign(ui::UIKeyAssign* keyAssign) {
    if (keyAssign->m_State == ui::KEY_ASSIGN_STATE_SHOWN) {
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_Off", 1, 0, 0.0f);
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_L", 0, 0, 0.0f);
        keyAssign->m_State = ui::KEY_ASSIGN_STATE_END;
    }
}

/** Hides the button over the audience member that Mario can strike; the display goes to `state`. */
inline void HideAudienceAttack(ui::UIAudienceAttack* attack, s32 state) {
    if (attack->m_State != 0 && attack->m_State != 3) {
        attack->m_Button->hide();
        attack->m_Button->deleteAnime(0);
        attack->m_State = state;
    }
}

/**
 * Remembers the menu to come back to, or forgets it once the player is back there (not while
 * several items are being used).
 */
inline void UpdateRestoreCursor() {
    BattleWork* wp = g_BattleWork;
    CommandWork* command = wp->m_Command;
    if (command->m_EventStarted == 0) {
        command->m_RestoreCursor = command->m_State;
    } else if (command->m_RestoreCursor == command->m_State) {
        BTLUNIT* act = wp->getUnit(wp->m_AttackUnitId);
        if (act == nullptr || static_cast<u32>(act->m_MultiItemState - 6) >= 5) {
            command->m_RestoreCursor = 0;
            command->m_EventStarted = 0;
        }
    }
}

/** Whether a jump or hammer attack is chosen through its shortcut, so that its menu is skipped. */
inline bool IsShortcutActive(s32 actKind) {
    switch (actKind) {
    case seq::ACTCLASS_JUMP:
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND_SHORTCUT_JUMP) {
            return true;
        }
        break;
    case seq::ACTCLASS_HAMMER:
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND_SHORTCUT_HAMMER) {
            return true;
        }
        break;
    }
    return false;
}

/** Sets the cost shown for the weapon chosen. */
inline void SetSelectCost(ui::UICommandList* list, s32 cost) {
    list->m_SelectCost = cost;
}

/** Sets what that cost is paid in. */
inline void SetSelectCostType(ui::UICommandList* list, s32 type) {
    list->m_SelectCostType = type;
}

// FAKE: always_inline helper for shared weapon target selection
/**
 * Starts the choice of a target for the weapon under the cursor: its name, icon and cost on the list, then
 * the target cursor.
 */
__attribute__((always_inline)) inline void BeginWeaponTargetSelect(CommandWork* command, bool keepPinch) {
    CommandCursor* cursor =
        GetMenuCursor(command, command->m_ActKind, g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId));
    const data::WEAPON* weapon = command->m_Weapons[cursor->m_Index].m_Weapon;
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->m_SelectName.assign(weapon->m_MsgName);
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->m_SelectIcon.assign(weapon->m_Icon);
    if (weapon->m_SpCost != 0) {
        SetSelectCost(g_BattleWork->m_UIManager->getUI<ui::UICommandList>(), weapon->m_SpCost);
        SetSelectCostType(g_BattleWork->m_UIManager->getUI<ui::UICommandList>(), 2);
    } else if (weapon->m_ItemValue != 0) {
        SetSelectCost(g_BattleWork->m_UIManager->getUI<ui::UICommandList>(), weapon->m_ItemValue);
        SetSelectCostType(g_BattleWork->m_UIManager->getUI<ui::UICommandList>(), 1);
    } else {
        SetSelectCost(g_BattleWork->m_UIManager->getUI<ui::UICommandList>(), 0);
        SetSelectCostType(g_BattleWork->m_UIManager->getUI<ui::UICommandList>(), 3);
    }
    command->startTargetSelect();
    command->m_State = 0xc;
    if (keepPinch) {
        g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->endKeepPinch(0, 0);
    } else {
        g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
        HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 0);
    }
}

// FAKE: a handle whose constructor is not constexpr, so that the static below is initialised at run time
// under a guard as in the original (snd::Handle's constructor is constexpr in snd/handle_ptr.h).
/** The handle of the danger sound. */
struct DangerVoiceHandle : snd::VoiceHandle {
    DangerVoiceHandle() {}
    using snd::VoiceHandle::operator=;
};

/**
 * Plays Mario's tired voice in time with his pose while he is in danger and the player is choosing;
 * quieter during the partner's turn.
 */
inline void UpdateMarioDangerVoice(BTLUNIT* actUnit) {
    static DangerVoiceHandle s_DangerSe;
    if (actUnit == nullptr || actUnit->m_Belong != unit::BTL_BELONG_PLAYER ||
        actUnit->m_MovePhase != seq::UNITMOVEPHASE_PLAYER) {
        return;
    }
    BTLUNIT* mario = g_BattleWork->getMario();
    if (mario == nullptr) {
        return;
    }
    f32 volume;
    if (!(mario->m_MoveColorLv <= 96.0f) && actUnit->m_KindId != UNITKIND_PARTY) {
        volume = 1.0f;
    } else {
        volume = 0.5f;
    }
    if (mario->m_Hp > 5) {
        return;
    }
    unit::UNITPARTS* body = mario->getBodyParts();
    unit::Model* model = body->m_Model.get();
    if (model == nullptr) {
        return;
    }
    const char* anime = model->m_ModelLoads.m_AnimeNames[0].c_str();
    if (std::strcmp(anime, "M_S_3") == 0 || std::strcmp(anime, "N_TiredA1") == 0) {
        f32 frame = model->getAnimeFrame(0);
        if (frame <= body->m_DangerSeFrame) {
            s_DangerSe = body->playSe("V_MAR_Danger", 0.0f, volume, 0.0f);
        }
        body->m_DangerSeFrame = frame;
    } else {
        body->m_DangerSeFrame = 2.0f;
        if (s_DangerSe.isValid()) {
            snd::se::Stop(s_DangerSe, snd::Fade(0.0f));
            s_DangerSe = snd::VoiceHandle();
        }
    }
}

/**
 * Collects the weapon's targets again and keeps the cursor on the same one if it is still there,
 * else on the first.
 */
inline void ResampleTargetsKeepCurrent() {
    WeaponTargetWork* work = &g_WeaponTargetWork;
    s32 oldOrder = work->m_Order[work->m_Current];
    s32 oldUnitId = work->m_Targets[oldOrder].m_UnitId;
    s32 oldPartsId = work->m_Targets[oldOrder].m_PartsId;
    SamplingEnemy(work);
    s32 current = 0;
    if (work->m_TargetCount >= 1) {
        for (s32 i = 0; i < work->m_TargetCount; i++) {
            s32 idx = work->m_Order[i];
            if (work->m_Targets[idx].m_UnitId == oldUnitId && work->m_Targets[idx].m_PartsId == oldPartsId) {
                current = i;
                break;
            }
        }
    }
    work->m_Current = current;
}

/** Readies the enemies' HP gauges, all of them hidden. */
inline void StartEnemyHPGauges() {
    ui::UIEnemyHP* enemyHp = g_BattleWork->m_UIManager->getUI<ui::UIEnemyHP>();
    enemyHp->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    for (s32 i = 0; i < ui::ENEMY_HP_GAUGE_MAX; i++) {
        enemyHp->m_Gauges[i].m_Model->changeAnime("Gauge_EnemyHP_Decrease", 0, 0, 0.0f);
        enemyHp->m_Gauges[i].m_Model->setAnimeSpeed(0.0f, 0);
        enemyHp->m_Gauges[i].m_Model->setAnimeFrame(100.0f, 0);
        enemyHp->m_Gauges[i].m_Model->changeAnime("Gauge_EnemyHP_Out", 1, 0, 0.0f);
        enemyHp->m_Gauges[i].m_Model->setAnimeFrame(999.0f, 1);
        enemyHp->m_Gauges[i].m_Model->hide();
    }
    enemyHp->m_State = 1;
}

}  // namespace

/**
 * Starts the choice of the acting unit's command: shows the HP of the one who chooses and starts the
 * audience's murmur. In the lesson on the X button it only waits for the audience instead.
 */
void CommandWork::startCommandInput() {
    BTLUNIT* attacker = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    m_State = 0;
    g_BattleWork->m_BattleFlags |= BATTLEFLAG_COMMAND;
    g_BattleWork->m_AC->m_AttackAC = 0;
    // The status bar shows the HP of the unit choosing, Mario's when no partner can choose.
    BTLUNIT* party = nullptr;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            party = unit;
            break;
        }
    }
    if (party == nullptr || attacker->m_KindId == UNITKIND_MARIO) {
        m_ChangeTime = snd::data::GetDefineData("BTL_CMD_CHANGE_TIME_MARIO")->value.f / 16.666666f;
        if (party != nullptr) {
            ::ui::hud::StatusHpMario();
        }
    } else {
        m_ChangeTime = snd::data::GetDefineData("BTL_CMD_CHANGE_TIME_PARTY")->value.f / 16.666666f;
        ::ui::hud::StatusHpParty();
    }
    m_ChangeRequested = false;

    // In the lecture of the X button, the audience attack waits as the lecture's data asks.
    AudienceWork* audience = g_BattleWork->m_Audience;
    if (audience->m_BaseFlags & AUDIENCE_BASE_FLAG_LECTURE_X) {
        g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND;
        ui::UIAudienceAttack* attack = g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>();
        attack->m_State = 1;
        attack->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        const data::ParamData* param = static_cast<const data::ParamData*>(
            data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
        data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
        while (param->m_Name == nullptr || std::strcmp(param->m_Name, "AUDIENCE_LECTURE_X_WAIT_FRAME") != 0) {
            param++;
        }
        f32 waitFrame = param->m_Value;
        m_State = 3;
        m_ActWaitTime = waitFrame;
        audience = g_BattleWork->m_Audience;
    }
    audience->soundNoize();
}

/**
 * A frame of choosing the command, through the ring menu, the lists and the choice of the target. True once
 * the command is settled.
 */
bool CommandWork::commandInput() {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* actUnit = wp->m_Units[static_cast<u32>(wp->m_AttackUnitId)];
    AudienceWork* audience = wp->m_Audience;

    if (audience->m_PresentItem != nullptr && static_cast<u32>(audience->m_PresentTargetId + 1) <= 0x40) {
        const fld::item::ItemData* itemData = fld::data::GetItemData(audience->m_PresentItem);
        if (itemData != nullptr && std::strcmp(itemData->id, "ITEM_NULL") != 0) {
            m_EventStarted = (m_State & ~1) == 0xe ? 2 : 1;
            endCommandInput();
            m_PrevActKind = m_ActKind;
            m_ActKind = ACTKIND_PRESENT_ITEM;
            m_State = 0x24;
            SetACHelpDisp(ACHELP_STATE_HIDDEN, true);
        }
    }

    if (g_BattleWork->m_Audience->m_BaseFlags & AUDIENCE_BASE_FLAG_MULTI_ITEM) {
        m_EventStarted = (m_State & ~1) == 0xe ? 2 : 1;
#if TTYD_VERSION >= 101
        // 1.0.1 clears the one-shot event flag here.
        if (m_EventEnded) {
            m_EventEnded = false;
        }
#endif
        endCommandInput();
        m_PrevActKind = m_ActKind;
        m_ActKind = ACTKIND_PRESENT_LOOK;
        m_State = 0x24;
    }

    UpdateRestoreCursor();

    if (m_ChangeRequested) {
        if (m_ChangeTime > 0.0f) {
            m_ChangeTime -= pouch::g_PouchData->fieldTimeStep;
            if (m_ChangeTime <= 0.0f) {
                snd::g_Battle->m_RequestCommand = true;
                snd::g_Battle->m_RequestMain = false;
            }
        }
    } else if (g_BtlPads[0].m_Hold[0] & BTLPAD_HOLD_INTERRUPT_WAIT) {
        m_ChangeRequested = true;
    }

    UpdateMarioDangerVoice(g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId));

    // FAKE: an s32 tested by its low bit; a bool turns the `if (main...())` arms into an `orr`.
    s32 loop = 0;
    s32 back;
    while (true) {
        switch (m_State) {
        case 0:
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND_SHORTCUT_DIRECT) {
                g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_DIRECT;
                selectWeaponDecide(m_ActKind, 0);
                BeginWeaponTargetSelect(this, false);
                break;
            }
            if (m_EventStarted != 0) {
                if (static_cast<u32>(m_ActKind - 9) <= 2) {
                    m_ActKind = m_PrevActKind;
                }
                if (m_EventStarted == 2) {
                    m_EventStarted = 0;
                }
            }
            StartEnemyHPGauges();
            m_EventEnded = false;
            g_BattleWork->m_BattleFlags2 |= BATTLEFLAG2_STATUS_DISP | BATTLEFLAG2_STATUS_WAIT;
            actUnit->changeDefaultPose();
            if (static_cast<u32>(actUnit->m_MultiItemState - 6) < 5) {
                m_State = 6;
                break;
            }
            openRing(0);
            m_State = 2;
            StartKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>(), 0);
            break;

        case 1:
            openRing(1);
            EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
            m_State = 2;
            StartKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>(), 0);
            break;

        case 2:
            if (mainRing()) {
                loop = 1;
            }
            break;

        case 3:
            if (m_ActWaitTime > 0.0f) {
                m_ActWaitTime -= pouch::g_PouchData->fieldTimeStep;
            } else if (startAudienceAttack()) {
                HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 0);
            }
            break;

        case 4:
            m_State = 5;
            m_Event = unit::RunEvent("_btl_cmd_error_msg_event", "btl_cmd_error_msg_event", 0);
            // fall through
        case 5:
            if (!unit::IsRunningEvent(as::ContextHandle(m_Event))) {
                m_Event.reset();
                m_State = 1;
                loop = 1;
            }
            break;

        case 6:
        case 7: {
            StartKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>(), 1);
            if (IsShortcutActive(m_ActKind)) {
                selectWeaponDecide(m_ActKind, 0);
                BeginWeaponTargetSelect(this, true);
                break;
            }
            if (m_State == 6) {
                BTLUNIT* unit;
                if (m_ActKind == seq::ACTCLASS_ITEM &&
                    (actUnit->m_Badge2kaiItem != 0 || actUnit->m_Badge3kaiItem != 0)) {
                    if (actUnit->m_MultiItemState != 0) {
                        openWeaponList(seq::ACTCLASS_ITEM, 0);
                    } else {
                        openWeaponList(seq::ACTCLASS_ITEM, 1);
                    }
                } else if (m_ActKind == ACTKIND_PRESENT_ITEM &&
                           (unit = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId)) != nullptr &&
                           static_cast<u32>(unit->m_MultiItemState - 6) <= 4) {
                    m_ActKind = seq::ACTCLASS_ITEM;
                    openWeaponList(seq::ACTCLASS_ITEM, 0);
                } else {
                    openWeaponList(m_ActKind, 1);
                }
            } else {
                openWeaponList(m_ActKind, 4);
            }
            m_State = 9;
            UpdateRestoreCursor();
            break;
        }

        case 8:
            m_State = 9;
            UpdateRestoreCursor();
            break;

        case 9:
            if (mainOperationList(m_ActKind)) {
                loop = 1;
            }
            break;

        case 0xa:
            m_State = 0xb;
            m_Event = unit::RunEvent("_btl_cmd_error_msg_event", "btl_cmd_error_msg_event", 0);
            // fall through
        case 0xb:
            if (!unit::IsRunningEvent(as::ContextHandle(m_Event))) {
                m_Event.reset();
                m_State = 8;
                loop = 1;
            }
            break;

        case 0xc: {
            CommandCursor* cursor = GetMenuCursor(this, m_ActKind, g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId));
            const data::WEAPON* weapon = m_Weapons[cursor->m_Index].m_Weapon;
            g_ACHelpDisp.m_Message = weapon->m_MsgAc;
            SetACHelpDisp(2, true);
            m_State = 0xd;
            break;
        }

        case 0xd: {
            s32 actKind = m_ActKind;
            changeFightingPose2();
            CommandCursor* cursor = GetMenuCursor(this, actKind, g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId));
            ResampleTargetsKeepCurrent();
            const data::WEAPON* weapon = m_Weapons[cursor->m_Index].m_Weapon;
            WeaponTargetWork* work = &g_WeaponTargetWork;
            if (weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_SINGLE) {
                if ((g_BtlPads[0].m_Repeat[0] & PAD_KEY_RIGHT) || (g_BtlPads[0].m_Trigger[0] & PAD_KEY_RIGHT)) {
                    work->m_Current++;
                    if (work->m_Current >= work->m_TargetCount) {
                        work->m_Current = 0;
                    }
                    if (work->m_TargetCount >= 2) {
                        snd::se::Play("", "SE_BTL_SYS_Enemy_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                if ((g_BtlPads[0].m_Repeat[0] & PAD_KEY_LEFT) || (g_BtlPads[0].m_Trigger[0] & PAD_KEY_LEFT)) {
                    work->m_Current--;
                    if (work->m_Current < 0) {
                        work->m_Current = work->m_TargetCount - 1;
                    }
                    if (work->m_TargetCount > 1) {
                        snd::se::Play("", "SE_BTL_SYS_Enemy_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
            }
            if (g_BtlPads[0].m_Trigger[0] & BTLPAD_B) {
                if (IsShortcutActive(m_ActKind)) {
                    snd::se::Play("", "SE_BTL_SYS_Ring_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
                } else {
                    snd::se::Play("", "SE_BTL_SYS_Enemy_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                g_BattleWork->m_Camera->setMode(0, 0);
                m_Flags &= ~COMMAND_FLAG_SELECT_TARGET;
                g_BattleWork->m_UIManager->getUI<ui::UIEnemyName>()->end();
                m_State = 7;
                SetACHelpDisp(ACHELP_STATE_HIDDEN, true);
                actUnit->changeDefaultPose();
                if (IsShortcutActive(m_ActKind)) {
                    m_State = 1;
                }
                break;
            }
            if (startAudienceAttack()) {
                m_EventStarted = 1;
                g_BattleWork->m_Camera->setMode(0, 0);
                m_Flags &= ~(COMMAND_FLAG_SELECT_TARGET | COMMAND_FLAG_OPENED);
                g_BattleWork->m_UIManager->getUI<ui::UIEnemyName>()->end();
                SetACHelpDisp(ACHELP_STATE_HIDDEN, true);
                break;
            }
            if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
                if (m_ActKind == ACTKIND_PRESENT_ITEM) {
                    break;
                }
                snd::se::Play("", "SE_BTL_SYS_Enemmy_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                m_State = 0x24;
                g_BattleWork->m_Camera->setMode(0, 0);
                m_Flags &= ~(COMMAND_FLAG_SELECT_TARGET | COMMAND_FLAG_OPENED);
                g_BattleWork->m_UIManager->getUI<ui::UIEnemyName>()->end();
                if (IsShortcutActive(m_ActKind)) {
                    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->hidePinch();
                } else {
                    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
                }
                HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 0);
                EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
                if (actKind == seq::ACTCLASS_ITEM && actUnit->m_MultiItemState == 0) {
                    if (m_MultiItemKind == 2) {
                        actUnit->m_MultiItemState = 9;
                        actUnit->payWeaponCost(data::GetWeapon(g_Weapon2kaiItem));
                    } else if (m_MultiItemKind == 3) {
                        actUnit->m_MultiItemState = 6;
                        actUnit->payWeaponCost(data::GetWeapon(g_Weapon3kaiItem));
                    }
                }
                SetACHelpDisp(ACHELP_STATE_SHOWN, false);
                loop = 1;
            }
            break;
        }

        case 0xe: {
            m_MultiItemMsgCursor.m_Index = 0;
            m_MultiItemMsgCursor.m_Top = 0;
            m_State = 0xf;
            m_MultiItemMsgCursor.m_Num = 2;
            m_Event = unit::RunEvent("select_msg", "btl_multi_item_cmd_msg_event", 0);
            m_Flags &= ~COMMAND_FLAG_OPENED;
            UpdateRestoreCursor();
            SetACHelpDisp(ACHELP_STATE_HIDDEN, true);
            ui::UIRingCommand* ring = g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>();
            s32 num = ring->m_Cursor->m_Num;
            if (num > 0) {
                s32 index = ring->m_Cursor->m_Index;
                for (s32 i = 0; i < num; i++) {
                    index = (index + 1 < num) ? (index + 1) : 0;
                }
                ring->m_Buttons[index].m_Layer->changeAnime("Btn_Main_Out2", 0, 1, 0.0f);
            }
            break;
        }

        case 0xf:
            if (waitCommandEvent()) {
                loop = 1;
            }
            break;

        case 0x10:
            back = 1;
            goto openMultiItem;
        case 0x11:
            back = 0;
        openMultiItem: {
            makeMultiItemTable();
            g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->openMultiItem(back);
            m_Flags |= COMMAND_FLAG_RING_LIST;
            m_State = 0x13;
            UpdateRestoreCursor();
            break;
        }

        case 0x12:
            m_State = 0x13;
            UpdateRestoreCursor();
            break;

        case 0x13:
            if (mainRingList()) {
                loop = 1;
            }
            break;

        case 0x14:
            m_State = 0x15;
            m_Event = unit::RunEvent("_btl_cmd_error_msg_event", "btl_cmd_error_msg_event", 0);
            // fall through
        case 0x15:
            if (!unit::IsRunningEvent(as::ContextHandle(m_Event))) {
                m_Event.reset();
                m_State = 0x12;
                loop = 1;
            }
            break;

        case 0x16:
        case 0x17: {
            StartKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>(), 1);
            s32 back = m_State == 0x16;
            makeOperationTable();
            g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->openOperation(back);
            m_Flags |= COMMAND_FLAG_OPENED | COMMAND_FLAG_SUB_LIST;
            m_State = 0x19;
            UpdateRestoreCursor();
            break;
        }

        case 0x18:
            m_State = 0x19;
            UpdateRestoreCursor();
            break;

        case 0x19:
            if (mainSubListOverRing()) {
                loop = 1;
            }
            break;

        case 0x1a:
            m_State = 0x1b;
            m_Event = unit::RunEvent("_btl_cmd_error_msg_event", "btl_cmd_error_msg_event", 0);
            // fall through
        case 0x1b:
            if (!unit::IsRunningEvent(as::ContextHandle(m_Event))) {
                m_Event.reset();
                m_State = 0x18;
                loop = 1;
            }
            break;

        case 0x1c:
        case 0x1d: {
            StartKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>(), 1);
            s32 back = m_State == 0x1c;
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                makePartyTable();
                g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->openChangePartyKeep(back);
            } else {
                g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->openChangeParty(back);
            }
            m_Flags |= COMMAND_FLAG_OPENED | COMMAND_FLAG_KEY_ASSIGN_LIST;
            m_State = 0x1e;
            UpdateRestoreCursor();
            break;
        }

        case 0x1e:
            if (mainSubList()) {
                loop = 1;
            }
            break;

        case 0x1f: {
            StartKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>(), 1);
            s32 back = m_State == 0x1f;
            makeMonosiriTable();
            g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->openMonosiri(back);
            m_Flags |= COMMAND_FLAG_OPENED | COMMAND_FLAG_MONOSIRI_LIST;
            m_State = 0x21;
            UpdateRestoreCursor();
            [[fallthrough]];
        }

        case 0x20:
            m_State = 0x21;
            UpdateRestoreCursor();
            break;

        case 0x21:
            if (mainMonosiriList()) {
                loop = 1;
            }
            break;

        case 0x22:
            m_State = 0x23;
            m_Event = unit::RunEvent("_btl_cmd_error_msg_event", "btl_monosiri_cmd_error_msg_event", 0);
            // fall through
        case 0x23:
            if (!unit::IsRunningEvent(as::ContextHandle(m_Event))) {
                m_Event.reset();
                m_State = 0x20;
                loop = 1;
            }
            break;

        case 0x24: {
            setAttackEvent(actUnit, this);
            m_Flags &= ~COMMAND_FLAG_OPENED;
            g_BattleWork->m_BattleFlags2 &= ~(BATTLEFLAG2_STATUS_DISP | BATTLEFLAG2_STATUS_WAIT);
            if (g_ACHelpDisp.m_State >= 4 && g_ACHelpDisp.m_State <= 6) {
                g_ACHelpDisp.m_Message = nullptr;
                g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
                g_ACHelpDisp.m_Closing = true;
                g_ACHelpDisp.m_Speed = 10.0f;
            }
            snd::g_Battle->m_RequestCommand = false;
            snd::g_Battle->m_RequestMain = true;
            if (m_ActKind != ACTKIND_PRESENT_ITEM && m_ActKind != ACTKIND_PRESENT_LOOK &&
                m_ActKind != seq::ACTCLASS_CHANGE_POSITION &&
                (m_ActKind != seq::ACTCLASS_OPERATION ||
                 (m_OperationKind != seq::ACT_OPERATION_CHANGE && m_OperationKind != seq::ACT_OPERATION_DEFEND))) {
                AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
                sound->m_Noize = false;
                sound->m_NoizeCount = 0.0f;
                if (sound->m_NoizeVoice.isValid()) {
                    snd::se::SetVolumeEx(sound->m_NoizeVoice, 0.0f, static_cast<f32>(g_AudienceNoizeFadeTime));
                }
                StopCrisisVoices();
            }
            return true;
        }
        }

        if (m_EventStarted == 0) {
            if (!(loop & 1)) {
                return false;
            }
            loop = 0;
        } else {
            UpdateRestoreCursor();
        }
    }
}

void CommandWork::endCommandInput() {
    m_Flags &= ~(COMMAND_FLAG_RING | COMMAND_FLAG_OPERATION_LIST | COMMAND_FLAG_SUB_LIST | COMMAND_FLAG_KEY_ASSIGN_LIST |
                 COMMAND_FLAG_SELECT_TARGET | 0x100000);
    ui::Manager* ui = g_BattleWork->m_UIManager;
    ui->getUI<ui::UIRingCommand>()->end(0, 0);
    ui::UIAudienceAttack* attack = g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>();
    if (attack->m_State != 0 && attack->m_State != 3) {
        attack->m_Button->hide();
        attack->m_Button->deleteAnime(0);
        attack->m_State = 0;
    }
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    g_BattleWork->m_UIManager->getUI<ui::UIEnemyName>()->end();
    // The menu's script event is stopped if it still runs.
    if (unit::IsRunningEvent(m_Event)) {
        as::ContextHandle event(m_Event.get());
        as::g_Manager->stopContext(event, true);
    }
}

/**
 * Starts an attack on the audience when X is pressed while a member is about to throw something: that member
 * becomes the target, and the others put their things away. True if it did.
 */
bool CommandWork::startAudienceAttack() {
    if (!(g_BtlPads[0].m_Trigger[0] & BTLPAD_X)) {
        return false;
    }
    BTLUNIT* mario;
    for (s32 i = 0;; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_KindId == UNITKIND_MARIO && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            mario = unit;
            break;
        }
    }
    if (mario->m_Attribute & unit::UNITATTR_Hide) {
        return false;
    }
    AudienceWork* aud = g_BattleWork->m_Audience;
    AudienceMember* member = aud->m_Members;
    for (s32 i = 0; i < AUDIENCE_MAX; i++, member++) {
        if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == audience::BATTLE_AUDIENCE_FLAG_ENABLE &&
            member->m_ItemOnIndex != -1) {
            AudienceItem& item = aud->m_Items[member->m_ItemOnIndex];
            if ((item.m_Seq < 5 || item.m_Seq == 7) && (item.m_Flags & audience::BATTLE_AUDIENCEITEM_FLAG_DRAW)) {
                aud->m_AttackAudienceNo = i;
                aud->m_AttackAudienceX = member->m_Position.get_x();
                aud->m_AttackAudienceY = member->m_Position.get_y();
                aud->m_AttackAudienceZ = member->m_Position.get_z() + 3.0f;
                AudienceWork* aud2 = g_BattleWork->m_Audience;
                aud2->m_Members[i].m_Flags |= audience::BATTLE_AUDIENCE_FLAG_ATTACKED_SOON;
                for (s32 j = 0; j < AUDIENCE_MAX; j++) {
                    if (j == i) {
                        continue;
                    }
                    AudienceMember& other = aud2->m_Members[j];
                    if ((other.m_Flags & AUDIENCE_FLAG_SEATED_MASK) == audience::BATTLE_AUDIENCE_FLAG_ENABLE &&
                        other.m_Status == audience::AUDIENCE_STATUS_ITEMON) {
                        AudienceItem& otherItem = aud2->m_Items[other.m_ItemOnIndex];
                        // The other items are dropped; a brick in the air falls on (flag 8).
                        if (std::strcmp(otherItem.m_ItemNo, "ITEM_TRASH_BRICK") == 0) {
                            otherItem.m_Flags |= 8;
                        } else {
                            otherItem.m_Flags = 0;
                        }
                        other.m_ItemOnIndex = -1;
                        aud2->changeStatus(j, audience::AUDIENCE_STATUS_WAIT);
                    }
                }
                endRing();
                if (m_ActKind != ACTKIND_PRESENT_LOOK) {
                    m_PrevActKind = m_ActKind;
                }
                m_ActKind = ACTKIND_AUDIENCE_ATTACK;
                m_State = 0x24;
                return true;
            }
        }
    }
    return false;
}

// The weapons a confused unit's operations 1 and 2 use, Mario's and the partner's. Names invented.
extern const char* g_ConfuseOperationWeaponMario1;
extern const char* g_ConfuseOperationWeaponParty1;
extern const char* g_ConfuseOperationWeaponMario2;
extern const char* g_ConfuseOperationWeaponParty2;

namespace {

// The multi-item use a confused unit drops (BTLUNIT::m_MultiItemState).
const s32 MULTI_ITEM_STATE_CONFUSE_DROP = 3;

// The event a confused unit runs when it does nothing it chose.
const char* const CONFUSE_FLUSTERED_EVENT = "subsetevt_confuse_flustered";

/** A unit work value that holds a string. */
inline unit::UnitWork MakeStringWork(const char* str) {
    unit::UnitWork work;
    work.m_Type = unit::UNITWORK_STRING;
    work.m_Value.str = str;
    return work;
}

/** A unit work value that holds a pointer. */
inline unit::UnitWork MakePointerWork(void* pointer) {
    unit::UnitWork work;
    work.m_Type = unit::UNITWORK_POINTER;
    work.m_Value.pointer = pointer;
    return work;
}

/** A unit work value that holds a number. */
inline unit::UnitWork MakeIntWork(s64 value) {
    unit::UnitWork work;
    work.m_Type = unit::UNITWORK_INT;
    work.m_Value.i = value;
    return work;
}

/** A random number from 0 to `num` - 1. */
inline s32 RandomIndex(s32 num) {
    std::uniform_int_distribution<s32> dist(0, num - 1);
    return dist(math::g_RandomEngine);
}

/** The unit whose turn it is. */
inline BTLUNIT* GetActingUnit() {
    return g_BattleWork->m_Units[static_cast<u32>(g_BattleWork->m_AttackUnitId)];
}

}  // namespace

/**
 * The confused unit (Mario or the partner) picks a menu class at random, then a weapon, an operation or a
 * partner of it at random (GameCube TTYD's BattleCommandInput confused path).
 */
unit::UnitWork CommandWork::chooseConfuseAct(BTLUNIT* unit, bool withItems) {
    s32 picks[21];
    if (unit->m_MultiItemState == MULTI_ITEM_STATE_CONFUSE_DROP) {
        unit->m_MultiItemState = 0;
    }
    if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
        g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
        g_ACHelpDisp.m_Closing = true;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    if (unit->m_Belong != unit::BTL_BELONG_PLAYER ||
        (unit->m_KindId != UNITKIND_MARIO && unit->m_KindId != UNITKIND_PARTY)) {
        return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
    }
    if (m_MultiItemKind != 0) {
        unit->m_MultiItemState = 0;
        m_MultiItemKind = 0;
    }

    // The menu class: neither the items nor the special moves.
    makeActClassTable();
    CommandCursor* classCursor = GetActingUnit()->m_KindId != UNITKIND_MARIO ? &m_PartyActClass : &m_MarioActClass;
    s32 num = 0;
    for (s32 i = 0; i < classCursor->m_Num; i++) {
        if (m_Ring[i].m_Enable && m_Ring[i].m_Kind != seq::ACTCLASS_ITEM && m_Ring[i].m_Kind != seq::ACTCLASS_SUPER_ACTION) {
            picks[num++] = i;
        }
    }
    picks[num] = -1;
    if (!(num > 0)) {
        return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
    }
    classCursor->m_Index = picks[RandomIndex(num)];
    const CommandRingItem& ring = m_Ring[classCursor->m_Index];
    m_ActKind = ring.m_Kind;
    if (!ring.m_Enable) {
        return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
    }

    switch (m_ActKind) {
    case seq::ACTCLASS_JUMP:
    case seq::ACTCLASS_HAMMER:
    case seq::ACTCLASS_ITEM:
    case seq::ACTCLASS_SUPER_ACTION:
    case seq::ACTCLASS_PARTY_TECH: {
        // A weapon of the class that hits one target and allows it.
        makeSelectWeaponTable(m_ActKind);
        s32 kind = m_ActKind;
        CommandCursor* cursor = GetMenuCursor(this, kind, g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId));
        num = 0;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            const data::WEAPON* weapon = m_Weapons[i].m_Weapon;
            if (m_Weapons[i].m_Enable && (weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_CONFUSE) &&
                (weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_COUNT_MASK) == data::WEAPON_TARGET_FLAG_SINGLE) {
                picks[num++] = i;
            }
        }
        picks[num] = -1;
        if (!(num > 0)) {
            return MakeIntWork(0);
        }
        cursor->m_Index = picks[Irand(num)];
        if (m_Weapons[cursor->m_Index].m_Enable) {
            selectWeaponDecide(m_ActKind, cursor->m_Index);
            data::WEAPON* weapon = m_Weapons[cursor->m_Index].m_Weapon;
            if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_CONFUSE) &&
                (weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_COUNT_MASK) == data::WEAPON_TARGET_FLAG_SINGLE) {
                s32 count = g_WeaponTargetWork.m_TargetCount;
                if (!(count > 0)) {
                    return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
                }
                g_WeaponTargetWork.m_Current = Irand(count);
                return MakePointerWork(weapon);
            }
        }
        break;
    }
    case seq::ACTCLASS_CHANGE_PARTY: {
        // A partner to change to.
        CommandCursor& cursor = m_ChangePartyCursor;
        num = 0;
        for (s32 i = 0; i < cursor.m_Num; i++) {
            if (m_ChangeParty[i].m_Enable) {
                picks[num++] = i;
            }
        }
        picks[num] = -1;
        if (!(num > 0)) {
            return MakeIntWork(0);
        }
        cursor.m_Index = picks[Irand(num)];
        const CommandParty& entry = m_ChangeParty[cursor.m_Index];
        if (!entry.m_Enable) {
            break;
        }
        const std::string& kind = entry.m_Kind;
        m_ChangePartyKind = kind;
        m_PartyActClass.m_Index = 0;
        return MakeStringWork("btldefaultevt_ChangeParty");
    }
    case seq::ACTCLASS_OPERATION: {
        // An operation: the partner change, running away or defending.
        makeOperationTable();
        CommandCursor* cursor = GetActingUnit()->m_KindId != UNITKIND_MARIO ? &m_PartyOperation : &m_MarioOperation;
        num = 0;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            s32 kind = m_Operations[i].m_Kind;
            if (m_Operations[i].m_Enable && (kind == 0 || kind == seq::ACT_OPERATION_ESCAPE ||
                                             kind == seq::ACT_OPERATION_DEFEND)) {
                picks[num++] = i;
            }
        }
        picks[num] = -1;
        if (!(num > 0)) {
            break;
        }
        cursor->m_Index = picks[Irand(num)];
        const CommandOperation& operation = m_Operations[cursor->m_Index];
        if (!operation.m_Enable) {
            break;
        }
        m_OperationKind = operation.m_Kind;
        switch (m_OperationKind) {
        case seq::ACT_OPERATION_CHARGE:
            if (unit->m_KindId == UNITKIND_MARIO) {
                return MakePointerWork(data::GetWeapon(g_ConfuseOperationWeaponMario1));
            }
            return MakePointerWork(data::GetWeapon(g_ConfuseOperationWeaponParty1));
        case seq::ACT_OPERATION_SUPER_CHARGE:
            if (unit->m_KindId == UNITKIND_MARIO) {
                return MakePointerWork(data::GetWeapon(g_ConfuseOperationWeaponMario2));
            }
            return MakePointerWork(data::GetWeapon(g_ConfuseOperationWeaponParty2));
        case seq::ACT_OPERATION_ESCAPE:
            snd::g_Battle->m_RequestCommand = false;
            snd::g_Battle->m_RequestMain = true;
            return MakeStringWork("btldefaultevt_Escape");
        case seq::ACT_OPERATION_APPEAL:
            return MakeStringWork("btldefaultevt_Appeal");
        case seq::ACT_OPERATION_DEFEND:
            if (unit->m_KindId == UNITKIND_MARIO) {
                return MakeStringWork("btldefaultevt_Defend");
            }
            return MakeStringWork("btldefaultevt_DefendParty");
        case seq::ACT_OPERATION_NO_ACT:
            return MakeStringWork("btldefaultevt_Wait");
        case seq::ACT_OPERATION_WAKEUP: {
            // The unit's own event (its data table's entry 2): a string stays one, the rest is
            // taken as a pointer.
            unit::UnitWork data = unit::FindUnitData(unit, BATTLEDATAINDEX_WAKEUP_EVENT);
            s32 type;
            s64 value;
            if (data.m_Type == unit::UNITWORK_STRING) {
                type = unit::UNITWORK_STRING;
                value = data.m_Value.i;
            } else {
                type = unit::UNITWORK_POINTER;
                value = data.getPointer();
            }
            unit::UnitWork work;
            work.m_Type = type;
            work.m_Value.i = value;
            return work;
        }
        case 0: {
            // The partner change, as in the menu class above.
            CommandCursor& party = m_ChangePartyCursor;
            num = 0;
            for (s32 i = 0; i < party.m_Num; i++) {
                if (m_ChangeParty[i].m_Enable) {
                    picks[num++] = i;
                }
            }
            picks[num] = -1;
            if (!(num > 0)) {
                return MakeIntWork(0);
            }
            party.m_Index = picks[Irand(num)];
            const CommandParty& entry = m_ChangeParty[party.m_Index];
            if (!entry.m_Enable) {
                return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
            }
            const std::string& kind = entry.m_Kind;
            m_ChangePartyKind = kind;
            m_PartyActClass.m_Index = 0;
            return MakeStringWork("btldefaultevt_ChangeParty");
        }
        }
        break;
    }
    }
    return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
}

namespace {

/**
 * Whether `unit` may give up its place this turn: no multi-item use running, all its moves left,
 * and not asleep, stopped, frozen or knocked out.
 */
inline bool CanChangePosition(BTLUNIT* unit) {
    if (unit->m_MultiItemState != 0 || unit->m_ThisTurnMaxMoveCount < 1 ||
        unit->m_ThisTurnMaxMoveCount != unit->m_MoveCount) {
        return false;
    }
    static const s32 s_Blocking[] = {STATUS_SLEEP, STATUS_STAN, STATUS_FREEZE, STATUS_DEAD};
    for (s32 status : s_Blocking) {
        s32 turn, power;
        unit->getStatus(status, &turn, &power);
        if (turn != 0) {
            return false;
        }
    }
    return true;
}

}  // namespace

bool CommandWork::checkChangePositionEnable() {
    // No change of place in the lecture on the audience.
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_ATTACK_AUDIENCE) {
        return false;
    }
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* mario = g_BattleWork->m_Units[i];
        if (mario == nullptr || mario->m_KindId != UNITKIND_MARIO || mario->m_Belong != unit::BTL_BELONG_PLAYER) {
            continue;
        }
        if (!CanChangePosition(mario) || (mario->m_Attribute & unit::UNITATTR_Hide)) {
            return false;
        }
        BTLUNIT* party = GetParty();
        if (party == nullptr || !CanChangePosition(party)) {
            return false;
        }
        return party->m_Status.m_OverTurnCount < 1;
    }
    return false;
}

/** Adds `percent` % of the audience's base number to its target (name invented). */
inline void AddAudienceRate(AudienceWork* audience, f32 percent) {
    f32 base = audience->m_BaseNum;
    AddAudienceTarget(audience, percent * 0.01f * base);
}

/**
 * The audience at the end of a battle: it grows by 15% of its base when the group's first unit is above
 * Mario's level, and by 5% for each turn the battle took less than a third of the group's levels (twice their
 * sum over Mario's level plus one) (name invented).
 */
// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) static void AddAudienceForEnemyLevels() {
    const BattleSetGroup* group = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group;
    data::UNITFIXDATA* fix = data::g_UnitFixDataTable.Find(group->m_Units[0].m_Kind);
    data::UNITDATA* first = data::g_UnitDataTable.Find(fix->m_BasicParam);
    s32 firstLevel = first->m_Level;
    s32 level = pouch::g_PouchData->level + 1;
    if (firstLevel > level) {
        AddAudienceRate(g_BattleWork->m_Audience, 15.0f);
        level = pouch::g_PouchData->level + 1;
    }
    s32 num = group->m_UnitNum;
    s32 turn = g_BattleWork->m_Turn;
    s32 sum = 0;
    const BattleSetUnit* unit = group->m_Units;
    for (s32 i = 0; i < num; i++, unit++) {
        fix = data::g_UnitFixDataTable.Find(unit->m_Kind);
        sum += data::g_UnitDataTable.Find(fix->m_BasicParam)->m_Level;
    }
    sum *= 2;
    s32 rate = sum / level;
    if (rate / 3 <= turn) {
        return;
    }
    s32 bonus = rate / 3 - turn;
    AddAudienceRate(g_BattleWork->m_Audience, static_cast<f32>(bonus) * 5.0f);
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
/** Runs the event that takes Koops' shell away after a won battle. */
__attribute__((noinline)) static void RunKouraDeleteEvent() {
    BTLUNIT* mario = g_BattleWork->getMario();
    as::ContextHandle handle = unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "btl_win_koura_delete_event", 0,
                                              "btl_win_koura_delete_event", 0);
    if (handle.get() != nullptr) {
        handle->m_BattleUnitId = mario->m_Id;
    }
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
/** Runs every unit's event for the end of the battle (BATTLEDATAINDEX_EVT_BATTLE_END). */
__attribute__((noinline)) static void RunBattleEndEvents() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: the original reads g_BattleWork at the top of every iteration; without the clobber GVN PRE
        // keeps it in a register on the paths that do not call RunUnitEvent.
        FAKE_CLOBBER();
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || unit->m_DataTable == nullptr) {
            continue;
        }
        const data::BATTLEDATA* entry = unit->m_DataTable;
        if (entry->m_Index == 0) {
            continue;
        }
        do {
            if (entry->m_Index == BATTLEDATAINDEX_EVT_BATTLE_END) {
                if (entry->m_Data.m_Type == unit::UNITWORK_STRING) {
                    const char* event = entry->m_Data.m_Value.str;
                    as::ContextHandle handle = unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName,
                                                                  unit->m_Id, "BattleEndEvent", event, 0);
                    if (handle.get() != nullptr) {
                        handle->m_BattleUnitId = unit->m_Id;
                    }
                }
                break;
            }
            entry++;
        } while (entry->m_Index != 0);
    }
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
/** Clears the work of the battle's end and of the level-up in the CommandWork. */
__attribute__((noinline)) static void ResetSeqEndWork(void* work) {
    struct SeqEndWork {
        s32 endStep;
        f32 endTimer;
        s32 totalStarPoint;
        s32 resultStarPoint;
        s32 resultBonus;
        bool isLevelUp;
        u8 pad_15[0x18 - 0x15];
        s32 lvupStatusCursor;
        s32 lvupStatusSelect;
        s32 lvupStatusNum;
        s32 reserved_1df4;
        s32 reserved_1df8;
        s32 lvupConfirmCursor;
        s32 lvupConfirmSelect;
        s32 lvupConfirmNum;
        u32 lvupDispFlags;
        u8 pad_3c[0x40 - 0x3c];
        as::ContextHandle lvupEventContext;
        u8 pad_58[0x60 - 0x58];
        CommandWork::LvupObject lvupObjects[3];
        s64 winRankWork;
        as::ContextHandle winRankEventContext;
        snd::Handle roomtoneSe;
    };
    SeqEndWork* w = static_cast<SeqEndWork*>(work);
    w->endStep = 0;
    w->endTimer = 0.0f;
    w->totalStarPoint = 0;
    w->resultStarPoint = 0;
    w->resultBonus = 0;
    w->isLevelUp = false;
    w->lvupStatusCursor = 0;
    w->lvupStatusSelect = 0;
    w->lvupStatusNum = 0;
    w->reserved_1df4 = 0;
    w->reserved_1df8 = 0;
    w->lvupConfirmCursor = 0;
    w->lvupConfirmSelect = 0;
    w->lvupConfirmNum = 0;
    w->lvupDispFlags = 0;
    w->lvupEventContext.m_Index = 0x2000;
    w->lvupEventContext.m_Serial = 0;
    w->lvupEventContext.m_Ptr = nullptr;
    w->lvupObjects[0].m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    w->lvupObjects[0].reserved_20 = 0;
    w->lvupObjects[0].reserved_28 = 0;
    w->lvupObjects[0].reserved_30 = 0;
    w->lvupObjects[0].m_ParamDisp = 0;
    w->lvupObjects[0].reserved_3c = 0;
    w->lvupObjects[0].reserved_40 = 0;
    w->lvupObjects[0].reserved_44 = false;

    w->lvupObjects[1].m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    w->lvupObjects[1].m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    w->lvupObjects[2].m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    w->lvupObjects[2].m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    w->lvupObjects[2].reserved_20 = 0;
    w->lvupObjects[2].reserved_30 = 0;

    w->lvupObjects[1].reserved_20 = 0;
    w->lvupObjects[1].reserved_28 = 0;
    w->lvupObjects[1].reserved_30 = 0;
    w->lvupObjects[1].m_ParamDisp = 0;
    w->lvupObjects[1].reserved_3c = 0;
    w->lvupObjects[1].reserved_40 = 0;
    w->lvupObjects[1].reserved_44 = false;
    w->winRankWork = 0;
    w->winRankEventContext.m_Serial = 0;
    w->winRankEventContext.m_Index = 0x2000;
    w->winRankEventContext.m_Ptr = nullptr;
    w->roomtoneSe.clear();
    // FAKE: the annotation hides the value from the optimiser.
    CommandWork::LvupObject* obj2 = reinterpret_cast<CommandWork::LvupObject*>(
                                        __builtin_annotation(reinterpret_cast<uintptr_t>(w->lvupObjects), "fake")) +
                                    2;
    (obj2 - 2)->m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    obj2->reserved_28 = 0;
    obj2->m_ParamDisp = 0;
    obj2->reserved_3c = 0;
    // FAKE: the annotation hides `0ULL` from the optimiser.
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(obj2) + 0x3d) = __builtin_annotation(0ULL, "fake");
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
/** Whether the unit kind is Koops'. */
__attribute__((noinline)) static bool IsNokotarou(const std::string& kind) {
    return kind == "UNITKIND_PARTY_NOKOTAROU";
}

void CommandWork::seqInit() {
    BattleWork* wp = g_BattleWork;
    switch (wp->m_SeqInit) {
    case BTLSEQ_INIT_START:
        wp->m_SeqInit = BTLSEQ_INIT_UNIT_SETUP;
        // falls through
    case BTLSEQ_INIT_UNIT_SETUP:
        UnitSetup();
        g_BattleWork->m_SeqInit = BTLSEQ_INIT_WAIT_INIT_EVENT;
        return;
    case BTLSEQ_INIT_WAIT_INIT_EVENT: {
        bool done = true;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit != nullptr && IsEventRunning(unit->m_InitEventContext)) {
                done = false;
            }
        }
        if (!done) {
            return;
        }
        wp->m_SeqInit = BTLSEQ_INIT_3;
        return;
    }
    case BTLSEQ_INIT_3:
        wp->m_SeqInit = BTLSEQ_INIT_4;
        return;
    case BTLSEQ_INIT_4:
        wp->m_SeqInit = BTLSEQ_INIT_END;
        return;
    case BTLSEQ_INIT_END:
        wp->m_StatusWindowOn = true;
        wp->updateStatusWindow();
        g_BattleWork->m_StatusWindowSystem = true;
        g_BattleWork->updateStatusWindow();
        g_BattleWork->m_SeqStage = BATTLE_STAGE_FIRST_ACT;
        g_BattleWork->m_SeqFirstAct = BTLSEQ_FIRST_ACT_START;
        return;
    default:
        return;
    }
}

void CommandWork::checkPinchStatus(bool first) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: the original reads g_BattleWork at the top of every pass.
        if (BTLUNIT* unit = (*static_cast<BattleWork* volatile*>(&g_BattleWork))->m_Units[i]) {
            unit->checkPinchStatus(first);
        }
    }
    // Mario or the partner in danger, then in a pinch, plays the pinch sound every second.
    BTLUNIT* unit = FindPinchUnit(unit::STATUSFLAG_DANGER);
    bool ok = unit != nullptr && (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) &&
              unit->m_Hp > 0;
    if (!ok) {
        unit = FindPinchUnit(unit::STATUSFLAG_PINCH);
        ok = unit != nullptr && (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) &&
             unit->m_Hp > 0;
    }
    if (!ok) {
        if (BTLUNIT* mario = g_BattleWork->getMario()) {
            mario->m_UnitWork[8].m_Type = unit::UNITWORK_INT;
            mario->m_UnitWork[8].m_Value.i = 0;
        }
        g_BattleWork->m_PinchSoundTimer = 0.0f;
        return;
    }
    g_BattleWork->m_PinchSoundTimer -= pouch::g_PouchData->fieldTimeStep;
    if (g_BattleWork->m_PinchSoundTimer <= 0.0f) {
        g_BattleWork->m_PinchSoundTimer = PINCH_SOUND_INTERVAL;
    }
}

// The slowed unit waits this many turns between moves, or this many when it has none.
const s32 SLOW_WAIT_TURNS = 2;
const s32 SLOW_WAIT_TURNS_NO_MOVE = 4;

/** A random offset in [0, |variance|), or 0 without variance. */
inline s32 TurnOrderRandom(s32 variance) {
    if (variance == 0) {
        return 0;
    }
    std::uniform_int_distribution<s32> dist(0, (variance < 0 ? -variance : variance) - 1);
    return dist(math::g_RandomEngine);
}

void CommandWork::startTurn() {
    StageWork* stage = g_BattleWork->m_StageWork;
    BtlActRec_JudgeTurnRuleKeep();
    g_BattleWork->m_Turn++;
    BattleWork* wp = g_BattleWork;
    if (wp->m_Turn > 1) {
        wp->checkMajinai();
        wp = g_BattleWork;
    }
    wp->m_StatusChangeMsgMask = 0;
    if (wp->m_TurnCount < 100) {
        wp->m_TurnCount++;
    }
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: the original reloads g_BattleWork at the top of every pass (no GVN load PRE), as
        // togenoko_getnum.
        FAKE_CLOBBER();
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        // The moves of the turn: doubled when quick, halved when slow; a slowed unit with one
        // move or none moves only every few turns, and a unit without moves waits (state 11).
        unit->m_MultiItemState = 0;
        unit->m_SlowWaitTurn++;
        s32 moves = unit->m_MaxMoveCount;
        unit->m_MoveCount = moves;
        if (unit->m_Status.m_QuickTurn != 0) {
            moves *= 2;
            unit->m_MoveCount = moves;
        }
        if (unit->m_Status.m_SlowTurn == 0) {
            unit->m_ThisTurnMaxMoveCount = moves;
        } else if (moves >= 2) {
            unit->m_MoveCount = moves / 2;
            unit->m_ThisTurnMaxMoveCount = moves / 2;
        } else {
            s32 waitTurns = unit->m_MaxMoveCount < 1 ? SLOW_WAIT_TURNS_NO_MOVE : SLOW_WAIT_TURNS;
            bool ready = unit->m_SlowWaitTurn >= waitTurns;
            unit->m_MoveCount = ready ? 1 : 0;
            unit->m_MultiItemState = ready ? 0 : UNIT_MOVE_STATE_DONE;
            unit->m_ThisTurnMaxMoveCount = ready ? 1 : 0;
        }
        if (unit->m_ThisTurnMaxMoveCount == 0) {
            unit->m_MoveCount = 0;
            unit->m_MultiItemState = UNIT_MOVE_STATE_DONE;
        }
        // The move priority: the kind's turn order, give or take half its variance.
        unit->m_MovePriority = unit->m_UnitData->m_TurnOrder +
                               TurnOrderRandom(unit->m_UnitData->m_TurnOrderVariance) -
                               unit->m_UnitData->m_TurnOrderVariance / 2;
        if (unit->m_StatusFlags & unit::STATUSFLAG_DEFEND) {
            unit->m_StatusFlags &= ~unit::STATUSFLAG_DEFEND;
            unit::UNITPARTS* parts = unit->getBodyParts();
            parts->m_AnimeFlags = (parts->m_AnimeFlags & ~unit::ANIME_FLAGS_TABLE_MASK) | disp::BTL_ANMFLG_CHANGE_TRG;
            parts->m_MotionSpeed = 1.0f;
        }
        unit->m_TurnAttackedCount = 0;
        unit->m_TurnStartHp = unit->m_Hp;
        unit->m_TurnStartFp = unit->m_Fp;
    }
    g_BattleWork->m_StageWork->turnFog();
    stage->m_NozzleTurnStarted = false;
    stage->m_NozzleWorkStarted = false;
}

void CommandWork::phaseFirstProcess() {
    BattleWork* wp = g_BattleWork;
    wp->m_Command->m_RestoreCursor = 0;
    wp->m_Command->m_EventStarted = 0;
    std::memset(wp->m_UnitOrder, -1, sizeof(wp->m_UnitOrder));
    s32 i;
    s32 num = 0;
    for (i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
        if (unit == nullptr) {
            continue;
        }
        unit->m_MoveColorLvTarget = 255.0f;
        // A unit in the middle of a slowed multi-item use waits.
        if (unit->m_MultiItemState == UNIT_MOVE_STATE_DONE && !unit->checkStatus(STATUS_SLOW)) {
            continue;
        }
        if (unit->m_MovePhase == g_BattleWork->m_Phase && !(unit->m_Attribute & unit::UNITATTR_RealTime)) {
            g_BattleWork->m_UnitOrder[num++] = unit->m_Id;
            unit->m_ProtectId = -1;
        }
    }
    sortPhaseMoveTable(num);
    MakePhaseEventTable();
}

// FAKE: noinline: the original keeps it out of line from phaseFirstProcess.
/**
 * Makes the table of the units that act in a phase, in the order of their place from left to right and of
 * their priority.
 */
__attribute__((noinline)) static void MakePhaseEventTable() {
    BattleWork* wp = g_BattleWork;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        wp->m_PhaseMoveTable[i].m_UnitId = -1;
        wp->m_PhaseMoveTable[i].m_Priority = 0;
    }
    // The units in the order of their place from left to right.
    s32 num = 0;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: the original reads g_BattleWork at the top of every iteration (as RunBattleEndEvents).
        FAKE_CLOBBER();
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || (unit->m_Attribute & unit::UNITATTR_RealTime)) {
            continue;
        }
        PhaseMoveEntry& entry = wp->m_PhaseMoveTable[num++];
        entry.m_UnitId = i;
        f32 x = unit->m_HomePosition.get_x();
        f32 prio = std::fabs(x);
        if (x >= 0.0f) {
            prio = x + 1000.0f;
        }
        entry.m_Priority = static_cast<s32>(prio);
    }
    for (s32 i = 0; i < num - 1; i++) {
        for (s32 j = 0; j < num - i - 1; j++) {
            if (wp->m_PhaseMoveTable[j].m_Priority > wp->m_PhaseMoveTable[j + 1].m_Priority) {
                PhaseMoveEntry swap = wp->m_PhaseMoveTable[j];
                wp->m_PhaseMoveTable[j] = wp->m_PhaseMoveTable[j + 1];
                wp->m_PhaseMoveTable[j + 1] = swap;
            }
        }
    }
}

/**
 * Whether every unit's event has ended and no reaction is left to play. `all` leaves out the damage events,
 * `party` also waits for the attacks' second events.
 */
bool CommandWork::waitAllActiveEvtEndEx(bool all, bool party) {
    BattleWork* wp = g_BattleWork;
    bool done = true;
    BTLUNIT** units = wp->m_Units;
    // FAKE: keeps &m_Units a separate base, computed once at the entry.
    FAKE_VALUE(units);
    s32 i = 0;
    do {
        BTLUNIT* unit = i >= 0 && i < UNIT_MAX ? units[i] : nullptr;
        if (unit != nullptr) {
            if (IsEventRunning(unit->m_PhaseEventContext)) {
                done = false;
            }
            if (IsEventRunning(unit->m_AttackEventContext)) {
                done = false;
            }
            if (party && IsEventRunning(unit->m_AttackSubEventContext)) {
                done = false;
            }
            if (!all && IsEventRunning(unit->m_DamageEventContext)) {
                done = false;
            }
            if (IsEventRunning(unit->m_EntryEventContext)) {
                done = false;
            }
        }
    } while (++i != UNIT_MAX);
    if (!done) {
        return false;
    }
    return !wp->afterReactionMain();
}

/**
 * The units' events, then the stage's: the nozzles, the fog, the falling frame, the map objects' shake and the
 * falling objects (those an enemy holds are not waited for).
 */
// FAKE: weak keeps per-unit DAE from stripping the unused `this` pointer at callers.
__attribute__((weak)) bool CommandWork::waitAllActiveEvtEnd(bool all) {
    StageWork* stage = g_BattleWork->m_StageWork;
    if (!waitAllActiveEvtEndEx(all, false)) {
        return false;
    }
    if (!stage->m_NozzleWaitsEnemy) {
        if (IsEventRunning(stage->m_NozzleTurnEvent[2])) {
            return false;
        }
        if (unit::IsRunningEvent(stage->m_NozzleTurnEvent[0])) {
            return false;
        }
        stage->m_NozzleTurnEvent[0].reset();
        if (unit::IsRunningEvent(stage->m_NozzleTurnEvent[1])) {
            return false;
        }
        stage->m_NozzleTurnEvent[1].reset();
    }
    if (!stage->m_FogWaitsEnemy && IsEventRunning(stage->m_FogEvent)) {
        return false;
    }
    if (IsEventRunning(stage->m_FallFrameEvent)) {
        return false;
    }
    if (!stage->m_MobjShakeWaitsEnemy && IsEventRunning(stage->m_Events[0])) {
        return false;
    }
    if (!stage->m_ObjectFallWaitsEnemy && IsEventRunning(stage->m_ObjectFallEvent)) {
        return false;
    }
    return true;
}

namespace {

/**
 * Whether `unit` is on side `belong` and still in the fight; with `skipPreDead` a unit about to
 * die is out already.
 */
inline bool IsFighting(BTLUNIT* unit, s32 belong, bool skipPreDead) {
    if (unit == nullptr || unit->m_Belong != belong) {
        return false;
    }
    if (skipPreDead && (unit->m_UnitFlags & unit::UNITFLAG_PreDead)) {
        return false;
    }
    s32 turn, power;
    unit->getStatus(STATUS_DEAD, &turn, &power);
    return turn == 0;
}

}  // namespace

/**
 * Marks each side that has lost by its loss condition; the battle is over when two sides have, or when it is
 * escaped from or interrupted (GameCube TTYD's BattleCheckConcluded).
 */
// FAKE: inline, though the original has it out of line: its callers set x0, which it does not read, and
// a
// plain definition loses that argument before the link.
inline bool CommandWork::checkConcluded(bool all) {
    s32 defeated = 0;
    for (s32 i = 0; i < 3; i++) {
        g_BattleWork->m_Alliances[i].m_Defeated = false;
        u32 condition = g_BattleWork->m_Alliances[i].m_LossCondition;
        bool lost = true;
        if (condition != 0) {
            if (condition & BATTLE_LOSS_ALL_UNITS) {
                s32 j;
                for (j = 0; j < UNIT_MAX; j++) {
                    BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, j);
                    if (unit != nullptr && unit->m_Belong == i) {
                        s32 turn, power;
                        unit->getStatus(STATUS_DEAD, &turn, &power);
                        if (turn == 0) {
                            if (all) {
                                if (!(unit->m_UnitFlags & unit::UNITFLAG_PreDead) &&
                                    !(unit->m_Attribute & (unit::UNITATTR_Corpse | unit::UNITATTR_Noncombatant))) {
                                    break;
                                }
                            } else {
                                if (!(unit->m_Attribute & (unit::UNITATTR_Corpse | unit::UNITATTR_Noncombatant))) {
                                    break;
                                }
                            }
                        }
                    }
                }
                if (j >= UNIT_MAX) {
                    g_BattleWork->m_Alliances[i].m_Defeated = true;
                    defeated++;
                    continue;
                }
                lost = false;
            } else {
                lost = false;
            }
            if (!lost) {
                // FAKE: an empty asm that counts as a write to memory, so that values are read again after it.
                FAKE_CLOBBER();
                if (g_BattleWork->m_Alliances[i].m_LossCondition & BATTLE_LOSS_LEADERS) {
                    lost = true;
                    BattleWork* wp = g_BattleWork;
                    for (s32 j = 0; j < UNIT_MAX; j++) {
                        BTLUNIT* unit = wp->m_Units[j];
                        if (unit != nullptr && unit->m_Belong == i && (unit->m_Attribute & unit::UNITATTR_Leader)) {
                            s32 turn, power;
                            unit->getStatus(STATUS_DEAD, &turn, &power);
                            if (turn == 0 && (!all || !(unit->m_UnitFlags & unit::UNITFLAG_PreDead)) &&
                                !(unit->m_Attribute & unit::UNITATTR_Noncombatant)) {
                                lost = false;
                                break;
                            }
                        }
                        wp = g_BattleWork;
                        // FAKE: an empty asm that counts as a write to memory, so that values are read again after it.
                        FAKE_CLOBBER();
                    }
                    if (lost) {
                        wp->m_Alliances[i].m_Defeated = true;
                        defeated++;
                        continue;
                    }
                }
            }
        }
        if (lost) {
            g_BattleWork->m_Alliances[i].m_Defeated = true;
            defeated++;
        }
    }
    if (defeated >= 2) {
        return true;
    }
    return (g_BattleWork->m_BattleFlags & (BATTLEFLAG_ESCAPE | BATTLEFLAG_INTERRUPT)) != 0;
}

void CommandWork::seqMain() {
    switch (g_BattleWork->m_SeqStage) {
    case 0:
        seqInit();
        checkPinchStatus(true);
        return;
    case BATTLE_STAGE_FIRST_ACT:
        checkPinchStatus(false);
        seqFirstAct();
        return;
    case 2:
        checkPinchStatus(false);
        seqTurn();
        return;
    case BATTLE_STAGE_END:
        seqEnd();
        return;
    default:
        return;
    }
}

void CommandWork::sortPhaseMoveTable(s32 num) {
    if (num < 1) {
        BattleWork* wp = g_BattleWork;
        num = 0;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            if (wp->m_UnitOrder[i] == -1) {
                break;
            }
            num++;
        }
    }
    if (num < 2) {
        return;
    }
    // Nearer the middle first, then by the units' move priority.
    for (s32 i = 0; i < num - 1; i++) {
        for (s32 j = 0; j < num - i - 1; j++) {
            u32 a = g_BattleWork->m_UnitOrder[j];
            u32 b = g_BattleWork->m_UnitOrder[j + 1];
            if (fabsf(g_BattleWork->m_Units[a]->m_HomePosition.get_x()) > fabsf(g_BattleWork->m_Units[b]->m_HomePosition.get_x())) {
                g_BattleWork->m_UnitOrder[j] = b;
                g_BattleWork->m_UnitOrder[j + 1] = a;
            }
        }
    }
    for (s32 i = 0; i < num - 1; i++) {
        for (s32 j = 0; j < num - i - 1; j++) {
            u32 a = g_BattleWork->m_UnitOrder[j];
            u32 b = g_BattleWork->m_UnitOrder[j + 1];
            if (g_BattleWork->m_Units[a]->m_MovePriority < g_BattleWork->m_Units[b]->m_MovePriority) {
                g_BattleWork->m_UnitOrder[j] = b;
                g_BattleWork->m_UnitOrder[j + 1] = a;
            }
        }
    }
}

/** Whether a value is zero as its type reads it; false for a value of no known type. */
static inline bool IsZeroWork(const unit::UnitWork& work) {
    switch (work.m_Type) {
    case unit::UNITWORK_STRING:
        return work.m_Value.str == nullptr;
    case unit::UNITWORK_POINTER:
        return work.m_Value.pointer == nullptr;
    case unit::UNITWORK_INT:
        return static_cast<s32>(work.m_Value.i) == 0;
    case unit::UNITWORK_FLOAT:
        return static_cast<s32>(work.m_Value.f) == 0;
    default:
        return false;
    }
}

/** Starts the screen fade `name`, lasting `msec` milliseconds. */
static inline void RunFade(const char* name, s32 msec) {
    fade::g_Manager->runOrNext(0, name, msec, math::Vec3(0.0f, 0.0f, 0.0f));
}

/** Whether a member of the audience still waits for its model. */
static inline bool IsAudienceLoading(AudienceWork* audience) {
    AudienceMember* member = audience->m_Members;
    for (s32 i = 0; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++, member++) {
        if (member->m_ModelRes.get() != nullptr && member->m_Model.get() == nullptr) {
            return true;
        }
    }
    return false;
}

/**
 * The first strike: places the units, runs the attack that opened the battle in the field and waits for its
 * end (GameCube TTYD's btlseqFirstAct).
 */
void CommandWork::seqFirstAct() {
    BattleWork* wp = g_BattleWork;
    s32 firstAttack = wp->m_FieldBattleInfo->m_FirstAttack;
    bool noFirstAttack = firstAttack == 0;
    m_FirstActTimer += pouch::g_PouchData->fieldTimeStep;

    switch (wp->m_SeqFirstAct) {
    case 0x2000000: {
        BattleSetData* setData = wp->m_FieldBattleInfo->m_SetData;
        m_FirstActTimer = 0.0f;
        wp->m_BattleFlags &= ~BATTLE_FLAG_GUARD;
        ResetGuardInput(wp->m_AC);

        if (wp->m_FieldBattleInfo->m_ArenaMatch != 0) {
            wp->m_UIManager->getUI<ui::UIArena>()->entry();
        }

        if (noFirstAttack) {
            g_BattleWork->m_SeqWaitTimer = 0.0f;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                unit->m_Position = math::Vec3(1000.0f, -1000.0f, 0.0f);
                if (unit::FindUnitData(unit, BATTLEDATAINDEX_EVT_PRE_ENTRY).m_Type == unit::UNITWORK_STRING) {
                    as::ContextHandle handle = unit::RunUnitEvent(
                        unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "pre_entry",
                        unit::FindUnitData(unit, BATTLEDATAINDEX_EVT_PRE_ENTRY).getEventFuncName(),
                        0);
                    handle->m_BattleUnitId = unit->m_Id;
                    unit->m_EntryEventContext = handle;
                }
            }
            if (setData->m_Flags & 0x2000) {
                s_HaikeiEntryEvent = unit::RunEvent(
                    g_StageScript.getAs<res::ResScript>(),
                    "_first_attack_haikei_set_entry_event", 0,
                    "_first_attack_haikei_set_entry_event", 0);
            }
            g_BattleWork->m_SeqFirstAct = 0x2000001;
            return;
        }

        f32 wait;
        switch (firstAttack) {
        case 1:
        case 2:
        case 3:
            wait = 10.0f;
            break;
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 16:
        case 17:
        case 18:
        case 0x13:
            wait = 0.0f;
            break;
        default:
            wait = 0.0f;
            break;
        }
        g_BattleWork->m_SeqWaitTimer = wait;
        s_HaikeiEntryEvent = unit::RunEvent(
            g_StageScript.getAs<res::ResScript>(),
            "_first_attack_haikei_set_entry_event", 0,
            "_first_attack_haikei_set_entry_event", 0);
        g_BattleWork->m_BattleFlags |= BATTLEFLAG_FIRST_ATTACK;

        BTLUNIT* attacker;
        BTLUNIT* target;
        GetFirstAttackUnit(&attacker, &target);
        g_BattleWork->m_AttackUnitId = attacker->m_Id;
        attacker->m_Token |= unit::UNITTOKEN_ACT;

        as::ContextHandle ceilHandle = unit::RunUnitEvent(
            target->m_ScriptRes, target->m_UnitData->m_ScriptName, target->m_Id,
            "ceilFall", target->m_DamageEvent.m_Func.getEventFuncName(), 0);
        ceilHandle->m_BattleUnitId = target->m_Id;
        target->m_DamageCode = BTL_CODE_FIRST_ATTACK_POSITION;
        target->m_EntryEventContext = ceilHandle;
        as::g_Manager->executeContext(ceilHandle);

        attacker->m_UnitFlags |= unit::UNITFLAG_Act_ItemNoDisp;
        if (firstAttack <= 6) {
            data::WEAPON* weapon = GetFirstAttackWeapon(firstAttack);
            if (weapon->m_SubScriptFunc != nullptr) {
                unit::LoadSubScript(weapon->m_SubScript, weapon->m_SubScriptFunc);
                attacker->m_AttackEvent.m_Func = weapon->m_AttackEvent;
            }
            attacker->m_AttackEventMode = 0;
            g_BattleWork->m_StatusWindowOn = false;
            g_BattleWork->updateStatusWindow();
        } else if (firstAttack <= 8) {
            data::WEAPON* weapon = GetFirstAttackWeapon(firstAttack);
            attacker->m_AttackEvent.m_Func = weapon->m_AttackEvent;
            attacker->m_AttackEventMode = 0;
            g_BattleWork->m_StatusWindowOn = false;
            g_BattleWork->updateStatusWindow();
        }

        if (attacker->m_Belong == unit::BTL_BELONG_PLAYER) {
            g_BattleWork->m_Audience->enterFew();
        } else {
            AudienceWork* aud = g_BattleWork->m_Audience;
            AddAudienceTarget(aud, static_cast<f32>(aud->m_BaseNum) * (-5.0f * 0.01f));
            BattleWork* bw = g_BattleWork;
            bw->m_BattleFlags |= BATTLE_FLAG_GUARD;
            ResetGuardInput(bw->m_AC);
        }

        {
            as::ContextHandle atkHandle = unit::RunUnitEvent(
                attacker->m_ScriptRes, attacker->m_UnitData->m_ScriptName, attacker->m_Id,
                "attack", attacker->m_AttackEvent.m_Func.getEventFuncName(), 0);
            if (atkHandle.get() != nullptr) {
                atkHandle->m_BattleUnitId = attacker->m_Id;
                attacker->m_AttackEventContext = atkHandle;
            }

            switch (firstAttack) {
            case 1:
            case 2:
            case 3:
            case 4:
            case 5:
            case 6: {
                BTLUNIT* party = g_BattleWork->getParty();
                if (party != nullptr) {
                    as::ContextHandle handle = unit::RunUnitEvent(
                        party->m_ScriptRes, party->m_UnitData->m_ScriptName, party->m_Id, "entry",
                        party->m_EntryEvent.m_Func.getEventFuncName(), 0);
                    handle->m_BattleUnitId = party->m_Id;
                    party->m_EntryEventContext = handle;
                }
                break;
            }
            case 7:
            case 8: {
                BTLUNIT* mario = g_BattleWork->getMario();
                if (mario != nullptr) {
                    as::ContextHandle handle = unit::RunUnitEvent(
                        mario->m_ScriptRes, mario->m_UnitData->m_ScriptName, mario->m_Id, "entry",
                        mario->m_EntryEvent.m_Func.getEventFuncName(), 0);
                    handle->m_BattleUnitId = mario->m_Id;
                    mario->m_EntryEventContext = handle;
                }
                break;
            }
            case 0x13: {
                as::ContextHandle handle = unit::RunUnitEvent(
                    attacker->m_ScriptRes, attacker->m_UnitData->m_ScriptName, attacker->m_Id, "entry",
                    attacker->m_EntryEvent.m_Func.getEventFuncName(), 0);
                handle->m_BattleUnitId = attacker->m_Id;
                attacker->m_EntryEventContext = handle;
                BTLUNIT* mario = g_BattleWork->getMario();
                if (mario != nullptr) {
                    mario->m_Position = math::Vec3(1000.0f, -1000.0f, 0.0f);
                }
                if (GetParty() != nullptr) {
                    mario->m_Position = math::Vec3(1000.0f, -1000.0f, 0.0f);
                }
                break;
            }
            }
        }
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* u = BattleGetUnitPtr(g_BattleWork, i);
            if (u == nullptr) {
                continue;
            }
            if (unit::FindUnitData(u, BATTLEDATAINDEX_EVT_FIRST_ATTACK_ENTRY).m_Type == unit::UNITWORK_STRING) {
                as::ContextHandle handle = unit::RunUnitEvent(
                    u->m_ScriptRes, u->m_UnitData->m_ScriptName, u->m_Id, "pre_entry",
                    unit::FindUnitData(u, BATTLEDATAINDEX_EVT_FIRST_ATTACK_ENTRY).getEventFuncName(), 0);
                handle->m_BattleUnitId = u->m_Id;
                u->m_EntryEventContext = handle;
            }
        }
        g_BattleWork->m_SeqFirstAct = 0x2000001;
        return;
    }

    case 0x2000001: {
        if (IsAudienceLoading(wp->m_Audience)) {
            return;
        }

        wp->m_SeqWaitTimer -= pouch::g_PouchData->fieldTimeStep;
        if (wp->m_SeqWaitTimer > 0.0f) {
            return;
        }

        switch (firstAttack) {
        case 0:
            wp->m_SeqWaitTimer = 50.0f;
            fade::g_Manager->runOrNext(0, "OFF_d_maku_up", 0, math::Vec3(0.0f, 0.0f, 0.0f));
            switch (pouch::g_PouchData->batStageSet) {
            case 0:
                snd::se::Play("", "SE_BTL_CMN_Gymnasium_Curtain_Up", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case 1:
                snd::se::Play("", "SE_BTL_CMN_SmallTheater_Curtain_Up", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case 2:
                snd::se::Play("", "SE_BTL_CMN_LargeTheater_Curtain_Up", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case 3:
                snd::se::Play("", "SE_BTL_CMN_OperaHouse_Curtain_Up", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            }
            break;
        case 0x13:
            wp->m_SeqWaitTimer = 20.0f;
            RunFade("black_in", 400);
            break;
        default:
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* u = wp->m_Units[i];
                if (u != nullptr) {
                    auto* model = u->getBodyParts()->m_Model.get();
                    if (model != nullptr && !model->m_StateReady) {
                        return;
                    }
                }
            }
            wp->m_SeqWaitTimer = 20.0f;
            fade::g_Manager->runOrNext(0, "OFF_d_maku_up", 400, math::Vec3(0.0f, 0.0f, 0.0f));
            switch (pouch::g_PouchData->batStageSet) {
            case 0:
                snd::se::Play("", "SE_BTL_CMN_Gymnasium_Curtain_Up_Fast", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case 1:
                snd::se::Play("", "SE_BTL_CMN_SmallTheater_Curtain_Up_Fast", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case 2:
                snd::se::Play("", "SE_BTL_CMN_LargeTheater_Curtain_Up_Fast", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case 3:
                snd::se::Play("", "SE_BTL_CMN_OperaHouse_Curtain_Up_Fast", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            }
            break;
        }

        s32 stg9 = pouch::GetGswEventNo("STG9_00", -1);
        // FAKE: get_no works on the global pouch and never reads the object; the original passes none.
        const pouch::GswEvent* event;
        if (event->get_no() != stg9) {
            snd::slot::SetVolume("SE_Group", 1.0f, snd::data::GetDefineData("SND_FADE_ULTRA_FAST")->value.f);
        }
        g_BattleWork->m_SeqFirstAct = 0x2000002;
        [[fallthrough]];
    }

    case 0x2000002: {
        BattleWork* bw = g_BattleWork;
        BattleSetData* setData = bw->m_FieldBattleInfo->m_SetData;
        bw->m_SeqWaitTimer -= pouch::g_PouchData->fieldTimeStep;
        if (bw->m_SeqWaitTimer > 0.0f) {
            return;
        }
        if (noFirstAttack && !(setData->m_Flags & 0x2000)) {
            s_HaikeiEntryEvent = unit::RunEvent(
                g_StageScript.getAs<res::ResScript>(),
                "_default_haikei_set_entry_event", 0,
                "_default_haikei_set_entry_event", 0);
        }
        g_BattleWork->m_Audience->soundEnter();
        unit::RunEvent(g_AudienceScript.getAs<res::ResScript>(), "btlataudevtStopEnterSound", 0,
                       "btlataudevtStopEnterSound", 0);
        g_BattleWork->m_SeqFirstAct = 0x2000003;
        [[fallthrough]];
    }

    case 0x2000003: {
        if (unit::IsEventBusy(s_HaikeiEntryEvent)) {
            return;
        }
        if (noFirstAttack) {
            BattleSetData* setData = g_BattleWork->m_FieldBattleInfo->m_SetData;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* u = BattleGetUnitPtr(g_BattleWork, i);
                if (u == nullptr) {
                    continue;
                }
                if (IsZeroWork(u->m_EntryEvent.m_Func)) {
                    as::ContextHandle handle = unit::RunUnitEvent(
                        u->m_UnitData->m_ScriptName, u->m_Id,
                        "entry", "subsetevt_entry_home_position", 0);
                    handle->m_BattleUnitId = u->m_Id;
                    u->m_EntryEventContext = handle;
                    continue;
                }
                if ((setData->m_Flags & 0x100000) &&
                    (u->m_KindId == UNITKIND_MARIO || u->m_KindId == UNITKIND_PARTY)) {
                    u->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
                    u->m_Attribute |= unit::UNITATTR_DispOff;
                    continue;
                }
                const char* func = nullptr;
                if (fld::g_Manager->m_PlayerManager->find("mario") != nullptr &&
                    fld::g_Manager->m_PlayerManager->find("mario")->isYoshiRide() &&
                    (u->m_KindId == UNITKIND_MARIO ||
                     // FAKE: operator==(string, const char*) written out.
                     (u->m_KindBase.size() == 20 &&
                      u->m_KindBase.compare(0, std::string::npos, "UNITKIND_PARTY_YOSHI", 20) == 0))) {
                    func = reinterpret_cast<const char*>(
                        unit::FindUnitData(u, BATTLEDATAINDEX_EVT_YOSHIRIDE_BTL_ENTER).getEventFunc());
                } else {
                    func = u->m_EntryEvent.m_Func.getEventFuncName();
                }
                as::ContextHandle handle = unit::RunUnitEvent(
                    u->m_ScriptRes, u->m_UnitData->m_ScriptName, u->m_Id, "entry", func, 0);
                handle->m_BattleUnitId = u->m_Id;
                u->m_EntryEventContext = handle;
            }
        }
        g_BattleWork->m_SeqFirstAct = 0x2000004;
        [[fallthrough]];
    }

    case 0x2000004: {
        fade::Fade* f = fade::g_Manager->m_Fades[0];
        if (f == nullptr || f->isEnd()) {
            if (g_BattleWork->m_FirstActSe.isValid()) {
                g_BattleWork->m_FirstActSe.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
                g_BattleWork->m_FirstActSe.Invalidate();
            }
            if (!noFirstAttack && (pouch::g_PouchData->countDown.flags & pouch::COUNTDOWN_RUNNING)) {
                pouch::g_PouchData->countDown.flags &= ~(pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED);
            }
        }
        if (waitAllActiveEvtEnd(false)) {
            g_BattleWork->m_StatusWindowOn = true;
            g_BattleWork->updateStatusWindow();
        }
        if (waitAllActiveEvtEnd(false) &&
            (fade::g_Manager->m_Fades[0] == nullptr || fade::g_Manager->m_Fades[0]->isEnd())) {
            if (pouch::g_PouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
                pouch::g_PouchData->countDown.flags &= ~(pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED);
            }
            BattleWork* bw = g_BattleWork;
            bw->m_BattleFlags |= BATTLEFLAG_FIRST_ACT_CURTAIN_OPEN_END;
            m_FirstActTimer = 0.0f;
            bw->m_SeqFirstAct = 0x2000005;
            if (BTLUNIT* u = bw->getUnit(bw->m_AttackUnitId)) {
                u->m_UnitFlags &= ~unit::UNITFLAG_Act_ItemNoDisp;
            }
        }
        return;
    }

    case 0x2000005:
        if (checkConcluded(false)) {
            g_BattleWork->m_Audience->perAct();
            g_BattleWork->m_SeqStage = BATTLE_STAGE_END;
            g_BattleWork->m_SeqEnd = BTLSEQ_END_START;
            return;
        }
        g_BattleWork->m_SeqFirstAct = 0x2000006;
        BattleStatusChangeMsgAdjust();
        [[fallthrough]];

    case 0x2000006:
        if (!waitAllActiveEvtEnd(false) || BattleStatusChangeMsgMain()) {
            return;
        }
        g_BattleWork->m_SeqFirstAct++;
        [[fallthrough]];

    case 0x2000007: {
        BattleWork* bw = g_BattleWork;
        if (!(bw->m_BattleFlags & (BATTLEFLAG_ESCAPE | BATTLEFLAG_INTERRUPT))) {
            bw->m_StatusWindowSystem = true;
            bw->updateStatusWindow();
            bw = g_BattleWork;
        }
        bw->consumeReserveItems();
        g_BattleWork->m_Audience->perAct();
        g_BattleWork->m_SeqFirstAct++;
        [[fallthrough]];
    }

    case 0x2000008: {
        AudienceWork* aud = g_BattleWork->m_Audience;
        if (unit::IsEventRunning(aud->m_Event)) {
            return;
        }
        aud->m_Event.reset();
        if (!checkConcluded(false) && BattleBreakSlot_CheckReaction()) {
            return;
        }
        g_BattleWork->m_SeqFirstAct++;
        [[fallthrough]];
    }

    case 0x2000009:
        if (BattleStatusChangeMsgMain()) {
            return;
        }
        g_BattleWork->m_SeqFirstAct++;
        [[fallthrough]];

    case 0x200000a: {
        if (!waitAllActiveEvtEnd(false)) {
            return;
        }
        BattleWork* bw = g_BattleWork;
        if (bw->m_FieldBattleInfo->m_ArenaMatch != 0 &&
            !bw->m_UIManager->getUI<ui::UIArena>()->isReady()) {
            return;
        }
        if (!g_BattleWork->m_UIManager->getUI<ui::UIMessage>()->isReady()) {
            return;
        }
        bw = g_BattleWork;
        bw->m_BattleFlags &= ~BATTLE_FLAG_GUARD;
        ResetGuardInput(bw->m_AC);
        if (bw->m_FieldBattleInfo->m_SetData->m_Flags & BATTLESET_FLAG_NO_ESCAPE) {
            bw->m_StageWork->closeWall();
            g_BattleWork->m_SeqFirstAct = 0x200000b;
        } else {
            g_BattleWork->m_SeqFirstAct = 0x200000c;
        }
        return;
    }

    case 0x200000b: {
        as::ContextHandle& wallEvent = wp->m_StageWork->m_CloseWallEvent;
        IsEventRunning(wallEvent);
        if (unit::IsEventBusy(wallEvent)) {
            return;
        }
        wp->m_SeqFirstAct = 0x200000c;
        return;
    }

    case 0x200000c: {
        wp->m_NanikaLuckEvent.reset();
        bool lucky = false;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* u = BattleGetUnitPtr(g_BattleWork, i);
            if (u != nullptr && u->m_BadgeNanikaLucky != 0) {
                if (!u->checkStatus(STATUS_DEAD)) {
                    lucky = true;
                }
            }
        }
        if (lucky) {
            as::ContextHandle h = unit::RunEvent("nanika_luck_event", "btl_nanika_luck_event", 0);
            h->m_BattleUnitId = unit::BTLID_SYSTEM;
            BattleWork* bw = g_BattleWork;
            bw->m_NanikaLuckEvent = h;
            bw->m_StatusChangeMsgMask = static_cast<u64>(-1);
            BattleStatusChangeMsgAdjust();
            g_BattleWork->m_SeqFirstAct = 0x200000d;
            g_BattleWork->m_NanikaLuckTimer = 0.0f;
        } else {
            g_BattleWork->m_SeqFirstAct = 0x200000e;
        }
        return;
    }

    case 0x200000d: {
        if (wp->m_NanikaLuckTimer < 300.0f) {
            wp->m_NanikaLuckTimer += pouch::g_PouchData->fieldTimeStep;
        }
        bool done = !IsEventRunning(wp->m_NanikaLuckEvent);
        bool evtEnd = waitAllActiveEvtEnd(false);
        if (!BattleStatusChangeMsgMain() && (done & evtEnd)) {
            g_BattleWork->m_SeqFirstAct = 0x200000e;
        }
        return;
    }

    case 0x200000e:
        if (wp->m_BattleFlags & BATTLEFLAG_FIRST_ATTACK) {
            wp->m_SeqFirstAct = 0x2000010;
            return;
        }
        wp->m_StageWork->nozzleWorkCheck(false, 2);
        g_BattleWork->m_SeqFirstAct = 0x200000f;
        [[fallthrough]];

    case 0x200000f:
        if (!waitAllActiveEvtEnd(false)) {
            return;
        }
        g_BattleWork->m_SeqFirstAct = 0x2000010;
        [[fallthrough]];

    case 0x2000010:
        if (m_FirstActTimer < 30.0f) {
            return;
        }
        g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_FIRST_ATTACK;
        g_BattleWork->m_SeqStage = 2;
        g_BattleWork->m_SeqTurn = 0x3000000;
        return;
    }
}

// FAKE: always_inline: keeps seqEnd's local helpers inlined as in the original under -O3 / ThinLTO.
/** Runs an event of `u`'s script and marks its context as the unit's; false when it does not start. */
__attribute__((always_inline)) static inline bool StartOwnedUnitEvent(unit::BTLUNIT* u, const char* eventName,
                                                                 const char* funcName, as::ContextHandle& out) {
    as::ContextHandle handle =
        unit::RunUnitEvent(u->m_ScriptRes, u->m_UnitData->m_ScriptName, u->m_Id, eventName, funcName, 0);
    if (handle.get() != nullptr) {
        handle->m_BattleUnitId = u->m_Id;
        out = handle;
        return true;
    }
    return false;
}

/** UnitWork::getEventFunc with a case per tag (the party's reborn event). */
static inline s64 EventFuncByTag(const unit::UnitWork& func) {
    switch (func.m_Type) {
    case unit::UNITWORK_STRING:
        return reinterpret_cast<s64>(func.m_Value.str);
    case unit::UNITWORK_POINTER:
        return reinterpret_cast<s64>(func.m_Value.pointer);
    case unit::UNITWORK_INT:
        return func.m_Value.i;
    default:
        return 0;
    }
}

/** The same with the event function taken from a data value (read after the unit's script). */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void StartOwnedUnitDataEvent(unit::BTLUNIT* u, const char* eventName,
                                                                     const unit::UnitWork& func,
                                                                     as::ContextHandle& out) {
    as::ContextHandle handle =
        unit::RunUnitEvent(u->m_ScriptRes, u->m_UnitData->m_ScriptName, u->m_Id, eventName,
                           reinterpret_cast<const char*>(EventFuncByTag(func)), 0);
    if (handle.get() != nullptr) {
        handle->m_BattleUnitId = u->m_Id;
        out = handle;
    }
}

/** Runs the event `u`'s data table holds at `index`; false without one. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline bool RunDataEventForIndex(unit::BTLUNIT* u, s32 index,
                                                                  const char* eventName, as::ContextHandle& out) {
    if (u->m_DataTable == nullptr) {
        return false;
    }
    for (const data::BATTLEDATA* entry = u->m_DataTable; entry->m_Index != 0; entry++) {
        if (entry->m_Index == index) {
            if (entry->m_Data.m_Type == unit::UNITWORK_STRING) {
                return StartOwnedUnitEvent(u, eventName, entry->m_Data.m_Value.str, out);
            }
            break;
        }
    }
    return false;
}

/** Points the camera at the winners. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void SetWinCamera(BattleSetData* setData) {
    u32 flags = g_BattleWork->m_BattleFlags;
    BattleCamera* camera = g_BattleWork->m_Camera;
    camera->setMode(0, (flags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) ? 0x15 : 0x14);
    if (BattleCamera* cam = g_BattleWork->m_Camera; cam->m_PriLimit <= 0) {
        cam->m_MoveSpeedLv = 7;
        cam->m_ZoomSpeedLv = 7;
    }
    if (BattleCamera* cam = g_BattleWork->m_Camera; cam->m_PriLimit <= 0) {
        cam->m_PosOffset = math::Vec3();
        cam->m_Flags |= CAMERA_FLAG_POS_OFFSET;
    }
    if (setData->m_Group->m_StarPointBonus != 0) {
        snd::g_GogoS->m_Battle->SetVolume(0.7f, static_cast<f32>(snd::SND_FADE_FAST));
    }
}

/** Compares the story's progress with the event `name`. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline s32 CompareEventInline(const as::string& name) {
    // FAKE: CompareNo works on the global pouch and never reads its object.
    const pouch::GswEvent* event;
    return event->CompareNo(name.c_str());
}

/** The story's progress. */
__attribute__((always_inline)) static inline s32 GetEventNoInline() {
    // FAKE: get_no works on the global pouch and never reads its object.
    const pouch::GswEvent* event;
    return event->get_no();
}

/** A copy of the handle `src`. */
__attribute__((always_inline)) static inline as::ContextHandle CopyContextHandle(const as::ContextHandle& src) {
    as::ContextHandle h;
    h = src;
    return h;
}

/** Stops the event `h` names. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void KillEventVal(as::ContextHandle h) {
    unit::KillEvent(h);
}

/** Whether the event `h` names runs. */
// FAKE: always_inline.
__attribute__((always_inline)) static inline bool IsRunningEventVal(as::ContextHandle h) {
    return unit::IsRunningEvent(h);
}

/** Moves the level-up cursor to HP, FP or BP. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void SelectLvupStat(s32 cursor) {
    switch (cursor) {
    case ui::LEVEL_UP_SELECT_HP:
        g_BattleWork->m_UIManager->getUI<ui::UILevelUp>()->selectHP();
        break;
    case ui::LEVEL_UP_SELECT_FP:
        g_BattleWork->m_UIManager->getUI<ui::UILevelUp>()->selectFP();
        break;
    case ui::LEVEL_UP_SELECT_BP:
        g_BattleWork->m_UIManager->getUI<ui::UILevelUp>()->selectBP();
        break;
    }
}

// FAKE: always_inline: the original's ThinLTO inlines soundFeverStop, IsRunningEvent,
// BattleCamera::setMode(0, 0x16), and fade::Manager::runOrNext at these switch sites; under LLVM 13's
// ColdThreshold (45) our ThinLTO keeps them out of line.
/** Fades the audience's fever loop out. */
__attribute__((always_inline)) static inline void StopFeverVoiceInline() {
    AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
    snd::se::Stop(sound->m_FeverVoice, snd::Fade(500.0f));
    sound->m_FeverVoice.Invalidate();
    snd::slot::SetVolume("SE_Voice_Audience_Fever", 1.0f, 500.0f);
}

/** Sets the camera's mode for a request of priority 0, with everything else at rest. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void CameraSetMode0Inline(BattleCamera* cam, s32 mode) {
    if (cam->m_PriLimit > 0) {
        return;
    }
    cam->m_Mode = mode;
    cam->m_PosOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    cam->m_Zoom = 0.0f;
    cam->m_MoveSpeedLv = 1;
    cam->m_ModeCount = 0;
    cam->m_ZoomSpeedLv = 1;
    cam->m_ModeStep = 0;
    cam->m_ModeReset = true;
    cam->m_Limit = false;
    u32 flags = cam->m_Flags;
    if (cam->m_PriLimit < 1) {
        flags &= ~(CAMERA_FLAG_NO_MOVE_X | CAMERA_FLAG_NO_MOVE_Y | CAMERA_FLAG_NO_MOVE_Z | CAMERA_FLAG_POS_OFFSET);
    }
    cam->m_Flags = flags & ~CAMERA_FLAG_POS_OFFSET;
}

/** Whether the context `handle` names is registered and runs. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline bool IsRunningEventInline(const as::ContextHandle& handle) {
    as::Context* ctx = handle.get();
    if (ctx == nullptr) {
        return false;
    }
    u32 idx = ctx->m_HandleIndex;
    return idx != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[idx].ptr == ctx &&
           ctx->m_State == as::Context::STATE_RUNNING;
}

// FAKE: IsRunningEventInline with the handle's serial read before the table entry is tested and no
// select on it, as the original's code in state 0x7000020.
/** The same, looking the handle up by its serial first. */
__attribute__((always_inline)) static inline bool IsRunningEventSerialFirstInline(const as::ContextHandle& handle) {
    u32 index = handle.m_Index;
    if (index == as::HandlePtr::INVALID_INDEX) {
        return false;
    }
    u64 serial = handle.m_Serial;
    as::HandleEntry& entry = as::g_HandleTable[index];
    if (entry.ptr == nullptr) {
        return false;
    }
    if (entry.serial != serial) {
        return false;
    }
    as::Context* ctx = static_cast<as::Context*>(entry.ptr);
    u32 idx = ctx->m_HandleIndex;
    return idx != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[idx].ptr == ctx &&
           ctx->m_State == as::Context::STATE_RUNNING;
}

/** Stops the battle fanfare if it plays. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void StopBattleFanfareInline() {
    snd::Voice* fanfare = snd::g_Battle->m_Fanfare.Get<snd::Voice>();
    if (fanfare != nullptr && fanfare->IsActive()) {
        fanfare->Stop(snd::Fade(1000.0f), false);
    }
}

/** Starts the fade `name` on channel `ch`, or the one waiting for it. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline void FadeMgrRunOrNextInline(s32 ch, const char* name, s32 msec) {
    fade::g_Manager->runOrNext(ch, name, msec, math::Vec3());
}

/** The same, on the fade manager's own fields. */
// FAKE: always_inline.
__attribute__((always_inline)) static inline void FadeRunOrNextInline(s32 ch, const char* name, s32 msec) {
    fade::Manager* mgr = fade::g_Manager;
    if (mgr->m_HasNextRun && mgr->m_NextRunChannel == ch) {
        mgr->run(0, mgr->m_NextRunName.c_str(), mgr->m_NextRunMsec, math::Vec3());
        mgr->m_HasNextRun = false;
    } else {
        mgr->run(ch, name, msec, math::Vec3());
    }
}

/**
 * The end of the battle by how it ended (BTLSEQ_END_*): the win with its star points and the level-up, the
 * loss, the escape and the end of the time (GameCube TTYD's btlseqEnd).
 */
void CommandWork::seqEnd() {
    FieldBattleInfo* info = g_BattleWork->m_FieldBattleInfo;
    BattleSetData* setData = info->m_SetData;
    pouch::PouchData* pouchData = pouch::g_PouchData;
    pouch::CountDown& countDown = pouchData->countDown;

    if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_NO_TIME_UP) &&
        static_cast<u32>(g_BattleWork->m_SeqEnd - 0x7000007) <= 0xe &&
        (countDown.flags & (pouch::COUNTDOWN_RUNNING | pouch::COUNTDOWN_ENDED)) ==
            (pouch::COUNTDOWN_RUNNING | pouch::COUNTDOWN_ENDED)) {
        g_BattleWork->m_SeqStage = BATTLE_STAGE_END;
        g_BattleWork->m_SeqEnd = BTLSEQ_END_TIME_UP;
        return;
    }

    switch (g_BattleWork->m_SeqEnd) {
    case BTLSEQ_END_START: {
        g_BattleWork->m_UIManager->getUI<ui::UILevelUp>()->entry();
        g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->entry();
        g_ACHelpDisp.m_Message = nullptr;
        if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
            g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
            g_ACHelpDisp.m_Closing = true;
            g_ACHelpDisp.m_Speed = 10.0f;
        }
        g_BattleWork->m_SeqEnd = 0x7000001;
        break;
    }
    case 0x7000001: {
        s32* endWork = &m_EndStep;
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_REACTION_STAR_POINT) ||
            !g_BattleWork->m_UIManager->getUI<ui::UILevelUp>()->isReady() ||
            !g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->isReady()) {
            return;
        }
        BattleWork* wp = g_BattleWork;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            if (wp->m_Units[i] != nullptr) {
                wp->m_Units[i]->m_MoveColorLvTarget = 255.0f;
            }
        }
        wp->m_BattleFlags &= ~BATTLE_FLAG_GUARD;
        ACWork* ac = wp->m_AC;
        ac->m_ResultACDefence = 0;
        ac->m_GuardInputCount = 0;
        ac->m_GuardInputTime = 0;
        std::memset(&ac->m_GuardInput, 0, sizeof(ACGuardInput));
        wp->m_AC->m_GuardButtonMode = false;
        wp->m_AC->m_CounterButtonMode = false;

        s32 myBelong = mario->m_Belong;
        s32 otherBelong = myBelong;
        // FAKE: expect_with_probability 0.3334: the original tests MONSTER first, so its case carries
        // slightly more weight than PLAYER; the u32 cast keeps the switch 32-bit.
        switch (__builtin_expect_with_probability(static_cast<u32>(myBelong), unit::BTL_BELONG_MONSTER, 0.3334)) {
        case unit::BTL_BELONG_MONSTER:
            otherBelong = unit::BTL_BELONG_PLAYER;
            break;
        case unit::BTL_BELONG_PLAYER:
            otherBelong = unit::BTL_BELONG_MONSTER;
            break;
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_INTERRUPT_DEBUG) {
            info->m_Result = 4;
        } else if (g_BattleWork->m_BattleFlags & BATTLEFLAG_INTERRUPT) {
            info->m_Result = 5;
        } else if (g_BattleWork->m_Alliances[myBelong].m_Defeated) {
            info->m_Result = 3;
        } else if (g_BattleWork->m_Alliances[otherBelong].m_Defeated) {
            info->m_Result = 1;
            pouch::g_PouchData->escapeRate = 0;
        } else if (g_BattleWork->m_BattleFlags & BATTLEFLAG_ESCAPE) {
            info->m_Result = 4;
        }

        switch (info->m_Result) {
        case 1:
            AddAudienceForEnemyLevels();
            g_BattleWork->m_SeqEnd = 0x7000007;
            RunKouraDeleteEvent();
            ::ui::hud::StatusHpDefault();
            break;
        case 3:
            g_BattleWork->m_SeqEnd = 0x7000002;
            break;
        case 4:
            RunBattleEndEvents();
            g_BattleWork->m_SeqEnd = 0x7000025;
            g_BattleWork->m_Audience->soundNoizeStop(1000.0f);
            g_BattleWork->m_Audience->soundFeverStop();
            snd::g_Battle->Stop(1000.0f);
            break;
        default:
            RunBattleEndEvents();
            g_BattleWork->m_SeqEnd = 0x7000025;
            g_BattleWork->m_Audience->soundNoizeStop(1000.0f);
            g_BattleWork->m_Audience->soundFeverStop();
            if (!(CompareEventInline(as::string("STG8_15")) == 0 &&
                  std::strcmp(setData->m_Group->m_Id, "las_29_black_peach_1") == 0)) {
                snd::g_Battle->Stop(1000.0f);
            }
            break;
        }
        ResetSeqEndWork(endWork);
        m_LvupDispFlags = 0;
        *endWork = 0;
        m_WinRankWork = 0;
        break;
    }
    case 0x7000002: {
        if (pouch::g_PouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
            pouch::g_PouchData->countDown.flags |= pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED;
        }
        ui::UIAudience* audienceUI = g_BattleWork->m_UIManager->getUI<ui::UIAudience>();
        audienceUI->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        audienceUI->m_Glow->hide();
        audienceUI->m_State = 2;
        EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
        RunBattleEndEvents();
        if (BattleCamera* cam = g_BattleWork->m_Camera; cam->m_PriLimit <= 0) {
            cam->m_MoveSpeedLv = 2;
            cam->m_ZoomSpeedLv = 2;
        }
        CameraSetMode0Inline(g_BattleWork->m_Camera, 0x16);
        if (BattleCamera* cam = g_BattleWork->m_Camera; cam->m_PriLimit <= 0) {
            cam->m_PosOffset = math::Vec3();
            cam->m_Flags |= CAMERA_FLAG_POS_OFFSET;
        }
        if (setData->m_Flags & 0x40) {
            FadeMgrRunOrNextInline(0, "black_out", 200);
        }
        g_BattleWork->m_Audience->soundNoizeStop(1000.0f);
        StopFeverVoiceInline();
        f32 slowFade = snd::data::GetDefineData("SND_FADE_SLOW")->value.f;
        snd::g_Battle->Stop(slowFade);
        u32 hash = snd::fnd::CalcCrc32("STG9_00", 0);
        // The STG9_00 step before the current one.
        s32 stg9Prev = *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted,
                                                             pouch::s_GswEventTable.m_Count, hash, "STG9_00", 0))
                            ->m_Data -
                        1;
        if (GetEventNoInline() != stg9Prev) {
            snd::slot::SetVolume("SE_Group", 0.0f, snd::data::GetDefineData("SND_FADE_VERY_FAST")->value.f);
            snd::slot::SetVolume("AMB_Master", 0.0f, snd::data::GetDefineData("SND_FADE_VERY_FAST")->value.f);
        }
        g_BattleWork->m_SeqEnd = 0x7000003;
        break;
    }
    case 0x7000003: {
        fade::Fade* fade = fade::g_Manager->m_Fades[0];
        if (fade == nullptr || fade->isEnd()) {
            if (g_BattleWork->m_FieldBattleInfo->m_SetData->m_Flags & 0x40) {
                g_BattleWork->m_SeqEnd = 0x7000027;
            } else {
                wld::fld::g_Manager->m_RequestGameOver = true;
                wld::fld::g_Manager->m_GameOverFrame = 1;
            }
        }
        break;
    }
    case BTLSEQ_END_TIME_UP: {
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_NO_INTERRUPT) {
            return;
        }
        fade::g_Manager->runOrNext(0, "white_out", 3000, math::Vec3());
        snd::g_GogoS->StopAllBattleSE(3000.0f);
        snd::se::Play("white_out", "SE_BTL_CMN_mri_Explosion", snd::Fade(0.0f), 0.0f, 1.0f);
        snd::slot::SetVolume("BGM", 0.0f, snd::data::GetDefineData("SND_FADE_VERY_SLOW")->value.f);
        s32 stg9 = pouch::GetGswEventNo("STG9_00", -1);
        if (GetEventNoInline() != stg9) {
            snd::slot::SetVolume("SE_Group", 0.0f, 3000.0f);
            snd::slot::SetVolume("AMB_Master", 0.0f, 3000.0f);
        }
        KillEventVal(CopyContextHandle(m_LvupEventContext));
        m_LvupEventContext.reset();
        g_BattleWork->m_BattleFlags |= BATTLE_FLAG_UNINTERRUPTIBLE;
        g_BattleWork->m_SeqEnd = 0x7000005;
        break;
    }
    case 0x7000005: {
        fade::Fade* fade = fade::g_Manager->m_Fades[0];
        if (fade == nullptr || fade->isEnd()) {
            if (pouch::g_PouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
                pouch::g_PouchData->countDown.state = 2;
            }
            info->m_Result = 3;
            wld::fld::g_Manager->m_RequestGameOver = true;
            wld::fld::g_Manager->m_GameOverFrame = 1;
        }
        break;
    }
    case 0x7000006:
        break;
    case 0x7000007: {
        if (pouch::g_PouchData->majinaiUsed != 3) {
            SetWinCamera(setData);
        }
        if (info->m_ArenaMatch != 0 && g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
            g_BattleWork->m_UIManager->getUI<ui::UIArena>()->m_Visible = true;
        }
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        unit::BTLUNIT* party = g_BattleWork->getParty();
        unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "close_curtain_b_event", 0,
                       "btl_win_close_curtain_b_event", 0);
        if (party != nullptr && party->m_Hp >= 1 && (party->m_StatusFlags & unit::STATUSFLAG_TURN)) {
            StartOwnedUnitEvent(party, "force_wakeup_event", "force_wakeup_event", party->m_AttackEventContext);
        }
        g_BattleWork->consumeReserveItems();
        for (s32 i = 0; i < STATUS_NORMAL; i++) {
            if (static_cast<u32>(i - STATUS_TERROR) < 3) {
                continue;
            }
            if (party != nullptr) {
                party->setStatus(i, 0, 0);
            }
            mario->setStatus(i, 0, 0);
        }
        if (!(mario->m_Attribute & unit::UNITATTR_Hide)) {
            const char* seName;
            switch (pouch::g_PouchData->batStageSet) {
            case 0:
                seName = "SE_BTL_CMN_Roomtone_Gymnasium";
                break;
            case 1:
                seName = "SE_BTL_CMN_Roomtone_SmallTheater";
                break;
            case 2:
                seName = "SE_BTL_CMN_Roomtone_LargeTheater";
                break;
            case 3:
                seName = "SE_BTL_CMN_Roomtone_OperaHouse";
                break;
            default:
                // Stage sets are 0..3; the name table is read without a range test.
                __builtin_unreachable();
            }
            m_RoomtoneSe = snd::se::Play("noise", seName, snd::Fade(0.0f), 0.0f, 1.0f);
            g_BattleWork->m_SeqEnd = 0x7000008;
        } else if (unit::BTLUNIT* partyHide = GetParty()) {
            RunDataEventForIndex(partyHide, BATTLEDATAINDEX_HIDE_EVENT, "hide_event",
                                 partyHide->m_AttackEventContext);
        }
        break;
    }
    case 0x7000008: {
        const math::Vec3& camSpd = g_BattleWork->m_Camera->m_MoveSpeed;
        f32 spdX = camSpd.get_x();
        f32 spdY = camSpd.get_y();
        f32 spdZ = camSpd.get_z();
        f32 spdLen = std::sqrt(spdX * spdX + spdY * spdY + spdZ * spdZ);
        if (spdLen > 0.2f) {
            break;
        }
        if (waitAllActiveEvtEnd(false)) {
            unit::ChangeStayPose(g_BattleWork->getMario()->m_Id);
            unit::BTLUNIT* party = GetParty();
            if (party != nullptr) {
                unit::ChangeStayPose(party->m_Id);
            }
            RunBattleEndEvents();
            DecideBattleRewards(info);
            if (!(g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER)) {
                u8* majinai = &pouch::g_PouchData->majinaiCount;
                unit::BTLUNIT* marioUnit = g_BattleWork->getMario();
                if (majinai[2] == 3) {
                    g_BattleWork->m_MajinaiDone = 3;
                    majinai[0]--;
                    majinai[1] = 0xff;
                    majinai[2] = 0;
                    if (pouch::g_PouchData->majinaiCount == 0) {
                        g_BattleWork->m_BattleFlags |= BATTLEFLAG_MAJINAI_EFFECT_END;
                    }
                    StartOwnedUnitEvent(marioUnit, "marioAttackEvent_MajinaiExpUp",
                                        "marioAttackEvent_MajinaiExpUp", marioUnit->m_AttackEventContext);
                    g_BattleWork->m_SeqEnd = 0x7000009;
                    break;
                }
            }
            g_BattleWork->m_SeqEnd = 0x700000a;
        }
        break;
    }
    case 0x7000009: {
        if (waitAllActiveEvtEnd(false)) {
            SetWinCamera(setData);
            g_BattleWork->m_SeqEnd = 0x700000a;
        }
        break;
    }
    case 0x700000a: {
        const math::Vec3& camSpd = g_BattleWork->m_Camera->m_MoveSpeed;
        f32 spdX = camSpd.get_x();
        f32 spdY = camSpd.get_y();
        f32 spdZ = camSpd.get_z();
        f32 spdLen = std::sqrt(spdX * spdX + spdY * spdY + spdZ * spdZ);
        if (!(spdLen > 0.2f) &&
            g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->isReady()) {
            g_BattleWork->m_StageWork->endFog();
            for (s32 i = 0; i < UNIT_MAX; i++) {
                unit::BTLUNIT* u = g_BattleWork->m_Units[i];
                if (u != nullptr && !(u->m_UnitFlags & unit::UNITFLAG_Broken)) {
                    if (u->m_Kind == "UNITKIND_ENEMY_MAGNUM_BATTENDER" ||
                        u->m_Kind == "UNITKIND_ENEMY_MAGNUM_BATTENDER_MKII") {
                        u->m_Attribute |= unit::UNITATTR_DispOff | unit::UNITATTR_NoShadow;
                    }
                    if (u->m_Kind == "UNITKIND_ENEMY_GESSO") {
                        u->m_Attribute |= unit::UNITATTR_DispOff | unit::UNITATTR_NoShadow;
                    }
                    if (u->m_Kind == "UNITKIND_ENEMY_BATTEN_LEADER") {
                        u->m_Attribute |= unit::UNITATTR_DispOff | unit::UNITATTR_NoShadow;
                    }
                    if (u->m_Kind == "UNITKIND_ENEMY_GONBABA") {
                        u->m_Attribute |= unit::UNITATTR_DispOff | unit::UNITATTR_NoShadow;
                    }
                }
            }
            g_BattleWork->m_SeqEnd = 0x700000b;
        }
        break;
    }
    case 0x700000b: {
        unit::BTLUNIT* party = g_BattleWork->getParty();
        if (party != nullptr) {
            bool isDead;
            {
                s32 deadTurn, deadPow;
                party->getStatus(STATUS_DEAD, &deadTurn, &deadPow);
                isDead = deadTurn != 0;
            }
            if (isDead) {
                unit::UnitWork func = unit::FindUnitData(party, BATTLEDATAINDEX_EVT_PARTY_REBORN);
                StartOwnedUnitDataEvent(party, "party_reborn_event", func, party->m_AttackEventContext);
            }
        }
        if (waitAllActiveEvtEnd(false)) {
            s32 bonus = setData->m_Group->m_StarPointBonus;
            if (bonus != 0) {
                m_ResultBonus = bonus < 0 ? -bonus : bonus;
                g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->startBonus();
            }
            g_BattleWork->m_SeqEnd = 0x700000c;
        }
        break;
    }
    case 0x700000c: {
        if (!waitAllActiveEvtEnd(false)) {
            break;
        }
        s32 rawBonus = setData->m_Group->m_StarPointBonus;
        if (rawBonus == 0) {
            g_BattleWork->m_SeqEnd = 0x700000e;
            break;
        }
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        s32 bonus = rawBonus < 0 ? -rawBonus : rawBonus;
        s32 remaining = bonus;
        f32 batchF = static_cast<f32>(bonus) / 99.0f;
        s32 batchSize = static_cast<s32>(batchF);
        f32 frac = batchF - static_cast<f32>(batchSize);
        f32 accum = 0.0f;
        s32 batch = 0;
        while (remaining > 0) {
            s32 count;
            if (batchSize == 0) {
                count = 1;
            } else {
                accum += frac;
                count = batchSize;
                if (accum >= 1.0f) {
                    count++;
                    accum -= 1.0f;
                }
            }
            if (count > remaining) {
                count = remaining;
            }
            remaining -= count;
            f32 delay = static_cast<f32>(batch) * 20.0f;
            for (s32 j = 0; j < count; j++) {
                bool doubleCoin = false;
                if (bonus >= 501) {
                    if (j & 1) {
                        continue;
                    }
                    doubleCoin = (j < count - 1);
                }
                item::ItemHandle coin;
                if (setData->m_Group->m_StarPointBonus > 0) {
                    coin = static_cast<item::Manager*>(g_BattleWork->m_ItemManager)
                               ->entryFallGet(delay, "", "ITEM_USE_COIN");
                } else {
                    coin = static_cast<item::Manager*>(g_BattleWork->m_ItemManager)
                               ->entryFall(delay, "", "ITEM_USE_COIN");
                }
                if (coin.get() != nullptr) {
                    f32 px = mario->m_Position.get_x();
                    f32 py = mario->m_Position.get_y();
                    f32 pz = mario->m_Position.get_z();
                    py += 150.0f;
                    px += static_cast<f32>(std::uniform_int_distribution<s32>(0, 199)(math::g_RandomEngine) - 100);
                    pz += static_cast<f32>(std::uniform_int_distribution<s32>(0, 49)(math::g_RandomEngine) - 25);
                    item::Item* target = coin.operator->();
                    math::Vec3 pos;
                    pos.set_x(px * ui::g_DispScale);
                    pos.set_y(py * ui::g_DispScale);
                    pos.set_z(pz * ui::g_DispScale);
                    target->m_Position = pos;
                    if (item::Item* c = coin.get()) {
                        f32 boundY = (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) ? -50.0f : 0.0f;
                        math::Vec3 boundPos;
                        boundPos.set_x(px * ui::g_DispScale);
                        boundPos.set_y(boundY * ui::g_DispScale);
                        boundPos.set_z(pz * ui::g_DispScale);
                        c->m_FirstBoundPos = boundPos;
                        if (doubleCoin) {
                            coin->m_Count = 2;
                        }
                    }
                    if (batch == 0) {
                        s_BonusCoinSoundLowered = false;
                        s_FirstBonusCoin = coin;
                    }
                    s_LastBonusCoin = coin;
                }
            }
            batch++;
        }
        m_ActWaitTime = 0.0f;
        m_EndTimer = static_cast<f32>(remaining) + 120.0f;
        unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "bonus_coin_event", 0,
                       "btl_win_bonus_coin_start_event", 0);
        g_BattleWork->m_SeqEnd = 0x700000d;
        break;
    }
    case 0x700000d: {
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (!s_BonusCoinSoundLowered && s_FirstBonusCoin.get() == nullptr) {
            s_BonusCoinSoundLowered = true;
            snd::slot::SetVolume("SE_VolChange", 0.3f, 1000.0f);
        }
        if (s_LastBonusCoin.get() == nullptr && !(m_EndTimer > 0.0f)) {
            snd::slot::SetVolume("SE_VolChange", 1.0f, 1000.0f);
            g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->endBonus();
            unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "bonus_coin_event", 0,
                           "btl_win_bonus_coin_end_event", 0);
            g_BattleWork->m_SeqEnd = 0x700000e;
        }
        break;
    }
    case 0x700000e: {
        if (!g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->isReady() ||
            !g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->m_Layout->isAnimeLoopTiming(0)) {
            break;
        }
        unit::BTLUNIT* party = GetParty();
        if (party != nullptr) {
            s32 deadTurn, deadPow;
            party->getStatus(STATUS_DEAD, &deadTurn, &deadPow);
            if (!g_BattleWork->m_ContinueFieldBGM) {
                if (deadTurn != 0) {
                    snd::g_Battle->PlayFanfare2();
                } else {
                    snd::g_Battle->PlayWinFanfare();
                }
            }
        } else if (!g_BattleWork->m_ContinueFieldBGM) {
            snd::g_Battle->PlayWinFanfare();
        }
        if (CompareEventInline(as::string("STG8_15")) == 0 &&
            std::strcmp(setData->m_Group->m_Id, "las_29_black_peach_2") == 0) {
            m_TotalStarPoint = 0;
            m_ResultStarPoint = 0;
            m_IsLevelUp = false;
            g_BattleWork->m_BattleFlags2 &= ~4u;
        } else {
            m_IsLevelUp = false;
            s32 exp = g_BattleWork->m_StoredExp;
            if (exp >= 100) {
                exp = 100;
            }
            if (exp <= 1) {
                exp = 1;
            }
            m_TotalStarPoint = exp;
            if (!(g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) && g_BattleWork->m_MajinaiDone == 3) {
                s32 rate = static_cast<s32>(data::GetParamData("MAJINAI_UP_EXP_RATE", 0)->m_Value);
                m_TotalStarPoint = (m_TotalStarPoint * rate) / 100;
            }
            if (pouchData->level >= 99) {
                m_TotalStarPoint = 0;
            } else if (m_TotalStarPoint >= 101) {
                m_TotalStarPoint = 100;
            }
            m_ResultStarPoint = m_TotalStarPoint;
            g_BattleWork->m_BattleFlags2 &= ~4u;
            if (m_TotalStarPoint >= 1) {
                g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->startResult();
                if (g_BattleWork->m_ContinueFieldEnv) {
                    if (static_cast<u32>(CompareEventInline(as::string("STG2_23"))) < 2 &&
                        CompareEventInline(as::string("STG2_24")) == -1) {
                        snd::se::Play("", "SE_BTL_CMN_mri_BattleEnd", snd::Fade(0.0f), 0.0f, 1.0f);
                    } else {
                        snd::se::Play("", "SE_BTL_CMN_las_BattleEnd", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    // FAKE: barrier after the battle end SE pair.
                    FAKE_BARRIER();
                }
            }
        }
        m_EndTimer = 120.0f;
        g_BattleWork->m_SeqEnd = 0x700000f;
        [[fallthrough]];
    }
    case 0x700000f: {
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (m_EndTimer <= 0.0f) {
            g_BattleWork->m_SeqEnd = 0x7000010;
        }
        break;
    }
    case 0x7000010: {
        if (m_TotalStarPoint >= 1) {
            unit::BTLUNIT* mario = g_BattleWork->getMario();
            unit::BTLUNIT* party = GetParty();
            RunDataEventForIndex(mario, BATTLEDATAINDEX_EVT_WIN_REACTION, "win",
                                 mario->m_DamageEventContext);
            if (party != nullptr) {
                RunDataEventForIndex(party, BATTLEDATAINDEX_EVT_WIN_REACTION, "win",
                                     party->m_DamageEventContext);
            }
            for (s32 i = 0; i < UNIT_MAX; i++) {
                // FAKE: barrier keeps g_BattleWork loaded each iteration.
                FAKE_BARRIER();
                unit::BTLUNIT* u = g_BattleWork->m_Units[i];
                // Only the first unit whose reaction event starts gets one.
                if (u != nullptr && u != mario && u != party &&
                    RunDataEventForIndex(u, BATTLEDATAINDEX_EVT_WIN_REACTION, "win", m_LvupEventContext)) {
                    break;
                }
            }
            g_BattleWork->m_SeqEnd = 0x7000011;
        } else if (g_BattleWork->m_BattleFlags & BATTLEFLAG_MAJINAI_EFFECT_END) {
            g_BattleWork->m_SeqEnd = 0x7000014;
        } else {
            g_BattleWork->m_SeqEnd = 0x7000020;
        }
        break;
    }
    case 0x7000011: {
        if (pouch::g_PouchData->starPoint >= 100) {
            pouch::g_PouchData->starPoint = 0;
            m_IsLevelUp = true;
            if (pouch::g_PouchData->level >= 98) {
                m_ResultStarPoint = 0;
            }
        }
        if (m_ResultStarPoint > 0) {
            f32 prev = m_EndTimer;
            m_EndTimer += pouch::g_PouchData->fieldTimeStep;
            if (g_BtlPads[0].m_Hold[0] & (BTLPAD_A | BTLPAD_B)) {
                if (m_EndTimer < 1000.0f) {
                    m_EndTimer += 1000.0f;
                }
            }
            if (static_cast<s32>(prev) / 4 != static_cast<s32>(m_EndTimer) / 4 || m_EndTimer >= 1000.0f) {
                m_ResultStarPoint--;
            }
        } else if (!g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->m_Moving) {
            f32 timer;
            if (m_EndTimer >= 1000.0f) {
                timer = 10.0f;
            } else if (m_EndTimer < 120.0f) {
                timer = (120.0f - m_EndTimer) + 20.0f;
            } else {
                timer = 20.0f;
            }
            m_EndTimer = timer;
            g_BattleWork->m_SeqEnd = 0x7000012;
        }
        break;
    }
    case 0x7000012: {
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (m_EndTimer <= 0.0f) {
            m_EndTimer = 60.0f;
            g_BattleWork->m_UIManager->getUI<ui::UIResultStarPoint>()->endResult();
            g_BattleWork->m_SeqEnd = 0x7000013;
            if (m_IsLevelUp) {
                m_EndTimer = 60.0f;
            } else {
                snd::slot::SetVolume("SE_Voice_Audience", 0.0f, 1500.0f);
                snd::slot::SetVolume("SE_Voice_Audience_Chara", 0.0f, 1500.0f);
                m_EndTimer = 5.0f;
            }
        }
        break;
    }
    case 0x7000013: {
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (m_EndTimer <= 0.0f) {
            m_WinRankWork = 0;
            g_BattleWork->m_SeqEnd = 0x7000014;
        }
        break;
    }
    case 0x7000014: {
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_MAJINAI_EFFECT_END) {
            unit::BTLUNIT* mario = g_BattleWork->getMario();
            as::ContextHandle handle =
                unit::RunEvent("btl_win_event_MajinaiEnd", "btl_win_event_MajinaiEnd", 0);
            if (handle.get() != nullptr) {
                handle->m_BattleUnitId = mario->m_Id;
                mario->m_AttackEventContext = handle;
            }
            g_BattleWork->m_SeqEnd = 0x7000015;
        } else {
            g_BattleWork->m_SeqEnd = 0x7000016;
        }
        break;
    }
    case 0x7000015: {
        if (waitAllActiveEvtEnd(false)) {
            if (m_TotalStarPoint >= 1) {
                g_BattleWork->m_SeqEnd = 0x7000016;
            } else {
                g_BattleWork->m_SeqEnd = 0x7000020;
            }
        }
        break;
    }
    case 0x7000016: {
        if (pouch::g_PouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
            pouch::g_PouchData->countDown.flags |= pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED;
        }
        m_LvupDispFlags &= ~seq::BTLSEQEND_DISPFLAG_GETEXP;
        if (!m_IsLevelUp) {
            g_BattleWork->m_SeqEnd = 0x7000020;
            break;
        }
        m_EndTimer = 0.0f;
        m_LvupStatusCursor = 1;
        m_LvupStatusSelect = 0;
        m_LvupStatusNum = 3;
        g_BattleWork->m_UIManager->getUI<ui::UIAudience>()->m_WindowVisible = false;
        for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
            g_BreakSlotWork.m_Reels[i].m_Flags |= BREAKSLOT_REEL_FLAG_HIDE;
        }
        g_BreakSlotWork.m_ReelNo = 0;
        snd::se::Stop(m_RoomtoneSe, snd::Fade(0.0f));
        g_BattleWork->m_SeqEnd = 0x7000017;
        break;
    }
    case 0x7000017: {
        if (m_EndTimer == 0.0f) {
            unit::BTLUNIT* mario = g_BattleWork->getMario();
            mario->enableSoundSignal();
            if (unit::BTLUNIT* party = GetParty()) {
                party->enableSoundSignal();
            }
            m_LvupEventContext = unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "close_curtain", 0,
                                                "btl_win_curtain_close_event", 0);
            g_BattleWork->m_StatusWindowSystem = false;
            g_BattleWork->updateStatusWindow();
            if (!g_BattleWork->m_ContinueFieldBGM) {
                snd::g_Battle->Stop(100.0f);
            } else if (snd::bgm::IsActive()) {
                snd::bgm::Pause(100.0f);
            }
            snd::Battle::PlayFanfare("BGM_BTL_Level_Up");
            g_BattleWork->m_Audience->addNum(g_BattleWork->m_Audience->m_Max);
        }
        // FAKE: GetFieldTimeStep is opaque until the link, the original adds the timer to the step.
        m_EndTimer += GetFieldTimeStep();
        if (IsRunningEventInline(m_LvupEventContext)) {
            return;
        }
        m_LvupEventContext = as::ContextHandle();
        SelectLvupStat(m_LvupStatusCursor);
        g_BattleWork->m_StatusWindowSystem = true;
        g_BattleWork->updateStatusWindow();
        g_BattleWork->m_StatusWindowOn = true;
        g_BattleWork->updateStatusWindow();
        g_BattleWork->m_SeqEnd = 0x7000018;
        break;
    }
    case 0x7000018: {
        s32 prevCursor = m_LvupStatusCursor;
        if (unit::IsEventBusy(m_LvupEventContext)) {
            bool running = IsRunningEventVal(CopyContextHandle(m_LvupEventContext));
            if (running) {
                return;
            }
            m_LvupEventContext = as::ContextHandle();
        }
        if (!g_BattleWork->m_UIManager->getUI<ui::UILevelUp>()->m_Layout->isAnimeLooped(0)) {
            return;
        }
        u32 trig = g_BtlPads[0].m_Trigger[0];
        if (trig & (BTLPAD_PAD_RIGHT | BTLPAD_STICK_RIGHT)) {
            if (m_LvupStatusCursor < m_LvupStatusNum - 1) {
                m_LvupStatusCursor++;
            }
        }
        if (trig & (BTLPAD_PAD_LEFT | BTLPAD_STICK_LEFT)) {
            if (m_LvupStatusCursor >= 1) {
                m_LvupStatusCursor--;
            }
        }
        if (m_LvupStatusCursor != prevCursor) {
            SelectLvupStat(m_LvupStatusCursor);
            m_LvupDispFlags &= ~seq::BTLSEQEND_DISPFLAG_LVUP_HELP;
        }
        if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
            pouch::PouchData* pouch = pouchData;
            bool canRaise = false;
            switch (m_LvupStatusCursor) {
            case ui::LEVEL_UP_SELECT_BP:
                canRaise = pouch->maxBp < 99;
                break;
            case ui::LEVEL_UP_SELECT_HP:
                canRaise = pouch->maxHpBase < 200;
                break;
            case ui::LEVEL_UP_SELECT_FP:
                canRaise = pouch->maxFpBase < 200;
                break;
            }
            if (canRaise) {
                snd::se::Play("", "SE_BTL_CMN_LvUp_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                m_LvupConfirmCursor = 0;
                m_LvupConfirmSelect = 0;
                m_LvupConfirmNum = 2;
                m_LvupDispFlags &= ~seq::BTLSEQEND_DISPFLAG_LVUP_HELP;
                g_BattleWork->m_SeqEnd = 0x700001a;
                m_LvupEventContext = unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(),
                                                    "seq_end_jump_event", 0, "btl_win_jump_event", 0);
            }
        }
        break;
    }
    case 0x7000019: {
        u32 trig = g_BtlPads[0].m_Trigger[0];
        if (trig & (BTLPAD_PAD_DOWN | BTLPAD_STICK_DOWN)) {
            m_LvupConfirmCursor++;
            if (m_LvupConfirmCursor >= m_LvupConfirmNum) {
                m_LvupConfirmCursor = 0;
            }
        }
        if (trig & (BTLPAD_PAD_UP | BTLPAD_STICK_UP)) {
            m_LvupConfirmCursor--;
            if (m_LvupConfirmCursor < 0) {
                m_LvupConfirmCursor = m_LvupConfirmNum - 1;
            }
        }
        if (trig & BTLPAD_B) {
            m_LvupDispFlags &= ~seq::BTLSEQEND_DISPFLAG_LVUP_CONFIRM;
            g_BattleWork->m_SeqEnd = 0x7000018;
        }
        if (trig & BTLPAD_A) {
            if (m_LvupConfirmCursor == 0) {
                m_LvupDispFlags &= ~(seq::BTLSEQEND_DISPFLAG_LVUP_SELECT | seq::BTLSEQEND_DISPFLAG_LVUP_CONFIRM);
                g_BattleWork->m_SeqEnd = 0x700001b;
            } else {
                m_LvupDispFlags &= ~seq::BTLSEQEND_DISPFLAG_LVUP_CONFIRM;
                g_BattleWork->m_SeqEnd = 0x7000018;
            }
        }
        break;
    }
    case 0x700001a: {
        if (!IsRunningEventInline(m_LvupEventContext)) {
            m_LvupEventContext = as::ContextHandle();
            g_BattleWork->m_SeqEnd = 0x700001b;
        }
        break;
    }
    case 0x700001b: {
        pouch::g_PouchData->level++;
        switch (m_LvupStatusCursor) {
        case ui::LEVEL_UP_SELECT_HP:
            pouch::g_PouchData->maxHpBase += 5;
            s_LvupMarioHpRecovered = true;
            break;
        case ui::LEVEL_UP_SELECT_FP:
            pouch::g_PouchData->maxFpBase += 5;
            s_LvupMarioFpRecovered = true;
            break;
        case ui::LEVEL_UP_SELECT_BP:
            pouch::g_PouchData->maxBp += 3;
            break;
        }
        if (m_LvupStatusCursor != ui::LEVEL_UP_SELECT_HP) {
            unit::BTLUNIT* mario = g_BattleWork->getMario();
            s_LvupMarioHpRecovered = mario->m_Hp < mario->m_MaxHp;
        }
        if (m_LvupStatusCursor != ui::LEVEL_UP_SELECT_FP) {
            s_LvupMarioFpRecovered = g_BattleWork->getMario()->getFp() < g_BattleWork->getMario()->getMaxFp();
        }
        s_LvupPartyHpRecovered = false;
        if (unit::BTLUNIT* party = g_BattleWork->getParty()) {
            s32 id = g_BattleWork->getPartyId(party->m_Kind);
            if (static_cast<u32>(id - 1) <= 6) {
                s_LvupPartyHpRecovered = party->m_Hp < party->m_MaxHp;
            }
        }
        s_LvupSpRecovered = pouch::g_PouchData->ap < pouch::g_PouchData->maxAp;
        m_EndTimer = 360.0f;
        g_BattleWork->m_SeqEnd = 0x700001c;
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        unit::BTLUNIT* party = g_BattleWork->getParty();
        if (mario != nullptr) {
            effect::Entry(g_BattleWork->m_EffectManager, "mario_hp", "Eff_CMN_BTL_Recovery_Max",
                          mario->m_Position * ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
            f32 x = mario->m_Position.get_x() * ui::g_DispScale;
            f32 y = (mario->m_Position.get_y() + static_cast<f32>(mario->m_Height)) * ui::g_DispScale;
            f32 z = ui::g_DispScale * mario->m_Position.get_z();
            g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->healHP(x, y, z, 999, false);
            mario->playSe("VIB_EFF_Heart_Recovery_Max", 0.0f, 1.0f, 0.0f);
        }
        if (party != nullptr) {
            effect::Entry(g_BattleWork->m_EffectManager, "party_hp", "Eff_CMN_BTL_Recovery_Max",
                          party->m_Position * ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
            f32 x = party->m_Position.get_x() * ui::g_DispScale;
            f32 y = (party->m_Position.get_y() + static_cast<f32>(party->m_Height)) * ui::g_DispScale;
            f32 z = ui::g_DispScale * party->m_Position.get_z();
            g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->healHP(x, y, z, 999, false);
            party->playSe("VIB_EFF_Heart_Recovery_Max", 0.0f, 1.0f, 0.0f);
        }
        break;
    }
    case 0x700001c: {
        f32 prev = m_EndTimer;
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (m_EndTimer <= 270.0f && prev > 270.0f) {
            pouchData->reviseMarioParam();
            pouchData->hp = pouchData->maxHp;
            unit::BTLUNIT* mario = g_BattleWork->getMario();
            mario->m_Hp = pouchData->maxHp;
            mario->reviseHpFp(false);
            if (unit::BTLUNIT* party = GetParty()) {
                s32 id = g_BattleWork->getPartyId(party->m_Kind);
                if (id != 0 && id <= 7) {
                    for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
                        pouch::g_PouchData->party[i].hp = pouch::g_PouchData->party[i].maxHp;
                    }
                    party->m_Hp = pouch::g_PouchData->party[id].hp;
                }
            }
        }
        if (m_EndTimer <= 240.0f && prev > 240.0f) {
            if (unit::BTLUNIT* mario = g_BattleWork->getMario()) {
                effect::Entry(g_BattleWork->m_EffectManager, "party_hp", "Eff_CMN_BTL_Flower_Max",
                              mario->m_Position * ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
                f32 x = mario->m_Position.get_x() * ui::g_DispScale;
                f32 y = (mario->m_Position.get_y() + static_cast<f32>(mario->m_Height)) * ui::g_DispScale;
                f32 z = ui::g_DispScale * mario->m_Position.get_z();
                g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->healFP(x, y, z, 999, false);
                mario->playSe("VIB_EFF_Flower_Recovery_Max", 0.0f, 1.0f, 0.0f);
            }
        }
        if (m_EndTimer <= 150.0f && prev > 150.0f) {
            pouchData->fp = pouchData->maxFp;
            unit::BTLUNIT* mario = g_BattleWork->getMario();
            mario->m_Fp = pouchData->maxFp;
            mario->reviseHpFp(false);
        }
        if (m_EndTimer <= 120.0f && prev > 120.0f) {
            g_BattleWork->m_Audience->m_UpDownPP = 800 - pouch::g_PouchData->ap;
            if (g_BattleWork->m_Audience->m_UpDownPP < 100) {
                g_BattleWork->m_Audience->m_UpDownPP = 100;
            }
            g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_APSRC_APPEAR_TRG;
            m_EndTimer = 121.0f;
            g_BattleWork->m_SeqEnd = 0x700001d;
        }
        break;
    }
    case 0x700001d: {
        ui::UIElementAP* apUI = g_BattleWork->m_UIManager->getUI<ui::UIElementAP>();
        s32 active = 0;
        const ui::UIElementAP::Star* star = apUI->m_Stars;
        for (s32 i = 0; i < 100; i++, star++) {
            active += (star->m_Active & 1);
        }
        if (active != 0) {
            return;
        }
        f32 prev = m_EndTimer;
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (m_EndTimer <= 120.0f && prev > 120.0f) {
            if (s_LvupSpRecovered) {
                snd::se::Play("", "SE_BTL_SYS_Special_Gauge_Recovery_Full", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            ::ui::hud::StatusFlash(s_LvupMarioHpRecovered, s_LvupPartyHpRecovered, s_LvupMarioFpRecovered,
                                   s_LvupSpRecovered);
        }
        if (m_EndTimer <= 0.0f) {
            if (effect::Effect* eff = g_BattleWork->m_EffectManager->find("Eff_CMN_BTL_Levelup_Confetti")) {
                eff->kill();
            }
            g_BattleWork->m_SeqEnd = 0x700001e;
        }
        break;
    }
    case 0x700001e: {
        s32 level = pouch::g_PouchData->level;
        const ::ui::hud::WinMarioRank* r = ::ui::hud::g_WinMarioRanks;
        s32 i = 0;
        for (; i < 5; i++) {
            if (r[i].level == level) {
                s32 j = 0;
                while (r->level != level) {
                    r = &::ui::hud::g_WinMarioRanks[++j];
                }
                pouch::g_PouchData->batStageSet = r->rank;
                m_WinRankEventContext =
                    unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "btl_win_rank_up_event", 0,
                                   "btl_win_rank_up_event", 0);
                ui::UILevelUp* lvupUI = g_BattleWork->m_UIManager->getUI<ui::UILevelUp>();
                lvupUI->m_State = 3;
                lvupUI->hide();
                g_BattleWork->m_SeqEnd = 0x700001f;
                break;
            }
        }
        if (i == 5) {
            snd::slot::SetVolume("SE_Voice_Audience", 0.0f, 500.0f);
            snd::slot::SetVolume("SE_Voice_Audience_Chara", 0.0f, 500.0f);
            g_BattleWork->m_SeqEnd = 0x7000024;
            break;
        }
        [[fallthrough]];
    }
    case 0x700001f: {
        if (!IsRunningEventInline(m_WinRankEventContext)) {
            snd::slot::SetVolume("SE_Voice_Audience", 0.0f, 500.0f);
            snd::slot::SetVolume("SE_Voice_Audience_Chara", 0.0f, 500.0f);
            g_BattleWork->m_SeqEnd = 0x7000024;
        }
        break;
    }
    case 0x7000020: {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        unit::BTLUNIT* party = g_BattleWork->getParty();
        mario->getBodyParts()->m_SoundSignalDisabled = true;
        // The partner is looked up again for the test; the call uses the one found first.
        if (g_BattleWork->getParty() != nullptr) {
            party->disableSoundSignal();
        }
        for (s32 i = 0; i < UNIT_MAX; i++) {
            // FAKE: barrier keeps g_BattleWork loaded each iteration.
            FAKE_BARRIER();
            unit::BTLUNIT* u = g_BattleWork->m_Units[i];
            // Only the first unit whose lecture event starts gets one.
            if (u != nullptr && RunDataEventForIndex(u, BATTLEDATAINDEX_LECTURE_STAR_POINT, "Lecture_StarPoint",
                                                     m_LvupEventContext)) {
                // FAKE: keeps the pointer's store in one block, shared by the live and the null path.
                FAKE_VALUE(m_LvupEventContext.m_Ptr);
                break;
            }
        }
        bool running = IsRunningEventSerialFirstInline(m_LvupEventContext);
        BattleWork* bw = g_BattleWork;
        if (running) {
            bw->m_SeqEnd = 0x7000023;
            break;
        }
        bw->getMario()->changePose("M_V_1");
        m_EndTimer = 60.0f;
        g_BattleWork->m_SeqEnd = 0x7000021;
        break;
    }
    case 0x7000021: {
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (m_EndTimer <= 0.0f) {
            g_BattleWork->getMario()->changePoseType(POSETYPE_RUN);
            unit::BTLUNIT* party = GetParty();
            if (party != nullptr && (!IsNokotarou(party->m_Kind) || party->m_Status.m_OverTurnCount <= 0)) {
                GetParty()->changePoseType(POSETYPE_RUN);
            }
            g_BattleWork->m_SeqEnd = 0x7000022;
        }
        break;
    }
    case 0x7000022:
        g_BattleWork->m_SeqEnd = 0x7000024;
        break;
    case 0x7000023: {
        if (!IsRunningEventInline(m_LvupEventContext)) {
            m_LvupEventContext = as::ContextHandle();
            g_BattleWork->m_SeqEnd = 0x7000024;
        }
        break;
    }
    case 0x7000024:
        g_BattleWork->m_SeqEnd = 0x7000025;
        break;
    case 0x7000025: {
        if (pouch::g_PouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
            pouch::g_PouchData->countDown.flags |= pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED;
        }
        snd::se::Stop(m_RoomtoneSe, snd::Fade(0.0f));
        FadeRunOrNextInline(0, "black_out", 200);
        g_BattleWork->m_SeqEnd = 0x7000026;
        g_BattleWork->m_Audience->soundNoizeStop(1000.0f);
        StopFeverVoiceInline();
        if (!(CompareEventInline(as::string("STG8_15")) == 0 &&
              std::strcmp(setData->m_Group->m_Id, "las_29_black_peach_1") == 0)) {
            f32 fade = 1000.0f;
            if (CompareEventInline(as::string("STG8_15")) == 0 &&
                std::strcmp(setData->m_Group->m_Id, "las_29_black_peach_2") == 0) {
                fade = snd::data::GetDefineData("SND_FADE_NORMAL")->value.f;
            }
            snd::g_Battle->Stop(fade);
        }
        StopBattleFanfareInline();
        u32 hash = snd::fnd::CalcCrc32("STG9_00", 0);
        // The STG9_00 step before the current one.
        s32 stg9Prev = *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted,
                                                             pouch::s_GswEventTable.m_Count, hash, "STG9_00", 0))
                            ->m_Data -
                        1;
        if (GetEventNoInline() != stg9Prev) {
            snd::slot::SetVolume("SE_Group", 0.0f, snd::data::GetDefineData("SND_FADE_VERY_FAST")->value.f);
            snd::slot::SetVolume("AMB_Master", 0.0f, snd::data::GetDefineData("SND_FADE_VERY_FAST")->value.f);
        }
        StopCrisisVoices();
        [[fallthrough]];
    }
    case 0x7000026: {
        fade::Fade* fade = fade::g_Manager->m_Fades[0];
        if (fade == nullptr || fade->isEnd()) {
            g_BattleWork->m_SeqEnd = 0x7000027;
        }
        break;
    }
    case 0x7000027: {
        unit::BTLUNIT* party = g_BattleWork->getParty();
        std::string partyKind;
        if (party != nullptr) {
            partyKind = party->m_Kind;
        } else {
            partyKind = "UNITKIND_NULL";
        }
        g_BattleWork->getPartyId(partyKind);
        BattleSetData* endSetData = g_BattleWork->m_FieldBattleInfo->m_SetData;
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        if (endSetData->m_Flags & 0x40) {
            if (mario->m_Hp <= 0) {
                mario->m_Hp = 1;
            }
        }
        g_BattleWork->getMario()->setParamToPouch();
        if (unit::BTLUNIT* party = g_BattleWork->getParty()) {
            party->setParamToPouch();
        }
        g_BattleWork->m_SeqStage = 4;
        g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 0;
        if (partyKind != "UNITKIND_NULL") {
            switch (TransPartyId(partyKind)) {
            case 0:
                g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 1;
                break;
            case 1:
                g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 2;
                break;
            case 2:
                g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 4;
                break;
            case 3:
                g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 5;
                break;
            case 4:
                g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 6;
                break;
            case 5:
                g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 3;
                break;
            case 6:
                g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 7;
                break;
            default:
                g_BattleWork->m_FieldBattleInfo->m_EndPartyKind = 0x11;
                break;
            }
        }
        BtlActRec_JudgeRuleKeep();
        break;
    }
    }
}

/**
 * The weapon of the first strike made on the field: `kind` 1 to 3 are Mario's jumps, 4 to 6 his hammers, 7 and
 * 8 the strikes of his partners. Null for no strike.
 */
static data::WEAPON* GetFirstAttackWeapon(s32 kind) {
    const char* const* weapon;
    switch (kind) {
    case 1:
    case 3:
        weapon = &g_MarioWeaponJump[0];
        break;
    case 2:
        weapon = &g_MarioWeaponJump[1];
        break;
    case 4:
        weapon = &g_MarioWeaponHammer[2];
        break;
    case 5:
        weapon = &g_MarioWeaponHammer[0];
        break;
    case 6:
        weapon = &g_MarioWeaponHammer[1];
        break;
    case 7:
        weapon = &PARTY_WEAPON_PNK_FIRST_ATTACK;
        break;
    case 8:
        weapon = &PARTY_WEAPON_PBM_FIRST;
        break;
    default:
        return nullptr;
    }
    const char* name = *weapon;
    snd::fnd::StringFind<data::WEAPON>& table = data::g_WeaponTable;
    if (name == nullptr || table.m_Sorted == nullptr) {
        return nullptr;
    }
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    snd::fnd::StringFind<data::WEAPON>::SearchData** found =
        snd::fnd::StringFind<data::WEAPON>::Search(table.m_Sorted, table.m_Count, hash, name, 0);
    return found != nullptr ? (*found)->m_Data : nullptr;
}

}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {
// FAKE: two parts of the action command work's reset (BattleWork::init), here so that they are inlined
// only at the link.
/** Clears the results of the last action command. */
__attribute__((visibility("hidden"))) void ClearACResult(ACWork* ac) {
    std::memset(&ac->m_Result, 0, offsetof(ACWork, pad_898) - offsetof(ACWork, m_Result));
}
/** Clears the positions of the action command's targets. */
__attribute__((visibility("hidden"))) void ClearACTargets(ACWork* ac) {
    std::memset(ac->m_TargetPositions, 0, sizeof(ac->m_TargetPositions));
}
SacHeihoVel::SacHeihoVel() {}
}  // namespace btl
}  // namespace wld
