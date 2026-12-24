// as::Context: the release of what a context owns, and the constructor of a script and the destructors
// of the script manager's objects.

#include "as/context.h"

#include <string.h>

#include "as/memory.h"
#include "as/script.h"
#include "as/variable.h"
#include "sys/time/manager.h"
#include "wld/fld/manager.h"

namespace as {

/** A script of `manager` with nothing loaded. */
Script::Script(Manager* manager)
    : m_Manager(manager), m_File(nullptr), m_Stream(nullptr), m_Module(nullptr), m_Next(nullptr),
      m_Name(), m_Path(), m_BuildState(0), m_FromFile(false), m_Loaded(false), m_Built(false),
      m_Compiling(false), m_Deferred(false), m_Bound(false), reserved_142(false), m_Persistent(false),
      m_GlobalSearch(false), m_SearchChanged(false), m_Precompiled(false), m_ImportCount(0),
      m_ImportNames(), pad_3cd0(), m_CompileTime(0), m_BindTime(0) {}

/** Has nothing to free but its members. */
Script::~Script() {}

/** Takes the object out of the handle table, so that every handle to it reads as empty. */
HandlePtr::~HandlePtr() {
    if (m_HandleIndex != INVALID_INDEX) {
        HandleEntry& entry = g_HandleTable[m_HandleIndex];
        if (entry.serial != 0 && entry.ptr == this) {
            entry.serial = 0;
            entry.ptr = nullptr;
        }
    }
}

/** A context of `manager` that runs nothing yet. */
Context::Context(Manager* manager)
    : m_Manager(manager),
      m_ScriptContext(nullptr),
      m_Module(nullptr),
      m_Function(nullptr),
      m_Priority(0),
      m_State(STATE_NONE),
      m_Name(),
      m_FunctionDecl(),
      m_ExitFunc(),
      m_ExitData(),
      m_PauseCount(0),
      m_HeldRunCtrl(0),
      m_FrameRunCtrl(0),
      m_RunCtrl(0),
      m_ExecuteTick(0),
      m_ExecuteTicks(0),
      m_SkipCounter(0),
      m_SkipMask(0),
      m_Timer(nullptr),
      m_Flags(m_Flags & 0x8000),
      m_BattleUnitId(0),
      m_InheritData(0),
      m_Next(nullptr),
      m_Owned(nullptr) {}

/** Has nothing to free but its members. */
Context::~Context() {}

/** Names the context and gives it its AngelScript context and its list. */
void Context::initialize(const char* name, asIScriptContext* scriptContext, s32 priority) {
    m_ExitFunc[0] = '\0';
    if (name != nullptr) {
        strcpy(m_Name, name);
    } else {
        m_Name[0] = '\0';
    }
    m_FunctionDecl[0] = '\0';
    m_ScriptContext = scriptContext;
    m_Module = nullptr;
    m_Function = nullptr;
    m_Priority = priority;
    m_State = STATE_NONE;
    // The index first, as in as::Handle's constructor.
    m_Brother.m_Index = HandlePtr::INVALID_INDEX;
    m_Brother.m_Serial = 0;
    m_Brother.m_Ptr = nullptr;
    m_Parent.m_Index = HandlePtr::INVALID_INDEX;
    m_Parent.m_Serial = 0;
    m_Parent.m_Ptr = nullptr;
    m_PauseCount = 0;
    m_HeldRunCtrl = 0;
    m_FrameRunCtrl = 0;
    m_RunCtrl = 0;
    m_Next = nullptr;
    scriptContext->SetCustomPointer(this);
    m_Flags = (m_Flags & ~(FLAG_HOLD | FLAG_SUSPENDED | FLAG_STOP_RESET | FLAG_EXIT |
                           FLAG_FIXED_RUN_CTRL)) |
              FLAG_EXIT;
    m_Timer = wld::fld::g_Manager->isBattle()
                  ? &sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE]
                  : &sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD];
    m_AbortHandler = nullptr;
    m_ScriptContext->SetCustomFlag(false);
    m_ScriptContext->SetCustomInt(NATIVE_DONE);
}

/** Releases the AngelScript context and what the work variables own, before the context is destroyed. */
void Context::finalize() {
    if (m_ScriptContext != nullptr) {
        m_ScriptContext->Release();
        m_ScriptContext = nullptr;
    }
    m_ExitArg.reset();
    m_NativeWork.reset();
    m_NativeWork2.reset();
    for (s32 i = 0; i < NATIVE_WORK_COUNT; i++) {
        m_NativeWorks[i].reset();
    }
    m_TimerWork.reset();
    for (s32 i = 0; i < TIMER_WORK_COUNT; i++) {
        m_TimerWorks[i].reset();
    }
    for (s32 i = 0; i < LOCAL_WORK_COUNT; i++) {
        m_LocalWork[i].reset();
    }
    if (m_Owned != nullptr) {
        m_Owned->~WorkMemoryBase();
        PoolFree(m_Owned);
        m_Owned = nullptr;
    }
}

/** Leaves `handler` in the context, to run if the script is stopped. Declared where it is used. */
// FAKE: an invented function in place of the assignment.
void SetAbortHandler(Context* context, const std::function<void()>& handler) {
    context->m_AbortHandler = handler;
}

}  // namespace as
