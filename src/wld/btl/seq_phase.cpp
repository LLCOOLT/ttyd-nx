// The battle's sequence around the phases (after GameCube TTYD's battle_seq.c): the set-up and
// the end of the battle, the first process of a phase, the waits for the units' events and the
// start and the frame of the command input. Inside the code the unit list calls
// wld/btl/ui/ui_layer.
//
// DRAFT (written without a build).

#include <math.h>

#include <cstring>
#include <string>

#include "as/handle.h"
#include "pouch/pouch.h"
#include "snd/data/data.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
#include "ui/hud/hud.h"
#include "snd/battle.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/battle_set_data.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/event.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/stage.h"
#include "wld/btl/target.h"
#include "wld/system.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "math/random.h"
#include <random>

namespace ui {
namespace hud {
// The status bar shows Mario's HP, or the partner's (0x7100968b70, 0x7100968c50).
void StatusHpMario();
void StatusHpParty();
}  // namespace hud
}  // namespace ui

namespace wld {
namespace btl {

using unit::BTLUNIT;

namespace unit {
// The battle's script next to g_CommonScript that runs the win events (0x7102573bc8; name
// invented).
extern __attribute__((visibility("hidden"))) res::ResHandle g_WinScript;
}  // namespace unit

// The weapons of the first strikes, by kind 1-8 (0x7100edcbf0; name invented): each entry points
// at the weapon's name.
extern const char* const* const s_FirstAttackWeapons[8];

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

// The data table entry of a unit's battle end event (a UNITWORK_STRING function name).
const s32 UNIT_DATA_BATTLE_END_EVENT = 0x43;

// The audience's base flag of the X button's lecture (FIXME: meaning read from its one use).
const u32 AUDIENCE_BASE_FLAG_LECTURE_X = 0x400000;

static void MakePhaseEventTable();

namespace {

// Whether the event `handle` names still runs; a handle whose context has gone is emptied.
inline bool IsEventRunning(as::ContextHandle& handle) {
    if (!unit::IsEventBusy(handle)) {
        return false;
    }
    if (!unit::IsRunningEvent(handle)) {
        handle = as::ContextHandle();
        return false;
    }
    return true;
}

// Whether `unit` is one of the player's that can act: alive and not knocked out.
inline bool IsPlayerUnitAlive(BTLUNIT* unit) {
    s32 turn, power;
    unit->getStatus(STATUS_DEAD, &turn, &power);
    return turn == 0 && unit->m_Belong == unit::BTL_BELONG_PLAYER;
}

// The first unit of the player whose status flags have `flag` and that can act, or null.
inline BTLUNIT* FindPinchUnit(u32 flag) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && (unit->m_StatusFlags & flag) && IsPlayerUnitAlive(unit)) {
            return unit;
        }
    }
    return nullptr;
}

// AudienceWork::addTargetNum(num, 0) as main inlines it: the extra members take up what they can,
// one step is taken, and the counts are kept in their bounds.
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

}  // namespace

// 0x71006b2fac
void CommandWork::startCommandInput() {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* attacker = wp->getUnit(wp->m_AttackUnitId);
    m_State = 0;
    wp->m_BattleFlags |= BATTLEFLAG_COMMAND;
    wp->m_AC->m_AttackAC = 0;
    // The status bar shows the HP of the unit choosing, Mario's when no partner can choose.
    BTLUNIT* party = nullptr;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = wp->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == unit::KIND_ID_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            party = unit;
            break;
        }
    }
    if (party == nullptr || attacker->m_KindId == unit::KIND_ID_MARIO) {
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
        m_State = 3;
        m_ActWaitTime = param->m_Value;
        audience = g_BattleWork->m_Audience;
    }
    audience->soundNoize();
}

// 0x71006b3194
bool CommandWork::commandInput() {
    // TODO: 8.8 KB, the frame of the command input (GameCube TTYD's BattleCommandInput): the
    // states of m_State open the ring (openRing), run it (mainRing) and its lists (mainSubList,
    // mainRingList, mainOperationList), the target selection and the partner change, and end
    // with endCommandInput and setAttackEvent. Not written yet.
    return false;
}

