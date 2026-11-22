// The script's global namespace: frame waits, local work variables, script threads (run, wait,
// exit), timers and system queries.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include <stdio.h>
#include <string.h>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "script/game.h"
#include "sys/system.h"
#include "sys/time/manager.h"

#define HIDDEN __attribute__((visibility("hidden")))

// The sys::time timers the frame counts read: the one under the fixed-rate root, and the field's
// and the battle's under it.
static const s32 BASE_TIMER = 1;
static const s32 FIELD_TIMER = 2;
static const s32 BATTLE_TIMER = 3;

// The frames of game time per frame of the timer a context's frame waits and frame counts run on:
// its own, or the base timer.
static f32 GetFrameRate(as::Context* context) {
    return context->m_Timer != nullptr ? context->m_Timer->m_Rate
                                       : sys::time::g_TimeManager->m_Timers[BASE_TIMER].m_Rate;
}

// Waits for the next frame; a stopped timer (no time passes) keeps the script waiting.
static void next_frame() {
    f32 rate = GetFrameRate(as::Context::running());
    as::Context* context = as::Context::running();
    if (!(rate > 0.0f)) {
        context->wait();
        return;
    }
    bool first = context->isFirstCall();
    as::Context* current = as::Context::current();
    if (first) {
        current->wait();
    } else {
        current->done();
    }
}

HIDDEN void wait_frame(f32 frame);

// Waits `msec` milliseconds of 60 frames a second.
static void wait_msec(f32 msec) { wait_frame(msec * 60.0f / 1000.0f); }

static u32 get_tick_count() {
    as::Context::current()->done();
    return sys::g_Counter;
}

static f32 get_base_frame_count() {
    as::Context::current()->done();
    return sys::time::g_TimeManager->m_Timers[BASE_TIMER].m_Rate;
}

static f32 get_base_msec_count() {
    as::Context::current()->done();
    return sys::time::g_TimeManager->m_Timers[BASE_TIMER].m_Rate * (1000.0f / 60.0f);
}

static f32 get_field_frame_count() {
    as::Context::current()->done();
    if (as::Context::running()->m_Timer == nullptr) {
        return sys::time::g_TimeManager->m_Timers[FIELD_TIMER].m_Rate;
    }
    return GetFrameRate(as::Context::running());
}

static f32 get_field_msec_count() {
    as::Context::current()->done();
    if (as::Context::running()->m_Timer == nullptr) {
        return sys::time::g_TimeManager->m_Timers[FIELD_TIMER].m_Rate * (1000.0f / 60.0f);
    }
    return GetFrameRate(as::Context::running()) * (1000.0f / 60.0f);
}

static f32 get_battle_frame_count() {
    as::Context::current()->done();
    if (as::Context::running()->m_Timer == nullptr) {
        return sys::time::g_TimeManager->m_Timers[BATTLE_TIMER].m_Rate;
    }
    return GetFrameRate(as::Context::running());
}

static f32 get_battle_msec_count() {
    as::Context::current()->done();
    if (as::Context::running()->m_Timer == nullptr) {
        return sys::time::g_TimeManager->m_Timers[BATTLE_TIMER].m_Rate * (1000.0f / 60.0f);
    }
    return GetFrameRate(as::Context::running()) * (1000.0f / 60.0f);
}

static f32 get_frame_count() {
    as::Context::current()->done();
    return GetFrameRate(as::Context::running());
}

static f32 get_msec_count() {
    as::Context::current()->done();
    return GetFrameRate(as::Context::running()) * (1000.0f / 60.0f);
}

// The debug output natives print nothing in the release build.
static void put_msg(const as::string& str) {}

static void put_val(s32 val) {}

static void put_val(u32 val) {}

static void put_val(u64 val) {}

static void put_val(f32 val) {}

static void put_val(bool val) {}

static void put_val(const as::string& val) {}

// The buffers of the formatting natives (0x710251e328): one conversion of the format at a time
// (then sprint's result), the format with every conversion turned into %s, and the converted
// arguments.
static char s_FormatSpec[0x100];
static char s_Format[0x100];
static char s_FormatArgs[10][0x100];

// Converts the arguments the conversions of `fmt` name (strings the script passes, read back
// with sscanf) into `args`, and writes the format that prints them into `format`
// (0x7100317410; not decompiled yet).
const char* FormatArgs(char* spec, char* format, char (*args)[0x100], const as::string& fmt,
                       const as::string& p0, const as::string& p1, const as::string& p2,
                       const as::string& p3, const as::string& p4, const as::string& p5,
                       const as::string& p6, const as::string& p7, const as::string& p8,
                       const as::string& p9);

