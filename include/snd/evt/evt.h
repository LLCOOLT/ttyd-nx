#pragma once

// snd::evt: the sound library's event system. An Event watches a condition (an IEvent: always,
// or a flag being set to a value or changing) and runs a Script of ScriptFunc steps when it holds.
// Flags (EventFlag) are named integers. Actions (Action) play or stop a voice, move the
// parameters of the ActionSet they belong to and run an event; the ActionManager keeps them and
// the triggers (TriggerManager) execute them. The class names are from RTTI; only the parts
// decompiled so far are declared.

#include <string>

#include "snd/fnd/fast_alloc.h"
#include "snd/fnd/link_list.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fnd/vec3.h"
#include "snd/data/data.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "types.h"

namespace snd {

class Manager;

namespace evt {

class Action;
class ActionManager;
class ActionSet;
class Event;
class EventFlag;
class Manager;
class Script;
class ScriptFuncBase;
class Trigger;
class TriggerManager;
class TriggerSet;

// The trigger manager and its triggers are in snd/evt/trigger.h.

// Sets the string of a running trigger set (0x710009637c).
void SetTriggerSetString(TriggerSet* set, const char* str);

}  // namespace evt

// The event and action data are in snd/data/data.h.

namespace evt {

// One step of a script.
class ScriptFuncBase {
public:
    // What Execute asks the script to do next.
    enum Result {
        RESULT_WAIT,
        RESULT_NEXT,
        RESULT_JUMP,
        RESULT_RETURN,
    };

    explicit ScriptFuncBase(Script* owner = nullptr)
        : m_Owner(owner), m_Next(nullptr), m_Jump(nullptr), m_Return(nullptr), m_Script(nullptr) {}
    virtual ~ScriptFuncBase() {}
    // Runs the step; `first` is set on the first call after the script reached it.
    virtual Result Execute(bool first) = 0;
    // Whether the step opens a block that its branches end (If, Loop).
    virtual bool IsBlock() const { return false; }
    // Whether the step ends the script (Return).
    virtual bool IsReturn() const { return false; }

    // The script that parsed the step (the factories store it at 0x08).
    // TODO: the manager's list of steps (Manager::m_ScriptFuncs) also takes node offset 8, so
    // this and m_Next would be its link; a union of the two here keeps the vtable store in the
    // destructor (0x710009280c), so the list is given m_Owner's offset.
    Script* m_Owner;  // 0x08
    // The steps that RESULT_NEXT, RESULT_JUMP (the other branch of If and Loop) and RESULT_RETURN
    // continue with.
    ScriptFuncBase* m_Next;
    ScriptFuncBase* m_Jump;
    ScriptFuncBase* m_Return;
    Script* m_Script;
};

// Runs the steps up to the matching end m_Count times (the count is read from m_Arg on entry).
class ScriptFuncLoop : public ScriptFuncBase {
public:
    explicit ScriptFuncLoop(Script* owner) : ScriptFuncBase(owner), m_Count(0), m_Arg(0) {}
    Result Execute(bool first) override;
    bool IsBlock() const override { return true; }
    // Takes the count argument and reads it once (0x7100092eac).
    void SetCount(s32 arg);

    s32 m_Count;
    s32 m_Arg;
};

// Runs the steps up to the matching end when m_Lhs compares with m_Rhs as m_Op says.
class ScriptFuncIf : public ScriptFuncBase {
public:
    enum Op {
        OP_EQ,
        OP_NE,
        OP_GE,
        OP_LE,
        OP_GT,
        OP_LT,
    };

    explicit ScriptFuncIf(Script* owner) : ScriptFuncBase(owner), m_Lhs(0), m_Rhs(0), m_Op(OP_EQ) {}
    Result Execute(bool first) override;
    bool IsBlock() const override { return true; }
    // The two operands (0x7100093070, 0x7100093078).
    void SetLhs(s32 lhs);
    void SetRhs(s32 rhs);
    // Takes the operator from its script spelling ("==", "!=", ">=", "<=", ">", "<")
    // (0x7100093080).
    void SetOp(const char* op);

