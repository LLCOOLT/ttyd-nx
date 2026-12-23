#pragma once

// A field NPC or enemy (RTTI wld::fld::npc::Npc): a character with the node of the NPC manager's
// list at 0xf20 (constructor 0x7100401b68). Only the members the script natives use are mapped;
// offsets in comments are from the NPC.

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
// A record of the battle group table ("wld::btl::data::btlgrp_tbl", 0x80 bytes): its name, and
// the name of its setup in "wld::btl::data::btlsetup_tbl" at 0x10. Not mapped further.
struct BattleGroupData {
    // One unit of the group (0x40 bytes): its kind's name (tou_main's evt_tou_get_fighter_tribe).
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

// What npc::Manager's entry (0x710054a100) makes an NPC from: the npc::Entry natives fill it.
struct EntryData {
    const char* name;      // 0x00: the dispos record's id
    void* script;          // 0x08: the owner's script (0x71005157dc)
    // The position and direction to place the NPC at instead of the record's (npc::Entry,
    // EntryGenerate).
    bool forcePos;               // 0x10
    nn::util::Float3 pos;        // 0x14
    bool forceDir;               // 0x20
    f32 dir;                     // 0x24
    bool forceInvisible;   // 0x28
    bool fromDispos;       // 0x29
    // The record's NPC was defeated (fld::Manager::disposMap passes NpcEntry::isDefeated).
    bool defeated;         // 0x2a
    u8 pad_2b[0x30 - 0x2b];
    const void* dispos;    // 0x30: the "wld::fld::data::s_disposNpc" record (0x180 bytes)
};
static_assert(offsetof(EntryData, defeated) == 0x2a && offsetof(EntryData, dispos) == 0x30, "EntryData layout");

// The number of action types (the script's ActionType_Init ... ActionType_Encount).
const s32 ACTION_TYPE_NUM = 19;

// The action types the states run (the script's npc::ActionType_*).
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
const s32 ACTION_TYPE_COUNT = 20;

// How ActionScripts::run stops the actions that are running, when the states do not pass the
// NPC's own mode (Npc::m_ActionStopMode).
const s32 ACTION_STOP_DEFAULT = 0x10;

// Bits of Chr::m_StatusFlags that the NPC states change.
const u32 NPC_STATUS_DRAW = 0x20;         // cleared when the Draw state is entered
const u32 NPC_STATUS_TALKABLE = 0x8;      // cleared when the Talkable state is left
const u32 NPC_STATUS_TALKING = 0x10;      // set by the Talking state's enter, cleared by its exit
const u32 NPC_STATUS_ESCAPED = 0x10000;   // set when the Escaped state is entered

// Bits of Npc::m_MapCheckFlags.
const u16 MAP_CHECK_SIDE = 0x1;   // Npc::setCheckToHitMapSide
const u16 MAP_CHECK_UPPER = 0x2;  // Npc::setCheckToHitMapUpper
const u16 MAP_CHECK_LOWER = 0x4;  // Npc::setCheckToHitMapLower
const u16 MAP_CHECK_LOWER_POS_HIGH = 0x8;  // npc::setCheckMapLowerPosHigh

// The ids the NpcStateManager constructor stores each state at.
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

// The NPC's state machine (RTTI wld::fld::npc::NpcStateManager; the object Npc::m_StateMachine
// points to).
class NpcStateManager : public base::StateManager<Npc, NpcStateId> {
public:
    explicit NpcStateManager(Npc* npc);  // 0x710054c0f4
    ~NpcStateManager() override;