static void print(const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
}

static s32 sprint(as::string& str, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    s32 length = sprintf(s_FormatSpec, s_Format, s_FormatArgs[0], s_FormatArgs[1], s_FormatArgs[2], s_FormatArgs[3],
                         s_FormatArgs[4], s_FormatArgs[5], s_FormatArgs[6], s_FormatArgs[7], s_FormatArgs[8],
                         s_FormatArgs[9]);
    str = s_FormatSpec;
    return length;
}

static void warning(bool exp, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    if (!exp) {
        FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    }
}

static void assert(bool exp) {}

static void assertmsg(bool exp, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    if (!exp) {
        FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    }
}

static as::Variable& lw(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no];
}

static s32& lw_int(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refInt();
}

static u32& lw_hex(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refHex();
}

static f32& lw_float(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refFloat();
}

static as::string& lw_string(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refString();
}

static void lw_string_set(s32 no, const as::string& str) {
    as::Context::current()->done();
    as::Context::current()->m_LocalWork[no].refString() = str;
}

static bool& lw_bool(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refBool();
}

static CScriptAny* lw_any(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refAny();
}

static as::Variable& slw(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no];
}

static s32& slw_int(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refInt();
}

static u32& slw_hex(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refHex();
}

static f32& slw_float(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refFloat();
}

static as::string& slw_string(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refString();
}

static void slw_string_set(s32 no, const as::string& str) {
    as::Context::current()->done();
    as::Context::current()->m_Script.get()->m_SharedWork[no].refString() = str;
}

static bool& slw_bool(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refBool();
}

static void stop(as::ContextHandle handle) {
    as::g_Manager->stopContext(handle, true);
    as::Context::current()->done();
}

static void pause(as::ContextHandle handle) {
    as::Context* context = handle.operator->();
    if (context->m_State == as::Context::STATE_RUNNING) {
        context->m_PauseCount++;
    }
    as::Context::current()->done();
}

static void resume(as::ContextHandle handle) {
    as::Context* context = handle.operator->();
    if (context->m_State == as::Context::STATE_RUNNING && context->m_PauseCount != 0) {
        context->m_PauseCount--;
    }
    as::Context::current()->done();
}

static void stop_with_all_child(as::ContextHandle handle) {
    as::g_Manager->stopContextTree(handle, true);
    as::Context::current()->done();
}

static void stop_my_all_child() {
    as::g_Manager->stopChildren(as::ContextHandle(as::Context::current()), true);
    as::Context::current()->done();
}

static void wait(as::ContextHandle handle) {
    as::Context* context = handle.get();
    bool running = context != nullptr && context->m_State == as::Context::STATE_RUNNING;
    as::Context* current = as::Context::current();
    if (running) {
        current->wait();
    } else {
        current->done();
    }
}

static bool busy(as::ContextHandle handle) {
    as::Context* context = handle.get();
    bool running = context != nullptr && context->m_State == as::Context::STATE_RUNNING;
    as::Context::current()->done();
    return running;
}

static void clear_my_parent() {
    as::Context::running()->m_Parent.reset();
    as::Context::current()->done();
}

static void clear_parent(as::ContextHandle handle) {
    as::Context* context = handle.get();
    if (context != nullptr && context->m_Parent.get() != nullptr) {
        context->m_Parent.reset();
    }
    as::Context::current()->done();
}

// The script of the function the calling context runs.
static as::Script* CallerScript(as::Manager* manager) {
    return static_cast<as::Script*>(manager->getRunningContext()->m_Module->GetCustomPointer());
}

// Whether a function `void func(void)` exists: in the calling function's script first, then in
// every loaded script.
static bool search_function(const as::string& func) {
    const char* name = as::Context::running()->m_ScriptContext->GetFunction()->GetModuleName();
    as::ScriptHandle script = as::g_Manager->findScript(name);
    char decl[256];
    sprintf(decl, "void %s(void)", func.c_str());
    if (script.get() != nullptr) {
        as::Manager* manager = as::g_Manager;
        as::Script* caller = CallerScript(manager);
        if (manager->findFunction(script.get(), decl, caller, false) != nullptr) {
            return true;
        }
    }
    for (as::Script* s = as::ScriptHandle(as::g_Manager->m_Scripts).get(); s != nullptr;
         s = s->m_Next) {
        if (as::g_Manager->findFunction(as::ScriptHandle(s).get(), decl, nullptr, false) != nullptr) {
            return true;
        }
    }
    return false;
}