// 0x71006b5404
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
        as::g_Manager->stopContext(m_Event, true);
    }
}

// 0x71006b5584
bool CommandWork::isCommandEventEnd() {
    // TODO: an item the audience threw: when the audience may throw (0x7102557c98 bit 10) and Mario
    // is not hidden, the first member holding a thrown item (AudienceWork's 200 members) becomes
    // the thrower, the others drop theirs ("ITEM_TRASH_BRICK" stays marked), the ring ends and the
    // menu goes to state 0x24 (returns true). Not written yet: AudienceWork's members are not
    // mapped.
    return false;
}

// The weapons a confused unit's operations 1 and 2 use, Mario's and the partner's (through the GOT
// slots 0x7100f0d048-0x7100f0d060; names invented, not traced further).
extern const char* g_ConfuseOperationWeaponMario1;
extern const char* g_ConfuseOperationWeaponParty1;
extern const char* g_ConfuseOperationWeaponMario2;
extern const char* g_ConfuseOperationWeaponParty2;

// WEAPON::m_TargetFlags' target count bits (the plural bit's name invented) and the
// WEAPON::m_SpecialFlags bit of the weapons a confused unit may pick (name invented).
const u32 WEAPON_TARGET_FLAG_COUNT_MASK = 0x3000000;
const u32 WEAPON_SPECIAL_FLAG_CONFUSE = 0x10000;

namespace {

// The multi-item use a confused unit drops (BTLUNIT::m_MultiItemState).
const s32 MULTI_ITEM_STATE_CONFUSE_DROP = 3;

// The event a confused unit runs when it does nothing it chose.
const char* const CONFUSE_FLUSTERED_EVENT = "subsetevt_confuse_flustered";

inline unit::UnitWork MakeStringWork(const char* str) {
    unit::UnitWork work;
    work.m_Type = unit::UNITWORK_STRING;
    work.m_Value.str = str;
    return work;
}

inline unit::UnitWork MakePointerWork(void* pointer) {
    unit::UnitWork work;
    work.m_Type = unit::UNITWORK_POINTER;
    work.m_Value.pointer = pointer;
    return work;
}

inline unit::UnitWork MakeIntWork(s64 value) {
    unit::UnitWork work;
    work.m_Type = unit::UNITWORK_INT;
    work.m_Value.i = value;
    return work;
}

}  // namespace

