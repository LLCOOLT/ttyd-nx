// The script's global namespace: frame waits, local work variables, script threads (run, wait,
// exit), timers and system queries.

#include <stdio.h>
#include <string.h>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "script/format.h"
#include "script/game.h"
#include "sys/system.h"
#include "sys/time/manager.h"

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

// What wait_frame keeps in m_NativeWork2 between calls: whether the timer ran on the last call
// (WAIT_RUNNING) or stood still (WAIT_STOPPED), and whether that call was the first.
static const s32 WAIT_STOPPED = 1;
static const s32 WAIT_RUNNING = 2;
static const s32 WAIT_STATE_MASK = 3;
static const s32 WAIT_FIRST = 4;

// Waits `frame` frames of the context's timer; the frames left are kept in m_NativeWork. A timer
// that stops right after the first call restarts the wait.
// 0x7100316200
static void wait_frame(f32 frame) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setFloat(frame);
        as::Context::current()->m_NativeWork2.setInt(0);
    }
    f32 rate = GetFrameRate(as::Context::current());
    s32 state = rate > 0.0f ? WAIT_RUNNING : WAIT_STOPPED;
    s32 lastState = as::Context::current()->m_NativeWork2.getInt();
    s32 lastFlags = as::Context::current()->m_NativeWork2.getInt();
    s32 first = as::Context::current()->isFirstCall() ? WAIT_FIRST : 0;
    as::Context::current()->m_NativeWork2.setInt(first | state);
    s32 lastRun = lastState & WAIT_STATE_MASK;
    if ((lastFlags & WAIT_FIRST) != 0 && lastRun == WAIT_RUNNING &&
        !(rate > 0.0f)) {
        as::Context::current()->m_NativeWork.setFloat(frame);
    }
    f32 waiting = as::Context::current()->m_NativeWork.getFloat();
    as::Context* context = as::Context::current();
    if (waiting <= 0.0f) {
        context->done();
        return;
    }
    f32 step = GetFrameRate(context);
    as::Variable& left = as::Context::current()->m_NativeWork;
    left.setFloat(left.refFloat() - step);
    f32 remaining = as::Context::current()->m_NativeWork.getFloat();
    bool finished = remaining <= 0.0f && lastRun == WAIT_STOPPED;
    context = as::Context::current();
    if (finished) {
        context->done();
        return;
    }
    context->wait();
}

// Waits `msec` milliseconds of 60 frames a second.
static void wait_msec(f32 msec) { wait_frame(msec * 60.0f / 1000.0f); }

// The number of frames since the game started.
static u32 get_tick_count() {
    as::Context::current()->done();
    return sys::g_Counter;
}

// How much time this frame stands for, in frames of a sixtieth of a second.
static f32 get_base_frame_count() {
    as::Context::current()->done();
    return sys::time::g_TimeManager->m_Timers[BASE_TIMER].m_Rate;
}

// How much time this frame stands for, in milliseconds.
static f32 get_base_msec_count() {
    as::Context::current()->done();
    return sys::time::g_TimeManager->m_Timers[BASE_TIMER].m_Rate * (1000.0f / 60.0f);
}

// How much time passes on the field in this frame, in frames. A script with a clock of its own gets
// that one.
static f32 get_field_frame_count() {
    as::Context::current()->done();
    if (as::Context::running()->m_Timer == nullptr) {
        return sys::time::g_TimeManager->m_Timers[FIELD_TIMER].m_Rate;
    }
    return GetFrameRate(as::Context::running());
}

// How much time passes on the field in this frame, in milliseconds. A script with a clock of its
// own gets that one.
static f32 get_field_msec_count() {
    as::Context::current()->done();
    if (as::Context::running()->m_Timer == nullptr) {
        return sys::time::g_TimeManager->m_Timers[FIELD_TIMER].m_Rate * (1000.0f / 60.0f);
    }
    return GetFrameRate(as::Context::running()) * (1000.0f / 60.0f);
}

// How much time passes in battle in this frame, in frames. A script with a clock of its own gets
// that one.
static f32 get_battle_frame_count() {
    as::Context::current()->done();
    if (as::Context::running()->m_Timer == nullptr) {
        return sys::time::g_TimeManager->m_Timers[BATTLE_TIMER].m_Rate;
    }
    return GetFrameRate(as::Context::running());
}

// How much time passes in battle in this frame, in milliseconds. A script with a clock of its own
// gets that one.
static f32 get_battle_msec_count() {
    as::Context::current()->done();
    if (as::Context::running()->m_Timer == nullptr) {
        return sys::time::g_TimeManager->m_Timers[BATTLE_TIMER].m_Rate * (1000.0f / 60.0f);
    }
    return GetFrameRate(as::Context::running()) * (1000.0f / 60.0f);
}

