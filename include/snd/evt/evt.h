#pragma once

// snd::evt: the sound library's event system. An Event watches a condition (an IEvent: always,
// or a flag being set to a value or changing) and runs a Script of ScriptFunc steps when it holds.
// Flags (EventFlag) are named integers. The class names are from RTTI; only the parts decompiled
// so far are declared.

#include "snd/fnd/unique_ptr.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "types.h"

namespace snd {
namespace evt {

class Action;
class ActionSet;
class Event;
class EventFlag;
class Manager;
class Script;
class ScriptFuncBase;
class Trigger;
class TriggerSet;

}  // namespace evt

namespace data {

// An entry of "snd::data::s_eventDataList".
struct EventData {
    const char* name;
    // The IEvent kind: 0 always, 1 flag change, 2 flag set.
    s32 type;
    // The event starts its script again after it ends.
    bool repeat;
    const char* flagName;
    s32 flagValue;
};

}  // namespace data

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

    virtual ~ScriptFuncBase() {}
    // Runs the step; `first` is set on the first call after the script reached it.
    virtual Result Execute(bool first) = 0;
    // Whether the step opens a block that its branches end (If, Loop).
    virtual bool IsBlock() const { return false; }
    // Whether the step ends the script (Return).
    virtual bool IsReturn() const { return false; }

    u8 pad_08[8];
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
    Result Execute(bool first) override;
    bool IsBlock() const override { return true; }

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

    Result Execute(bool first) override;
    bool IsBlock() const override { return true; }
    // Takes the operator from its script spelling ("==", "!=", ">=", "<=", ">", "<")
    // (0x7100093080).
    void SetOp(const char* op);

    s32 m_Lhs;
    s32 m_Rhs;
    Op m_Op;
};

class ScriptFuncReturn : public ScriptFuncBase {
public:
    Result Execute(bool first) override;
    bool IsReturn() const override { return true; }
};

// Variable `m_Var` = value of `m_Value`.
class ScriptFuncSet : public ScriptFuncBase {
public:
    Result Execute(bool first) override;
    void SetVar(s32 var);
    void SetValue(s32 value);

    s32 m_Var;
    s32 m_Value;
};

class ScriptFuncAdd : public ScriptFuncBase {
public:
    Result Execute(bool first) override;
    void SetVar(s32 var);
    void SetValue(s32 value);

    s32 m_Var;
    s32 m_Value;
};

class ScriptFuncSub : public ScriptFuncBase {
public:
    Result Execute(bool first) override;
    void SetVar(s32 var);
    void SetValue(s32 value);

    s32 m_Var;
    s32 m_Value;
};

// The script of an event: a chain of ScriptFunc steps.
class Script : public Name, private HandlePtr {
public:
    // Runs the steps from m_Current until one waits or the script ends (0x710008f740).
    void Update();
    // Takes the steps of `script` (0x710008f858).
    void Assign(const Script& script);
    // Starts from the first step (0x710008f870).
    void Start();
    // Whether a step is still to run (0x710008f8a8).
    bool IsRunning() const;
    const HandlePtr* GetHandlePtr() const { return this; }

    // A script argument: a literal, or -10000 - i for local variable i, or -20000 - i for event
    // flag i of the manager. Reads the value (0x710008f8c4).
    s32 GetVar(s32 arg);
    // Writes `value`, limited to 16 bits, to the variable or flag `arg` names (0x710008f930).
    void SetVar(s32 arg, s32 value);
    // Local variable `index` (0x710008f8b8).
    s32 GetLocal(s32 index) const;

    static const s32 LOCAL_BASE = -10000;
    static const s32 FLAG_BASE = -20000;
    static const s32 LOCAL_COUNT = 8;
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
    u8 pad_28[0x10];
    ScriptFuncBase* m_Begin;
    ScriptFuncBase* m_End;
    ScriptFuncBase* m_Current;
    s32 m_Locals[LOCAL_COUNT];
    bool m_Loops[LOOP_DEPTH];
    s32 m_LoopDepth;
    bool m_Running;
    bool m_Finished;
    u8 pad_7a[1];
    bool m_FirstStep;
};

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

// The event manager. Only the parts decompiled so far are declared.
class Manager {
public:
    virtual ~Manager();

    // A handle to event flag `index` (0x710008e930).
    Handle GetFlag(s32 index);
    // Returns a script to its pool (0x710008ec24).
    void DestroyScript(const Handle& script);
    // Returns an event to its pool (0x710008eda8).
    void DestroyEvent(Event* event);
    // The event flag `flag_name` (0x710008e978, 0x710008ea20).
    void SetEventValue(const char* flag_name, s32 val);
    s32 GetEventValue(const char* flag_name);
    // Starts the event `event` (0x710008e2a0).
    EventHandle Run(const char* event);
};

// An event: runs its script while its condition holds.
class Event : public Name, private HandlePtr {
public:
    ~Event() override;

    // Polls the running script; stops for good when it ends unless the event repeats (0x710008cf54).
    void Update();
    // Hands the event back to the manager (0x710008cfd0).
    void Release();

    Manager* m_Manager;
    u8 pad_28[0x10];
    Handle m_Condition;
    const data::EventData* m_Data;
    Script* m_Script;
    bool m_Finished;
    bool m_Running;
};

class EventFlag : public HandlePtr {
public:
    ~EventFlag() override;

    virtual const char* GetName() const { return m_Name.get(); }

    u8 pad_10[0x10];
    fnd::UniquePtr<char> m_Name;
    s32 m_Value;
};

}  // namespace evt
}  // namespace snd