// A context started by run() or post_run() takes over the starting context's characters, its
// inherited values and its local work variables, and becomes its child.
static void InheritContext(as::ContextHandle& handle) {
    as::Context* parent = as::Context::running();
    as::Context* child = handle.operator->();
    child->m_Gmap = parent->m_Gmap;
    child->m_Player = parent->m_Player;
    child->m_Npc = parent->m_Npc;
    child->m_Party = parent->m_Party;
    child->m_Mobj = parent->m_Mobj;
    child->m_Item = parent->m_Item;
    child->m_BattleUnitId = parent->m_BattleUnitId;
    child->m_InheritWork[0].setVariable(parent->m_InheritWork[0]);
    child->m_InheritWork[1].setVariable(parent->m_InheritWork[1]);
    child->m_InheritData = parent->m_InheritData;
    handle.get()->m_LocalWork[0].setVariable(as::Context::current()->m_LocalWork[0]);
    handle.get()->m_LocalWork[1].setVariable(as::Context::current()->m_LocalWork[1]);
    handle.get()->m_LocalWork[2].setVariable(as::Context::current()->m_LocalWork[2]);
    handle.get()->m_LocalWork[3].setVariable(as::Context::current()->m_LocalWork[3]);
    handle.get()->m_LocalWork[4].setVariable(as::Context::current()->m_LocalWork[4]);
    handle.get()->m_LocalWork[5].setVariable(as::Context::current()->m_LocalWork[5]);
    handle.get()->m_LocalWork[6].setVariable(as::Context::current()->m_LocalWork[6]);
    handle.get()->m_LocalWork[7].setVariable(as::Context::current()->m_LocalWork[7]);
    handle.get()->m_LocalWork[8].setVariable(as::Context::current()->m_LocalWork[8]);
    handle.get()->m_LocalWork[9].setVariable(as::Context::current()->m_LocalWork[9]);
    handle.get()->m_LocalWork[10].setVariable(as::Context::current()->m_LocalWork[10]);
    handle.get()->m_LocalWork[11].setVariable(as::Context::current()->m_LocalWork[11]);
    handle.get()->m_LocalWork[12].setVariable(as::Context::current()->m_LocalWork[12]);
    handle.get()->m_LocalWork[13].setVariable(as::Context::current()->m_LocalWork[13]);
    handle.get()->m_LocalWork[14].setVariable(as::Context::current()->m_LocalWork[14]);
    handle.get()->m_LocalWork[15].setVariable(as::Context::current()->m_LocalWork[15]);
    handle.get()->m_Parent = as::ContextHandle(as::Context::current());
    handle->m_Flags |= as::Context::FLAG_CHILD;
    handle->m_Flags |= as::Context::FLAG_INHERITED;
}

static as::ContextHandle run(const as::ScriptHandle& script, const as::string& func) {
    as::ScriptHandle target(script.get());
    as::ContextHandle handle;
    char decl[256];
    sprintf(decl, "void %s(void)", func.c_str());
    as::Manager* manager = as::g_Manager;
    as::Script* caller = CallerScript(manager);
    if (manager->findFunction(target.get(), decl, caller, false) == nullptr) {
        // Not in that script: the one the calling function belongs to.
        const char* name = as::Context::running()->m_ScriptContext->GetFunction()->GetModuleName();
        target = as::g_Manager->findScript(name);
    }
    if (as::Script* s = target.get()) {
        handle = as::g_Manager->createContext(s->m_Name, target, decl,
                                              as::Context::running()->m_Priority,
                                              as::Context::running()->m_RunCtrl, 2);
        if (handle.get() != nullptr) {
            InheritContext(handle);
        }
    }
    as::Context::current()->done();
    return handle;
}

HIDDEN as::ContextHandle run(const as::ScriptHandle& script, const as::string& func, CScriptAny* arg);

HIDDEN as::ContextHandle run(const CScriptAny& classObj, const as::string& func);

HIDDEN as::ContextHandle run(const as::string& func);

HIDDEN as::ContextHandle run(const as::string& func, CScriptAny* arg);

HIDDEN as::ContextHandle post_run(const CScriptAny& classObj, const as::string& func);

HIDDEN as::ContextHandle post_run(const as::string& func);

HIDDEN as::ContextHandle post_run(const as::string& func, CScriptAny* arg);

HIDDEN as::ContextHandle run_brother(const CScriptAny& classObj, const as::string& func);

HIDDEN as::ContextHandle run_brother(const as::string& func);

HIDDEN as::ContextHandle run_brother(const as::string& func, CScriptAny* arg);

HIDDEN as::ContextHandle post_run_brother(const as::string& func);

HIDDEN as::ContextHandle post_run_brother(const as::string& func, CScriptAny* arg);

