// The script namespace `gor_Irai`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace gor_Irai_native {
HIDDEN void irai_cancel_func();
HIDDEN void irai_init_func();
HIDDEN void irai_check_func();
HIDDEN void irai_end_func();
HIDDEN void set_buy_hint_flag();
HIDDEN void get_progress_irai_hint_msg();
HIDDEN void get_irai_hint_msg();
}  // namespace gor_Irai_native

using namespace gor_Irai_native;

namespace gor_Irai {

// The request (irai) board's work. Hidden: the functions that fill it, not decompiled yet, are in
// this file in main.
extern __attribute__((visibility("hidden"))) s32 g_Wrk00;          // 0x710260cf18
// FAKE: `used` keeps its loads while the functions that set it are not written (0x710260cf20).
__attribute__((used)) const char* g_Wrk12;
extern __attribute__((visibility("hidden"))) s32 g_Wrk11;          // 0x710260cf28

// Starts the board (0x7100a4ea90), works out the hint level of the request in progress
// (0x7100a4e590) and returns it (0x7100a4e6c0).
__attribute__((visibility("hidden"))) void StartIrai();
__attribute__((visibility("hidden"))) void PrepareHintLevel();
__attribute__((visibility("hidden"))) s32 GetProgressHintLevel();

}  // namespace gor_Irai

static void irai_start_func() {
    gor_Irai::StartIrai();
    as::Context::current()->done();
}

static s32 get_progress_hint_level() {
    s32 level = gor_Irai::GetProgressHintLevel();
    as::Context::current()->done();
    return level;
}

static void prepare_hint_level() {
    gor_Irai::PrepareHintLevel();
    as::Context::current()->done();
}

static s32 get_irai_wrk00() {
    as::Context::current()->done();
    return gor_Irai::g_Wrk00;
}

static as::string get_irai_wrk12() {
    as::Context::current()->done();
    if (gor_Irai::g_Wrk12 == nullptr) {
        return "";
    }
    return gor_Irai::g_Wrk12;
}

static s32 get_irai_wrk11() {
    as::Context::current()->done();
    return gor_Irai::g_Wrk11;
}


// The script API of namespace `gor_Irai`.
static as::RegisterGlobalFunction s_irai_start_func("gor_Irai", asFUNCTION(irai_start_func), "void irai_start_func()");
static as::RegisterGlobalFunction s_irai_cancel_func("gor_Irai", asFUNCTION(irai_cancel_func), "void irai_cancel_func(as_s32 num)");
static as::RegisterGlobalFunction s_irai_init_func("gor_Irai", asFUNCTION(irai_init_func), "void irai_init_func()");
static as::RegisterGlobalFunction s_irai_check_func("gor_Irai", asFUNCTION(irai_check_func), "void irai_check_func()");
static as::RegisterGlobalFunction s_irai_end_func("gor_Irai", asFUNCTION(irai_end_func), "void irai_end_func()");
static as::RegisterGlobalFunction s_get_progress_hint_level("gor_Irai", asFUNCTION(get_progress_hint_level), "int get_progress_hint_level()");
static as::RegisterGlobalFunction s_prepare_hint_level("gor_Irai", asFUNCTION(prepare_hint_level), "void prepare_hint_level()");
static as::RegisterGlobalFunction s_set_buy_hint_flag("gor_Irai", asFUNCTION(set_buy_hint_flag), "void set_buy_hint_flag()");
static as::RegisterGlobalFunction s_get_progress_irai_hint_msg("gor_Irai", asFUNCTION(get_progress_irai_hint_msg), "string get_progress_irai_hint_msg()");
static as::RegisterGlobalFunction s_get_irai_hint_msg("gor_Irai", asFUNCTION(get_irai_hint_msg), "string get_irai_hint_msg()");
static as::RegisterGlobalFunction s_get_irai_wrk00("gor_Irai", asFUNCTION(get_irai_wrk00), "as_s32 get_irai_wrk00()");
static as::RegisterGlobalFunction s_get_irai_wrk12("gor_Irai", asFUNCTION(get_irai_wrk12), "string get_irai_wrk12()");
static as::RegisterGlobalFunction s_get_irai_wrk11("gor_Irai", asFUNCTION(get_irai_wrk11), "as_s32 get_irai_wrk11()");