    s32 m_Lhs;
    s32 m_Rhs;
    Op m_Op;
};

class ScriptFuncReturn : public ScriptFuncBase {
public:
    explicit ScriptFuncReturn(Script* owner) : ScriptFuncBase(owner) {}
    Result Execute(bool first) override { return RESULT_RETURN; }
    bool IsReturn() const override { return true; }
};

// Variable `m_Var` = value of `m_Value`.
class ScriptFuncSet : public ScriptFuncBase {
public:
    explicit ScriptFuncSet(Script* owner) : ScriptFuncBase(owner), m_Var(0), m_Value(0) {}
    Result Execute(bool first) override;
    void SetVar(s32 var);
    void SetValue(s32 value);

    s32 m_Var;
    s32 m_Value;
};

class ScriptFuncAdd : public ScriptFuncBase {
public:
    explicit ScriptFuncAdd(Script* owner) : ScriptFuncBase(owner), m_Var(0), m_Value(0) {}
    Result Execute(bool first) override;
    void SetVar(s32 var);
    void SetValue(s32 value);

    s32 m_Var;
    s32 m_Value;
};

class ScriptFuncSub : public ScriptFuncBase {
public:
    explicit ScriptFuncSub(Script* owner) : ScriptFuncBase(owner), m_Var(0), m_Value(0) {}
    Result Execute(bool first) override;
    void SetVar(s32 var);
    void SetValue(s32 value);

    s32 m_Var;
    s32 m_Value;
};

static_assert(offsetof(ScriptFuncBase, m_Owner) == 0x08, "ScriptFuncBase::m_Owner");
static_assert(offsetof(ScriptFuncBase, m_Next) == 0x10, "ScriptFuncBase::m_Next");
static_assert(offsetof(ScriptFuncBase, m_Script) == 0x28, "ScriptFuncBase::m_Script");
static_assert(sizeof(ScriptFuncBase) == 0x30, "ScriptFuncBase size");
static_assert(offsetof(ScriptFuncLoop, m_Count) == 0x30, "ScriptFuncLoop::m_Count");
static_assert(offsetof(ScriptFuncSet, m_Var) == 0x30, "ScriptFuncSet::m_Var");

// The steps below take their arguments as floats; one at or below Script::LOCAL_BASE names a local
// variable of the script.

// "play name vol fade": plays the sound effect `name` (on the script's actor if it has one) at
// m_Volume percent and keeps its handle in the script.
class ScriptFuncPlay : public ScriptFuncBase {
public:
    explicit ScriptFuncPlay(Script* owner) : ScriptFuncBase(owner), m_Name(), m_Volume(1.0f), m_Fade(0.0f) { m_Name[0] = '\0'; }
    Result Execute(bool first) override;
    void SetName(const char* name);

    char m_Name[0x80];
    f32 m_Volume;
    f32 m_Fade;
};

// "bgm_play name vol fade".
class ScriptFuncBgmPlay : public ScriptFuncBase {
public:
    explicit ScriptFuncBgmPlay(Script* owner) : ScriptFuncBase(owner), m_Name(), m_Volume(1.0f), m_Fade(0.0f) { m_Name[0] = '\0'; }
    Result Execute(bool first) override;
    void SetName(const char* name);

    char m_Name[0x80];
    f32 m_Volume;
    f32 m_Fade;
};

// "bgm_stop fade", "bgm_pause fade", "bgm_resume fade".
class ScriptFuncBgmStop : public ScriptFuncBase {
public:
    explicit ScriptFuncBgmStop(Script* owner) : ScriptFuncBase(owner), m_Fade(0.0f) {}
    Result Execute(bool first) override;

    f32 m_Fade;
};

class ScriptFuncBgmPause : public ScriptFuncBase {
public:
    explicit ScriptFuncBgmPause(Script* owner) : ScriptFuncBase(owner), m_Fade(0.0f) {}
    Result Execute(bool first) override;