    Npc* m_Npc;  // 0x40
};
static_assert(sizeof(NpcStateManager) == 0x48, "NpcStateManager layout");
static_assert(offsetof(NpcStateManager, m_Npc) == 0x40, "NpcStateManager layout");

// Npc::m_ExitReason values that pick a state of their own (changeStateExit).
const s32 EXIT_REASON_FIRST_ATTACK = 3;
const s32 EXIT_REASON_DASH_ATTACK = 4;

// The number of prowl points (GetProwlPointCount).
const s32 PROWL_POINT_MAX = 4;

// The setup record of an NPC kind (the object at 0x10f8; the class is not mapped).
struct NpcData {
    const char* id;  // 0x00: what the NPC is known by (Npc::getId)
    // The model record ("wld::fld::data::s_modelNpc") and its texture variant, or null
    // (fld::LoadNpcModel; provisional names).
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
    bool actionFlag4d;  // 0x4d
    bool actionFlag4e;  // 0x4e
    u8 pad_4f;
    s32 battleParam50;  // 0x50
    s32 battleParam54;  // 0x54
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

// An area an NPC prowls or traces in (npc::GetProwlParam, GetTraceParam).
struct NpcArea {
    nn::util::Float3 center;
    nn::util::Float3 size;
    f32 rot;
};

// A "wld::fld::data::s_disposNpc" record (0x180 bytes): where and how one NPC is placed. The NPC
// keeps a copy at 0x1100 (Npc::m_StateManager and the members after it). npc::EntryGenerate builds
// one from a DisposData.
struct DisposNpc {
    const char* dataName;   // 0x00: the map's id (NpcEntry::m_EntryFlagPrefix)
    const char* name;       // 0x08: what Entry looks the record up by
    const char* npcId;      // 0x10
    nn::util::Float3 pos;   // 0x18
    f32 rot;                // 0x24
    // fld::Manager::disposMap leaves the record out (and loadScripts stops at it).
    bool notPlaced;         // 0x28
    bool invisible;         // 0x29
    bool enemy;             // 0x2a
    u8 pad_2b[0x30 - 0x2b];
    const char* btlSetId;   // 0x30
    const char* modelName;  // 0x38
    const char* houseId;    // 0x40
    u8 pad_48[0xa4 - 0x48];
    u32 mapCheck;           // 0xa4
    bool traceHitOff;       // 0xa8
    u8 pad_a9[0xac - 0xa9];
    f32 viewAngle;   // 0xac
    f32 viewDist;    // 0xb0
    f32 viewTop;     // 0xb4
    f32 viewBottom;  // 0xb8
    bool viewLineDisabled;  // 0xbc
    u8 pad_bd[0xc0 - 0xbd];
    NpcArea prowlArea;  // 0xc0
    s32 prowlType;      // 0xdc
    NpcArea traceArea;  // 0xe0
    s32 traceType;      // 0xfc
    const char* traceActionType;  // 0x100
    f32 distanceHideLength;       // 0x108
    bool unk_10c;                 // 0x10c (DisposData 0xfc)
    u8 pad_10d[0x110 - 0x10d];
    f32 unk_110;                  // 0x110 (DisposData 0x100)
    bool useCameraFade;           // 0x114
    u8 pad_115[0x118 - 0x115];
    const char* distEraseParent;  // 0x118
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

// Whether a character stands inside an area: the box of half-extents size around center, turned
// by rot degrees about the y axis (an area of size 0 holds no one).
bool IsInsideArea(NpcArea area, const chr::Chr* chr);  // 0x7100502d98
// Draws the area's box in the debug build (0x7100502f84; Npc::updateHit).
void DrawArea(f32 r, f32 g, f32 b, const NpcArea& area);

// Where an NPC is on its prowl (Npc 0x1010). With a constructor of its own: main's Npc constructor
// stores the order and the step through the address of the points.
struct NpcProwl {
    NpcProwl() : m_Points(), m_Type(0), m_Order(1), m_Step(1), m_OrderSet(false) {}

