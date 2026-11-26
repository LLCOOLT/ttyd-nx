#pragma once

// A field NPC or enemy (RTTI wld::fld::npc::Npc): a character with the node of the NPC manager's
// list at 0xf20 (constructor 0x7100401b68). Only the members the script natives use are mapped;
// offsets in comments are from the NPC.

#include <string>
#include <vector>

#include "as/context.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/script_func.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace npc {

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
};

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

// Npc::m_ExitReason values that pick a state of their own (changeStateExit).
const s32 EXIT_REASON_FIRST_ATTACK = 3;
const s32 EXIT_REASON_DASH_ATTACK = 4;

// The number of prowl points (GetProwlPointCount).
const s32 PROWL_POINT_MAX = 4;

// The setup record of an NPC kind (the object at 0x10f8; the class is not mapped).
struct NpcData {
    const char* id;  // 0x00: what the NPC is known by (Npc::getId)
    u8 pad_8[0x38 - 0x8];
    f32 chaseSpeed;  // ResetChaseSpeed
    u8 pad_3c[0x4c - 0x3c];
    bool floating;   // InitFloating
    u8 pad_4d[0x58 - 0x4d];
    s32 attackPower;  // GetAttackPower
    u8 pad_5c[0x60 - 0x5c];
    const char* fieldExitItemSet;  // 0x60 (GetFieldExitItemSet)
    const char* encountPattern;    // 0x68 (GetEncountPattern)
    u8 pad_70[0x78 - 0x70];
    const char* stampSE;   // 0x78 (GetStampSE)
    const char* hammerSE;  // 0x80 (GetHammerSE)
    u8 pad_88[0x90 - 0x88];
    const char* deadSE;    // 0x90 (GetDeadSE)
    const char* togeSE;    // 0x98 (GetTogeSE)
    void* keyControl;      // 0xa0 (Npc::getKeyControl)
};

// An area an NPC prowls or traces in (npc::GetProwlParam, GetTraceParam).
struct NpcArea {
    nn::util::Float3 center;
    nn::util::Float3 size;
    f32 rot;
};

// Whether a character stands inside an area: the box of half-extents size around center, turned
// by rot degrees about the y axis (an area of size 0 holds no one).
bool IsInsideArea(NpcArea area, const chr::Chr* chr);  // 0x7100502d98

// The NPC's entry record (at 0x1100): what the pre-entry and defeat flags are named after.
class NpcEntry {
public:
    void setDefeat(bool defeat);  // 0x710054a7f8
    bool isDefeated();            // 0x710054ab08

    const char* m_EntryFlagPrefix;  // 0x00 (Npc + 0x1100): the start of the pre-entry flag's name
    u8 pad_8[0x10 - 0x8];
};