    f32 m_Fade;
};

class ScriptFuncBgmResume : public ScriptFuncBase {
public:
    explicit ScriptFuncBgmResume(Script* owner) : ScriptFuncBase(owner), m_Fade(0.0f) {}
    Result Execute(bool first) override;

    f32 m_Fade;
};

// "bgm_silent rate fade": m_Rate percent.
class ScriptFuncBgmSilent : public ScriptFuncBase {
public:
    explicit ScriptFuncBgmSilent(Script* owner) : ScriptFuncBase(owner), m_Rate(1.0f), m_Fade(0.0f) {}
    Result Execute(bool first) override;

    f32 m_Rate;
    f32 m_Fade;
};

// "slot_vol name vol fade" and "slot_lpf name rate fade" (percent).
class ScriptFuncSlotVol : public ScriptFuncBase {
public:
    explicit ScriptFuncSlotVol(Script* owner) : ScriptFuncBase(owner), m_Name(), m_Volume(1.0f), m_Fade(0.0f) { m_Name[0] = '\0'; }
    Result Execute(bool first) override;
    void SetName(const char* name);

    char m_Name[0x80];
    f32 m_Volume;
    f32 m_Fade;
};

class ScriptFuncSlotLpf : public ScriptFuncBase {
public:
    explicit ScriptFuncSlotLpf(Script* owner) : ScriptFuncBase(owner), m_Name(), m_Rate(0.0f), m_Fade(0.0f) {}
    Result Execute(bool first) override;
    void SetName(const char* name);

    char m_Name[0x80];
    f32 m_Rate;
    f32 m_Fade;
};

// "event name": starts the event `name`.
class ScriptFuncEvent : public ScriptFuncBase {
public:
    explicit ScriptFuncEvent(Script* owner) : ScriptFuncBase(owner), m_Name() {}
    Result Execute(bool first) override;
    void SetName(const char* name);

    char m_Name[0x80];
};

// "wait time": waits m_Time frames (read again from m_Arg each time the script reaches it).
class ScriptFuncWait : public ScriptFuncBase {
public:
    explicit ScriptFuncWait(Script* owner) : ScriptFuncBase(owner), m_Time(0.0f), m_Arg(0) {}
    Result Execute(bool first) override;
    void SetTime(s32 arg);

    f32 m_Time;
    s32 m_Arg;
};

// The script of an event: a chain of ScriptFunc steps.
class Script : public Name, private HandlePtr {
public:
    // (0x710008f57c)
    Script(Manager* manager = nullptr, const char* name = nullptr);
    // (0x710008f620)
    ~Script() override;

    // Parses the script text into steps, line by line (0x710008f814).
    void Parse(const char* text);
    // Parses one statement at `*cursor` and moves past it; false at the end or on an error
    // (0x710008fc58).
    bool ParseLine(const char** cursor);
    // The next word at `*cursor` (a brace is a word of its own); with `raw` set, bytes from 0x80
    // up are taken one by one (0x7100092464).
    std::string ReadToken(const char** cursor, bool raw);
    // An argument as the steps store it: "#flag" (an event flag), "$n" (local n) or a number
    // (0x710008f9f4, and the same code again at 0x710008fa8c).
    s32 ParseArg(const char* arg);
    s32 ReadArg(const char* arg);
    // Appends a step, linking the block ends (0x710008fb24).
    void AddFunc(ScriptFuncBase* func);
    // Frees a chain of steps and the blocks inside it (0x710008fbdc).
    void DestroyFuncs(ScriptFuncBase* func);

    // The handles an action gives the event's script (0x710008f9b8, 0x710008f9cc, 0x710008f9e0;
    // m_SeqVoice, m_VibVoice, m_Actor). FIXME: Event::SetVoice and Event::SetSlot pass on to the
    // first two, so they may be the voice and the mixer slot.
    void SetSeqVoice(const Handle& voice);
    void SetVibVoice(const Handle& voice);
    void SetActor(const Handle& actor);

