// The script namespace `sub`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "pouch/pouch.h"
#include "nn/util/util_MathEst.h"
#include "nn/os/os_Tick.h"
#include "math/random.h"
#include "ui/manager.h"
#include <random>

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace sub_native {
HIDDEN void LoadProgressTime();
HIDDEN void SaveProgressTime();
HIDDEN void SetProgressTime();
HIDDEN void StopCountDown();
HIDDEN void IntplFrameInitFloat();
HIDDEN void IntplFrameGetFloat();
}  // namespace sub_native

using namespace sub_native;
using pouch::g_PouchData;


// A random number from 0 to `max`.
static s32 Rnd(s32 max) {
    as::Context::current()->done();
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return dist(math::g_RandomEngine) % (max + 1);
}

// Starts a count-down of `msec` milliseconds.
static void StartCountDown(s32 msec, s32 msec2) {
    pouch::CountDown& countDown = g_PouchData->countDown;
    countDown.msec = msec;
    countDown.msec2 = msec2;
    countDown.angle = 0.0f;
    countDown.scale = 1.0f;
    countDown.state = 0;
    countDown.result = 0;
    countDown.elapsed = 0;
    countDown.startTime = g_PouchData->fieldTime;
    countDown.maxAngle = 180.0f;
    countDown.minAngle = -180.0f;
    countDown.lastTick = 0;
    countDown.flags = pouch::COUNTDOWN_RUNNING;
    as::Context::current()->done();
}

static void EndCountDown() {
    if (g_PouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
        g_PouchData->countDown.state = 2;
    }
    as::Context::current()->done();
}

static void PauseCountDown() {
    u16 flags = g_PouchData->countDown.flags;
    if (flags & pouch::COUNTDOWN_RUNNING) {
        g_PouchData->countDown.flags = flags | pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED;
    }
    as::Context::current()->done();
}

static void RestartCountDown() {
    u16 flags = g_PouchData->countDown.flags;
    if (flags & pouch::COUNTDOWN_RUNNING) {
        g_PouchData->countDown.flags = flags & ~(pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED);
    }
    as::Context::current()->done();
}

// -1 when no count-down runs, 1 when it has ended, 0 while it counts.
static s32 GetStatusCountDown() {
    u16 flags = g_PouchData->countDown.flags;
    as::Context::current()->done();
    if (!(flags & pouch::COUNTDOWN_RUNNING)) {
        return -1;
    }
    return (flags & pouch::COUNTDOWN_ENDED) != 0;
}

// The milliseconds left.
static s32 GetCountDownMsec() {
    pouch::CountDown& countDown = g_PouchData->countDown;
    s32 msec = countDown.msec;
    nn::os::Tick tick = {static_cast<int64_t>(countDown.elapsed)};
    s64 ns = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds;
    u16 flags = countDown.flags;
    as::Context::current()->done();
    s32 left = msec - static_cast<s32>(ns / 1000000);
    return (flags & pouch::COUNTDOWN_ENDED) ? 0 : left;
}

static void SetCountDonwFlagOn(u16 flag) {
    g_PouchData->countDown.flags |= flag;
    as::Context::current()->done();
}

static void SetCountDonwFlagOff(u16 flag) {
    g_PouchData->countDown.flags &= ~flag;
    as::Context::current()->done();
}

// Shows the count-down's timer at its place for events.
static void SetCountDownEvent(bool flag) {
    ui::g_Manager->m_Timer->m_EventPos = flag;
    as::Context::current()->done();
}

static void GetSinCos(f32 deg, f32& sin, f32& cos) {
    nn::util::SinCosEst(&sin, &cos, deg * 3.141592f / 180.0f);
    as::Context::current()->done();
}

const s32 COUNTDOWN_FLAG_DispOff = 4;  // 0x7100d315bc

// The script API of namespace `sub`.
static as::RegisterGlobalProperty s_COUNTDOWN_FLAG_DispOff("sub", "as_u16 COUNTDOWN_FLAG_DispOff", &COUNTDOWN_FLAG_DispOff);
static as::RegisterGlobalFunction s_Rnd("sub", asFUNCTION(Rnd), "as_s32 Rnd(as_s32 max)");
static as::RegisterGlobalFunction s_LoadProgressTime("sub", asFUNCTION(LoadProgressTime), "as_s64 LoadProgressTime(string flag)");
static as::RegisterGlobalFunction s_SaveProgressTime("sub", asFUNCTION(SaveProgressTime), "void SaveProgressTime(string flag)");
static as::RegisterGlobalFunction s_SetProgressTime("sub", asFUNCTION(SetProgressTime), "void SetProgressTime(string flag, int msec)");
static as::RegisterGlobalFunction s_StartCountDown("sub", asFUNCTION(StartCountDown), "void StartCountDown(as_s32 msec, as_s32 msec2)");
static as::RegisterGlobalFunction s_EndCountDown("sub", asFUNCTION(EndCountDown), "void EndCountDown()");
static as::RegisterGlobalFunction s_StopCountDown("sub", asFUNCTION(StopCountDown), "void StopCountDown()");
static as::RegisterGlobalFunction s_PauseCountDown("sub", asFUNCTION(PauseCountDown), "void PauseCountDown()");
static as::RegisterGlobalFunction s_RestartCountDown("sub", asFUNCTION(RestartCountDown), "void RestartCountDown()");
static as::RegisterGlobalFunction s_GetStatusCountDown("sub", asFUNCTION(GetStatusCountDown), "as_s32 GetStatusCountDown()");
static as::RegisterGlobalFunction s_GetCountDownMsec("sub", asFUNCTION(GetCountDownMsec), "int GetCountDownMsec()");
static as::RegisterGlobalFunction s_SetCountDonwFlagOn("sub", asFUNCTION(SetCountDonwFlagOn), "void SetCountDonwFlagOn(u16 flag)");
static as::RegisterGlobalFunction s_SetCountDonwFlagOff("sub", asFUNCTION(SetCountDonwFlagOff), "void SetCountDonwFlagOff(u16 flag)");
static as::RegisterGlobalFunction s_SetCountDownEvent("sub", asFUNCTION(SetCountDownEvent), "void SetCountDownEvent(bool flag)");
static as::RegisterGlobalFunction s_IntplFrameInitFloat("sub", asFUNCTION(IntplFrameInitFloat), "void IntplFrameInitFloat(int movetype, float start, float end, float frame)");
static as::RegisterGlobalFunction s_IntplFrameGetFloat("sub", asFUNCTION(IntplFrameGetFloat), "bool IntplFrameGetFloat(float& val)");
static as::RegisterGlobalFunction s_GetSinCos("sub", asFUNCTION(GetSinCos), "void GetSinCos(as_f32 deg, as_f32& sin, as_f32& cos)");