// How much time passes for the script in this frame, in frames.
static f32 get_frame_count() {
    as::Context::current()->done();
    return GetFrameRate(as::Context::running());
}

// How much time passes for the script in this frame, in milliseconds.
static f32 get_msec_count() {
    as::Context::current()->done();
    return GetFrameRate(as::Context::running()) * (1000.0f / 60.0f);
}

// The debug output natives print nothing in the release build.
static void put_msg(const as::string& str) {}

// Does nothing in this version; it was for debug output.
static void put_val(s32 val) {}

// Does nothing in this version; it was for debug output.
static void put_val(u32 val) {}

// Does nothing in this version; it was for debug output.
static void put_val(u64 val) {}

// Does nothing in this version; it was for debug output.
static void put_val(f32 val) {}

// Does nothing in this version; it was for debug output.
static void put_val(bool val) {}

// Does nothing in this version; it was for debug output.
static void put_val(const as::string& val) {}

char s_FormatSpec[0x100];
char s_Format[0x100];
char s_FormatArgs[10][0x100];

// Copies `fmt` into `format` with each conversion replaced by %s, and prints argument n with the
// n-th conversion into args[n]: the argument's text is read back with sscanf as the conversion's
// type first. `spec` holds one conversion at a time.
// 0x7100317620
// Shape from main: c is a byte (and #0xff switch), text++ is the outer loop's one latch, the
// conversion walks its own pointer p (main reads (text + i)[1] with no hoisted text + 1), the
// 'l' checks go through spec + i, and 's' is the first case (main sign-extends n there with no copy).
void FormatArgs(char* spec, char* format, char (*args)[0x100], const as::string& fmt,
                const as::string& p0, const as::string& p1, const as::string& p2,
                const as::string& p3, const as::string& p4, const as::string& p5,
                const as::string& p6, const as::string& p7, const as::string& p8,
                const as::string& p9) {
    static as::string s_Args[10];
    // The values the arguments are read back into.
    static s32 s_Int;
    static u32 s_Hex;
    static u32 s_Unsigned;
    static f32 s_Float;
    static u64 s_LongHex;

    s_Args[0] = p0;
    s_Args[1] = p1;
    s_Args[2] = p2;
    s_Args[3] = p3;
    s_Args[4] = p4;
    s_Args[5] = p5;
    s_Args[6] = p6;
    s_Args[7] = p7;
    s_Args[8] = p8;
    s_Args[9] = p9;

    const char* text = fmt.c_str();
    s32 n = 0;
    for (;;) {
        u8 c = *text;
        if (c == '%') {
            // The conversion: from the % up to its type character.
            s64 i = 0;
            const char* p = text;
            for (;;) {
                spec[i] = c;
                bool converted = true;
                switch (c) {
                case 's':
                    spec[i + 1] = '\0';
                    sprintf(args[n], spec, s_Args[n].c_str());
                    break;
                case 'X':
                case 'x':
                    spec[i + 1] = '\0';
                    sscanf(s_Args[n].c_str(), "%x", &s_Hex);
                    sprintf(args[n], spec, s_Hex);
                    break;
                case 'c':
                case 'd':
                    spec[i + 1] = '\0';
                    sscanf(s_Args[n].c_str(), "%d", &s_Int);
                    sprintf(args[n], spec, s_Int);
                    break;
                case 'u':
                    spec[i + 1] = '\0';
                    sscanf(s_Args[n].c_str(), "%u", &s_Unsigned);
                    sprintf(args[n], spec, s_Unsigned);
                    break;
                case 'f':
                    spec[i + 1] = '\0';
                    sscanf(s_Args[n].c_str(), "%f", &s_Float);
                    sprintf(args[n], spec, s_Float);
                    break;
                case 'l': {
                    // The length modifier is read from `spec`, not from the format (as in main).
                    char* s = spec + i;
                    if (s[1] == 'l') {
                        if (s[2] == 'x') {
                            s[1] = '\0';
                            sscanf(s_Args[n].c_str(), "%llx", &s_LongHex);
                            sprintf(args[n], spec, s_LongHex);
                            break;
                        }
                    } else if (s[1] == 'x') {
                        s[1] = '\0';
                        sscanf(s_Args[n].c_str(), "%lx", &s_Hex);
                        sprintf(args[n], spec, s_Hex);
                        break;
                    }
                    converted = false;
                    break;
                }
                default:
                    converted = false;
                    break;
                }
                if (converted) {
                    break;
                }
                c = *++p;
                i++;
                if (c == '\0') {
                    break;
                }
            }
            text = p;
            n++;
            *format++ = '%';
            *format++ = 's';
        } else if (c == '\0') {
            break;
        } else {
            *format++ = c;
        }
        text++;
    }
    *format = '\0';
}

