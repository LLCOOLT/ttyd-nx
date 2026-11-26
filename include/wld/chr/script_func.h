#pragma once

// A script function a character runs for one of its actions (0x70 bytes; the class has no RTTI).
// The NPC keeps one per action type; the npc Switch* natives replace them.

#include <cstddef>
#include <string>

#include "angelscript.h"
#include "as/context.h"
#include "as/handle.h"
#include "types.h"

class CScriptAny;

namespace wld {
namespace chr {

class ScriptFunc {
public:
    // Sets the function `funcName` of `script` ("void <funcName>(void)" unless `arg` is given);
    // `category` names the slot in messages (0x710050eb48).
    void set(const char* category, const char* funcName, const as::ScriptHandle& script, bool enable,
             bool withArg, CScriptAny* arg);

    u8 pad_0[0x18];
    std::string m_FuncName;    // 0x18
    u8 pad_30[0x38 - 0x30];
    as::ScriptHandle m_Script;  // 0x38
    as::ContextHandle m_Context;  // 0x50: the context running the function, if any
    bool m_Started;  // 0x68: the function was run (cleared when its context is stopped)
    u8 pad_69[0x70 - 0x69];
};

static_assert(offsetof(ScriptFunc, m_Started) == 0x68, "ScriptFunc layout");

static_assert(offsetof(ScriptFunc, m_Context) == 0x50, "ScriptFunc layout");

// The script functions of a character's actions and the contexts running them (the object at
// Chr + 0xb18, 0x140 bytes; the class has no RTTI).
class ActionScripts {
public:
    // Stops the running actions, then runs the function of action `type` (0x710050ff38).
    void run(u32 type, s32 stopMode);
    // Stops every running action (0x7100510164).
    void stop(s32 mode);

    // Drops the contexts of the actions that have ended (0x710050f0a0); `mode` is passed on to
    // what follows each ended action.
    void releaseEnded(s32 mode);

    // Whether the action `type` is running.
    bool isRunning(u32 type) const {
        if (m_Funcs[type].m_Started) {
            as::Context* context = m_Funcs[type].m_Context.get();
            if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
                return true;
            }
        }
        return m_Last == &m_Funcs[type];
    }

    // Whether a started action is still running.
    bool isBusy() const {
        for (u32 i = 0; i < m_Num; i++) {
            if (m_Funcs[i].m_Started) {
                as::Context* context = m_Funcs[i].m_Context.get();
                if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
                    return true;
                }
            }
            if (&m_Funcs[i] == m_Last) {
                return true;
            }
        }
        return false;
    }

    u8 pad_0[0x38];
    ScriptFunc* m_Funcs;  // 0x38: by action type
    u8 pad_40[0x80 - 0x40];
    u32 m_Num;            // 0x80: the number of action types
    ScriptFunc* m_Last;   // 0x88: an entry that keeps the table busy once the search reaches it
    u8 pad_90[0x128 - 0x90];
    as::ContextHandle m_Current;  // 0x128: the context of the action run last
};

static_assert(offsetof(ActionScripts, m_Funcs) == 0x38, "ActionScripts layout");
static_assert(offsetof(ActionScripts, m_Num) == 0x80, "ActionScripts layout");
static_assert(offsetof(ActionScripts, m_Last) == 0x88, "ActionScripts layout");
static_assert(offsetof(ActionScripts, m_Current) == 0x128, "ActionScripts layout");
static_assert(sizeof(ActionScripts) == 0x140, "ActionScripts layout");

}  // namespace chr
}  // namespace wld