// The confused unit (Mario or the partner) picks a menu class at random, then a weapon, an
// operation or a partner of it at random (GameCube TTYD's BattleCommandInput confused path).
// 0x71006b5798
unit::UnitWork CommandWork::chooseConfuseAct(BTLUNIT* unit) {
    if (unit->m_MultiItemState == MULTI_ITEM_STATE_CONFUSE_DROP) {
        unit->m_MultiItemState = 0;
    }
    if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
        g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
        g_ACHelpDisp.m_Closing = true;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    if (unit->m_Belong != unit::BTL_BELONG_PLAYER ||
        (unit->m_KindId != unit::KIND_ID_MARIO && unit->m_KindId != unit::KIND_ID_PARTY)) {
        return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
    }
    if (m_MultiItemKind != 0) {
        unit->m_MultiItemState = 0;
        m_MultiItemKind = 0;
    }
    s32 picks[21];
    bool actingMario = g_BattleWork->m_Units[g_BattleWork->m_AttackUnitId]->m_KindId == unit::KIND_ID_MARIO;

    // The menu class: neither the items nor the special moves.
    makeActClassTable();
    CommandCursor* classCursor = actingMario ? &m_MarioActClass : &m_PartyActClass;
    s32 num = 0;
    for (s32 i = 0; i < classCursor->m_Num; i++) {
        if (m_Ring[i].m_Enable && m_Ring[i].m_Kind != seq::ACTCLASS_ITEM && m_Ring[i].m_Kind != seq::ACTCLASS_SUPER_ACTION) {
            picks[num++] = i;
        }
    }
    picks[num] = -1;
    if (num < 1) {
        return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
    }
    std::uniform_int_distribution<s32> dist(0, num - 1);
    classCursor->m_Index = picks[dist(math::g_RandomEngine)];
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
        BTLUNIT* actor = g_BattleWork->m_AttackUnitId < UNIT_MAX ? g_BattleWork->m_Units[g_BattleWork->m_AttackUnitId]
                                                                 : nullptr;
        CommandCursor* cursor = nullptr;
        switch (m_ActKind) {
        case seq::ACTCLASS_JUMP:
            cursor = &m_Cursors[COMMAND_CURSOR_JUMP];
            break;
        case seq::ACTCLASS_HAMMER:
            cursor = &m_Cursors[COMMAND_CURSOR_HAMMER];
            break;
        case seq::ACTCLASS_ITEM:
            cursor = &m_Cursors[COMMAND_CURSOR_ITEM];
            break;
        case seq::ACTCLASS_MULTI_ITEM:
            cursor = &m_Cursors[COMMAND_CURSOR_MULTI_ITEM];
            break;
        case seq::ACTCLASS_SUPER_ACTION:
            cursor = &m_Cursors[COMMAND_CURSOR_SUPER_ACTION];
            break;
        case seq::ACTCLASS_OPERATION:
            cursor = actor->m_KindId == unit::KIND_ID_MARIO ? &m_MarioOperation : &m_PartyOperation;
            break;
        case seq::ACTCLASS_PARTY_TECH:
            cursor = &m_Cursors[COMMAND_CURSOR_PARTY_TECH];
            break;
        case seq::ACTCLASS_CHANGE_PARTY:
            cursor = &m_Cursors[COMMAND_CURSOR_CHANGE_PARTY];
            break;
        case ACTKIND_SPECIAL:
            cursor = &m_Cursors[COMMAND_CURSOR_SPECIAL];
            break;
        case ACTKIND_SELECT_ACT_CLASS:
            cursor = actor->m_KindId == unit::KIND_ID_MARIO ? &m_MarioActClass : &m_PartyActClass;
            break;
        }
        num = 0;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            const data::WEAPON* weapon = m_Weapons[i].m_Weapon;
            if (m_Weapons[i].m_Enable && (weapon->m_SpecialFlags & WEAPON_SPECIAL_FLAG_CONFUSE) &&
                (weapon->m_TargetFlags & WEAPON_TARGET_FLAG_COUNT_MASK) == data::WEAPON_TARGET_FLAG_SINGLE) {
                picks[num++] = i;
            }
        }
        picks[num] = -1;
        if (num < 1) {
            return MakeIntWork(0);
        }
        cursor->m_Index = picks[Irand(num)];
        if (m_Weapons[cursor->m_Index].m_Enable) {
            selectWeaponDecide(m_ActKind, cursor->m_Index);
            data::WEAPON* weapon = m_Weapons[cursor->m_Index].m_Weapon;
            if ((weapon->m_SpecialFlags & WEAPON_SPECIAL_FLAG_CONFUSE) &&
                (weapon->m_TargetFlags & WEAPON_TARGET_FLAG_COUNT_MASK) == data::WEAPON_TARGET_FLAG_SINGLE &&
                g_WeaponTargetWork.m_TargetCount > 0) {
                g_WeaponTargetWork.m_Current = Irand(g_WeaponTargetWork.m_TargetCount);
                return MakePointerWork(weapon);
            }
        }
        return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
    }
    case seq::ACTCLASS_OPERATION: {
        // An operation: the partner change, running away or defending.
        makeOperationTable();
        CommandCursor* cursor = actingMario ? &m_MarioOperation : &m_PartyOperation;
        num = 0;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            s32 kind = m_Operations[i].m_Kind;
            if (m_Operations[i].m_Enable && (kind == 0 || kind == seq::ACT_OPERATION_ESCAPE ||
                                             kind == seq::ACT_OPERATION_DEFEND)) {
                picks[num++] = i;
            }
        }
        picks[num] = -1;
        if (num < 1) {
            return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
        }
        cursor->m_Index = picks[Irand(num)];
        const CommandOperation& operation = m_Operations[cursor->m_Index];
        if (!operation.m_Enable) {
            return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
        }
        m_OperationKind = operation.m_Kind;
        switch (m_OperationKind) {
        case 0:
            break;  // the partner change, below
        case 1:
            return MakePointerWork(data::GetWeapon(unit->m_KindId == unit::KIND_ID_MARIO ? g_ConfuseOperationWeaponMario1
                                                                                         : g_ConfuseOperationWeaponParty1));
        case 2:
            return MakePointerWork(data::GetWeapon(unit->m_KindId == unit::KIND_ID_MARIO ? g_ConfuseOperationWeaponMario2
                                                                                         : g_ConfuseOperationWeaponParty2));
        case seq::ACT_OPERATION_ESCAPE:
            snd::g_Battle->m_RequestCommand = false;
            // FIXME: main writes the u16 0x100 at 0x2ac (m_RequestCommand and the byte after it).
            return MakeStringWork("btldefaultevt_Escape");
        case seq::ACT_OPERATION_APPEAL:
            return MakeStringWork("btldefaultevt_Appeal");
        case seq::ACT_OPERATION_DEFEND:
            return MakeStringWork(unit->m_KindId == unit::KIND_ID_MARIO ? "btldefaultevt_Defend"
                                                                        : "btldefaultevt_DefendParty");
        case seq::ACT_OPERATION_NO_ACT:
            return MakeStringWork("btldefaultevt_Wait");
        case 7: {
            // The unit's own event (its data table's entry 2): a string stays one, the rest is
            // taken as a pointer.
            unit::UnitWork work = MakePointerWork(nullptr);
            if (unit->m_DataTable != nullptr) {
                for (const data::BATTLEDATA* entry = unit->m_DataTable; entry->m_Index != 0; entry++) {
                    if (entry->m_Index != 2) {
                        continue;
                    }
                    s32 type = entry->m_Data.m_Type;
                    if (type == unit::UNITWORK_STRING) {
                        work = entry->m_Data;
                    } else if (type == unit::UNITWORK_POINTER || type == unit::UNITWORK_INT) {
                        work.m_Value = entry->m_Data.m_Value;
                    }
                    break;
                }
            }
            return work;
        }
        default:
            return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
        }
        // falls into the partner change
    }
    // falls through
    case seq::ACTCLASS_CHANGE_PARTY: {
        // A partner to change to.
        CommandCursor& cursor = m_Cursors[COMMAND_CURSOR_CHANGE_PARTY];
        if (cursor.m_Num < 1) {
            return MakeIntWork(0);
        }
        num = 0;
        for (s32 i = 0; i < cursor.m_Num; i++) {
            if (m_ChangeParty[i].m_Enable) {
                picks[num++] = i;
            }
        }
        picks[num] = -1;
        if (num < 1) {
            return MakeIntWork(0);
        }
        cursor.m_Index = picks[Irand(num)];
        if (!m_ChangeParty[cursor.m_Index].m_Enable) {
            return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
        }
        m_ChangePartyKind = m_ChangeParty[cursor.m_Index].m_Kind;
        m_PartyActClass.m_Index = 0;
        return MakeStringWork("btldefaultevt_ChangeParty");
    }
    default:
        return MakeStringWork(CONFUSE_FLUSTERED_EVENT);
    }
}