// Puts a debug message together, but prints nothing in this version.
static void print(const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
}

// Writes a text with up to ten values filled in. `fmt` is written as for the C function printf.
// Returns the length.
static s32 sprint(as::string& str, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    s32 length = sprintf(s_FormatSpec, s_Format, s_FormatArgs[0], s_FormatArgs[1], s_FormatArgs[2], s_FormatArgs[3],
                         s_FormatArgs[4], s_FormatArgs[5], s_FormatArgs[6], s_FormatArgs[7], s_FormatArgs[8],
                         s_FormatArgs[9]);
    str = s_FormatSpec;
    return length;
}

// Puts a warning together when `exp` is false, but prints nothing in this version.
static void warning(bool exp, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    if (!exp) {
        FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    }
}

// Does nothing in this version; it was a check for debugging.
static void assert(bool exp) {}

// Puts a message together when `exp` is false, but prints nothing in this version.
static void assertmsg(bool exp, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    if (!exp) {
        FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    }
}

// Local work variable `no` of the script.
static as::Variable& lw(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no];
}

// Local work variable `no` of the script, as a whole number.
static s32& lw_int(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refInt();
}

// Local work variable `no` of the script, as a number without sign.
static u32& lw_hex(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refHex();
}

// Local work variable `no` of the script, as a number with fractions.
static f32& lw_float(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refFloat();
}

// Local work variable `no` of the script, as a text.
static as::string& lw_string(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refString();
}

// Sets local work variable `no` of the script to a text.
static void lw_string_set(s32 no, const as::string& str) {
    as::Context::current()->done();
    as::Context::current()->m_LocalWork[no].refString() = str;
}

// Local work variable `no` of the script, as true or false.
static bool& lw_bool(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refBool();
}

// Local work variable `no` of the script, as an object of any type.
static CScriptAny* lw_any(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_LocalWork[no].refAny();
}

// Work variable `no` that all functions of the script file share.
static as::Variable& slw(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no];
}

// Work variable `no` that all functions of the script file share, as a whole number.
static s32& slw_int(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refInt();
}

// Work variable `no` that all functions of the script file share, as a number without sign.
static u32& slw_hex(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refHex();
}

// Work variable `no` that all functions of the script file share, as a number with fractions.
static f32& slw_float(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refFloat();
}

// Work variable `no` that all functions of the script file share, as a text.
static as::string& slw_string(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refString();
}

// Sets work variable `no` that all functions of the script file share to a text.
static void slw_string_set(s32 no, const as::string& str) {
    as::Context::current()->done();
    as::Context::current()->m_Script.get()->m_SharedWork[no].refString() = str;
}

// Work variable `no` that all functions of the script file share, as true or false.
static bool& slw_bool(s32 no) {
    as::Context::current()->done();
    return as::Context::current()->m_Script.get()->m_SharedWork[no].refBool();
}

// Stops a running script function.
static void stop(as::ContextHandle handle) {
    as::g_Manager->stopContext(handle, true);
    as::Context::current()->done();
}

// Pauses a running script function. It goes on after as many calls of resume.
static void pause(as::ContextHandle handle) {
    as::Context* context = handle.operator->();
    if (context->m_State == as::Context::STATE_RUNNING) {
        context->m_PauseCount++;
    }
    as::Context::current()->done();
}

// Lets a paused script function go on.
static void resume(as::ContextHandle handle) {
    as::Context* context = handle.operator->();
    if (context->m_State == as::Context::STATE_RUNNING && context->m_PauseCount != 0) {
        context->m_PauseCount--;
    }
    as::Context::current()->done();
}

// Stops a running script function and all that it has started.
static void stop_with_all_child(as::ContextHandle handle) {
    as::g_Manager->stopContextTree(handle, true);
    as::Context::current()->done();
}

// Stops all script functions that this one has started.
static void stop_my_all_child() {
    as::g_Manager->stopChildren(as::ContextHandle(as::Context::current()), true);
    as::Context::current()->done();
}

// Waits until another script function has ended.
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

// Whether a script function is still running.
static bool busy(as::ContextHandle handle) {
    as::Context* context = handle.get();
    bool running = context != nullptr && context->m_State == as::Context::STATE_RUNNING;
    as::Context::current()->done();
    return running;
}

// Cuts the script function loose from the one that started it, so that it goes on when that one is
// stopped. Guess: the effect.
static void clear_my_parent() {
    as::Context::running()->m_Parent.reset();
    as::Context::current()->done();
}

// Cuts a script function loose from the one that started it.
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