    // Runs the steps from m_Current until one waits or the script ends (0x710008f740).
    void Update();
    // Takes the steps of `script` (0x710008f858).
    void Assign(const Script& script);
    // Starts from the first step (0x710008f870).
    void Start();
    // Whether a step is still to run (0x710008f8a8).
    bool IsRunning() const;
    const HandlePtr* GetHandlePtr() const { return this; }
    // The script a handle names, or null.
    static Script* FromHandlePtr(HandlePtr* ptr) { return static_cast<Script*>(ptr); }

    // A script argument: a literal, or -10000 - i for local variable i, or -20000 - i for event
    // flag i of the manager. Reads the value (0x710008f8c4).
    s32 GetVar(s32 arg);
    // Writes `value`, limited to 16 bits, to the variable or flag `arg` names (0x710008f930).
    void SetVar(s32 arg, s32 value);
    // Local variable `index` (0x710008f8b8).
    s32 GetLocal(s32 index) const;

    static const s32 LOCAL_BASE = -10000;
    static const s32 FLAG_BASE = -20000;
    static const s32 LOCAL_COUNT = 4;
    static const s32 LOOP_DEPTH = 4;

    // Enters a loop (Loop steps nest up to LOOP_DEPTH deep).
    void PushLoop() {
        m_Loops[m_LoopDepth] = true;
        m_LoopDepth++;
    }
    // Leaves the innermost loop; false if none is open.
    bool PopLoop() {
        if (m_LoopDepth - 1 < 0 || !m_Loops[m_LoopDepth - 1]) {
            return false;
        }
        m_LoopDepth--;
        m_Loops[m_LoopDepth] = false;
        return true;
    }

    Manager* m_Manager;
    // The link of Manager::m_Scripts.
    fnd::LinkNode<Script> m_Link;
    ScriptFuncBase* m_Begin;
    ScriptFuncBase* m_End;
    ScriptFuncBase* m_Current;
    s32 m_Locals[LOCAL_COUNT];
    // The last sound effect a Play step started.
    Handle m_Voice;
    bool m_Loops[LOOP_DEPTH];
    s32 m_LoopDepth;
    bool m_Running;
    bool m_Finished;
    // Set when a statement could not be parsed.
    bool m_Error;
    bool m_FirstStep;
    Handle m_SeqVoice;
    Handle m_Actor;
    Handle m_VibVoice;
};

// A parser for script statements the base parser does not know (print_msg, print_val).
// Parse is called with the words after the keyword, phase 0 first, until it returns PARSE_DONE.
class IScriptParser {
public:
    // FAKE: the empty statement keeps the vtable store (clang skips it for an empty body; docs/FAKES.md).
    virtual ~IScriptParser() { ; }
    virtual std::string GetName() const = 0;
    enum ParseResult {
        PARSE_MORE,
        PARSE_DONE,
    };

    virtual ParseResult Parse(Script* script, s32 phase, const std::string& arg) = 0;

    // The manager's list of parsers.
    fnd::LinkList<IScriptParser>::Link m_Link;
};

class ScriptParserPrintMsg : public IScriptParser {
public:
    std::string GetName() const override;
    ParseResult Parse(Script* script, s32 phase, const std::string& arg) override;
};

class ScriptParserPrintVal : public IScriptParser {
public:
    std::string GetName() const override;
    ParseResult Parse(Script* script, s32 phase, const std::string& arg) override;
};

// "print_msg text" and "print_val arg": debug output, empty in the game.
class ScriptFuncPrintMsg : public ScriptFuncBase {
public:
    explicit ScriptFuncPrintMsg(Script* owner) : ScriptFuncBase(owner) { m_Message = ""; }
    Result Execute(bool first) override;