namespace {

// Whether `unit` may give up its place this turn: no multi-item use running, all its moves left,
// and not asleep, stopped, frozen or knocked out.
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

// 0x71006b5ef4
bool CommandWork::checkChangePositionEnable() {
    // FIXME: BATTLEFLAG_LECTURE_ATTACK_AUDIENCE is the bit tested; the meaning here is not traced.
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_ATTACK_AUDIENCE) {
        return false;
    }
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* mario = g_BattleWork->m_Units[i];
        if (mario == nullptr || mario->m_KindId != unit::KIND_ID_MARIO || mario->m_Belong != unit::BTL_BELONG_PLAYER) {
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

// The audience at the end of a battle: it grows by 15% of its base when the group's first unit is
// above Mario's level, and by 5% for each turn the battle took less than a third of the group's
// levels (twice their sum over Mario's level plus one) (name invented).
// 0x71006b9dc0
static void AddAudienceForEnemyLevels() {
    const BattleSetGroup* group = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group;
    data::UNITFIXDATA* fix = data::g_UnitFixDataTable.Find(group->m_Units[0].m_Kind);
    data::UNITDATA* first = data::g_UnitDataTable.Find(fix->m_BasicParam);
    s32 level = pouch::g_PouchData->level + 1;
    if (level < first->m_Level) {
        AudienceWork* audience = g_BattleWork->m_Audience;
        AddAudienceTarget(audience, audience->m_BaseNum * 0.15f);
        level = pouch::g_PouchData->level + 1;
    }
    // FIXME: BattleSetGroup::m_ExpRate is the group's unit count.
    s32 num = group->m_ExpRate;
    s32 turn = g_BattleWork->m_Turn;
    s32 sum = 0;
    for (s32 i = 0; i < num; i++) {
        fix = data::g_UnitFixDataTable.Find(group->m_Units[i].m_Kind);
        sum += data::g_UnitDataTable.Find(fix->m_BasicParam)->m_Level;
    }
    sum *= 2;
    s32 rate = level != 0 ? sum / level : 0;
    s32 bonus = rate / 3 - turn;
    if (bonus == 0 || rate / 3 < turn) {
        return;
    }
    AudienceWork* audience = g_BattleWork->m_Audience;
    AddAudienceTarget(audience, static_cast<f32>(bonus) * 5.0f * 0.01f * audience->m_BaseNum);
}

// 0x71006ba150
static void RunKouraDeleteEvent() {
    BTLUNIT* mario = g_BattleWork->getMario();
    as::ContextHandle handle = unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "btl_win_koura_delete_event", 0,
                                              "btl_win_koura_delete_event", 0);
    if (handle.get() != nullptr) {
        handle->m_BattleUnitId = mario->m_Id;
    }
}

// 0x71006ba220
static void RunBattleEndEvents() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || unit->m_DataTable == nullptr) {
            continue;
        }
        for (const data::BATTLEDATA* entry = unit->m_DataTable; entry->m_Index != 0; entry++) {
            if (entry->m_Index == UNIT_DATA_BATTLE_END_EVENT && entry->m_Data.m_Type == unit::UNITWORK_STRING) {
                as::ContextHandle handle = unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName,
                                                              unit->m_Id, "BattleEndEvent", entry->m_Data.m_Value.str, 0);
                if (handle.get() != nullptr) {
                    handle->m_BattleUnitId = unit->m_Id;
                }
            }
        }
    }
}

