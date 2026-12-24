// The script namespace `sub`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "as/variable.h"
#include "snd/snd.h"
#include "nn/util/util_MathEst.h"
#include "nn/os/os_Tick.h"
#include "math/random.h"
#include "ui/manager.h"
#include "wld/system.h"
#include <random>

using pouch::g_PouchData;

/** A random number from 0 to `max`. */
static s32 Rnd(s32 max) {
    as::Context::current()->done();
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return dist(math::g_RandomEngine) % (max + 1);
}

// The longest time LoadProgressTime gives: a day, in milliseconds.
static const s32 PROGRESS_TIME_MAX = 86400000;

/**
 * The milliseconds of play time since SaveProgressTime saved it in the global words `flag`_H (the low word)
 * and `flag`_L (the high word), at most a day.
 */
static s64 LoadProgressTime(as::string flag) {
    u32 low = pouch::g_Switch->getGsw((flag + "_H").c_str());
    u32 high = pouch::g_Switch->getGsw((flag + "_L").c_str());
    s64 playTime = g_PouchData->playTime;
    s64 saved = static_cast<s64>((static_cast<u64>(high) << 32) | low);
    nn::os::Tick tick = {static_cast<int64_t>(playTime - saved)};
    s64 ns = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds;
    u32 msec = static_cast<u32>(ns / 1000000);
    as::Context::current()->done();
    if (msec >= PROGRESS_TIME_MAX) {
        msec = PROGRESS_TIME_MAX;
    }
    return msec < PROGRESS_TIME_MAX ? msec : PROGRESS_TIME_MAX;
}

/** Saves the play time in the global words `flag`_H (the low word) and `flag`_L (the high word). */
static void SaveProgressTime(as::string flag) {
    s32 low = static_cast<s32>(g_PouchData->playTime);
    s32 high = static_cast<s32>(g_PouchData->playTime >> 32);
    pouch::g_Switch->setGsw((flag + "_H").c_str(), low);
    pouch::g_Switch->setGsw((flag + "_L").c_str(), high);
    as::Context::current()->done();
}

/** Does nothing in this release (not even end the native call). */
static void SetProgressTime(as::string flag, s32 msec) {}

/** Starts a count-down of `msec` milliseconds. */
static void StartCountDown(s32 msec, s32 msec2) {
    pouch::CountDown& countDown = g_PouchData->countDown;
    countDown.msec = msec;
    countDown.msec2 = msec2;
    countDown.angle = 0.0f;
    countDown.scale = 1.0f;
    countDown.state = 0;
    countDown.cnt = 0;
    countDown.elapsed = 0;
    countDown.startTime = g_PouchData->fieldTime;
    countDown.px = 180.0f;
    countDown.py = -180.0f;
    countDown.lastTick = 0;
    countDown.flags = pouch::COUNTDOWN_RUNNING;
    as::Context::current()->done();
}

/** Ends the countdown, if one runs. */
static void EndCountDown() {
    if (g_PouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
        g_PouchData->countDown.state = 2;  // COUNTDOWN_STATE_OUT in src/wld/system.cpp
    }
    as::Context::current()->done();
}

/** Stops the count-down's clock and its ticking sound. */
static void StopCountDown() {
    g_PouchData->countDown.flags |= pouch::COUNTDOWN_STOPPED;
    wld::StopCountDownSe();
    as::Context::current()->done();
}

/** Stops the countdown for a while. */
static void PauseCountDown() {
    u16 flags = g_PouchData->countDown.flags;
    if (flags & pouch::COUNTDOWN_RUNNING) {
        g_PouchData->countDown.flags = flags | pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED;
    }
    as::Context::current()->done();
}

/** Lets the paused countdown go on. */
static void RestartCountDown() {
    u16 flags = g_PouchData->countDown.flags;
    if (flags & pouch::COUNTDOWN_RUNNING) {
        g_PouchData->countDown.flags = flags & ~(pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED);
    }
    as::Context::current()->done();
}

/** -1 when no count-down runs, 1 when it has ended, 0 while it counts. */
static s32 GetStatusCountDown() {
    u16 flags = g_PouchData->countDown.flags;
    as::Context::current()->done();
    if (!(flags & pouch::COUNTDOWN_RUNNING)) {
        return -1;
    }
    return (flags & pouch::COUNTDOWN_ENDED) != 0;
}

/** The milliseconds left. */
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

/** Sets the flags `flag` of the countdown (COUNTDOWN_*). */
static void SetCountDonwFlagOn(u16 flag) {
    g_PouchData->countDown.flags |= flag;
    as::Context::current()->done();
}

/** Clears the flags `flag` of the countdown (COUNTDOWN_*). */
static void SetCountDonwFlagOff(u16 flag) {
    g_PouchData->countDown.flags &= ~flag;
    as::Context::current()->done();
}

/** Shows the count-down's timer at its place for events. */
static void SetCountDownEvent(bool flag) {
    ui::g_Manager->m_Timer->m_EventPos = flag;
    as::Context::current()->done();
}

/**
 * Starts an interpolation from `start` to `end` over `frame` frames of the field clock with curve
 * `movetype`; IntplFrameGetFloat steps it. The state is kept in the context's native work variables.
 */
static void IntplFrameInitFloat(s32 movetype, f32 start, f32 end, f32 frame) {
    as::Context* context = as::Context::current();
    context->m_NativeWork2.setInt(movetype);
    context->m_NativeWorks[10].setFloat(start);
    context->m_NativeWorks[11].setFloat(end);
    context->m_NativeWorks[12].setFloat(0.0f);
    context->m_TimerWork.setFloat(frame);
    as::Context::current()->done();
}

/**
 * The value of the interpolation IntplFrameInitFloat started, into `val`, then a frame step; true once it
 * has reached the end.
 */
static bool IntplFrameGetFloat(f32& val) {
    as::Context* context = as::Context::current();
    f32 start = context->m_NativeWorks[10].getFloat();
    f32 end = context->m_NativeWorks[11].getFloat();
    // BUG: the curve is read from m_NativeWorks[9], where IntplFrameInitFloat never writes it
    // (it writes m_NativeWork2).
    s32 movetype = context->m_NativeWorks[9].getInt();
    s32 time = static_cast<s32>(context->m_NativeWorks[12].getFloat());
    s32 duration = static_cast<s32>(context->m_TimerWork.getFloat());
    val = IntplValue(start, end, movetype, time, duration, false);
    f32 last = context->m_NativeWorks[12].getFloat();
    f32 total = context->m_TimerWork.getFloat();
    f32 next = last + g_PouchData->fieldTimeStep;
    context->m_NativeWorks[12].setFloat(next);
    if (next > context->m_TimerWork.getFloat()) {
        context->m_NativeWorks[12].setFloat(context->m_TimerWork.getFloat());
    }
    as::Context::current()->done();
    return last >= total;
}

/** The sine and the cosine of `deg` degrees. */
static void GetSinCos(f32 deg, f32& sin, f32& cos) {
    f32 rad = deg * 3.141592f / 180.0f;
    sin = nn::util::SinEst(rad);
    cos = nn::util::CosEst(rad);
    as::Context::current()->done();
}

const s32 COUNTDOWN_FLAG_DispOff = 4;

/** The script API of namespace `sub`. */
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