    // The corners of the prowl area (npc::SetProwlParam, GetProwlPoint).
    math::Vec3 m_Points[PROWL_POINT_MAX];  // 0x00
    s32 m_Type;                            // 0x40
    s32 m_Order;                           // 0x44
    s32 m_Step;       // 0x48: the step from one prowl point to the next (nextProwlPoint)
    bool m_OrderSet;  // 0x4c (npc::SetProwlOrder)
};
static_assert(sizeof(NpcProwl) == 0x50, "NpcProwl layout");

// What an NPC sees (Npc 0x2340, built on the stack by the find tests): a fan of `angle` degrees
// and `dist` around its direction, between `bottom` and `top` above it when either is set.
// The NPC's actions (Npc 0x1800): the running one and the script function of each type. Main's
// Npc constructor builds the whole block, then resets every function and name (this constructor,
// before the members after it).
struct NpcActions {
    // FAKE: always_inline: main builds it inside Npc::Npc.
    __attribute__((always_inline)) NpcActions() {
        m_ActionType = -1;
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

    s32 m_ActionType;       // 0x00: the action whose script runs (ActionType_*), or -1
    bool m_AdditionalEntry;  // 0x04
    u8 pad_05[0x08 - 0x05];
    // The script function of each action type (the script's ActionType_*), 0x08.
    chr::ScriptFunc m_Actions[ACTION_TYPE_COUNT];
    as::string m_ActionNames[ACTION_TYPE_COUNT];  // 0x8c8
};

static_assert(sizeof(NpcActions) == 0x22a8 - 0x1800, "NpcActions layout");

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

// How far `target` lies from the way `npc` faces, in degrees from 0 to 180 (0x7100502580).
f32 CalcViewAngle(const chr::Chr* npc, const chr::Chr* target, bool useDir);
// Whether `npc` sees `target` (0x71005024cc).
bool IsInsideView(NpcView view, const chr::Chr* npc, const chr::Chr* target);
// Draws the view's fan in the debug build (0x71005029dc; Npc::updateHit).
void DrawView(const NpcView& view, const chr::Chr* npc, f32 r, f32 g, f32 b);

class Npc;
// Whether two NPCs belong to the same battle set (m_BattleSetId; 0x7100548d70).
bool IsSameBattleSet(Npc* a, Npc* b);
// Whether `player` stands in the way of `npc` (its collision touches him; 0x710054b730).
bool IsBlocked(const Npc* npc, const player::Player* player);
// Whether `player` touches the NPC's "access" hit (0x710054b870).
bool IsAccessedByPlayer(const Npc* npc, const player::Player* player);
// Whether the NPC's access is offered for talking (both offer bytes set, a talk balloon). Inlined
// everywhere in main, so it has no address of its own.
bool IsTalkOffered(const Npc* npc);
// Whether an enemy finds `player` in its search area and view (0x710054b9c0), and whether it has
// lost him (0x710054bb70).
bool IsFindPlayer(const Npc* npc, const player::Player* player);
bool IsLostPlayer(const Npc* npc, const player::Player* player);

// The NPC's entry record (at 0x1100): what the pre-entry and defeat flags are named after.
class NpcEntry {
public:
    void setDefeat(bool defeat);  // 0x710054a7f8
    bool isDefeated();            // 0x710054ab08

    const char* m_EntryFlagPrefix;  // 0x00 (Npc + 0x1100): the start of the pre-entry flag's name
    const char* m_DisposName;       // 0x08 (Npc + 0x1108): dispos.name copy
};
static_assert(sizeof(NpcEntry) == 0x10, "NpcEntry layout");
static_assert(offsetof(NpcEntry, m_DisposName) == 0x8, "NpcEntry layout");

// A running context is held: by the run control of the frame or one it keeps, or by one of the
// low four flags.
inline bool IsHeld(const as::Context* context) {
    s32 runCtrl = context->m_RunCtrl;
    return (context->m_FrameRunCtrl & runCtrl) != 0 || (context->m_HeldRunCtrl & runCtrl) != 0 ||
           (context->m_Flags & 0xf) != 0;
}

// Npc::m_EncountFlags: the first-strike badges never skip the NPC's battle.
const u32 NPC_ENCOUNT_NO_FIRST_STRIKE_SKIP = 0x10000000;

class Npc : public chr::Chr, public nn::util::IntrusiveListBaseNode<Npc> {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Npc, chr::Chr>(); }

