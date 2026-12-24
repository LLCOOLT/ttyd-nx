#pragma once

// A field NPC or enemy (RTTI wld::fld::npc::Npc): a character with the node of the NPC manager's
// list at 0xf20. Offsets in comments are from the NPC.

#include <stddef.h>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/battle_set_data.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/script_func.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {
namespace data {
/**
 * A record of the battle group table ("wld::btl::data::btlgrp_tbl", 0x80 bytes): its name, and
 * the name of its setup in "wld::btl::data::btlsetup_tbl" at 0x10.
 */
struct BattleGroupData {
    /** One unit of the group (0x40 bytes): its kind's name (tou_main's evt_tou_get_fighter_tribe). */
    struct Unit {
        const char* kindName;
        u8 pad_8[0x38 - 0x8];
        const char* itemTable;  // 0x38
    };

    const char* name;
    u8 pad_8[0x10 - 0x8];
    const char* setupName;
    const char* stageName;  // 0x18
    u32 flags;              // 0x20
    s32 unitNum;        // 0x24: the number of units (evt_tou_get_fighter_num)
    const Unit* units;  // 0x28
    const char* setItem;    // 0x30: becomes BattleSetData::m_SetItem0
    u8 pad_38[0x60 - 0x38];
    const char* bgm;        // 0x60
    u8 pad_68[0x80 - 0x68];
};
static_assert(sizeof(BattleGroupData) == 0x80, "BattleGroupData layout");
static_assert(offsetof(BattleGroupData, bgm) == 0x60, "BattleGroupData layout");
static_assert(sizeof(BattleGroupData::Unit) == 0x40, "BattleGroupData::Unit layout");
static_assert(offsetof(BattleGroupData::Unit, itemTable) == 0x38, "BattleGroupData::Unit layout");
}  // namespace data
}  // namespace btl
}  // namespace wld

