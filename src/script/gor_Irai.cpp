// The script namespace `gor_Irai`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace gor_Irai_native {
HIDDEN void irai_cancel_func();
HIDDEN void irai_init_func();
HIDDEN void irai_check_func();
}  // namespace gor_Irai_native

using namespace gor_Irai_native;

namespace gor_Irai {

// The request (irai) board's work. Hidden: the functions that fill it, not decompiled yet, are in
// this file in main.
extern __attribute__((visibility("hidden"))) void* g_Work;           // 0x710260cf10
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

// The hint message of each request (GSW_IRI_NUM) at each hint level from 1.
static const char* const s_HintMsg[31][7] = {
    {"", "", "", "", "", "", ""},  // 0
    {"", "irai_hint_012", "", "", "", "", ""},  // 1
    {"", "", "", "", "", "", ""},  // 2
    {"", "", "", "", "", "", ""},  // 3
    {"", "irai_hint_017", "irai_hint_018", "irai_hint_019", "", "", ""},  // 4
    {"", "", "", "", "", "", ""},  // 5
    {"", "", "", "", "", "", ""},  // 6
    {"irai_hint_021", "", "", "", "", "", ""},  // 7
    {"", "", "", "", "", "", ""},  // 8
    {"", "irai_hint_022", "", "", "", "", ""},  // 9
    {"irai_hint_023", "", "", "", "", "", ""},  // 10
    {"", "", "", "", "", "", ""},  // 11
    {"irai_hint_056", "", "", "", "", "", ""},  // 12
    {"", "irai_hint_025", "", "", "", "", ""},  // 13
    {"irai_hint_026", "irai_hint_027", "irai_hint_055", "", "", "", ""},  // 14
    {"", "irai_hint_028", "irai_hint_029", "", "", "", ""},  // 15
    {"irai_hint_057", "irai_hint_030", "", "", "", "", ""},  // 16
    {"", "irai_hint_031", "irai_hint_032", "irai_hint_033", "", "", ""},  // 17
    {"", "irai_hint_034", "", "", "", "", ""},  // 18
    {"", "irai_hint_035", "", "", "", "", ""},  // 19
    {"", "", "", "", "", "", ""},  // 20
    {"irai_hint_037", "irai_hint_038", "", "", "", "", ""},  // 21
    {"irai_hint_039", "", "", "", "", "", ""},  // 22
    {"", "", "", "", "", "", ""},  // 23
    {"", "irai_hint_040", "", "", "", "", ""},  // 24
    {"", "", "irai_hint_042", "irai_hint_043", "irai_hint_044", "", ""},  // 25
    {"irai_hint_046", "", "", "", "", "", ""},  // 26
    {"", "irai_hint_047", "", "", "", "", ""},  // 27
    {"", "", "", "", "", "", ""},  // 28
    {"", "irai_hint_048", "irai_hint_049", "irai_hint_050", "irai_hint_051", "", ""},  // 29
    {"", "irai_hint_054", "", "", "", "", ""},  // 30
};

static void irai_start_func() {
    gor_Irai::StartIrai();
    as::Context::current()->done();
}

static void irai_end_func() {
    g_ScriptAllocator.Free(gor_Irai::g_Work);
    as::Context::current()->done();
}

static void set_buy_hint_flag() {
    if (pouch::g_Switch->getGsw("GSW_IRI_NUM") == 29 && !pouch::g_Switch->getGswf("GSWF_IRI_29_NARIKINMAMA") &&
        pouch::g_PouchData->checkItem("ITEM_KEY_PRESENT") == 0 && pouch::g_Switch->getGswf("GSWF_IRI_29_KONARIKIN")) {
        switch (pouch::g_Switch->getGsw("GSW_IRI_29_PRESENT")) {
        case 0: {
            bool comp = pouch::g_Switch->getGswf("GSWF_IRI_COMP_18");
            pouch::Switch* sw = pouch::g_Switch;
            if (comp) {
                sw->setGswf("GSWF_IRI_29_BUY_HINT_MAKE_CAKE", true);
            } else {
                sw->setGswf("GSWF_IRI_29_BUY_HINT_NOT_MAKE_CAKE", true);
            }
            break;
        }
        case 1:
            pouch::g_Switch->setGswf("GSWF_IRI_29_BUY_HINT_MANGO", true);
            break;
        default:
            pouch::g_Switch->setGswf("GSWF_IRI_29_BUY_HINT_SHISSHI", true);
            break;
        }
    }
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

static as::string get_progress_irai_hint_msg() {
    s32 num = pouch::g_Switch->getGsw("GSW_IRI_NUM");
    s32 level = gor_Irai::GetProgressHintLevel();
    const char* msg = level > 0 ? s_HintMsg[num][level - 1] : "";
    as::Context::current()->done();
    return msg;
}

static as::string get_irai_hint_msg() {
    s32 num = pouch::g_Switch->getGsw("GSW_IRI_NUM");
    s32 level = pouch::g_Switch->getGsw("GSW_IRI_HINT_LEVEL");
    const char* msg = level > 0 ? s_HintMsg[num][level - 1] : "";
    as::Context::current()->done();
    return msg;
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