    std::string m_Message;
};

class ScriptFuncPrintVal : public ScriptFuncBase {
public:
    explicit ScriptFuncPrintVal(Script* owner) : ScriptFuncBase(owner), m_Arg(0) {}
    Result Execute(bool first) override;

    s32 m_Arg;
};

// Adds the print parsers to the event manager (0x7100093340).
void RegisterScriptParsers();

// The condition of an event.
class IEvent : public HandlePtr {
public:
    IEvent() : m_Script(nullptr), m_Data(nullptr) {}

    // Whether the condition holds now.
    virtual bool Check() = 0;
    // Starts the script, or reports whether it is still running.
    virtual bool Execute(bool start);
    virtual bool IsRepeat() const;

    Script* m_Script;
    const data::EventData* m_Data;
};

class IEventAlways : public IEvent {
public:
    bool Check() override;
};

// Holds when the flag takes a value other than the last one seen.
class IEventFlagChange : public IEvent {
public:
    IEventFlagChange() : m_LastValue(0) {}
    bool Check() override;

    Handle m_Flag;
    s32 m_LastValue;
};

// Holds when the flag changes to m_Value.
class IEventFlagSet : public IEvent {
public:
    IEventFlagSet() : m_LastValue(0), m_Value(0) {}
    bool Check() override;

    Handle m_Flag;
    s32 m_LastValue;
    s32 m_Value;
};

// An event: runs its script while its condition holds.
class Event : public Name, public HandlePtr {
public:
    // The channels an event hands parameters to a voice's children on.
    static const s32 CHANNEL_COUNT = 4;

    // (0x710008cd94)
    Event(Manager* manager = nullptr, const char* name = nullptr);
    ~Event() override;

    // Follows a voice's position (0x710008c72c).
    void SetPos(const fnd::Vec3& pos);
    // The child voice of `channel` (-1: none) and its volume, filter and send (0x710008c924,
    // 0x710008ca98-0x710008cb44).
    s32 GetChannelVoice(s32 channel);
    f32 GetChannelVolume(s32 channel);
    f32 GetChannelLpf(s32 channel);
    f32 GetChannelSendAuxA(s32 channel);
    // What it adds to its voice (0x710008c93c-0x710008ca40).
    f32 GetVolume();
    f32 GetLpf();
    f32 GetBiquad();
    f32 GetSendAuxA();

    // Polls the running script; stops for good when it ends unless the event repeats (0x710008cf54).
    void Update();
    // Hands the event back to the manager (0x710008cfd0).
    void Release();
    // Makes the event's script (a copy of the one parsed for the data's name) and its condition
    // (0x710008cfdc).
    void SetData(const data::EventData* data);
    // Passes the voice, the mixer slot and the actor on to the script (0x710008d2a8, 0x710008d2b8,
    // 0x710008d2c8).
    void SetVoice(const Handle& voice);
    void SetSlot(const Handle& slot);
    void SetActor(const Handle& actor);
    // Starts the script when the condition holds and the event is idle (0x710008d2d8).
    void CheckStart();

    const HandlePtr* GetHandlePtr() const { return this; }
    // The event a handle names, or null.
    static Event* FromHandlePtr(HandlePtr* ptr) { return static_cast<Event*>(ptr); }

    Manager* m_Manager;
    // The link of Manager::m_Events.
    fnd::LinkNode<Event> m_Link;
    Handle m_Condition;
    const data::EventData* m_Data;
    Script* m_Script;
    bool m_Finished;
    bool m_Running;
};

class EventFlag : public HandlePtr {
public:
    EventFlag() : m_Value(0) { SetName(nullptr); }
    ~EventFlag() override;

    virtual const char* GetName() const { return m_Name.get(); }
    // Copies `name` (an empty name for null) (0x710008e668).
    void SetName(const char* name);