namespace wld {
namespace fld {
namespace npc {

class Manager;
struct DisposData;

struct DisposNpc;

/** What npc::Manager's entry makes an NPC from: the npc::Entry natives fill it. */
struct EntryData {
    const char* name;      // 0x00: the dispos record's id
    void* script;          // 0x08: the owner's script
    // The position and direction to place the NPC at instead of the record's (npc::Entry,
    // EntryGenerate).
    bool forcePos;               // 0x10
    nn::util::Float3 pos;        // 0x14
    bool forceDir;               // 0x20
    f32 dir;                     // 0x24
    bool forceInvisible;   // 0x28
    bool fromDispos;       // 0x29
    // The record's NPC was defeated (fld::Manager::disposMap passes DisposNpc::isDefeated).
    bool defeated;         // 0x2a
    u8 pad_2b[0x30 - 0x2b];
    const DisposNpc* dispos;    // 0x30
};
static_assert(offsetof(EntryData, defeated) == 0x2a && offsetof(EntryData, dispos) == 0x30, "EntryData layout");

// The number of action types the scripts know (npc::ActionType_NUM); the states' own ACTION_TYPE_EVENT_WAIT has this
// value and is one more.
const s32 ACTION_TYPE_NUM = 19;

/** The action types the states run (the script's npc::ActionType_*). */
enum NpcActionType {
    ACTION_TYPE_NONE = -1,
    ACTION_TYPE_INIT = 0,
    ACTION_TYPE_MAIN = 1,
    ACTION_TYPE_ENTRY = 2,
    ACTION_TYPE_REACTION = 3,
    ACTION_TYPE_FIND = 4,
    ACTION_TYPE_LOST = 5,
    ACTION_TYPE_RETURN = 6,
    ACTION_TYPE_ESCAPED = 7,
    ACTION_TYPE_BATTLE_GUEST = 8,
    ACTION_TYPE_EXIT = 9,
    ACTION_TYPE_EXIT_BY_STAR = 10,
    ACTION_TYPE_EXIT_BY_FIRST_ATTACK = 11,
    ACTION_TYPE_EXIT_BY_DASH_ATTACK = 12,
    ACTION_TYPE_EXIT_BY_GIMMICK = 13,
    ACTION_TYPE_DRAW = 14,
    ACTION_TYPE_TALK = 15,
    ACTION_TYPE_FALL = 16,
    ACTION_TYPE_DAMAGE = 17,
    ACTION_TYPE_ENCOUNT = 18,
    ACTION_TYPE_EVENT_WAIT = 19,
};
const s32 ACTION_TYPE_COUNT = 20;  // with ACTION_TYPE_EVENT_WAIT

// The run control bit of an action's script context (Npc::m_ActionRunCtrl): the system flags in effect hold the
// contexts of the bits they cover (GetRunCtrl in src/main_loop.cpp).
const s32 ACTION_RUN_CTRL_LEVEL1 = 0x1;    // held by every system flag, as the next one
const s32 ACTION_RUN_CTRL_ENEMY = 0x4;     // held by every system flag
const s32 ACTION_RUN_CTRL_NPC = 0x8;       // goes on through SYSTEM_FLAG_STOP only
const s32 ACTION_RUN_CTRL_DEFAULT = 0x10;  // goes on through doors and events too; for the exits and the escape

// Bits of Npc::m_ActionFlags (the script constants npc::ACTION_*).
const s32 NPC_ACTION_TALK = 1 << 0;
const s32 NPC_ACTION_SEARCH = 1 << 1;
const s32 NPC_ACTION_STAMP_TOLERANCE = 1 << 2;
const s32 NPC_ACTION_HAMMER_TOLERANCE = 1 << 3;
const s32 NPC_ACTION_MUTEKI_NO_HIT = 1 << 4;
const s32 NPC_ACTION_STAR_TOLERANCE = 1 << 5;
const s32 NPC_ACTION_MUTEKI_FORCE_NOTIFY = 1 << 6;

// Npc::m_EventStateType (the script constants npc::EventStateType_*): what beginEvent does with the main action.
const s32 EVENT_STATE_NONE = 0;
const s32 EVENT_STATE_PAUSE = 1;
const s32 EVENT_STATE_STOP = 2;
const s32 EVENT_STATE_THROUGH = 3;

// Bits of Npc::m_MapCheckFlags.
const u16 MAP_CHECK_SIDE = 0x1;   // Npc::setCheckToHitMapSide
const u16 MAP_CHECK_UPPER = 0x2;  // Npc::setCheckToHitMapUpper
const u16 MAP_CHECK_LOWER = 0x4;  // Npc::setCheckToHitMapLower
const u16 MAP_CHECK_LOWER_POS_HIGH = 0x8;  // npc::setCheckMapLowerPosHigh

/** The ids the NpcStateManager constructor stores each state at. */
enum NpcStateId {
    NPC_STATE_DISPOS_PREPARE = 0,
    NPC_STATE_PREPARE = 1,
    NPC_STATE_ENTRY_WAIT = 2,
    NPC_STATE_ENTRY = 3,
    NPC_STATE_NORMAL = 4,
    NPC_STATE_BLOCK = 5,
    NPC_STATE_REACTION = 6,
    NPC_STATE_FIND_PLAYER = 7,
    NPC_STATE_LOST_PLAYER = 8,
    NPC_STATE_RETURN = 9,
    NPC_STATE_ENCOUNT = 10,
    NPC_STATE_ESCAPED = 11,
    NPC_STATE_EXIT = 12,
    NPC_STATE_EXIT_BY_FIRST_ATTACK = 13,
    NPC_STATE_EXIT_BY_DASH_ATTACK = 14,
    NPC_STATE_DRAW = 15,
    NPC_STATE_TALKABLE = 16,
    NPC_STATE_TALKING = 17,
    NPC_STATE_ZOMBIE = 18,
    NPC_STATE_PAUSE = 19,
    NPC_STATE_DAMAGE = 20,
    NPC_STATE_FALL = 21,
    NPC_STATE_EVENT = 22,
    NPC_STATE_DEAD = 23,
    NPC_STATE_EVENT_WAIT = 24,
    NPC_STATE_RANGE_ACTION = 25,
    NPC_STATE_REACTION_WIND = 26,
    NPC_STATE_NUM = 27,
};
class Npc;

/**
 * The NPC's state machine (RTTI wld::fld::npc::NpcStateManager; the object Npc::m_StateMachine
 * points to).
 */
class NpcStateManager : public base::StateManager<Npc, NpcStateId> {
public:
    explicit NpcStateManager(Npc* npc);
    ~NpcStateManager() override;