// The object `handle` names, as the table's HandlePtr (as::Handle<T>::get() before its cast).
// FAKE: stands in for an untyped accessor of as::Handle (include/as/handle.h is wide): the null
// result typed as HandlePtr keeps main's null test before the m_Parent store. Not static: that
// changes run_brother's register allocation.
inline as::HandlePtr* GetHandlePtr(const as::ContextHandle& handle) {
    if (handle.m_Index == as::HandlePtr::INVALID_INDEX) {
        return nullptr;
    }
    as::HandleEntry& entry = as::g_HandleTable[handle.m_Index];
    if (entry.ptr == nullptr) {
        return nullptr;
    }
    return entry.serial == handle.m_Serial ? entry.ptr : nullptr;
}

// The new context becomes a child of the starting one. Not always_inline like the helpers around
// it: it must be inlined after SetBrother (the order of the temporaries decides run_brother's
// registers), and called by InheritWork's callers rather than by InheritWork.
static inline void SetParent(as::ContextHandle& handle) {
    as::ContextHandle parent(as::Context::current());
    static_cast<as::Context*>(GetHandlePtr(handle))->m_Parent = parent;
}

// The brother forms: stopping the starting context stops the new one too.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static void SetBrother(as::ContextHandle& handle) {
    handle.get()->m_Brother = as::ContextHandle(as::Context::current());
}

// Marks a new script function as started by another one.
inline __attribute__((always_inline)) static void MarkChild(as::ContextHandle& handle) {
    handle->m_Flags |= as::Context::FLAG_CHILD;
    handle->m_Flags |= as::Context::FLAG_INHERITED;
}

// The context `handle` names, or null, read from its table entry `entry`: operator->() with the
// entry already found. Not static: argument promotion would load the serial first.
inline as::Context* GetEntryContext(const as::HandleEntry& entry, const as::ContextHandle& handle) {
    as::Context* ptr = static_cast<as::Context*>(entry.ptr);
    return entry.serial == handle.m_Serial ? ptr : nullptr;
}

// MarkChild() with the handle's table entry looked up once.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static void MarkChildEntry(as::ContextHandle& handle) {
    const as::HandleEntry& entry = as::g_HandleTable[handle.m_Index];
    GetEntryContext(entry, handle)->m_Flags |= as::Context::FLAG_CHILD;
    GetEntryContext(entry, handle)->m_Flags |= as::Context::FLAG_INHERITED;
}

// Passes `arg` to the function the new context runs.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static void SetArg(as::ContextHandle& handle, CScriptAny* arg) {
    handle.get()->m_ScriptContext->SetArgObject(0, arg);
}

// A context started by run(), post_run() or their brother forms takes over the starting
// context's characters, its inherited values and its local work variables, is passed `arg`
// first when `passArg` is set; the caller then makes it a child of the starting context (SetParent).
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static void InheritWork(as::ContextHandle& handle, CScriptAny* arg = nullptr,
                                                              bool passArg = false) {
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
    // Kept (possibly original): the loop is unrolled as in main.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < as::LOCAL_WORK_COUNT; i++) {
        handle.get()->m_LocalWork[i].setVariable(as::Context::current()->m_LocalWork[i]);
    }
    if (passArg) {
        SetArg(handle, arg);
    }
}

// Makes a new script function the child of the running one, with its characters and work variables.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static void InheritContext(as::ContextHandle& handle) {
    InheritWork(handle);
    SetParent(handle);
    MarkChild(handle);
}

// The script of the function the running context runs: where a function the script asked for
// does not have is looked up.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static as::ScriptHandle RunningFunctionScript() {
    const char* name = as::Context::running()->m_ScriptContext->GetFunction()->GetModuleName();
    return as::g_Manager->findScript(name);
}

// Looks `decl` up in `target` (the caller then falls back to the running function's script,
// RunningFunctionScript, when it is not there). Returns the function found, or null.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static asIScriptFunction* FindTarget(const as::ScriptHandle& target,
                                                                           const char* decl) {
    as::Manager* manager = as::g_Manager;
    as::Script* caller = CallerScript(manager);
    return manager->findFunction(target.get(), decl, caller, false);
}

// Looks the method `decl` of the class `type` up in `target`.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static asIScriptFunction* FindMethod(const as::ScriptHandle& target,
                                                                           asITypeInfo* type, const char* decl) {
    as::Manager* manager = as::g_Manager;
    const char* nameSpace = type->GetNamespace();
    const char* name = type->GetName();
    return manager->findMethod(target.get(), nameSpace, name, decl);
}

// Starts `decl` of `target` with the running context's priority and run control.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static as::ContextHandle CreateContext(const as::ScriptHandle& target,
                                                                             const char* decl, u64 flags) {
    as::Script* s = target.get();
    return as::g_Manager->createContext(s->m_Name, target, decl, as::Context::current()->m_Priority,
                                        as::Context::current()->m_RunCtrl, flags);
}