    // Declared first so that it stays the key function: the vtable is not emitted until the
    // destructor is written.
    ~Npc() override;  // 0x7100402498
    void* getDefaultParam() override;  // 0x710040d348: the type node (GetStaticType)
    void onUpdateBegin() override;   // 0x710040457c: empty
    void updateBefore() override;    // 0x7100403504
    void updateChildren() override;  // 0x7100403514
    const char* getId() override;    // 0x7100404580
    void show() override;            // 0x710040458c
    void hide() override;            // 0x71004045d4
    void* getKeyControl() override;  // 0x710040d464
    void setCheckToHitMapUpper(bool enable) override;  // 0x710040cc68
    void setCheckToHitMapLower(bool enable) override;  // 0x710040cc8c
    void setCheckToHitMapSide(bool enable) override;   // 0x710040ccb0
    bool isCheckToHitMapUpper() override;  // 0x710040ccc8
    bool isCheckToHitMapLower() override;  // 0x710040cd34
    bool isCheckToHitMapSide() override;   // 0x710040cda0

    void resetSwitch();                        // 0x7100409f3c
    void resetSwitch(s32 actionType);          // 0x710040a040
    void switchAll();                          // 0x710040aabc
    void switchAll(const char* nameSpace);     // 0x710040ac04
    bool isPreEntry();                         // 0x710040c14c
    void forceRunPreEntry();                   // 0x710040c220
    void clearPreEntry();                      // 0x710040c3d4
    void setPreEntry();                        // 0x710040c49c
    void beginEvent(s32 eventStateType);       // 0x7100408638
    // Sets the talk event to the function `name` of `script` (0x710040a9c4).
    void setTalkEvent(const char* name, const as::ScriptHandle& script);
    void endEvent();                           // 0x7100408854
    void changeStateExit(s32 reason);          // 0x7100408464
    // Changes to the state `id`; unless `force`, not away from the dead state, and only kept
    // for later while the states do not run yet (0x7100403430).
    void changeState(NpcStateId id, bool force);

    // Makes `type` the NPC's action and runs its script, unless it is the action already.
    void runAction(s32 type, s32 stopMode) {
        if (m_ActionWork.m_ActionType == type) {
            return;
        }
        m_ActionWork.m_ActionType = type;
        m_ActionScripts.run(type, stopMode);
    }

    // The same, stopping the running actions the NPC's own way.
    void runAction(s32 type) {
        if (m_ActionWork.m_ActionType == type) {
            return;
        }
        m_ActionWork.m_ActionType = type;
        m_ActionScripts.run(type, m_ActionStopMode);
    }

    // Forgets the action `type` if it is the NPC's action (its state is left).
    void endAction(s32 type) {
        if (m_ActionWork.m_ActionType == type) {
            m_ActionWork.m_ActionType = ACTION_TYPE_NONE;
        }
    }

    // Pauses the script of the main action while it runs (0x710040c0a0), and lets it go on
    // again (resumeMainAction, 0x710040c0f4).
    void pauseMainAction();
    // Lets the main action go on where it was paused (its pause count drops by one) or held:
    // true then, false when the main action does not run or runs freely.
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
    // When one of the actions runs paused or held, resumes every paused one.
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

    // Whether the state machine is in the state `id`.
    bool isState(NpcStateId id) const {
        base::State<Npc>* state = m_StateMachine->m_Current;
        return state != nullptr && state->m_Id == id;
    }
    // Runs the reactions registered for the hit flags `flags` (the handlers looked up through
    // the object at 0xaf0); true when one ran (0x710040ba5c).
    bool access(u32 flags, Npc* other);
    void pushActionPrev();                     // 0x7100409470
    void pushActionFirst();                    // 0x71004094f8
    void popActionPrev(bool state, bool anime, bool dir, bool prevClear);  // 0x7100409590
    void periodActionPrevAnim(const char* except);                         // 0x71004096c0
    void setBattleSetId(std::string battleSetId);        // 0x71004077d8
    // Lets an NPC that does not float fall: the fall speed grows while it is off the ground and
    // moves it down (0x710054bd00; the Event and EventWait states' update).
    void updateFreeFall();
    void exitChild();                                    // 0x710040d09c
    // Run the script functions "<name>_rangeaction_enter" and "_rangeaction_leave" of the NPC
    // (0x7100408eb0, 0x7100409190).
    void runRangeActionEnter();
    void runRangeActionLeave();
    // Stops the init, entry, reaction, find and lost actions if they run (0x7100408adc; the
    // Talkable state's enter, for an NPC whose main action a talk pauses).
    void stopActionsForTalk();
    // Takes `child` out of the children (0x710040cf54).
    void removeChild(Npc* child);
    void setBattleSetIdDirect(std::string battleSetId);  // 0x71004078e8