    Npc* m_Npc;  // 0x40
};
static_assert(sizeof(NpcStateManager) == 0x48, "NpcStateManager layout");
static_assert(offsetof(NpcStateManager, m_Npc) == 0x40, "NpcStateManager layout");

// Npc::m_ExitReason (the script constants npc::ExitReason_*; the dash attack's has none). The two attacks pick a
// state of their own (changeStateExit).
const s32 EXIT_REASON_NONE = 0;
const s32 EXIT_REASON_BATTLE = 1;
const s32 EXIT_REASON_PARENT_DEAD = 2;
const s32 EXIT_REASON_FIRST_ATTACK = 3;
const s32 EXIT_REASON_DASH_ATTACK = 4;

// The number of prowl points (GetProwlPointCount).
const s32 PROWL_POINT_MAX = 4;

// NpcProwl::m_Type (the script constants npc::PROWL_TYPE_*).
const s32 PROWL_TYPE_AREA = 0;
const s32 PROWL_TYPE_LINE = 1;            // from corner to corner, round and round
const s32 PROWL_TYPE_BACK_AND_FORTH = 2;  // to the last corner and back again; the scripts have no name for it

/** The setup record of an NPC kind (the object at 0x10f8). */
struct NpcData {
    const char* id;  // 0x00: what the NPC is known by (Npc::getId)
    // The model record ("wld::fld::data::s_modelNpc") and its texture variant, or null (fld::LoadNpcModel).
    const char* model;    // 0x08
    const char* texture;  // 0x10
    bool fixPera;         // 0x18
    u8 pad_19[0x20 - 0x19];
    // The kind's script, "contents:/script/wld/fld/npc/<script>.bin" (fld::Manager::
    // loadScripts), or null.
    const char* script;        // 0x20
    const char* scriptPrefix;  // 0x28
    u8 pad_30[0x34 - 0x30];
    f32 walkSpeed;   // 0x34
    f32 chaseSpeed;  // ResetChaseSpeed
    // The view the NPC kind has where its dispos record gives none (npc::ResetViewParam).
    f32 viewAngle;   // 0x3c
    f32 viewDist;    // 0x40
    f32 viewTop;     // 0x44
    f32 viewBottom;  // 0x48
    bool floating;   // InitFloating
    bool stampTolerance;   // 0x4d: gives NPC_ACTION_STAMP_TOLERANCE
    bool hammerTolerance;  // 0x4e: gives NPC_ACTION_HAMMER_TOLERANCE
    u8 pad_4f;
    s32 reserved_50;  // 0x50
    s32 reserved_54;  // 0x54
    s32 attackPower;  // GetAttackPower
    u8 pad_5c[0x60 - 0x5c];
    const char* fieldExitItemSet;  // 0x60 (GetFieldExitItemSet)
    const char* encountPattern;    // 0x68 (GetEncountPattern)
    const char* landingSE;         // 0x70
    const char* stampSE;   // 0x78 (GetStampSE)
    const char* hammerSE;  // 0x80 (GetHammerSE)
    const char* jumpSE;    // 0x88
    const char* deadSE;    // 0x90 (GetDeadSE)
    const char* togeSE;    // 0x98 (GetTogeSE)
    union {
        void* keyControl;      // 0xa0 (Npc::getKeyControl)
        const char* voiceSE;   // 0xa0 (msg::Manager::getVoice)
    };
    const char* inSELabel;     // 0xa8
    const char* outSELabel;    // 0xb0
    const char* loopSELabel;   // 0xb8
    const char* soundTrigger;  // 0xc0
    const char* soundAction;   // 0xc8
    const char* hammerEffect;  // 0xd0
    const char* landingEffect; // 0xd8
    const char* defeatedEffect;  // 0xe0 (npc::EntryDefeatedEffect)
    const char* inEffectLabel;       // 0xe8
    const char* outEffectLabel;      // 0xf0
    const char* loopEffectLabel;     // 0xf8
    const char* loopStopEffectLabel; // 0x100
};
static_assert(sizeof(NpcData) == 0x108, "NpcData layout");
static_assert(offsetof(NpcData, viewTop) == 0x44, "NpcData layout");
static_assert(offsetof(NpcData, stampSE) == 0x78, "NpcData layout");
static_assert(offsetof(NpcData, loopSELabel) == 0xb8, "NpcData layout");
static_assert(offsetof(NpcData, loopStopEffectLabel) == 0x100, "NpcData layout");

/** An area an NPC prowls or traces in (npc::GetProwlParam, GetTraceParam). */
struct NpcArea {
    nn::util::Float3 center;
    nn::util::Float3 size;
    f32 rot;
};

/**
 * A "wld::fld::data::s_disposNpc" record: where and how one NPC is placed. The NPC keeps a copy
 * (Npc::m_Dispos). npc::EntryGenerate builds one from a DisposData.
 */
struct DisposNpc {
    /** Sets or clears the flag that keeps the NPC's defeat. */
    void setDefeat(bool defeat);
    /** Whether the flag that keeps the NPC's defeat is set. */
    bool isDefeated();