// The module that declares the class `type`, as run() finds it: the class's own module, or the
// module findClassModule finds for `decl` (null if there is none).
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static asIScriptModule* FindClassModule(asITypeInfo* type,
                                                                              const as::ScriptHandle& target,
                                                                              const char* decl) {
    if (type->GetModule() != nullptr) {
        return type->GetModule();
    }
    as::Manager* manager = as::g_Manager;
    const char* nameSpace = type->GetNamespace();
    const char* name = type->GetName();
    return manager->findClassModule(target.get(), nameSpace, name, decl);
}

// Starts the method `decl` of the class `type` on the object `classObj` holds.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static as::ContextHandle CreateMethodContext(const as::ScriptHandle& target,
                                                                                   const CScriptAny& classObj,
                                                                                   asITypeInfo* type, const char* decl,
                                                                                   u64 flags) {
    as::Script* s = target.get();
    return as::g_Manager->createMethodContext(s->m_Name, target, classObj.GetValueObject(),
                                              type->GetNamespace(), type->GetName(), decl,
                                              as::Context::current()->m_Priority,
                                              as::Context::current()->m_RunCtrl, flags);
}

// Starts the function `func` of a given script file beside the running one.
// 0x710031b1b0
static as::ContextHandle run(const as::ScriptHandle& script, const as::string& func) {
    as::ScriptHandle target(script.get());
    as::ContextHandle handle;
    char decl[256];
    sprintf(decl, "void %s(void)", func.c_str());
    as::Manager* manager = as::g_Manager;
    as::Script* caller = CallerScript(manager);
    if (manager->findFunction(target.get(), decl, caller, false) == nullptr) {
        target = RunningFunctionScript();
    }
    if (target.get() != nullptr) {
        handle = CreateContext(target, decl, 2);
        if (handle.get() != nullptr) {
            InheritContext(handle);
        }
    }
    as::Context::current()->done();
    return handle;
}

// Starts the function `func` of a given script file beside the running one and hands it `arg`.
// 0x710031bef0
static as::ContextHandle run(const as::ScriptHandle& script, const as::string& func, CScriptAny* arg) {
    as::ScriptHandle target(script.get());
    as::ContextHandle handle;
    char decl[256];
    sprintf(decl, "void %s(any@ arg)", func.c_str());
    if (FindTarget(target, decl) == nullptr) {
        target = RunningFunctionScript();
    }
    if (target.get() != nullptr) {
        handle = CreateContext(target, decl, 2);
        if (handle.get() != nullptr) {
            InheritWork(handle, arg, true);
            SetParent(handle);
            MarkChild(handle);
        }
    }
    arg->Release();
    as::Context::current()->done();
    return handle;
}

// How RunFunction finds the script of a class object's class.
enum ClassLookup {
    // The class's module, or the one findClassModule finds (run).
    LOOKUP_MODULE,
    // The running context's script if findMethod finds the method there (post_run, run_brother).
    LOOKUP_METHOD,
};

// Starts `func` of the running context's script, or, given a class object, the method `func` of
// its class on the object. `flags` 3 puts the new context in the late list (the post_ forms).
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static as::ContextHandle RunFunction(
    const CScriptAny* classObj, const as::string& func, u64 flags, ClassLookup lookup) {
    as::ScriptHandle target(as::Context::current()->m_Script.get());
    as::ContextHandle handle;
    char decl[256];
    sprintf(decl, "void %s(void)", func.c_str());
    if (classObj == nullptr) {
        if (FindTarget(target, decl) == nullptr) {
            target = RunningFunctionScript();
        }
        if (target.get() != nullptr) {
            handle = CreateContext(target, decl, flags);
            if (handle.get() != nullptr) {
                InheritWork(handle);
                SetParent(handle);
                MarkChildEntry(handle);
            }
        }
    } else {
        s32 typeId = classObj->GetTypeId();
        asITypeInfo* type = as::g_Engine->GetTypeInfoById(typeId);
        if (lookup == LOOKUP_MODULE) {
            asIScriptModule* module = FindClassModule(type, target, decl);
            if (module == nullptr) {
                target = RunningFunctionScript();
            } else {
                as::ScriptHandle script(static_cast<as::Script*>(module->GetCustomPointer()));
                // FAKE: a dead store of the serial before the assignment. It keeps the block after the
                // constructor too big for the first JumpThreading, so the inlined operator='s lookup is not
                // folded by GVN, as in main. The same store of m_Ptr leaves one branch of the other arm
                // inverted (b.eq/b, main has b.ne/b).
                target.m_Serial = script.m_Serial;
                target = script;
            }
        } else if (FindMethod(target, type, decl) == nullptr) {
            target = RunningFunctionScript();
        }
        if (target.get() != nullptr) {
            handle = CreateMethodContext(target, *classObj, type, decl, flags);
            if (handle.get() != nullptr) {
                InheritWork(handle);
                SetParent(handle);
                MarkChildEntry(handle);
            }
        }
    }
    as::Context::current()->done();
    return handle;
}