    // Draft declarations.
    Npc(Manager* manager);                    // 0x7100401b68
    void updateVisibility() override;         // 0x7100402be4 (slot 3)
    void updateMove() override;               // 0x7100403524 (slot 5)
    void updateHit() override;                // 0x71004039ac (slot 6)
    void setHitSize(const math::Vec3& size) override;  // 0x710040cbcc (slot 46)
    void setSeparateHammerHit(bool enable) override;   // 0x710040ca74 (slot 47)
    // Sets the NPC up from its entry record: data, model, scripts and actions (0x710040461c).
    void entry(const EntryData* data);
    // Picks one of the battle sets listed for a "/" battle set id by weight (0x7100407204).
    void selectBattleSet();
    // Applies a battle group and its setup (0x71004079f8).
    void setBattleGroup(const btl::data::BattleGroupData* group);
    // The debug text of what pushActionPrev kept; exists tells whether it kept anything
    // (0x7100409770).
    void getActionPrevInfo(bool* exists, std::string* info);
    // Points the action type at its default function "npc_default_*" (0x710040b84c).
    void switchDefault(s32 type);
    // Advances to the next prowl point (0x710040c564).
    void nextProwlPoint();
    // Makes child a child of this NPC (0x710040ce1c).
    void addChild(Npc* child);

