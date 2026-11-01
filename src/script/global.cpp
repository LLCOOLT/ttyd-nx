// The script's global namespace: frame waits, local work variables, script threads (run, wait,
// exit), timers and system queries.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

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

// The timer the base frame counts read: the one under the fixed-rate root.
static const s32 BASE_TIMER = 1;

HIDDEN void next_frame();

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

HIDDEN f32 get_field_frame_count();

HIDDEN f32 get_field_msec_count();

HIDDEN f32 get_battle_frame_count();

HIDDEN f32 get_battle_msec_count();

HIDDEN f32 get_frame_count();

HIDDEN f32 get_msec_count();

// The debug output natives print nothing in the release build.
static void put_msg(const as::string& str) {}

static void put_val(s32 val) {}

static void put_val(u32 val) {}

static void put_val(u64 val) {}

static void put_val(f32 val) {}

static void put_val(bool val) {}

static void put_val(const as::string& val) {}

HIDDEN void print(const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9);

HIDDEN s32 sprint(as::string& str, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9);

HIDDEN void warning(bool exp, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9);

static void assert(bool exp) {}

HIDDEN void assertmsg(bool exp, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9);

HIDDEN as::Variable& lw(s32 no);

HIDDEN s32& lw_int(s32 no);

HIDDEN u32& lw_hex(s32 no);

HIDDEN f32& lw_float(s32 no);

HIDDEN as::string& lw_string(s32 no);

HIDDEN void lw_string_set(s32 no, const as::string& str);

HIDDEN bool& lw_bool(s32 no);

HIDDEN CScriptAny* lw_any(s32 no);

HIDDEN as::Variable& slw(s32 no);

HIDDEN s32& slw_int(s32 no);

HIDDEN u32& slw_hex(s32 no);

HIDDEN f32& slw_float(s32 no);

HIDDEN as::string& slw_string(s32 no);

HIDDEN void slw_string_set(s32 no, const as::string& str);

HIDDEN bool& slw_bool(s32 no);

HIDDEN void stop(as::ContextHandle handle);

HIDDEN void pause(as::ContextHandle handle);

HIDDEN void resume(as::ContextHandle handle);

HIDDEN void stop_with_all_child(as::ContextHandle handle);

HIDDEN void stop_my_all_child();

HIDDEN void wait(as::ContextHandle handle);

HIDDEN bool busy(as::ContextHandle handle);

HIDDEN void clear_my_parent();

HIDDEN void clear_parent(as::ContextHandle handle);

HIDDEN bool search_function(const as::string& func);

HIDDEN as::ContextHandle run(const as::ScriptHandle& script, const as::string& func);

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

HIDDEN void exit(const as::string& func);

HIDDEN void exit(const as::string& func, CScriptAny* arg);

HIDDEN void exit_on();

HIDDEN void exit_off();

HIDDEN void inline_start(as::ContextHandle& handle);

static void inline_start(as::Variable& handle) {
    as::Context::current()->done();
}

static void inline_start() {
    as::Context::current()->done();
}

HIDDEN void inline_end();

HIDDEN void shared_inline_start(as::ContextHandle& handle);

static void shared_inline_start(as::Variable& handle) {
    as::Context::current()->done();
}

static void shared_inline_start() {
    as::Context::current()->done();
}

HIDDEN void shared_inline_end();

HIDDEN void brother_start(as::ContextHandle& handle);

static void brother_start(as::Variable& handle) {
    as::Context::current()->done();
}

static void brother_start() {
    as::Context::current()->done();
}

HIDDEN void brother_end();

HIDDEN void shared_brother_start(as::ContextHandle& handle);

static void shared_brother_start(as::Variable& handle) {
    as::Context::current()->done();
}

static void shared_brother_start() {
    as::Context::current()->done();
}

HIDDEN void shared_brother_end();

static void exit_start() {
    as::Context::current()->done();
}

HIDDEN void exit_end();

HIDDEN s32 run_ctrl(s32 flg);

HIDDEN void update_run_ctrl();

HIDDEN void fixed_run_ctrl();

HIDDEN void start_timer(f32 msec);

HIDDEN bool wait_timer();

HIDDEN void enable_thread_build();

HIDDEN void disable_thread_build();

HIDDEN void set_skip_counter(u32 mask, u32 counter);

static bool is_system_flag_menu() {
    as::Context::current()->done();
    return (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0;
}

static bool is_system_flag_itemget() {
    as::Context::current()->done();
    return (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_ITEMGET) != 0;
}

HIDDEN s64 get_current_tick();

HIDDEN s32 convert_tick_to_msec(s64 tick);

HIDDEN void enable_multi_thread();

HIDDEN void disable_multi_thread();

HIDDEN void enable_line_debug();

HIDDEN void disable_line_debug();

HIDDEN void halt(bool& value);

HIDDEN void halt(s32& value);

HIDDEN void global_search_on();

HIDDEN void global_search_off();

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
static as::RegisterGlobalFunction s_halt("", asFUNCTIONPR(halt, (bool&), void), "void halt(bool& value)");
static as::RegisterGlobalFunction s_halt2("", asFUNCTIONPR(halt, (s32&), void), "void halt(int& value)");
static as::RegisterGlobalFunction s_global_search_on("", asFUNCTION(global_search_on), "void global_search_on()");
static as::RegisterGlobalFunction s_global_search_off("", asFUNCTION(global_search_off), "void global_search_off()");