    // The link of Manager::m_Flags.
    fnd::LinkNode<EventFlag> m_Link;
    fnd::UniquePtr<char> m_Name;
    s32 m_Value;
};

// A set of actions that move a slot's values (the mixer slots read them).
// The parameters an ActionSet's actions move. There are GROUP_COUNT groups of four, each
// claimed by the owner of the last action that moved it (-1: no owner).
class ActionSet : public Name, public HandlePtr {
public:
    static const s32 GROUP_COUNT = 4;

    // A value moving towards a target by `step` per 60th of a second.
    struct Ramp {
        // Left unset: ActionSet's constructor sets the groups' ramps.
        Ramp() {}
        Ramp(f32 initial) : value(initial), target(initial), step(0.0f) {}

        // Moves `value` by `rate` steps, stopping at the target.
        void Update(f32 rate) {
            if (step == 0.0f) {
                return;
            }
            value = rate * step + value;
            if (step < 0.0f ? value < target : value > target) {
                value = target;
                step = 0.0f;
            }
        }
        // Heads for `goal`, reaching it in `time` milliseconds (at once for 0).
        void MoveTo(f32 goal, f32 time) {
            target = goal;
            if (time == 0.0f) {
                value = goal;
                step = 0.0f;
            } else {
                step = (goal - value) / (time / g_Proxy->GetFrameMilliSeconds());
            }
        }

        f32 value;
        f32 target;
        f32 step;
    };

    struct Group {
        Ramp volume;
        Ramp lpf;
        Ramp biquad;
        Ramp sendAuxA;
    };

    // (0x710008bbf4)
    ActionSet(ActionManager* manager = nullptr, const char* name = nullptr);
    // Destroys its actions (0x710008bdc0).
    ~ActionSet() override;

    // Called once a frame (0x710008c010) and with the time passed (0x710008c014).
    void Update();
    void UpdateTime(f32 ms);
    // Hands the set back to the manager (0x710008c1a4).
    void Release();
    // Makes the actions the data names (0x710008c1b0).
    void SetData(const data::ActionSetData* data);
    // Pass the voice, the mixer slot, the actor, the tag and the position on to the actions
    // (0x710008c4a0, 0x710008c518, 0x710008c590, 0x710008c618, 0x710008c690, 0x710008c72c).
    void SetVoice(const Handle& voice);
    void SetSlot(const Handle& slot);
    void SetActor(const Handle& actor);
    void SetTag(s32 tag);
    void SetPos(f32 x, f32 y, f32 z);
    void SetPos(const fnd::Vec3& pos);
    // Plays the set's own voice, at the set's position or not, and stops it (0x710008c7ac,
    // 0x710008c824, 0x710008c8b0); whether it still plays (0x710008c90c).
    void PlayVoice(const char* name, f32 fade);
    void PlayVoicePos(const char* name, f32 fade, const fnd::Vec3& pos);
    void StopVoice(f32 fade);
    bool IsVoiceValid() const;
    // Group `index`, and its owner (0x710008c914, 0x710008c924, 0x710008c930).
    Group* GetGroup(s32 index);
    s32 GetGroupOwner(s32 index) const;
    void SetGroupOwner(s32 index, s32 owner);
    // The parameters of the unowned groups combined: the product of the volumes, the sums of the
    // rest (0x710008c93c, 0x710008c990, 0x710008c9e8, 0x710008ca40); and of the groups `owner`
    // owns (0x710008ca98, 0x710008caec, 0x710008cb44).
    f32 GetVolume() const;
    f32 GetLpf() const;
    f32 GetBiquad() const;
    f32 GetSendAuxA() const;
    f32 GetVolume(s32 owner) const;
    f32 GetLpf(s32 owner) const;
    f32 GetSendAuxA(s32 owner) const;
    // Moves every parameter back to its default over `fade` milliseconds and frees the groups
    // (0x710008cb9c).
    void ResetParams(f32 fade);

    const HandlePtr* GetHandlePtr() const { return this; }
    // The set a handle names, or null.
    static ActionSet* FromHandlePtr(HandlePtr* ptr) { return static_cast<ActionSet*>(ptr); }