    // Defined in src/wld/fld/npc/npc.cpp; the game has no out-of-line copies.
    void setEnemyItem(bool set);
    void setDeleteOnEscaped(bool isDelete);
    void setDeleteOnDefeat(bool isDelete);
    void setNoAttentionTalking(bool noAttention);
    void setDisableEventWait(bool disable);
    void setUrouroMoving(bool flg);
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
    s32 m_UnusedF74;              // 0xf74: only the constructor touches it
    bool m_FreeFallDisabled;      // 0xf78
    bool m_EncountAnimDisabled;   // 0xf79
    bool m_LowerCheckDisabled;    // 0xf7a: postCollision leaves the floor out (provisional name)
    bool m_EntryHitMap;           // 0xf7b: collides with the map from its entry on
    bool m_Dead;                  // 0xf7c: npc::IsAlive is false while set
    bool m_InitActionRun;         // 0xf7d: the DisposPrepare state has run the init action
    bool m_ActionBusy;            // 0xf7e
    bool m_ViewLine;              // 0xf7f
    bool m_ViewLineDisabled;      // 0xf80
    bool m_DrawDebugArea;         // 0xf81
    bool m_BattleStarted;         // 0xf82: cleared by npc::Manager::entryBattle (provisional name)
    // The EventWait state does not go back to Normal by itself while set (provisional name).
    bool m_EventWaitKeep;         // 0xf83
    bool m_RangeAction;           // 0xf84
    bool m_BlockDisabled;         // 0xf85
    // Set by Talking's enter when the talk starts; the next Talkable update and postCollision
    // skip once and clear it (provisional name).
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
    // A list no decompiled function fills: only the constructor and destructor touch it.
    std::vector<void*> m_UnusedList;  // 0x10a8
    // The NPCs and hariko the NPC fears, by name (npc::SetFearNpcList, SetFearHarikoList).
    std::vector<std::string> m_FearNpcList;     // 0x10c0
    std::vector<std::string> m_FearHarikoList;  // 0x10d8
    bool m_IsChild;  // 0x10f0 (npc::IsChild)
    u8 pad_10f1[0x10f8 - 0x10f1];
    NpcData* m_Data;              // 0x10f8
    NpcEntry m_StateManager;  // 0x1100
    // 0x1110: the prowl route's name, or null (the middle of the pre-entry flag's name).
    const char* m_Prowl;
    nn::util::Float3 m_DisposPos;  // 0x1118: where the dispos record places the NPC
    f32 m_DisposRot;               // 0x1124 (npc::ResetRotNecessary)
    u8 pad_1128;
    bool m_DisposHidden;  // 0x1129: placed hidden (npc::SetAlive shows the NPC again when clear)
    u8 pad_112a[0x1130 - 0x112a];
    const char* m_DisposBtlSetId;   // 0x1130: dispos.btlSetId copy
    u8 pad_1138[0x1148 - 0x1138];
    const char* m_BattleSetFlag;    // 0x1148
    bool m_BattleSetCond0;          // 0x1150
    u8 pad_1151[0x1158 - 0x1151];
    const char* m_BattleSetName0;   // 0x1158
    s32 m_BattleSetWeight0;         // 0x1160
    bool m_BattleSetCond1;          // 0x1164
    const char* m_BattleSetName1;   // 0x1168
    s32 m_BattleSetWeight1;         // 0x1170
    bool m_BattleSetCond2;          // 0x1174
    const char* m_BattleSetName2;   // 0x1178
    s32 m_BattleSetWeight2;         // 0x1180
    bool m_BattleSetCond3;          // 0x1184
    const char* m_BattleSetName3;   // 0x1188
    s32 m_BattleSetWeight3;         // 0x1190
    bool m_BattleSetCond4;          // 0x1194
    const char* m_BattleSetName4;   // 0x1198
    s32 m_BattleSetWeight4;         // 0x11a0
    u8 pad_11a4[0x11a8 - 0x11a4];
    // The walk back along the trace takes the NPC's hit shape out of the 0x8002 groups (the
    // dispos record's 0xa8; npc::ReturnTraceWalk).
    bool m_TraceHitOff;  // 0x11a8
    u8 pad_11a9[0x11ac - 0x11a9];
    // The view of the dispos record; 0 takes the NPC kind's (npc::ResetViewParam).
    f32 m_DisposViewAngle;   // 0x11ac
    f32 m_DisposViewDist;    // 0x11b0
    f32 m_DisposViewTop;     // 0x11b4
    f32 m_DisposViewBottom;  // 0x11b8
    u8 pad_11bc[0x11c0 - 0x11bc];
    // The prowl and trace areas and the prowl type the NPC was placed with (npc::ResetProwlParam,
    // ResetTraceParam).
    NpcArea m_DisposProwlArea;  // 0x11c0
    s32 m_DisposProwlType;      // 0x11dc
    NpcArea m_DisposTraceArea;  // 0x11e0
    u8 pad_11fc[0x1200 - 0x11fc];
    const char* m_TraceActionType;  // 0x1200 (npc::GetTraceActionType)
    u8 pad_1208[0x1214 - 0x1208];
    bool m_UseCameraFade;  // 0x1214
    u8 pad_1215[0x1218 - 0x1215];
    const char* m_DisposDistEraseParent;  // 0x1218
    f32 m_DisposCameraFadeNear;           // 0x1220
    u8 pad_1224[0x1228 - 0x1224];
    const char* m_DisposFuncInit;         // 0x1228
    const char* m_DisposFuncEntry;        // 0x1230
    const char* m_DisposFuncMain;         // 0x1238
    const char* m_DisposFuncTalk;         // 0x1240
    const char* m_DisposFuncAction;       // 0x1248
    const char* m_DisposFuncExit;         // 0x1250
    const char* m_DisposFuncEscape;       // 0x1258
    u8 pad_1260[0x1280 - 0x1260];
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
    s32 m_ActionStopMode;         // 0x22a8: how the running actions are stopped for a new one
    s32 m_ExitReason;             // 0x22ac
    s32 m_EventStateType;  // 0x22b0: the beginEvent kind while an event runs, else 0
    s32 m_TalkablePhase;          // 0x22b4: 0 on entering Talkable, then 1 and 2 as its update follows the player
    s32 m_BattleParam50;          // 0x22b8 (NpcData::0x50)
    s32 m_BattleParam54;          // 0x22bc (NpcData::0x54)
    f32 m_WalkMoveSpeed;          // 0x22c0
    f32 m_ChaseMoveSpeed;         // 0x22c4
    f32 m_FallSpeed;              // 0x22c8: of updateFreeFall, 0 on the ground
    s32 m_Unused22cc;             // 0x22cc: only the constructor touches it (-1)
    s32 m_ActionFlags;            // 0x22d0
    u32 m_Unused22d4;             // 0x22d4: only the constructor touches it (0x120fc3f)
    u16 m_MapCheckFlags;  // 0x22d8 (MAP_CHECK_*)
    u8 pad_22da[0x22e0 - 0x22da];
    gmap::Gmap* m_Gmap;  // 0x22e0
    s32 m_Unused22e8;    // 0x22e8: only the constructor touches it
    // The state machine (RTTI wld::fld::npc::NpcStateManager), 0x22f0.
    base::StateManager<Npc, NpcStateId>* m_StateMachine;
    res::ResHandle m_Script;  // 0x22f8: the NPC's script (entry)
    as::ScriptHandle m_UnusedScript;  // 0x2318: only the constructor touches it
    bool m_FindDisabled;          // 0x2330
    bool m_FindPaused;            // 0x2331
    bool m_ProwlDisabled;         // 0x2332
    bool m_AreaEncountDisabled;   // 0x2333
    bool m_VehicleHornFindDisabled;  // 0x2334
    bool m_ChaseEnded;            // 0x2335: set as FindPlayer's postCollision sends the NPC back, cleared when FindPlayer starts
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
    s32 m_Unused23b4[4];
    bool m_Unused23c4;
    bool m_Unused23c5;
};
static_assert(sizeof(Npc) == 0x23d0, "Npc layout");
static_assert(offsetof(Npc, m_PrevMotion) == 0xf48, "Npc layout");
static_assert(offsetof(Npc, m_ViewLineDisabled) == 0xf80, "Npc layout");
static_assert(offsetof(Npc, m_Prowl) == 0x1110, "Npc layout");
static_assert(offsetof(Npc, m_DisposProwlType) == 0x11dc, "Npc layout");
static_assert(offsetof(Npc, m_WalkMoveSpeed) == 0x22c0, "Npc layout");
static_assert(offsetof(Npc, m_Unused23b4) == 0x23b4, "Npc layout");

// The script type npc::Handle: wld/fld/handles.h. Its constructors:
inline NpcHandle::NpcHandle(Npc* npc) : Handle<Npc>(npc) {}
inline NpcHandle::NpcHandle(Npc* npc, typename util::Handle<Npc>::DeferredTag tag)
    : Handle<Npc>(npc, tag) {}
#ifdef TTYD_NPC_HANDLE_COPY_DEFERRED
// FAKE: a unit that defines this copies through the out-of-line util::GetHandleObject and setLink, inlined
// only at the link (npc::Manager::entryBattle 0x710054a53c).
inline NpcHandle::NpcHandle(const NpcHandle& h)
    : Handle<Npc>(static_cast<Npc*>(util::GetHandleObject(h)), typename util::Handle<Npc>::DeferredTag()) {}
#else
inline NpcHandle::NpcHandle(const NpcHandle& h) : Handle<Npc>(h.get()) {}
#endif
inline NpcHandle::NpcHandle(const chr::ChrHandle& h) : Handle<Npc>(chr::DynamicCast<Npc>(h.get())) {}

// The NPC called `name` (0x71003f7e60), among those of `owner`'s script.
NpcHandle GetHandle(const char* name, NpcHandle owner);

}  // namespace npc
}  // namespace fld
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::npc::Npc, wld::chr::Chr>();