    const char* dataName;   // 0x00: the map's id, the start of the pre-entry flags' names
    const char* name;       // 0x08: what Entry looks the record up by
    const char* npcId;      // 0x10: the NPC's id, null for one a script entered without it
    nn::util::Float3 pos;   // 0x18
    f32 rot;                // 0x24 (npc::ResetRotNecessary)
    // fld::Manager::disposMap leaves the record out (and loadScripts stops at it).
    bool notPlaced;         // 0x28
    bool invisible;         // 0x29: placed hidden (npc::SetAlive shows the NPC again when clear)
    bool enemy;             // 0x2a
    u8 pad_2b[0x30 - 0x2b];
    const char* btlSetId;   // 0x30
    // 0x38: where a defeat is kept: "GF", "CF" or the name of a local flag group.
    const char* defeatFlagKind;
    const char* houseId;    // 0x40
    // Up to five battle sets, one of which is drawn by weight (Npc::selectBattleSet): a set takes part when
    // the flag's value is the set's condition.
    const char* battleSetFlag;   // 0x48
    bool battleSetCond0;         // 0x50
    u8 pad_51[0x58 - 0x51];
    const char* battleSetName0;  // 0x58
    s32 battleSetWeight0;        // 0x60
    bool battleSetCond1;         // 0x64
    const char* battleSetName1;  // 0x68
    s32 battleSetWeight1;        // 0x70
    bool battleSetCond2;         // 0x74
    const char* battleSetName2;  // 0x78
    s32 battleSetWeight2;        // 0x80
    bool battleSetCond3;         // 0x84
    const char* battleSetName3;  // 0x88
    s32 battleSetWeight3;        // 0x90
    bool battleSetCond4;         // 0x94
    const char* battleSetName4;  // 0x98
    s32 battleSetWeight4;        // 0xa0
    u32 mapCheck;                // 0xa4 (MAP_CHECK_*)
    // The walk back along the trace takes the NPC's hit shape out of the NPCs' groups (npc::ReturnTraceWalk).
    bool traceHitOff;            // 0xa8
    u8 pad_a9[0xac - 0xa9];
    // The view; 0 takes the NPC kind's (npc::ResetViewParam).
    f32 viewAngle;   // 0xac
    f32 viewDist;    // 0xb0
    f32 viewTop;     // 0xb4
    f32 viewBottom;  // 0xb8
    bool viewLineDisabled;  // 0xbc
    u8 pad_bd[0xc0 - 0xbd];
    NpcArea prowlArea;  // 0xc0
    s32 prowlType;      // 0xdc (PROWL_TYPE_*)
    NpcArea traceArea;  // 0xe0
    s32 traceType;      // 0xfc
    const char* traceActionType;  // 0x100 (npc::GetTraceActionType)
    f32 distanceHideLength;       // 0x108
    bool reserved_10c;
    u8 pad_10d[0x110 - 0x10d];
    f32 reserved_110;
    bool useCameraFade;           // 0x114
    u8 pad_115[0x118 - 0x115];
    const char* distEraseParent;  // 0x118: the map object the NPC fades with, or null
    f32 cameraFadeNear;           // 0x120
    u8 pad_124[0x128 - 0x124];
    // The action functions (DisposData::funcInit ... funcEscape).
    const char* funcInit;    // 0x128
    const char* funcEntry;   // 0x130
    const char* funcMain;    // 0x138
    const char* funcTalk;    // 0x140
    const char* funcAction;  // 0x148
    const char* funcExit;    // 0x150
    const char* funcEscape;  // 0x158
    const char* helpLabel;     // 0x160
    u8 pad_168[0x170 - 0x168];
    const char* soundTrigger;  // 0x170
    const char* soundAction;   // 0x178
};
static_assert(sizeof(DisposNpc) == 0x180 && offsetof(DisposNpc, notPlaced) == 0x28, "DisposNpc layout");

/**
 * Whether a character stands inside an area: the box of half-extents size around center, turned
 * by rot degrees about the y axis (an area of size 0 holds no one).
 */
bool IsInsideArea(NpcArea area, const chr::Chr* chr);
/** Draws the area's box in the debug build (Npc::updateHit). */
void DrawArea(f32 r, f32 g, f32 b, const NpcArea& area);

/** Where an NPC is on its prowl (Npc 0x1010). */
struct NpcProwl {
    NpcProwl() : m_Points(), m_Type(PROWL_TYPE_AREA), m_Order(1), m_Step(1), m_OrderSet(false) {}

    // The corners of the prowl area (npc::SetProwlParam, GetProwlPoint).
    math::Vec3 m_Points[PROWL_POINT_MAX];  // 0x00
    s32 m_Type;                            // 0x40 (PROWL_TYPE_*)
    s32 m_Order;                           // 0x44: the point it walks to
    s32 m_Step;       // 0x48: the step from one prowl point to the next (nextProwlPoint)
    bool m_OrderSet;  // 0x4c (npc::SetProwlOrder)
};
static_assert(sizeof(NpcProwl) == 0x50, "NpcProwl layout");

/**
 * The NPC's actions: the running one and the script function of each type. The constructor builds the whole
 * block, then resets every function and name.
 */
struct NpcActions {
    // FAKE: always_inline: the game builds it inside Npc::Npc.
    __attribute__((always_inline)) NpcActions() {
        m_ActionType = ACTION_TYPE_NONE;
        for (s32 i = 0; i < ACTION_TYPE_COUNT; i++) {
            chr::ScriptFunc& func = m_Actions[i];
            func.m_FuncName.clear();
            func.m_Arg = nullptr;
            func.m_Script.reset();
            func.m_Context.reset();
            func.m_Started = false;
            m_ActionNames[i] = "";
        }
    }