    ActionManager* m_Manager;
    // The link of ActionManager::m_ActionSets.
    fnd::LinkNode<ActionSet> m_Link;
    const data::ActionSetData* m_Data;
    // Set to have the manager release the set on its next Update.
    bool m_ReleaseRequested;
    u32 unk_44;
    Handle m_Actions[data::ActionSetData::ACTION_COUNT];
    s32 m_ActionCount;
    Handle m_Actor;
    Handle m_Voice;
    fnd::Vec3 m_Pos;
    // Whether m_Voice follows m_Pos.
    bool m_VoiceAtPos;
    Group m_Groups[GROUP_COUNT];
    s32 m_GroupOwners[GROUP_COUNT];
};

// An action of an ActionSet.
class Action : public Name, public HandlePtr {
public:
    // (0x710008b24c)
    Action(ActionManager* manager = nullptr, const char* name = nullptr);
    // Ends its event (0x710008b320).
    ~Action() override;

    // Called once a frame (0x710008b548) and with the time passed (0x710008b54c); both empty.
    void Update();
    void UpdateTime(f32 ms);
    // Hands the action back to the manager (0x710008b550).
    void Release();
    // (0x710008b55c, 0x710008b564, 0x710008b578, 0x710008b58c, 0x710008b5a0, 0x710008b5b4,
    // 0x710008b5d4)
    void SetData(const data::ActionData* data);
    void SetVoice(const Handle& voice);
    void SetSlot(const Handle& slot);
    void SetActor(const Handle& actor);
    void SetActionSet(const Handle& set);
    void SetTag(s32 tag);
    void SetPos(const fnd::Vec3& pos);
    // The data's id, 0 without data (0x710008b5bc).
    s32 GetId() const;
    // Does what the data says, scaling the parameter values by `volume` if it asks to
    // (0x710008b5e8).
    void Execute(f32 volume);

    const HandlePtr* GetHandlePtr() const { return this; }
    // The action a handle names, or null.
    static Action* FromHandlePtr(HandlePtr* ptr) { return static_cast<Action*>(ptr); }

    ActionManager* m_Manager;
    // The link of ActionManager::m_Actions.
    fnd::LinkNode<Action> m_Link;
    const data::ActionData* m_Data;
    Handle m_ActionSet;
    // Set to have the manager release the action on its next Update.
    bool m_ReleaseRequested;
    s32 m_Tag;
    // Set by Execute, cleared every frame by the manager (ResetExecuted).
    bool m_Executed;
    fnd::Vec3 m_Pos;
    // The voice the action plays itself.
    Handle m_OwnVoice;
    // The voice, the mixer slot and the actor the action stops or hands to its event.
    Handle m_Voice;
    Handle m_Slot;
    Handle m_Actor;
    // Made empty by the constructor; nothing seen sets them.
    Handle m_UnusedHandles[2];
    // The event the action runs.
    Handle m_Event;
};

// The actions and action sets of the library: two pools and two lists, one lock for the lists.
class ActionManager {
public:
    // (0x7100089e88)
    explicit ActionManager(snd::Manager* owner);
    virtual ~ActionManager();

    // Makes the library's action manager (0x710008a5c4); does nothing more (0x710008a618).
    static ActionManager* Create(snd::Manager* owner);
    void Initialize();