// Sets the function the context runs when it is stopped; the first one set stays.
static void exit(const as::string& func) {
    char decl[256];
    sprintf(decl, "void %s(void)", func.c_str());
    char* exitFunc = as::Context::current()->m_ExitFunc;
    if (exitFunc[0] == '\0') {
        strcpy(exitFunc, decl);
    }
    as::Context::current()->done();
}

static void exit(const as::string& func, CScriptAny* arg) {
    char decl[256];
    sprintf(decl, "void %s(any@ arg)", func.c_str());
    as::Context* context = as::Context::current();
    if (context->m_ExitFunc[0] == '\0') {
        strcpy(context->m_ExitFunc, decl);
        context->m_ExitArg.setAny(*arg);
    }
    arg->Release();
    as::Context::current()->done();
}

static void exit_on() {
    as::Context::running()->m_Flags |= as::Context::FLAG_EXIT;
    as::Context::current()->done();
}

static void exit_off() {
    as::Context::current()->m_Flags &= ~as::Context::FLAG_EXIT;
    as::Context::current()->done();
}

static void inline_start(as::ContextHandle& handle) {
    as::Context::current()->done();
}

static void inline_start(as::Variable& handle) {
    as::Context::current()->done();
}

static void inline_start() {
    as::Context::current()->done();
}

static void inline_end() {
    as::Context::current()->abort();
}

static void shared_inline_start(as::ContextHandle& handle) {
    as::Context::current()->done();
}

static void shared_inline_start(as::Variable& handle) {
    as::Context::current()->done();
}

static void shared_inline_start() {
    as::Context::current()->done();
}

static void shared_inline_end() {
    as::Context::current()->abort();
}

static void brother_start(as::ContextHandle& handle) {
    as::Context::current()->done();
}

static void brother_start(as::Variable& handle) {
    as::Context::current()->done();
}

static void brother_start() {
    as::Context::current()->done();
}

static void brother_end() {
    as::Context::current()->abort();
}

static void shared_brother_start(as::ContextHandle& handle) {
    as::Context::current()->done();
}

static void shared_brother_start(as::Variable& handle) {
    as::Context::current()->done();
}

static void shared_brother_start() {
    as::Context::current()->done();
}

static void shared_brother_end() {
    as::Context::current()->abort();
}

static void exit_start() {
    as::Context::current()->done();
}

static void exit_end() {
    as::Context::current()->abort();
}

static s32 run_ctrl(s32 flg) {
    s32 old = as::Context::current()->m_RunCtrl;
    as::Context* context = as::Context::current();
    if ((context->m_Flags & as::Context::FLAG_FIXED_RUN_CTRL) == 0) {
        context->m_RunCtrl = flg;
    }
    as::Context::current()->done();
    return old;
}