// Starts the method `func` of a script object beside the running function.
// 0x710031cc60
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) static as::ContextHandle run(const CScriptAny* classObj, const as::string& func) {
    return RunFunction(classObj, func, 2, LOOKUP_MODULE);
}

// Without a class object (null): the callee looks in the calling script.
static as::ContextHandle run(const as::string& func) {
    return run(nullptr, func);
}

// Starts `func(arg)` of the running context's script; `flags` as for RunFunction, `brother` makes the
// running context also the new one's brother.
// run_brother passes the function it found on to createContext and the argument after the
// links; the other forms look the function up again and pass the argument first.
// FAKE: always_inline, so that it is inlined at every use, as in main.
inline __attribute__((always_inline)) static as::ContextHandle RunFunctionArg(
    const as::string& func, CScriptAny* arg, u64 flags, bool brother, bool withFunction) {
    as::ScriptHandle target(as::Context::current()->m_Script.get());
    as::ContextHandle handle;
    char decl[256];
    sprintf(decl, "void %s(any@ arg)", func.c_str());
    asIScriptFunction* function = FindTarget(target, decl);
    if (function == nullptr) {
        target = RunningFunctionScript();
    }
    if (as::Script* s = target.get()) {
        if (withFunction) {
            handle = as::g_Manager->createContext(s->m_Name, target, decl, function,
                                                  as::Context::current()->m_Priority,
                                                  as::Context::current()->m_RunCtrl, flags);
        } else {
            handle = CreateContext(target, decl, flags);
        }
        if (handle.get() != nullptr) {
            if (withFunction) {
                InheritWork(handle);
                SetParent(handle);
                SetBrother(handle);
                SetArg(handle, arg);
            } else {
                InheritWork(handle, arg, true);
                SetParent(handle);
                if (brother) {
                    SetBrother(handle);
                }
            }
            MarkChild(handle);
        }
    }
    arg->Release();
    as::Context::current()->done();
    return handle;
}

// Starts the function `func` beside the running one and hands it `arg`.
// 0x710031dd80
static as::ContextHandle run(const as::string& func, CScriptAny* arg) {
    return RunFunctionArg(func, arg, 2, false, false);
}

// Starts the method `func` of a script object, to run each frame after the ordinary script
// functions.
// 0x710031eb30
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) static as::ContextHandle post_run(const CScriptAny* classObj, const as::string& func) {
    return RunFunction(classObj, func, 3, LOOKUP_METHOD);
}

// Without a class object (null): the callee looks in the calling script.
static as::ContextHandle post_run(const as::string& func) {
    return post_run(nullptr, func);
}

// Starts the function `func`, to run each frame after the ordinary script functions, and hands it
// `arg`.
// 0x710031fba0
static as::ContextHandle post_run(const as::string& func, CScriptAny* arg) {
    return RunFunctionArg(func, arg, 3, false, false);
}

// Starts the method `func` of a script object as a brother: it is stopped together with the running
// function.
// 0x7100320950
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) static as::ContextHandle run_brother(const CScriptAny* classObj, const as::string& func) {
    as::ScriptHandle target(as::Context::current()->m_Script.get());
    as::ContextHandle handle;
    char decl[256];
    sprintf(decl, "void %s(void)", func.c_str());
    if (classObj == nullptr) {
        if (FindTarget(target, decl) == nullptr) {
            target = RunningFunctionScript();
        }
        if (target.get() != nullptr) {
            handle = CreateContext(target, decl, 2);
            if (handle.get() != nullptr) {
                InheritWork(handle);
                SetParent(handle);
                SetBrother(handle);
                MarkChild(handle);
            }
        }
    } else {
        s32 typeId = classObj->GetTypeId();
        asITypeInfo* type = as::g_Engine->GetTypeInfoById(typeId);
        if (FindMethod(target, type, decl) == nullptr) {
            target = RunningFunctionScript();
        }
        if (target.get() != nullptr) {
            handle = CreateMethodContext(target, *classObj, type, decl, 2);
            if (handle.get() != nullptr) {
                InheritWork(handle);
                SetParent(handle);
                SetBrother(handle);
                MarkChild(handle);
            }
        }
    }
    as::Context::current()->done();
    return handle;
}