// A running context is held: by the run control of the frame or one it keeps, or by one of the
// low four flags.
inline bool IsHeld(const as::Context* context) {
    s32 runCtrl = context->m_RunCtrl;
    return (context->m_FrameRunCtrl & runCtrl) != 0 || (context->m_HeldRunCtrl & runCtrl) != 0 ||
           (context->m_Flags & 0xf) != 0;
}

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
        if (m_ActionType == type) {
            return;
        }
        m_ActionType = type;
        m_ActionScripts.run(type, stopMode);
    }

    // The same, stopping the running actions the NPC's own way.
    void runAction(s32 type) {
        if (m_ActionType == type) {
            return;
        }
        m_ActionType = type;
        m_ActionScripts.run(type, m_ActionStopMode);
    }

    // Forgets the action `type` if it is the NPC's action (its state is left).
    void endAction(s32 type) {
        if (m_ActionType == type) {
            m_ActionType = ACTION_TYPE_NONE;
        }
    }

    // Pauses the script of the main action while it runs, and lets it go on again.
    void pauseMainAction() {
        as::Context* main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
        if (main != nullptr && main->m_State == as::Context::STATE_RUNNING) {
            main->m_PauseCount++;
        }
    }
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
    void resumeMainAction() {
        as::Context* main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
        if (main != nullptr && main->m_State == as::Context::STATE_RUNNING &&
            main->m_PauseCount != 0) {
            main->m_PauseCount--;
        }
    }

    // Whether the state machine is in the state `id`.
    bool isState(NpcStateId id) const {
        base::State<Npc>* state = m_StateMachine->m_Current;
        return state != nullptr && state->m_Id == id;
    }
    // Runs the reactions registered for the hit flags `flags` (the handlers looked up through
    // the object at 0xaf0); true when one ran (0x710040ba5c).
    bool startReaction(u32 flags, void* other);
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
    u8 pad_f74[0xf78 - 0xf74];
    bool m_FreeFallDisabled;      // 0xf78
    bool m_EncountAnimDisabled;   // 0xf79
    u8 pad_f7a;
    bool m_EntryHitMap;           // 0xf7b: collides with the map from its entry on
    bool m_Dead;                  // 0xf7c: npc::IsAlive is false while set
    bool m_InitActionRun;         // 0xf7d: the DisposPrepare state has run the init action
    u8 pad_f7e;
    bool m_ViewLine;              // 0xf7f
    u8 pad_f80[0xf84 - 0xf80];
    bool m_RangeAction;           // 0xf84
    bool m_BlockDisabled;         // 0xf85
    u8 pad_f86[0xf88 - 0xf86];
    std::string m_AnimeOnTalk;    // 0xf88 (npc::SetAnimeOnTalk)
    std::string m_DamageAnim;     // 0xfa0 (npc::SetDamageAnim)
    u8 pad_fb8[0xfe8 - 0xfb8];
    std::string m_StumpSE;        // 0xfe8 (npc::SetStumpSE)
    f32 m_FloorOffset;            // 0x1000
    u8 pad_1004[0x1050 - 0x1004];
    s32 m_ProwlType;              // 0x1050
    s32 m_ProwlOrder;             // 0x1054
    u8 pad_1058[0x105c - 0x1058];
    bool m_ProwlOrderSet;  // 0x105c (npc::SetProwlOrder)
    u8 pad_105d[0x1060 - 0x105d];
    f32 m_ProwlInterval;          // 0x1060
    bool m_TraceRecord;           // 0x1064
    bool m_TraceProwlContinue;    // 0x1065
    bool m_NoHitMapSide;  // 0x1066: no collision with the map's sides (isCheckToHitMapSide)
    u8 pad_1067[0x1080 - 0x1067];
    s32 m_PrevStateId;     // 0x1080: the state left by the last changeState
    s32 m_ReservedStateId;  // 0x1084: a change requested before the states ran (m_StateReady)
    Npc* m_Parent;                 // 0x1088: the NPC whose child this one is, or null
    std::vector<Npc*> m_Children;  // 0x1090 (exitChild)
    u8 pad_10a8[0x10f0 - 0x10a8];
    bool m_IsChild;  // 0x10f0 (npc::IsChild)
    u8 pad_10f1[0x10f8 - 0x10f1];
    NpcData* m_Data;              // 0x10f8
    NpcEntry m_StateManager;  // 0x1100
    // 0x1110: the prowl route's name, or null (the middle of the pre-entry flag's name).
    const char* m_Prowl;
    u8 pad_1118[0x1129 - 0x1118];
    bool m_DisposHidden;  // 0x1129: placed hidden (npc::SetAlive shows the NPC again when clear)
    u8 pad_112a[0x11c0 - 0x112a];
    // The prowl and trace areas and the prowl type the NPC was placed with (npc::ResetProwlParam,
    // ResetTraceParam).
    NpcArea m_DisposProwlArea;  // 0x11c0
    s32 m_DisposProwlType;      // 0x11dc
    NpcArea m_DisposTraceArea;  // 0x11e0
    u8 pad_11fc[0x1200 - 0x11fc];
    const char* m_TraceActionType;  // 0x1200 (npc::GetTraceActionType)
    u8 pad_1208[0x1388 - 0x1208];
    std::string m_BattleSetId;    // 0x1388 (npc::GetBattleSetID)
    u8 pad_13a0[0x1800 - 0x13a0];
    s32 m_ActionType;             // 0x1800: the action whose script runs (ActionType_*), or -1
    bool m_AdditionalEntry;       // 0x1804
    u8 pad_1805[0x1808 - 0x1805];
    // The script function of each action type (the script's ActionType_*), 0x1808.
    chr::ScriptFunc m_Actions[ACTION_TYPE_NUM];
    u8 pad_2058[0x22a8 - 0x2058];
    s32 m_ActionStopMode;         // 0x22a8: how the running actions are stopped for a new one
    s32 m_ExitReason;             // 0x22ac
    u8 pad_22b0[0x22b4 - 0x22b0];
    s32 m_TalkablePhase;          // 0x22b4: 0 on entering Talkable, then 1 and 2 as its update follows the player
    u8 pad_22b8[0x22c0 - 0x22b8];
    f32 m_WalkMoveSpeed;          // 0x22c0
    f32 m_ChaseMoveSpeed;         // 0x22c4
    f32 m_FallSpeed;              // 0x22c8: of updateFreeFall, 0 on the ground
    u8 pad_22cc[0x22d0 - 0x22cc];
    s32 m_ActionFlags;            // 0x22d0
    u8 pad_22d4[0x22d8 - 0x22d4];
    u16 m_MapCheckFlags;  // 0x22d8 (MAP_CHECK_*)
    u8 pad_22da[0x22f0 - 0x22da];
    // The state machine (RTTI wld::fld::npc::NpcStateManager), 0x22f0.
    base::StateManager<Npc, NpcStateId>* m_StateMachine;
    u8 pad_22f8[0x2330 - 0x22f8];
    bool m_FindDisabled;          // 0x2330
    bool m_FindPaused;            // 0x2331
    bool m_ProwlDisabled;         // 0x2332
    bool m_AreaEncountDisabled;   // 0x2333
    bool m_VehicleHornFindDisabled;  // 0x2334
    bool m_ChaseEnded;            // 0x2335: set as FindPlayer's postCollision sends the NPC back, cleared when FindPlayer starts
    bool m_DisableEventWait;      // 0x2336
    bool m_UrouroMoving;          // 0x2337
    u8 pad_2338[0x233c - 0x2338];
    s32 m_ChaseWaitFrames;        // 0x233c: a countdown of the find and return states
    f32 m_ViewAngle;              // 0x2340
    f32 m_ViewDist;               // 0x2344
    void* m_ViewTarget;           // 0x2348
    bool m_ViewUseDir;            // 0x2350
    u8 pad_2351[0x2354 - 0x2351];
    NpcArea m_ProwlArea;          // 0x2354 (npc::GetProwlParam)
    NpcArea m_TraceArea;          // 0x2370 (npc::GetTraceParam)
};

// The script type npc::Handle: wld/fld/handles.h. Its constructors:
inline NpcHandle::NpcHandle(Npc* npc) : Handle<Npc>(npc) {}
inline NpcHandle::NpcHandle(const NpcHandle& h) : Handle<Npc>(h.get()) {}
inline NpcHandle::NpcHandle(const chr::ChrHandle& h) : Handle<Npc>(chr::DynamicCast<Npc>(h.get())) {}

// The NPC called `name` (0x71003f7e60), among those of `owner`'s script.
NpcHandle GetHandle(const char* name, NpcHandle owner);

}  // namespace npc
}  // namespace fld
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::npc::Npc, wld::chr::Chr>();