static void update_run_ctrl() {
    as::Context::current()->m_FrameRunCtrl = as::g_Manager->m_FrameRunCtrl;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

static void fixed_run_ctrl() {
    as::Context::current()->m_Flags |= as::Context::FLAG_FIXED_RUN_CTRL;
    as::Context::current()->done();
}

static void start_timer(f32 msec) {
    as::Context::current()->m_TimerWork.setFloat(msec);
    as::Context::current()->done();
}

static bool wait_timer() {
    f32 rate = GetFrameRate(as::Context::running());
    as::Context::current()->m_TimerWork.refFloat() -= rate * (1000.0f / 60.0f);
    f32 left = as::Context::current()->m_TimerWork.getFloat();
    as::Context::current()->end(left <= 0.0f ? as::NATIVE_DONE : as::NATIVE_SUSPEND);
    return !(left <= 0.0f);
}

// Building scripts on their own thread can only be switched while no build runs; the natives
// wait until then.
static void enable_thread_build() {
    as::Manager* manager = as::g_Manager;
    bool ok = true;
    if (!manager->m_ThreadBuild) {
        if (manager->m_Building) {
            ok = false;
        } else {
            manager->m_ThreadBuild = true;
        }
    }
    as::Context* context = as::Context::current();
    if (ok) {
        context->done();
    } else {
        context->wait();
    }
}

static void disable_thread_build() {
    as::Manager* manager = as::g_Manager;
    bool ok = true;
    if (manager->m_ThreadBuild) {
        if (manager->m_Building) {
            ok = false;
        } else {
            manager->m_ThreadBuild = false;
        }
    }
    as::Context* context = as::Context::current();
    if (ok) {
        context->done();
    } else {
        context->wait();
    }
}

static void set_skip_counter(u32 mask, u32 counter) {
    as::Context::running()->m_SkipMask = mask;
    as::Context::current()->m_SkipCounter = counter;
    as::Context::current()->done();
}

static bool is_system_flag_menu() {
    as::Context::current()->done();
    return (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0;
}

static bool is_system_flag_itemget() {
    as::Context::current()->done();
    return (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_ITEMGET) != 0;
}

static s64 get_current_tick() {
    s64 tick = as::g_Proxy->GetTick();
    as::Context::current()->done();
    return tick;
}

static s32 convert_tick_to_msec(s64 tick) {
    s32 msec = as::g_Proxy->GetMilliSeconds(tick);
    as::Context::current()->done();
    return msec;
}

static void enable_multi_thread() {
    as::Context::current()->m_Flags |= as::Context::FLAG_MULTI_THREAD;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

static void disable_multi_thread() {
    as::Context::current()->m_Flags &= ~as::Context::FLAG_MULTI_THREAD;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

static void enable_line_debug() {
    as::Context::current()->m_Flags |= as::Context::FLAG_LINE_DEBUG;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

static void disable_line_debug() {
    as::Context::current()->m_Flags &= ~as::Context::FLAG_LINE_DEBUG;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// The script passes its variable by reference (`halt(bool& value)`), which AngelScript hands over
// as a pointer: the native only tests that one was given, so the script stays here for good.
static void halt(bool* value) {
    as::Context* context = as::Context::current();
    if (value != nullptr) {
        context->wait();
    } else {
        context->done();
    }
}

static void halt(s32* value) {
    as::Context* context = as::Context::current();
    if (value != nullptr) {
        context->wait();
    } else {
        context->done();
    }
}

static void global_search_on() {
    as::Manager* manager = as::g_Manager;
    as::Context* context = manager->getCurrentContext();
    for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
        script->m_SearchChanged = true;
    }
    manager->setGlobalSearch(context->m_Script.get(), true);
    as::Context::current()->done();
}

static void global_search_off() {
    as::Manager* manager = as::g_Manager;
    as::Context* context = manager->getCurrentContext();
    for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
        script->m_SearchChanged = true;
    }
    manager->setGlobalSearch(context->m_Script.get(), false);
    as::Context::current()->done();
}

// The script API.
static as::RegisterGlobalFunction s_next_frame("", asFUNCTION(next_frame), "void next_frame()");
static as::RegisterGlobalFunction s_wait_frame("", asFUNCTION(wait_frame), "void wait_frame(as_f32 frame)");
static as::RegisterGlobalFunction s_wait_msec("", asFUNCTION(wait_msec), "void wait_msec(as_f32 msec)");
static as::RegisterGlobalFunction s_get_tick_count("", asFUNCTION(get_tick_count), "as_u32 get_tick_count()");
static as::RegisterGlobalFunction s_get_base_frame_count("", asFUNCTION(get_base_frame_count), "f32 get_base_frame_count(void)");
static as::RegisterGlobalFunction s_get_base_msec_count("", asFUNCTION(get_base_msec_count), "f32 get_base_msec_count(void)");
static as::RegisterGlobalFunction s_get_field_frame_count("", asFUNCTION(get_field_frame_count), "f32 get_field_frame_count(void)");
static as::RegisterGlobalFunction s_get_field_msec_count("", asFUNCTION(get_field_msec_count), "f32 get_field_msec_count(void)");
static as::RegisterGlobalFunction s_get_battle_frame_count("", asFUNCTION(get_battle_frame_count), "f32 get_battle_frame_count(void)");
static as::RegisterGlobalFunction s_get_battle_msec_count("", asFUNCTION(get_battle_msec_count), "f32 get_battle_msec_count(void)");
static as::RegisterGlobalFunction s_get_frame_count("", asFUNCTION(get_frame_count), "f32 get_frame_count(void)");
static as::RegisterGlobalFunction s_get_msec_count("", asFUNCTION(get_msec_count), "f32 get_msec_count(void)");
static as::RegisterGlobalFunction s_put_msg("", asFUNCTION(put_msg), "void put_msg(const string& str)");
static as::RegisterGlobalFunction s_put_val("", asFUNCTIONPR(put_val, (s32), void), "void put_val(int val)");
static as::RegisterGlobalFunction s_put_val2("", asFUNCTIONPR(put_val, (u32), void), "void put_val(as_u32 val)");
static as::RegisterGlobalFunction s_put_val3("", asFUNCTIONPR(put_val, (u64), void), "void put_val(as_u64 val)");
static as::RegisterGlobalFunction s_put_val4("", asFUNCTIONPR(put_val, (f32), void), "void put_val(as_f32 val)");
static as::RegisterGlobalFunction s_put_val5("", asFUNCTIONPR(put_val, (bool), void), "void put_val(bool val)");
static as::RegisterGlobalFunction s_put_val6("", asFUNCTIONPR(put_val, (const as::string&), void), "void put_val(const string& val)");
static as::RegisterGlobalFunction s_print("", asFUNCTION(print), "void print(const string& fmt, string p0=\"0\",string p1=\"0\",string p2=\"0\",string p3=\"0\",string p4=\"0\",string p5=\"0\",string p6=\"0\",string p7=\"0\",string p8=\"0\",string p9=\"0\")");
static as::RegisterGlobalFunction s_sprint("", asFUNCTION(sprint), "int sprint(string& str, const string& fmt, string p0=\"0\",string p1=\"0\",string p2=\"0\",string p3=\"0\",string p4=\"0\",string p5=\"0\",string p6=\"0\",string p7=\"0\",string p8=\"0\",string p9=\"0\")");
static as::RegisterGlobalFunction s_warning("", asFUNCTION(warning), "void warning(bool exp, const string& fmt, string p0=\"0\",string p1=\"0\",string p2=\"0\",string p3=\"0\",string p4=\"0\",string p5=\"0\",string p6=\"0\",string p7=\"0\",string p8=\"0\",string p9=\"0\")");
static as::RegisterGlobalFunction s_assert("", asFUNCTION(assert), "void assert(bool exp)");
static as::RegisterGlobalFunction s_assertmsg("", asFUNCTION(assertmsg), "void assertmsg(bool exp, const string& fmt, string p0=\"0\",string p1=\"0\",string p2=\"0\",string p3=\"0\",string p4=\"0\",string p5=\"0\",string p6=\"0\",string p7=\"0\",string p8=\"0\",string p9=\"0\")");
static as::RegisterGlobalFunction s_lw("", asFUNCTION(lw), "as::Variable& lw(int no)");
static as::RegisterGlobalFunction s_lw_int("", asFUNCTION(lw_int), "int& lw_int(int no)");
static as::RegisterGlobalFunction s_lw_hex("", asFUNCTION(lw_hex), "as_u32& lw_hex(int no)");
static as::RegisterGlobalFunction s_lw_float("", asFUNCTION(lw_float), "as_f32& lw_float(int no)");
static as::RegisterGlobalFunction s_lw_string("", asFUNCTION(lw_string), "string& lw_string(int no)");
static as::RegisterGlobalFunction s_lw_string_set("", asFUNCTION(lw_string_set), "void lw_string_set(int no, const string& str)");
static as::RegisterGlobalFunction s_lw_bool("", asFUNCTION(lw_bool), "bool& lw_bool(int no)");
static as::RegisterGlobalFunction s_lw_any("", asFUNCTION(lw_any), "any@ lw_any(int no)");
static as::RegisterGlobalFunction s_slw("", asFUNCTION(slw), "as::Variable& slw(int no)");
static as::RegisterGlobalFunction s_slw_int("", asFUNCTION(slw_int), "int& slw_int(int no)");
static as::RegisterGlobalFunction s_slw_hex("", asFUNCTION(slw_hex), "as_u32& slw_hex(int no)");
static as::RegisterGlobalFunction s_slw_float("", asFUNCTION(slw_float), "as_f32& slw_float(int no)");
static as::RegisterGlobalFunction s_slw_string("", asFUNCTION(slw_string), "string& slw_string(int no)");
static as::RegisterGlobalFunction s_slw_string_set("", asFUNCTION(slw_string_set), "void slw_string_set(int no, const string& str)");
static as::RegisterGlobalFunction s_slw_bool("", asFUNCTION(slw_bool), "bool& slw_bool(int no)");
static as::RegisterGlobalFunction s_stop("", asFUNCTION(stop), "void stop(as::ContextHandle handle)");
static as::RegisterGlobalFunction s_pause("", asFUNCTION(pause), "void pause(as::ContextHandle handle)");
static as::RegisterGlobalFunction s_resume("", asFUNCTION(resume), "void resume(as::ContextHandle handle)");
static as::RegisterGlobalFunction s_stop_with_all_child("", asFUNCTION(stop_with_all_child), "void stop_with_all_child(as::ContextHandle handle)");
static as::RegisterGlobalFunction s_stop_my_all_child("", asFUNCTION(stop_my_all_child), "void stop_my_all_child()");
static as::RegisterGlobalFunction s_wait("", asFUNCTION(wait), "void wait(as::ContextHandle handle)");
static as::RegisterGlobalFunction s_busy("", asFUNCTION(busy), "bool busy(as::ContextHandle handle)");
static as::RegisterGlobalFunction s_clear_my_parent("", asFUNCTION(clear_my_parent), "void clear_my_parent()");
static as::RegisterGlobalFunction s_clear_parent("", asFUNCTION(clear_parent), "void clear_parent(as::ContextHandle handle)");
static as::RegisterGlobalFunction s_search_function("", asFUNCTION(search_function), "bool search_function(const string& func)");
static as::RegisterGlobalFunction s_run("", asFUNCTIONPR(run, (const as::ScriptHandle&, const as::string&), as::ContextHandle), "as::ContextHandle run(const as::ScriptHandle& script, const string& func)");
static as::RegisterGlobalFunction s_run2("", asFUNCTIONPR(run, (const as::ScriptHandle&, const as::string&, CScriptAny*), as::ContextHandle), "as::ContextHandle run(const as::ScriptHandle& script, const string& func, any@ arg)");
static as::RegisterGlobalFunction s_run3("", asFUNCTIONPR(run, (const CScriptAny&, const as::string&), as::ContextHandle), "as::ContextHandle run(const any& class_obj, const string& func)");
static as::RegisterGlobalFunction s_run4("", asFUNCTIONPR(run, (const as::string&), as::ContextHandle), "as::ContextHandle run(const string& func)");
static as::RegisterGlobalFunction s_run5("", asFUNCTIONPR(run, (const as::string&, CScriptAny*), as::ContextHandle), "as::ContextHandle run(const string& func, any@ arg)");
static as::RegisterGlobalFunction s_post_run("", asFUNCTIONPR(post_run, (const CScriptAny&, const as::string&), as::ContextHandle), "as::ContextHandle post_run(const any& class_obj, const string& func)");
static as::RegisterGlobalFunction s_post_run2("", asFUNCTIONPR(post_run, (const as::string&), as::ContextHandle), "as::ContextHandle post_run(const string& func)");
static as::RegisterGlobalFunction s_post_run3("", asFUNCTIONPR(post_run, (const as::string&, CScriptAny*), as::ContextHandle), "as::ContextHandle post_run(const string& func, any@ arg)");
static as::RegisterGlobalFunction s_run_brother("", asFUNCTIONPR(run_brother, (const CScriptAny&, const as::string&), as::ContextHandle), "as::ContextHandle run_brother(const any& class_obj, const string& func)");
static as::RegisterGlobalFunction s_run_brother2("", asFUNCTIONPR(run_brother, (const as::string&), as::ContextHandle), "as::ContextHandle run_brother(const string& func)");
static as::RegisterGlobalFunction s_run_brother3("", asFUNCTIONPR(run_brother, (const as::string&, CScriptAny*), as::ContextHandle), "as::ContextHandle run_brother(const string& func, any@ arg)");
static as::RegisterGlobalFunction s_post_run_brother("", asFUNCTIONPR(post_run_brother, (const as::string&), as::ContextHandle), "as::ContextHandle post_run_brother(const string& func)");
static as::RegisterGlobalFunction s_post_run_brother2("", asFUNCTIONPR(post_run_brother, (const as::string&, CScriptAny*), as::ContextHandle), "as::ContextHandle post_run_brother(const string& func, any@ arg)");
static as::RegisterGlobalFunction s_exit("", asFUNCTIONPR(exit, (const as::string&), void), "void exit(const string& func)");
static as::RegisterGlobalFunction s_exit2("", asFUNCTIONPR(exit, (const as::string&, CScriptAny*), void), "void exit(const string& func, any@ arg)");
static as::RegisterGlobalFunction s_exit_on("", asFUNCTION(exit_on), "void exit_on(void)");
static as::RegisterGlobalFunction s_exit_off("", asFUNCTION(exit_off), "void exit_off(void)");
static as::RegisterGlobalFunction s_inline_start("", asFUNCTIONPR(inline_start, (as::ContextHandle&), void), "void inline_start(as::ContextHandle& handle)");
static as::RegisterGlobalFunction s_inline_start2("", asFUNCTIONPR(inline_start, (as::Variable&), void), "void inline_start(as::Variable& handle)");
static as::RegisterGlobalFunction s_inline_start3("", asFUNCTIONPR(inline_start, (), void), "void inline_start(void)");
static as::RegisterGlobalFunction s_inline_end("", asFUNCTION(inline_end), "void inline_end(void)");
static as::RegisterGlobalFunction s_shared_inline_start("", asFUNCTIONPR(shared_inline_start, (as::ContextHandle&), void), "void shared_inline_start(as::ContextHandle& handle)");
static as::RegisterGlobalFunction s_shared_inline_start2("", asFUNCTIONPR(shared_inline_start, (as::Variable&), void), "void shared_inline_start(as::Variable& handle)");
static as::RegisterGlobalFunction s_shared_inline_start3("", asFUNCTIONPR(shared_inline_start, (), void), "void shared_inline_start(void)");
static as::RegisterGlobalFunction s_shared_inline_end("", asFUNCTION(shared_inline_end), "void shared_inline_end(void)");
static as::RegisterGlobalFunction s_brother_start("", asFUNCTIONPR(brother_start, (as::ContextHandle&), void), "void brother_start(as::ContextHandle& handle)");
static as::RegisterGlobalFunction s_brother_start2("", asFUNCTIONPR(brother_start, (as::Variable&), void), "void brother_start(as::Variable& handle)");
static as::RegisterGlobalFunction s_brother_start3("", asFUNCTIONPR(brother_start, (), void), "void brother_start(void)");
static as::RegisterGlobalFunction s_brother_end("", asFUNCTION(brother_end), "void brother_end(void)");
static as::RegisterGlobalFunction s_shared_brother_start("", asFUNCTIONPR(shared_brother_start, (as::ContextHandle&), void), "void shared_brother_start(as::ContextHandle& handle)");
static as::RegisterGlobalFunction s_shared_brother_start2("", asFUNCTIONPR(shared_brother_start, (as::Variable&), void), "void shared_brother_start(as::Variable& handle)");
static as::RegisterGlobalFunction s_shared_brother_start3("", asFUNCTIONPR(shared_brother_start, (), void), "void shared_brother_start(void)");
static as::RegisterGlobalFunction s_shared_brother_end("", asFUNCTION(shared_brother_end), "void shared_brother_end(void)");
static as::RegisterGlobalFunction s_exit_start("", asFUNCTION(exit_start), "void exit_start(void)");
static as::RegisterGlobalFunction s_exit_end("", asFUNCTION(exit_end), "void exit_end(void)");
static as::RegisterGlobalFunction s_run_ctrl("", asFUNCTION(run_ctrl), "int run_ctrl(int flg)");
static as::RegisterGlobalFunction s_update_run_ctrl("", asFUNCTION(update_run_ctrl), "void update_run_ctrl()");
static as::RegisterGlobalFunction s_fixed_run_ctrl("", asFUNCTION(fixed_run_ctrl), "void fixed_run_ctrl()");
static as::RegisterGlobalFunction s_start_timer("", asFUNCTION(start_timer), "void start_timer(as_f32 msec)");
static as::RegisterGlobalFunction s_wait_timer("", asFUNCTION(wait_timer), "bool wait_timer()");
static as::RegisterGlobalFunction s_enable_thread_build("", asFUNCTION(enable_thread_build), "void enable_thread_build()");
static as::RegisterGlobalFunction s_disable_thread_build("", asFUNCTION(disable_thread_build), "void disable_thread_build()");
static as::RegisterGlobalFunction s_set_skip_counter("", asFUNCTION(set_skip_counter), "void set_skip_counter(as_u32 mask, as_u32 counter)");
static as::RegisterGlobalFunction s_is_system_flag_menu("", asFUNCTION(is_system_flag_menu), "bool is_system_flag_menu()");
static as::RegisterGlobalFunction s_is_system_flag_itemget("", asFUNCTION(is_system_flag_itemget), "bool is_system_flag_itemget()");
static as::RegisterGlobalFunction s_get_current_tick("", asFUNCTION(get_current_tick), "as_s64 get_current_tick()");
static as::RegisterGlobalFunction s_convert_tick_to_msec("", asFUNCTION(convert_tick_to_msec), "as_s32 convert_tick_to_msec(as_s64 tick)");
static as::RegisterGlobalFunction s_enable_multi_thread("", asFUNCTION(enable_multi_thread), "void enable_multi_thread()");
static as::RegisterGlobalFunction s_disable_multi_thread("", asFUNCTION(disable_multi_thread), "void disable_multi_thread()");
static as::RegisterGlobalFunction s_enable_line_debug("", asFUNCTION(enable_line_debug), "void enable_line_debug()");
static as::RegisterGlobalFunction s_disable_line_debug("", asFUNCTION(disable_line_debug), "void disable_line_debug()");
static as::RegisterGlobalFunction s_halt("", asFUNCTIONPR(halt, (bool*), void), "void halt(bool& value)");
static as::RegisterGlobalFunction s_halt2("", asFUNCTIONPR(halt, (s32*), void), "void halt(int& value)");
static as::RegisterGlobalFunction s_global_search_on("", asFUNCTION(global_search_on), "void global_search_on()");
static as::RegisterGlobalFunction s_global_search_off("", asFUNCTION(global_search_off), "void global_search_off()");