// Without a class object (null): the callee looks in the calling script.
static as::ContextHandle run_brother(const as::string& func) {
    return run_brother(nullptr, func);
}

// Starts the function `func` as a brother, which is stopped together with the running function, and
// hands it `arg`.
// 0x71003223c0
static as::ContextHandle run_brother(const as::string& func, CScriptAny* arg) {
    return RunFunctionArg(func, arg, 2, true, true);
}

// Starts the function `func` as a brother that runs each frame after the ordinary script functions.
// 0x7100323220
static as::ContextHandle post_run_brother(const as::string& func) {
    as::ScriptHandle target(as::Context::current()->m_Script.get());
    as::ContextHandle handle;
    char decl[256];
    sprintf(decl, "void %s(void)", func.c_str());
    if (FindTarget(target, decl) == nullptr) {
        target = RunningFunctionScript();
    }
    if (target.get() != nullptr) {
        handle = CreateContext(target, decl, 3);
        if (handle.get() != nullptr) {
            InheritWork(handle);
            SetParent(handle);
            SetBrother(handle);
            MarkChild(handle);
        }
    }
    as::Context::current()->done();
    return handle;
}

// Starts the function `func` as a brother that runs each frame after the ordinary script functions,
// and hands it `arg`.
// 0x7100324040
static as::ContextHandle post_run_brother(const as::string& func, CScriptAny* arg) {
    return RunFunctionArg(func, arg, 3, true, false);
}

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

// Chooses the function `func` to run with `arg` when this script function is stopped. Only the
// first choice counts.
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

// Lets the function chosen with exit run when this script function is stopped.
static void exit_on() {
    as::Context::running()->m_Flags |= as::Context::FLAG_EXIT;
    as::Context::current()->done();
}