    s32 m_ActionType;       // 0x00: the action whose script runs (ACTION_TYPE_*)
    bool m_AdditionalEntry;  // 0x04
    u8 pad_05[0x08 - 0x05];
    // The script function of each action type (the script's ActionType_*), 0x08.
    chr::ScriptFunc m_Actions[ACTION_TYPE_COUNT];
    as::string m_ActionNames[ACTION_TYPE_COUNT];  // 0x8c8
};

static_assert(sizeof(NpcActions) == 0x22a8 - 0x1800, "NpcActions layout");

/**
 * What an NPC sees: a fan of `angle` degrees and `dist` around its direction, between `bottom` and `top` above
 * it when either is set.
 */
struct NpcView {
    f32 angle;    // 0x0
    f32 dist;     // 0x4
    f32 top;      // 0x8
    f32 bottom;   // 0xc
    // Turn the fan by the character's direction (Param::m_Dir) rather than its model's angle.
    bool useDir;  // 0x10
};
static_assert(sizeof(NpcView) == 0x14, "NpcView layout");
static_assert(offsetof(NpcView, useDir) == 0x10, "NpcView layout");

/** How far `target` lies from the way `npc` faces, in degrees from 0 to 180. */
f32 CalcViewAngle(const chr::Chr* npc, const chr::Chr* target, bool useDir);
/** Whether `npc` sees `target`. */
bool IsInsideView(NpcView view, const chr::Chr* npc, const chr::Chr* target);
/** Draws the view's fan in the debug build (Npc::updateHit). */
void DrawView(const NpcView& view, const chr::Chr* npc, f32 r, f32 g, f32 b);

class Npc;
/** Whether two NPCs belong to the same battle set (m_BattleSetId). */
bool IsSameBattleSet(Npc* a, Npc* b);
/** Whether `player` stands in the way of `npc` (its collision touches him). */
bool IsBlocked(const Npc* npc, const player::Player* player);
/** Whether `player` touches the NPC's "access" hit. */
bool IsAccessedByPlayer(const Npc* npc, const player::Player* player);
/** Whether the NPC's access is offered for talking, in this frame and the last. */
bool IsTalkOffered(const Npc* npc);
/** Whether an enemy finds `player`: he can be fought, stands in its chase area and is in its view. */
bool IsFindPlayer(const Npc* npc, const player::Player* player);
/** Whether an enemy has lost `player`: he hides or is safe, or he is neither seen nor in the chase area. */
bool IsLostPlayer(const Npc* npc, const player::Player* player);

/**
 * A running context is held: by the run control of the frame or one it keeps, or by one of the
 * low four flags.
 */
inline bool IsHeld(const as::Context* context) {
    s32 runCtrl = context->m_RunCtrl;
    return (context->m_FrameRunCtrl & runCtrl) != 0 || (context->m_HeldRunCtrl & runCtrl) != 0 ||
           (context->m_Flags & 0xf) != 0;
}

// BattleSetData::m_Flags: the first-strike badges never skip the NPC's battle.
const u32 NPC_ENCOUNT_NO_FIRST_STRIKE_SKIP = 0x10000000;

/** An NPC or an enemy of the field. */
class Npc : public chr::Chr, public nn::util::IntrusiveListBaseNode<Npc> {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Npc, chr::Chr>(); }

    ~Npc() override;
    void* getChrType() override;  // The type node (GetStaticType)
    void onUpdateBegin() override;   // empty
    void updateBefore() override;
    void updateModel() override;
    const char* getId() override;
    void show() override;
    void hide() override;
    void* getKeyControl() override;
    void setCheckToHitMapUpper(bool enable) override;
    void setCheckToHitMapLower(bool enable) override;
    void setCheckToHitMapSide(bool enable) override;
    bool isCheckToHitMapUpper() override;
    bool isCheckToHitMapLower() override;
    bool isCheckToHitMapSide() override;

    /** Gives every action the function that the NPC's own script has for it. */
    void resetSwitch();
    /** The same for the action `actionType` alone. */
    void resetSwitch(s32 actionType);
    /** switchAll with the namespace of the "npc_init" function that runs now, else of the running function. */
    void switchAll();
    /** Gives every action the function that the namespace `nameSpace` of the running script has for it. */
    void switchAll(const char* nameSpace);
    bool isPreEntry();
    void forceRunPreEntry();
    void clearPreEntry();
    void setPreEntry();
    void beginEvent(s32 eventStateType);
    /** Sets the talk event to the function `name` of `script`. */
    void setTalkEvent(const char* name, const as::ScriptHandle& script);
    void endEvent();
    /** Makes the NPC leave the field for `reason` (EXIT_REASON_*); the two attacks have a state of their own. */
    void changeStateExit(s32 reason);
    /**
     * Changes to the state `id`; unless `force`, not away from the dead state, and only kept for later while
     * the states do not run yet.
     */
    void changeState(NpcStateId id, bool force);

    /** Makes `type` the NPC's action and runs its script by ACTION_RUN_CTRL_*, unless it is the action already. */
    void runAction(s32 type, s32 runCtrl) {
        if (m_ActionWork.m_ActionType == type) {
            return;
        }
        m_ActionWork.m_ActionType = type;
        m_ActionScripts.run(type, runCtrl);
    }

    /** The same with the NPC's own run control (m_ActionRunCtrl). */
    void runAction(s32 type) {
        if (m_ActionWork.m_ActionType == type) {
            return;
        }
        m_ActionWork.m_ActionType = type;
        m_ActionScripts.run(type, m_ActionRunCtrl);
    }