// 0x71006ba3c0
static bool IsNokotarou(const std::string& kind) {
    return kind == "UNITKIND_PARTY_NOKOTAROU";
}

// 0x71006ba4b8
void CommandWork::seqInit() {
    BattleWork* wp = g_BattleWork;
    switch (wp->m_SeqInit) {
    case BTLSEQ_INIT_START:
        wp->m_SeqInit = BTLSEQ_INIT_UNIT_SETUP;
        // falls through
    case BTLSEQ_INIT_UNIT_SETUP:
        UnitSetup();
        g_BattleWork->m_SeqInit = BTLSEQ_INIT_WAIT_INIT_EVENT;
        // falls through
    case BTLSEQ_INIT_WAIT_INIT_EVENT: {
        wp = g_BattleWork;
        bool done = true;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = wp->m_Units[i];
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
        // falls through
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

// 0x71006ba654
void CommandWork::checkPinchStatus(bool first) {
    BattleWork* wp = g_BattleWork;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        if (BTLUNIT* unit = wp->m_Units[i]) {
            unit->checkPinchStatus(first);
        }
    }
    // Mario or the partner in danger, then in a pinch, plays the pinch sound every second.
    BTLUNIT* unit = FindPinchUnit(unit::STATUSFLAG_DANGER);
    if (unit == nullptr) {
        unit = FindPinchUnit(unit::STATUSFLAG_PINCH);
    }
    if (unit != nullptr && (unit->m_KindId == unit::KIND_ID_MARIO || unit->m_KindId == unit::KIND_ID_PARTY) &&
        unit->m_Hp > 0) {
        g_BattleWork->m_PinchSoundTimer -= pouch::g_PouchData->fieldTimeStep;
        if (g_BattleWork->m_PinchSoundTimer <= 0.0f) {
            g_BattleWork->m_PinchSoundTimer = PINCH_SOUND_INTERVAL;
        }
        return;
    }
    if (BTLUNIT* mario = g_BattleWork->getMario()) {
        mario->m_UnitWork[8].m_Type = unit::UNITWORK_INT;
        mario->m_UnitWork[8].m_Value.i = 0;
    }
    g_BattleWork->m_PinchSoundTimer = 0.0f;
}

// The slowed unit waits this many turns between moves, or this many when it has none.
const s32 SLOW_WAIT_TURNS = 2;
const s32 SLOW_WAIT_TURNS_NO_MOVE = 4;

// 0x71006ba810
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
        bool wait = false;
        if (unit->m_Status.m_SlowTurn != 0) {
            if (moves < 2) {
                s32 waitTurns = unit->m_MaxMoveCount > 0 ? SLOW_WAIT_TURNS : SLOW_WAIT_TURNS_NO_MOVE;
                bool ready = unit->m_SlowWaitTurn >= waitTurns;
                unit->m_MoveCount = ready ? 1 : 0;
                unit->m_MultiItemState = ready ? 0 : 11;
                unit->m_ThisTurnMaxMoveCount = ready ? 1 : 0;
                wait = !ready;
            } else {
                unit->m_MoveCount = moves / 2;
                unit->m_ThisTurnMaxMoveCount = moves / 2;
            }
        } else {
            unit->m_ThisTurnMaxMoveCount = moves;
            wait = moves == 0;
        }
        if (wait) {
            unit->m_MoveCount = 0;
            unit->m_MultiItemState = 11;
        }
        // The move priority: the kind's turn order, give or take half its variance.
        s32 variance = unit->m_UnitData->m_TurnOrderVariance;
        s32 random = 0;
        if (variance != 0) {
            std::uniform_int_distribution<s32> dist(0, (variance < 0 ? -variance : variance) - 1);
            random = dist(math::g_RandomEngine);
            variance = unit->m_UnitData->m_TurnOrderVariance;
        }
        unit->m_MovePriority = unit->m_UnitData->m_TurnOrder + random - variance / 2;
        if (unit->m_StatusFlags & unit::STATUSFLAG_DEFEND) {
            unit->m_StatusFlags &= ~unit::STATUSFLAG_DEFEND;
            // TODO: the defending pose ends on the unit's main part (the first part with bit 0 of
            // its +0x440 flags, then the part of that id in the list): its +0x4c4 becomes 1.0f
            // and its +0x4b8 flags (flags & 0xfffffb68) | 1.
        }
        unit->m_TurnClearValue = 0;
        unit->m_TurnStartHp = unit->m_Hp;
        unit->m_TurnStartFp = unit->m_Fp;
    }
    stage->turnFog();
    // TODO: two bytes at 0x26e0 of the stage work are cleared (pad_26e0 and m_NozzleWorkStarted).
    stage->m_NozzleWorkStarted = false;
}