// Keeps the function chosen with exit from running.
static void exit_off() {
    as::Context::current()->m_Flags &= ~as::Context::FLAG_EXIT;
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs beside the rest.
static void inline_start(as::ContextHandle& handle) {
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs beside the rest.
static void inline_start(as::Variable& handle) {
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs beside the rest.
static void inline_start() {
    as::Context::current()->done();
}

// Ends the block that inline_start began.
static void inline_end() {
    as::Context::current()->abort();
}

// Does nothing by itself: it marks where a block of the script starts that runs beside the rest and
// shares its variables.
static void shared_inline_start(as::ContextHandle& handle) {
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs beside the rest and
// shares its variables.
static void shared_inline_start(as::Variable& handle) {
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs beside the rest and
// shares its variables.
static void shared_inline_start() {
    as::Context::current()->done();
}

// Ends the block that shared_inline_start began.
static void shared_inline_end() {
    as::Context::current()->abort();
}

// Does nothing by itself: it marks where a block of the script starts that runs as a brother.
static void brother_start(as::ContextHandle& handle) {
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs as a brother.
static void brother_start(as::Variable& handle) {
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs as a brother.
static void brother_start() {
    as::Context::current()->done();
}

// Ends the block that brother_start began.
static void brother_end() {
    as::Context::current()->abort();
}

// Does nothing by itself: it marks where a block of the script starts that runs as a brother and
// shares the variables.
static void shared_brother_start(as::ContextHandle& handle) {
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs as a brother and
// shares the variables.
static void shared_brother_start(as::Variable& handle) {
    as::Context::current()->done();
}

// Does nothing by itself: it marks where a block of the script starts that runs as a brother and
// shares the variables.
static void shared_brother_start() {
    as::Context::current()->done();
}

// Ends the block that shared_brother_start began.
static void shared_brother_end() {
    as::Context::current()->abort();
}

// Does nothing by itself: it marks where the block starts that runs when the script function is
// stopped.
static void exit_start() {
    as::Context::current()->done();
}

// Ends the block that exit_start began.
static void exit_end() {
    as::Context::current()->abort();
}

// Sets in which states of the game the script function runs, and returns the old setting. It stays
// as it is after fixed_run_ctrl.
static s32 run_ctrl(s32 flg) {
    s32 old = as::Context::current()->m_RunCtrl;
    as::Context* context = as::Context::current();
    if ((context->m_Flags & as::Context::FLAG_FIXED_RUN_CTRL) == 0) {
        context->m_RunCtrl = flg;
    }
    as::Context::current()->done();
    return old;
}

// Takes over the present states of the game for deciding whether the script function runs.
static void update_run_ctrl() {
    as::Context::current()->m_FrameRunCtrl = as::g_Manager->m_FrameRunCtrl;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// Keeps run_ctrl from changing anything from now on.
static void fixed_run_ctrl() {
    as::Context::current()->m_Flags |= as::Context::FLAG_FIXED_RUN_CTRL;
    as::Context::current()->done();
}

// Starts a countdown of `msec` milliseconds for wait_timer.
static void start_timer(f32 msec) {
    as::Context::current()->m_TimerWork.setFloat(msec);
    as::Context::current()->done();
}

// Waits until the countdown of start_timer has run out.
static bool wait_timer() {
    f32 rate = GetFrameRate(as::Context::running());
    as::Context::current()->m_TimerWork.refFloat() -= rate * (1000.0f / 60.0f);
    f32 left = as::Context::current()->m_TimerWork.getFloat();
    // FAKE: Context::end written out with a member function pointer: clang loads a virtual callee
    // only after the arguments of a member call, but a pointer-to-member call loads it first (main
    // selects the result after the vtable load).
    as::Context* context = as::Context::current();
    (context->m_ScriptContext->*&asIScriptContext::SetCustomInt)(left <= 0.0f ? as::NATIVE_DONE : as::NATIVE_SUSPEND);
    context->m_AbortHandler = nullptr;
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

// Keeps scripts from being built in the background from now on; waits while one is being built.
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

// Lets the script function run only in the frames whose number, limited to the bits of `mask`,
// equals `counter`.
static void set_skip_counter(u32 mask, u32 counter) {
    as::g_Manager->getCurrentContext()->m_SkipMask = mask;
    as::Context::current()->m_SkipCounter = counter;
    as::Context::current()->done();
}

// Whether the menu is open.
static bool is_system_flag_menu() {
    as::Context::current()->done();
    return (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0;
}

// Whether the sign for a found item is being shown.
static bool is_system_flag_itemget() {
    as::Context::current()->done();
    return (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_ITEMGET) != 0;
}

// The present time of the system clock.
static s64 get_current_tick() {
    s64 tick = as::g_Proxy->GetTick();
    as::Context::current()->done();
    return tick;
}

// Converts a time of the system clock to milliseconds.
static s32 convert_tick_to_msec(s64 tick) {
    s32 msec = as::g_Proxy->GetMilliSeconds(tick);
    as::Context::current()->done();
    return msec;
}

// Lets the script function run at the same time as others.
static void enable_multi_thread() {
    as::Context::current()->m_Flags |= as::Context::FLAG_MULTI_THREAD;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// Keeps the script function from running at the same time as others.
static void disable_multi_thread() {
    as::Context::current()->m_Flags &= ~as::Context::FLAG_MULTI_THREAD;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// Turns on the debugging of single lines for the script function.
static void enable_line_debug() {
    as::Context::current()->m_Flags |= as::Context::FLAG_LINE_DEBUG;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// Turns off the debugging of single lines for the script function.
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

// Stops the script here for good, unless `value` is null.
static void halt(s32* value) {
    as::Context* context = as::Context::current();
    if (value != nullptr) {
        context->wait();
    } else {
        context->done();
    }
}

// Lets this script file's functions be found from every other script file.
static void global_search_on() {
    as::Manager* manager = as::g_Manager;
    as::Context* context = manager->getCurrentContext();
    for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
        script->m_SearchChanged = true;
    }
    manager->setGlobalSearch(context->m_Script.get(), true);
    as::Context::current()->done();
}

// Lets this script file's functions no longer be found from other script files.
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
static as::RegisterGlobalFunction s_run3("", asFUNCTIONPR(run, (const CScriptAny*, const as::string&), as::ContextHandle), "as::ContextHandle run(const any& class_obj, const string& func)");
static as::RegisterGlobalFunction s_run4("", asFUNCTIONPR(run, (const as::string&), as::ContextHandle), "as::ContextHandle run(const string& func)");
static as::RegisterGlobalFunction s_run5("", asFUNCTIONPR(run, (const as::string&, CScriptAny*), as::ContextHandle), "as::ContextHandle run(const string& func, any@ arg)");
static as::RegisterGlobalFunction s_post_run("", asFUNCTIONPR(post_run, (const CScriptAny*, const as::string&), as::ContextHandle), "as::ContextHandle post_run(const any& class_obj, const string& func)");
static as::RegisterGlobalFunction s_post_run2("", asFUNCTIONPR(post_run, (const as::string&), as::ContextHandle), "as::ContextHandle post_run(const string& func)");
static as::RegisterGlobalFunction s_post_run3("", asFUNCTIONPR(post_run, (const as::string&, CScriptAny*), as::ContextHandle), "as::ContextHandle post_run(const string& func, any@ arg)");
static as::RegisterGlobalFunction s_run_brother("", asFUNCTIONPR(run_brother, (const CScriptAny*, const as::string&), as::ContextHandle), "as::ContextHandle run_brother(const any& class_obj, const string& func)");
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