    /** Forgets the action `type` if it is the NPC's action (its state is left). */
    void endAction(s32 type) {
        if (m_ActionWork.m_ActionType == type) {
            m_ActionWork.m_ActionType = ACTION_TYPE_NONE;
        }
    }

    /** Pauses the script of the main action while it runs, and lets it go on again (resumeMainAction). */
    void pauseMainAction();
    /**
     * Lets the main action go on where it was paused (its pause count drops by one) or held:
     * true then, false when the main action does not run or runs freely.
     */
    bool keepMainAction() {
        as::Context* main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
        if (main == nullptr || main->m_State != as::Context::STATE_RUNNING) {
            return false;
        }
        if (main->m_PauseCount != 0) {
            main->m_PauseCount--;
            return true;
        }
        return IsHeld(main);
    }
    /** When one of the actions runs paused or held, resumes every paused one. */
    inline void resumeActionsIfHeld() {
        for (u32 i = 0; i < m_ActionScripts.m_Num; i++) {
            as::Context* context = m_ActionScripts.m_Funcs[i].m_Context.get();
            if (context != nullptr && context->m_State == as::Context::STATE_RUNNING &&
                (context->m_PauseCount != 0 || IsHeld(context))) {
                resumeActions();
                return;
            }
        }
    }
    inline void resumeActions() {
        for (u32 i = 0; i < m_ActionScripts.m_Num; i++) {
            as::Context* context = m_ActionScripts.m_Funcs[i].m_Context.get();
            if (context != nullptr && context->m_State == as::Context::STATE_RUNNING &&
                context->m_PauseCount != 0) {
                context->m_PauseCount--;
            }
        }
    }
    void resumeMainAction();

    /** Whether the state machine is in the state `id`. */
    bool isState(NpcStateId id) const {
        base::State<Npc>* state = m_StateMachine->m_Current;
        return state != nullptr && state->m_Id == id;
    }
    /**
     * Reacts to being touched at the places `flags` (collision::hit::HIT_PLACE_FLAG_*) by Mario or a partner's
     * attack: an enemy that Mario beats at once leaves the field, one that reacts to such a touch goes to its
     * Reaction state, which starts the battle or the NPC's reaction. `other` is the NPC of the pair when another
     * one reacts for it. Whether it reacted.
     */
    bool access(u32 flags, Npc* other);
    void pushActionPrev();
    void pushActionFirst();
    void popActionPrev(bool state, bool anime, bool dir, bool prevClear);
    void periodActionPrevAnim(const char* except);
    void setBattleSetId(std::string battleSetId);
    /**
     * Lets an NPC that does not float fall: the fall speed grows while it is off the ground and moves it down
     * (the Event and EventWait states' update).
     */
    void updateFreeFall();
    void exitChild();
    /** Run the script functions "<name>_rangeaction_enter" and "_rangeaction_leave" of the NPC. */
    void runRangeActionEnter();
    void runRangeActionLeave();
    /**
     * Stops the init, entry, reaction, find and lost actions if they run (the Talkable state's enter, for an
     * NPC whose main action a talk pauses).
     */
    void stopActionsForTalk();
    /** Takes `child` out of the children. */
    void removeChild(Npc* child);
    void setBattleSetIdDirect(std::string battleSetId);

    Npc(Manager* manager);
    void update() override;
    void updateMove() override;
    void updateHit() override;
    void setHitSize(const math::Vec3& size) override;
    void setSeparateHammerHit(bool enable) override;
    /** Sets the NPC up from its entry record: data, model, scripts and actions. */
    void entry(const EntryData* data);
    /** Picks one of the battle sets listed for a "/" battle set id by weight. */
    void selectBattleSet();
    /** Applies a battle group and its setup. */
    void setBattleGroup(const btl::data::BattleGroupData* group);
    /** The debug text of what pushActionPrev kept; exists tells whether it kept anything. */
    void getActionPrevInfo(bool* exists, std::string* info);
    /** Points the action type at its default function "npc_default_*". */
    void switchDefault(s32 type);
    /** Advances to the next prowl point. */
    void nextProwlPoint();
    /** Makes child a child of this NPC. */
    void addChild(Npc* child);

    /** The members of the same names, set by the scripts (the npc natives called like them). */
    void setEnemyItem(bool set);
    void setDeleteOnEscaped(bool isDelete);
    void setDeleteOnDefeat(bool isDelete);
    void setNoAttentionTalking(bool noAttention);
    void setDisableEventWait(bool disable);
    void setUrouroMoving(bool flg);
    /** Whether a trace ends the prowl: the opposite of m_TraceProwlContinue. */
    void setTraceProwlEnd(bool inProwlEnd);