    // Releases the actions and sets whose release was requested and updates the rest
    // (0x710008a7dc); passes the time on (0x710008a8ac).
    void Update();
    void UpdateTime(f32 ms);
    // Makes an action from the data called `name` or from `data` (0x710008a914, 0x710008a948).
    Handle CreateAction(const char* name);
    Handle CreateAction(const data::ActionData* data);
    // Destroys an action (0x710008a6f4, 0x710008aaac, 0x710008ae84) or all of them
    // (0x710008aae8).
    void DestroyAction(Action* action);
    void DestroyAction(const Handle& action);
    void ReleaseAction(Action* action);
    void DestroyAllActions();
    // Makes the set `name` from the data called `data_name` or from `data`, and tells the triggers
    // (0x710008ab24, 0x710008ab68).
    Handle CreateActionSet(const char* data_name, const char* name);
    Handle CreateActionSet(const data::ActionSetData* data, const char* name);
    // Destroys a set (0x710008a61c, 0x710008ad24, 0x710008ae88) or all of them (0x710008ad60).
    void DestroyActionSet(ActionSet* set);
    void DestroyActionSet(const Handle& set);
    void ReleaseActionSet(ActionSet* set);
    void DestroyAllActionSets();
    // Offers every action of every set to the trigger `trigger` (0x710008ad9c).
    void RegisterTrigger(const Handle& trigger);
    // Moves the parameters of every set back to their defaults (0x710008ae24).
    void ResetParams(f32 fade);
    // Clears the executed mark of every action (0x710008ae68).
    void ResetExecuted();

    // The library's action manager (0x71024f4d18).
    static __attribute__((visibility("hidden"))) ActionManager* s_Instance;

    snd::Manager* m_Owner;
    fnd::LinkList<Action> m_Actions;
    fnd::FastAlloc<Action, 0> m_ActionPool;
    fnd::LinkList<ActionSet> m_ActionSets;
    fnd::FastAlloc<ActionSet, 0> m_ActionSetPool;
    fnd::Mutex m_Mutex;
};

// The event manager: pools and lists of events, flags and scripts, and the list of every script
// step.
class Manager {
public:
    // (0x710008d50c)
    explicit Manager(snd::Manager* owner);
    virtual ~Manager();

    // Makes the library's event manager (0x710008df00); reads it (0x710008df54); does nothing
    // more (0x710008df60).
    static Manager* Create(snd::Manager* owner);
    static Manager* GetInstance();
    void Initialize();

    // Releases the finished events, starts and polls the rest and runs the scripts (0x710008e154).
    void Update();
    // Destroy every flag, script and event (0x710008df64, 0x710008e058, 0x710008e460).
    void DestroyAllFlags();
    void DestroyAllScripts();
    void DestroyAllEvents();

    // Makes a flag (0x710008e748); a handle to the flag `name`, or its index or -1
    // (0x710008e820, 0x710008e8ac).
    Handle CreateFlag(const data::EventFlagData* data);
    Handle GetFlag(const char* name);
    s32 GetFlagIndex(const char* name);
    // A handle to event flag `index` (0x710008e930).
    Handle GetFlag(s32 index);
    // The event flag `flag_name` (0x710008e978, 0x710008ea20).
    void SetEventValue(const char* flag_name, s32 val);
    s32 GetEventValue(const char* flag_name);

    // Makes a script, or finds the one called `name` (0x710008eabc, 0x710008ed1c).
    Handle CreateScript(const char* name);
    Handle FindScript(const char* name);
    // Returns a script to its pool (0x710008ec24).
    void DestroyScript(const Handle& script);
    // Keeps a script step (0x710008ee74).
    void AddScriptFunc(ScriptFuncBase* func);

    // Starts the event `event` (0x710008e2a0).
    EventHandle Run(const char* event);
    // Returns an event to its pool (0x710008eda8, 0x710008e370).
    void DestroyEvent(Event* event);
    void DestroyEvent(const Handle& event);

    // The library's event manager (0x71024f4d20).
    static __attribute__((visibility("hidden"))) Manager* s_Instance;

    snd::Manager* m_Owner;
    fnd::LinkList<Event> m_Events;
    fnd::FastAlloc<Event, 0> m_EventPool;
    fnd::LinkList<EventFlag> m_Flags;
    fnd::FastAlloc<EventFlag, 0> m_FlagPool;
    fnd::LinkList<Script> m_Scripts;
    fnd::FastAlloc<Script, 0> m_ScriptPool;
    fnd::LinkList<ScriptFuncBase> m_ScriptFuncs;
};

}  // namespace evt
}  // namespace snd