// 0x71006baa8c
void CommandWork::phaseFirstProcess() {
    BattleWork* wp = g_BattleWork;
    wp->m_Command->m_RestoreCursor = 0;
    wp->m_Command->m_EventStarted = 0;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        wp->m_UnitOrder[i] = -1;
    }
    s32 num = 0;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        unit->m_MoveColorLvTarget = 255.0f;
        // A unit in the middle of a slowed multi-item use waits.
        if (unit->m_MultiItemState == 11) {
            s32 turn, power;
            unit->getStatus(STATUS_SLOW, &turn, &power);
            if (turn == 0) {
                continue;
            }
        }
        if (unit->m_MovePhase == g_BattleWork->m_Phase && !(unit->m_Attribute & unit::UNITATTR_RealTime)) {
            g_BattleWork->m_UnitOrder[num++] = unit->m_Id;
            unit->m_ProtectId = -1;
        }
    }
    sortPhaseMoveTable(num);
    MakePhaseEventTable();
}

// 0x71006bad90
static void MakePhaseEventTable() {
    BattleWork* wp = g_BattleWork;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        wp->m_PhaseMoveTable[i].m_UnitId = -1;
        wp->m_PhaseMoveTable[i].m_Priority = 0;
    }
    // The units in the order of their place from left to right.
    s32 num = 0;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || (unit->m_Attribute & unit::UNITATTR_RealTime)) {
            continue;
        }
        PhaseMoveEntry& entry = wp->m_PhaseMoveTable[num++];
        entry.m_UnitId = i;
        f32 x = unit->m_HomePosition.get_x();
        entry.m_Priority = static_cast<s32>(x >= 0.0f ? x + 1000.0f : -x);
    }
    for (s32 i = 0; i < num - 1; i++) {
        for (s32 j = 0; j < num - 1 - i; j++) {
            if (wp->m_PhaseMoveTable[j + 1].m_Priority < wp->m_PhaseMoveTable[j].m_Priority) {
                PhaseMoveEntry swap = wp->m_PhaseMoveTable[j];
                wp->m_PhaseMoveTable[j] = wp->m_PhaseMoveTable[j + 1];
                wp->m_PhaseMoveTable[j + 1] = swap;
            }
        }
    }
}