    // The animation, motion and direction kept by pushActionPrev (0xf30).
    std::string m_PrevAnime;
    std::string m_PrevMotion;  // 0xf48
    f32 m_PrevDir;             // 0xf60
    bool m_StateLocked;     // 0xf64
    bool m_TalkCanceled;    // 0xf65: set by Talking's enter when the talk does not start; its exit then only clears it
    bool m_IsEnemy;         // 0xf66
    bool m_IsEnemyItem;     // 0xf67
    bool m_Undead;          // 0xf68
    bool m_Floating;        // 0xf69
    bool m_Chasing;         // 0xf6a: set when the FindPlayer state starts, cleared when LostPlayer starts
    bool m_ReturnEnabled;   // 0xf6b
    bool m_ForceReturn;     // 0xf6c
    bool m_FoundReturn;     // 0xf6d
    bool m_FindManually;    // 0xf6e
    bool m_FixDirOnTalk;    // 0xf6f
    bool m_NoAttentionTalking;    // 0xf70
    bool m_PauseMainByTalkable;   // 0xf71
    bool m_DeleteOnEscaped;       // 0xf72
    bool m_DeleteOnDefeat;        // 0xf73
    s32 reserved_f74;             // 0xf74: only the constructor touches it
    bool m_FreeFallDisabled;      // 0xf78
    bool m_EncountAnimDisabled;   // 0xf79
    bool m_LowerCheckDisabled;    // 0xf7a: postCollision leaves the floor out
    bool m_EntryHitMap;           // 0xf7b: collides with the map from its entry on
    bool m_Dead;                  // 0xf7c: npc::IsAlive is false while set
    bool m_InitActionRun;         // 0xf7d: the DisposPrepare state has run the init action
    bool m_ActionBusy;            // 0xf7e
    bool m_ViewLine;              // 0xf7f
    bool m_ViewLineDisabled;      // 0xf80
    bool m_DrawDebugArea;         // 0xf81
    bool m_BattleStarted;         // 0xf82: cleared by npc::Manager::entryBattle
    // The EventWait state does not go back to Normal by itself while set.
    bool m_EventWaitKeep;         // 0xf83
    bool m_RangeAction;           // 0xf84
    bool m_BlockDisabled;         // 0xf85
    // Set by Talking's enter when the talk starts; the next Talkable update and postCollision skip once and
    // clear it.
    bool m_TalkStarted;           // 0xf86
    u8 pad_f87;
    std::string m_AnimeOnTalk;    // 0xf88 (npc::SetAnimeOnTalk)
    std::string m_DamageAnim;     // 0xfa0 (npc::SetDamageAnim)
    // The functions run as the player enters and leaves the range (npc::SetRangeActionFunc).
    std::string m_RangeActionEnterFunc;  // 0xfb8
    std::string m_RangeActionLeaveFunc;  // 0xfd0
    std::string m_StumpSE;        // 0xfe8 (npc::SetStumpSE)
    f32 m_FloorOffset;            // 0x1000
    u8 pad_1004[0x1010 - 0x1004];
    NpcProwl m_ProwlState;        // 0x1010
    f32 m_ProwlInterval;          // 0x1060
    bool m_TraceRecord;           // 0x1064
    bool m_TraceProwlContinue;    // 0x1065
    bool m_NoHitMapSide;  // 0x1066: no collision with the map's sides (isCheckToHitMapSide)
    u8 pad_1067;
    // The positions recorded by the trace record, walked back from the last (npc::ReturnTraceWalk).
    std::vector<math::Vec3> m_TracePoints;  // 0x1068
    s32 m_PrevStateId;     // 0x1080: the state left by the last changeState
    s32 m_ReservedStateId;  // 0x1084: a change requested before the states ran (m_StateReady)
    Npc* m_Parent;                 // 0x1088: the NPC whose child this one is, or null
    std::vector<Npc*> m_Children;  // 0x1090 (exitChild)
    // Unknown: a list nothing fills; only the constructor and destructor touch it.
    std::vector<void*> m_UnusedList;  // 0x10a8
    // The NPCs and hariko the NPC fears, by name (npc::SetFearNpcList, SetFearHarikoList).
    std::vector<std::string> m_FearNpcList;     // 0x10c0
    std::vector<std::string> m_FearHarikoList;  // 0x10d8
    bool m_IsChild;  // 0x10f0 (npc::IsChild)
    u8 pad_10f1[0x10f8 - 0x10f1];
    NpcData* m_Data;              // 0x10f8
    DisposNpc m_Dispos;           // 0x1100: the NPC's copy of its record, its strings kept in m_DisposStrings
    char* m_DisposStringPos;              // 0x1280
    char m_DisposStrings[0x100];          // 0x1288
    std::string m_BattleSetId;    // 0x1388 (npc::GetBattleSetID)
    // The NPC's battle: its setup, the BGM (m_Bgm) and the battle rule with its two parameters
    // (m_RuleType, m_RuleParam0, m_RuleParam1; btl::SetBattleRule).
    btl::BattleSetData m_BattleSetData;  // 0x13a0
    s32 m_BattleCoinBase;    // 0x17f8
    // The level from which Mario's first-strike badges (ITEM_BADGE_YATTUKE_*) win the battle at
    // once (btl::CallBattle).
    s32 m_FirstStrikeLevel;  // 0x17fc
    NpcActions m_ActionWork;      // 0x1800
    s32 m_ActionRunCtrl;          // 0x22a8: the run control of the actions' contexts (ACTION_RUN_CTRL_*)
    s32 m_ExitReason;             // 0x22ac (EXIT_REASON_*)
    s32 m_EventStateType;  // 0x22b0: the beginEvent kind while an event runs (EVENT_STATE_*)
    s32 m_TalkablePhase;          // 0x22b4: the step of the Talkable state (TALKABLE_PHASE_* in state/talkable.cpp)
    s32 reserved_22b8;            // 0x22b8: a copy of NpcData::reserved_50
    s32 reserved_22bc;            // 0x22bc: a copy of NpcData::reserved_54
    f32 m_WalkMoveSpeed;          // 0x22c0
    f32 m_ChaseMoveSpeed;         // 0x22c4
    f32 m_FallSpeed;              // 0x22c8: of updateFreeFall, 0 on the ground
    s32 reserved_22cc;            // 0x22cc: only the constructor touches it (-1)
    s32 m_ActionFlags;            // 0x22d0 (NPC_ACTION_*)
    // 0x22d4: only the constructor touches it. Guess: hit places, an old default of m_ReactionFlags.
    u32 reserved_22d4;
    u16 m_MapCheckFlags;  // 0x22d8 (MAP_CHECK_*)
    u8 pad_22da[0x22e0 - 0x22da];
    gmap::Gmap* m_Gmap;  // 0x22e0
    s32 reserved_22e8;    // 0x22e8: only the constructor touches it
    // The state machine (RTTI wld::fld::npc::NpcStateManager), 0x22f0.
    base::StateManager<Npc, NpcStateId>* m_StateMachine;
    res::ResHandle m_Script;  // 0x22f8: the NPC's script (entry)
    as::ScriptHandle m_UnusedScript;  // 0x2318: only the constructor touches it
    bool m_FindDisabled;          // 0x2330
    bool m_FindPaused;            // 0x2331
    bool m_ProwlDisabled;         // 0x2332
    bool m_AreaEncountDisabled;   // 0x2333
    bool m_VehicleHornFindDisabled;  // 0x2334
    // 0x2335: set as FindPlayer's postCollision sends the NPC back, cleared when FindPlayer starts
    bool m_ChaseEnded;
    bool m_DisableEventWait;      // 0x2336
    bool m_UrouroMoving;          // 0x2337
    bool m_GrassInfluence;        // 0x2338
    u8 pad_2339[0x233c - 0x2339];
    s32 m_ChaseWaitFrames;        // 0x233c: a countdown of the find and return states
    NpcView m_View;               // 0x2340: how the NPC sees the player (npc::SetViewParam)
    NpcArea m_ProwlArea;          // 0x2354 (npc::GetProwlParam)
    NpcArea m_TraceArea;          // 0x2370 (npc::GetTraceParam)
    NpcHandle m_UnusedNpc;        // 0x2390: only the constructor touches it
    f32 m_ReactionCooldown;       // 0x23b0
    // 0x23b4: only the constructor touches these.
    s32 reserved_23b4[4];
    bool reserved_23c4;
    bool reserved_23c5;
};
static_assert(sizeof(Npc) == 0x23d0, "Npc layout");
static_assert(offsetof(Npc, m_PrevMotion) == 0xf48, "Npc layout");
static_assert(offsetof(Npc, m_ViewLineDisabled) == 0xf80, "Npc layout");
static_assert(offsetof(Npc, m_Dispos) == 0x1100, "Npc layout");
static_assert(offsetof(Npc, m_DisposStringPos) == 0x1280, "Npc layout");
static_assert(offsetof(Npc, m_WalkMoveSpeed) == 0x22c0, "Npc layout");
static_assert(offsetof(Npc, reserved_23b4) == 0x23b4, "Npc layout");

/** The script type npc::Handle: wld/fld/handles.h. Its constructors: */
inline NpcHandle::NpcHandle(Npc* npc) : Handle<Npc>(npc) {}
inline NpcHandle::NpcHandle(Npc* npc, typename util::Handle<Npc>::DeferredTag tag)
    : Handle<Npc>(npc, tag) {}
#ifdef TTYD_NPC_HANDLE_COPY_DEFERRED
// FAKE: a file that defines this copies a handle through two functions of their own (npc::Manager::entryBattle).
inline NpcHandle::NpcHandle(const NpcHandle& h)
    : Handle<Npc>(static_cast<Npc*>(util::GetHandleObject(h)), typename util::Handle<Npc>::DeferredTag()) {}
#else
inline NpcHandle::NpcHandle(const NpcHandle& h) : Handle<Npc>(h.get()) {}
#endif
inline NpcHandle::NpcHandle(const chr::ChrHandle& h) : Handle<Npc>(chr::DynamicCast<Npc>(h.get())) {}

/** The NPC called `name`, among those of `owner`'s script. */
NpcHandle GetHandle(const char* name, NpcHandle owner);

}  // namespace npc
}  // namespace fld
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::npc::Npc, wld::chr::Chr>();
