#pragma once

// A script function a character runs for one of its actions (0x70 bytes; the class has no RTTI).
// The NPC keeps one per action type; the npc Switch* natives replace them.

#include <cstddef>
#include <string>

#include "angelscript.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/variable.h"
#include "types.h"
#include "wld/handle.h"

class CScriptAny;

namespace wld {
namespace chr {

class Chr;

class ScriptFunc {
public:
    // The function name is cleared again after its construction (main's constructors of the
    // owners store its first two bytes after zeroing it).
    ScriptFunc() { m_FuncName.clear(); }
    // FAKE: the same with the category cleared too (docs/FAKES.md): Party's m_InitFunc only.
    struct ClearBoth {};
    explicit ScriptFunc(ClearBoth) {
        m_Category.clear();
        m_FuncName.clear();
    }

    // Sets the function `funcName` of `script` ("void <funcName>(void)", or taking `arg`'s type
    // when `arg` is given). Without `replace` a slot that has a function keeps it; with `check`
    // a function the script lacks clears the script handle. `category` names the slot in messages
    // (0x710050eb48).
    void set(const char* category, const char* funcName, const as::ScriptHandle& script, bool replace,
             bool check, CScriptAny* arg);

    std::string m_Category;    // 0x00: set's `category`, written by every set
    std::string m_FuncName;    // 0x18
    CScriptAny* m_Arg = nullptr;  // 0x30: the function's argument, or null
    as::ScriptHandle m_Script;  // 0x38
    as::ContextHandle m_Context;  // 0x50: the context running the function, if any
    bool m_Started = false;  // 0x68: the function was run (cleared when its context is stopped)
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
    // Stops the actions and forgets what ran (0x71005102ac; npc::ChangeStateEventWait).
    void reset();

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

    // Makes action `type` the pending one with its three arguments, unless one is pending and
    // `force` is clear (0x710050fbcc).
    void request(u32 type, bool force, const as::Variable& arg0, const as::Variable& arg1,
                 const as::Variable& arg2);
    // Creates the context of the pending action ("void <chr>_<func>(void)" in the action's
    // script, else the function itself) and runs it (0x710050f208).
    void start(s32 mode);
    // Releases the arguments after stopping the actions (0x710050ef0c).
    ~ActionScripts();

    Handle<Chr> m_Owner;          // 0x00: the character
    as::ContextHandle m_Stopped;  // 0x20: the context of the action stopped last
    ScriptFunc* m_Funcs;  // 0x38: by action type
    // FIXME: one table mapped twice. stop, releaseEnded and request keep the flag of action `type`
    // as bit (type & 7) of word (type >> 3) of m_RunWords; m_RunFlags is its first word, which
    // is all the flags of the first eight types.
    union {
        u32 m_RunFlags;       // 0x40: bit (1 << type) while the action of the type runs
        u32 m_RunWords[16];   // 0x40
    };
    u32 m_Num;            // 0x80: the number of action types
    ScriptFunc* m_Last;   // 0x88: an entry that keeps the table busy once the search reaches it
    as::Variable m_Args[3];       // 0x90: the arguments of the pending action (request)
    as::ContextHandle m_Pending;  // 0x108: cleared by request
    u32 m_LastType;               // 0x120: the type request was given last
    u8 pad_124[0x128 - 0x124];
    as::ContextHandle m_Current;  // 0x128: the context of the action run last
};

static_assert(offsetof(ActionScripts, m_Funcs) == 0x38, "ActionScripts layout");
static_assert(offsetof(ActionScripts, m_Num) == 0x80, "ActionScripts layout");
static_assert(offsetof(ActionScripts, m_Last) == 0x88, "ActionScripts layout");
static_assert(offsetof(ActionScripts, m_Current) == 0x128, "ActionScripts layout");
static_assert(sizeof(ActionScripts) == 0x140, "ActionScripts layout");

}  // namespace chr
}  // namespace wld