// 0x71006bb288
bool CommandWork::waitAllActiveEvtEndEx(bool all, bool party) {
    BattleWork* wp = g_BattleWork;
    bool done = true;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = wp->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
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
    if (!done) {
        return false;
    }
    return !wp->afterReactionMain();
}

// The units' events, then the stage's: the nozzles, the fog, the falling frame, the map
// objects' shake and the falling objects (those an enemy holds are not waited for).
// 0x71006baf10
bool CommandWork::waitAllActiveEvtEnd(bool all) {
    if (!waitAllActiveEvtEndEx(all, false)) {
        return false;
    }
    StageWork* stage = g_BattleWork->m_StageWork;
    if (!stage->m_NozzleWaitsEnemy) {
        if (IsEventRunning(stage->m_NozzleTurnEvent[2]) || IsEventRunning(stage->m_NozzleTurnEvent[0]) ||
            IsEventRunning(stage->m_NozzleTurnEvent[1])) {
            return false;
        }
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

// Whether `unit` is on side `belong` and still in the fight; with `skipPreDead` a unit about to
// die is out already.
inline bool IsFighting(BTLUNIT* unit, s32 belong, bool skipPreDead) {
    if (unit == nullptr || unit->m_Belong != belong) {
        return false;
    }
    s32 turn, power;
    unit->getStatus(STATUS_DEAD, &turn, &power);
    if (turn != 0) {
        return false;
    }
    return !skipPreDead || !(unit->m_UnitFlags & unit::UNITFLAG_PreDead);
}

}  // namespace

// Marks each side that has lost by its loss condition; the battle is over when two sides have,
// or when it is escaped from or interrupted (GameCube TTYD's BattleCheckConcluded).
// 0x71006bb524
bool CommandWork::checkConcluded(bool all) {
    s32 defeated = 0;
    for (s32 i = 0; i < 3; i++) {
        BattleAlliance& alliance = g_BattleWork->m_Alliances[i];
        alliance.m_Defeated = false;
        u32 condition = alliance.m_LossCondition;
        bool lost = true;
        if (condition != 0) {
            if (condition & BATTLE_LOSS_ALL_UNITS) {
                lost = true;
                for (s32 j = 0; j < UNIT_MAX; j++) {
                    BTLUNIT* unit = g_BattleWork->m_Units[j];
                    if (IsFighting(unit, i, all) &&
                        !(unit->m_Attribute & (unit::UNITATTR_Corpse | unit::UNITATTR_Noncombatant))) {
                        lost = false;
                        break;
                    }
                }
            } else {
                lost = false;
            }
            if (!lost && (condition & BATTLE_LOSS_LEADERS)) {
                lost = true;
                for (s32 j = 0; j < UNIT_MAX; j++) {
                    BTLUNIT* unit = g_BattleWork->m_Units[j];
                    if (unit != nullptr && (unit->m_Attribute & unit::UNITATTR_Leader) && IsFighting(unit, i, all) &&
                        !(unit->m_Attribute & unit::UNITATTR_Noncombatant)) {
                        lost = false;
                        break;
                    }
                }
            }
        }
        if (lost) {
            defeated++;
            alliance.m_Defeated = true;
        }
    }
    if (defeated >= 2) {
        return true;
    }
    return (g_BattleWork->m_BattleFlags & (BATTLEFLAG_ESCAPE | BATTLEFLAG_INTERRUPT)) != 0;
}

// 0x71006ba418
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

// 0x71006bac0c
void CommandWork::sortPhaseMoveTable(s32 num) {
    BattleWork* wp = g_BattleWork;
    if (num < 1) {
        num = 0;
        while (num < UNIT_MAX && wp->m_UnitOrder[num] != -1) {
            num++;
        }
    }
    if (num < 2) {
        return;
    }
    // Nearer the middle first, then by the units' move priority.
    for (s32 i = 0; i < num - 1; i++) {
        for (s32 j = 0; j < num - 1 - i; j++) {
            s32 a = g_BattleWork->m_UnitOrder[j];
            s32 b = g_BattleWork->m_UnitOrder[j + 1];
            if (fabsf(g_BattleWork->m_Units[b]->m_HomePosition.get_x()) < fabsf(g_BattleWork->m_Units[a]->m_HomePosition.get_x())) {
                g_BattleWork->m_UnitOrder[j] = b;
                g_BattleWork->m_UnitOrder[j + 1] = a;
            }
        }
    }
    for (s32 i = 0; i < num - 1; i++) {
        for (s32 j = 0; j < num - 1 - i; j++) {
            s32 a = g_BattleWork->m_UnitOrder[j];
            s32 b = g_BattleWork->m_UnitOrder[j + 1];
            if (g_BattleWork->m_Units[a]->m_MovePriority < g_BattleWork->m_Units[b]->m_MovePriority) {
                g_BattleWork->m_UnitOrder[j] = b;
                g_BattleWork->m_UnitOrder[j + 1] = a;
            }
        }
    }
}

// 0x71006bb750
void CommandWork::seqFirstAct() {
    // TODO: 6.9 KB, the first strike (GameCube TTYD's _btlseqFirstAct; BattleWork::m_SeqFirstAct
    // from BTLSEQ_FIRST_ACT_START): the strike of the field's first attack (its weapon from
    // GetFirstAttackWeapon), the waits for the units' events, then the turn
    // (m_SeqStage 2, m_SeqTurn 0x3000000). Not written yet.
}

// 0x71006b60a8
void CommandWork::seqEnd() {
    // TODO: 15.6 KB, the end of the battle (GameCube TTYD's _btlseqEnd; BattleWork::m_SeqEnd from
    // BTLSEQ_END_START): the units' end events (RunBattleEndEvents), the win, the shell's removal
    // (RunKouraDeleteEvent, Koops by IsNokotarou), the star points and the level up, the escape
    // and the game over. Not written yet.
}

// 0x71006bd260
static data::WEAPON* GetFirstAttackWeapon(s32 kind) {
    if (kind < 1 || kind > 8) {
        return nullptr;
    }
    const char* name = *s_FirstAttackWeapons[kind - 1];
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
