// The script namespace `sys`: system flags, the language, cut-scene bars, time and the clock.

#include <list>
#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "nn/oe/oe_IdleApi.h"
#include "nn/os/os_Tick.h"
#include "nn/time/time_Api.h"
#include "script/game.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"

// Sets the system's event flag (sys::SetSystemFlag(4, on)) and holds the field's NPCs while it is
// set: each NPC that is shown and not yet held stops its main action and stands still ("静止"),
// remembering its animation; clearing the flag resumes them and restores the animation (a walk
// one, "Walk_...", restarts).
// 0x710086ffc0
static void SetSystemFlag_Event(bool on) {
    sys::SetSystemFlag(4, on);
    std::list<wld::fld::npc::Npc*> npcs = wld::fld::g_Manager->m_NpcManager->getNpcList();
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc->isHidden()) {
            continue;
        }
        if (!npc->m_IsEnemy) {
            if (on) {
                as::string anim(npc->m_ModelLoads.m_AnimeNames[0].c_str());
                const char* dmg = npc->m_DamageAnim.empty() ? "ダメージ" : npc->m_DamageAnim.c_str();
                if (anim != "歩き" && anim != "走り" && anim != dmg) {
                    auto mut_r18 = npc->m_ModelLoads.m_AnimeNames;
                    mut_r18[1] = npc->m_ModelLoads.m_AnimeNames[0];
                    npc->changeAnime("静止", 0.0f, 0, false, false);
                }
            } else {
                const char* prevName = npc->m_ModelLoads.m_AnimeNames[1].c_str();
                if (prevName != nullptr && !as::string(prevName).empty()) {
                    const char* dmg = npc->m_DamageAnim.empty() ? "ダメージ" : npc->m_DamageAnim.c_str();
                    if (as::string(prevName) != dmg) {
                        npc->changeAnime(prevName, 0.0f, 0, false, false);
                    }
                }
            }
        } else {
            bool active = npc->m_ExistState != wld::chr::EXIST_STATE_REMOVED && npc->m_StateReady;
            if (active && !npc->m_Dead && (npc->m_Undead ? npc->isVisible() : npc->m_ExitReason == 0) &&
                !npc->m_DisableEventWait && !npc->m_StateLocked) {
                wld::base::State<wld::fld::npc::Npc>* state = npc->m_StateMachine->m_Current;
                if (state != nullptr && (state->m_Id == wld::fld::npc::NPC_STATE_REACTION ||
                                         state->m_Id == wld::fld::npc::NPC_STATE_REACTION_WIND)) {
                    continue;
                }
                if (on) {
                    npc->pauseMainAction();
                } else {
                    npc->resumeMainAction();
                }
            }
        }
    }
    as::Context::current()->done();
}


static void SetSystemFlag(u32 flag, bool on) {
    sys::SetSystemFlag(flag, on);
    as::Context::current()->done();
}

static bool CheckSystemFlag(u32 flag) {
    u32 flags = sys::g_SystemFlags;
    u32 ignored = sys::g_SystemFlagsIgnored;
    as::Context::current()->done();
    return (flags & flag & ~ignored) != 0;
}

static s32 GetCounter() {
    as::Context::current()->done();
    return sys::g_Counter;
}

static void SetFieldTimeStepScale(f32 scale) {
    sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Scale = scale;
    as::Context::current()->done();
}

static as::string GetLanguageIETF() {
    as::Context::current()->done();
    sys::g_LanguageCode = nn::settings::LanguageCode::Make(sys::g_Language);
    return as::string(sys::g_LanguageCode.string);
}

static bool IsLanguageAsia() {
    as::Context::current()->done();
    switch (sys::g_Language) {
    case nn::settings::Language_Japanese:
    case nn::settings::Language_Chinese:
    case nn::settings::Language_Korean:
    case nn::settings::Language_Taiwanese:
    case nn::settings::Language_SimplifiedChinese:
    case nn::settings::Language_TraditionalChinese:
        return true;
    default:
        return false;
    }
}

static void ReturnTitle() {
    wld::fld::g_Manager->m_ReturnTitle = true;
    as::Context::current()->done();
}

static void ReturnStaffCredit() {
    wld::fld::g_Manager->m_ReturnStaffCredit = true;
    as::Context::current()->done();
}

static void SetUserInactivityDetectionTimeExtended(bool isExtended) {
    bool extended = nn::oe::IsUserInactivityDetectionTimeExtended();
    if (isExtended) {
        if (!extended) {
            nn::oe::SetUserInactivityDetectionTimeExtended(isExtended);
        }
    } else if (extended) {
        nn::oe::SetUserInactivityDetectionTimeExtended(isExtended);
    }

    as::Context::current()->done();
}

static void CinemaIn() {
    wld::fld::g_Manager->m_CinemaIn = true;
    as::Context::current()->done();
}

static void CinemaOut() {
    wld::fld::g_Manager->m_CinemaOut = true;
    as::Context::current()->done();
}

static void CinemaInQuick() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_CinemaIn = true;
    field->m_CinemaQuick = true;
    as::Context::current()->done();
}

static void CinemaOutQuick() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_CinemaOut = true;
    field->m_CinemaQuick = true;
    as::Context::current()->done();
}

static bool IsCinemaOut() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_CinemaIsOut;
}

static void HouseIn() {
    wld::fld::g_Manager->m_HouseIn = true;
    as::Context::current()->done();
}

static void HouseOut() {
    wld::fld::g_Manager->m_HouseOut = true;
    as::Context::current()->done();
}

static void HouseInQuick() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_HouseIn = true;
    field->m_HouseQuick = true;
    as::Context::current()->done();
}

static void HouseOutQuick() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_HouseOut = true;
    field->m_HouseQuick = true;
    as::Context::current()->done();
}

static bool IsHouseOut() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_HouseIsOut;
}

static void RequestGameOver() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_RequestGameOver = true;
    field->m_GameOverFrame = 0;
    as::Context::current()->done();
}

static void GetCurrentTime(s16& year, s8& month, s8& day, s8& hour, s8& minute, s8& second) {
    as::Context::current()->done();
    nn::time::PosixTime now;
    nn::time::StandardUserSystemClock::GetCurrentTime(&now);
    nn::time::CalendarTime calendar;
    nn::time::CalendarAdditionalInfo info;
    nn::time::ToCalendarTime(&calendar, &info, now);
    year = calendar.year;
    month = calendar.month;
    day = calendar.day;
    hour = calendar.hour;
    minute = calendar.minute;
    second = calendar.second;
}

static s32 GetCurrentTimeToDays() {
    as::Context::current()->done();
    nn::time::PosixTime now;
    nn::time::StandardUserSystemClock::GetCurrentTime(&now);
    nn::time::CalendarTime calendar;
    nn::time::CalendarAdditionalInfo info;
    nn::time::ToCalendarTime(&calendar, &info, now);
    return nn::time::DateToDays(calendar.year, calendar.month, calendar.day);
}

static void GetDaysToDate(s16& year, s8& month, s8& day, u64 days) {
    as::Context::current()->done();
    int y, m, d;
    nn::time::DaysToDate(&y, &m, &d, days);
    year = y;
    month = m;
    day = d;
}

static u64 OSGetTime() {
    as::Context::current()->done();
    return nn::os::GetSystemTick().m_Value;
}

static u64 OSSecondsToTicks(u64 s) {
    as::Context::current()->done();
    nn::TimeSpan span = {static_cast<int64_t>(s * 1000000000)};
    return nn::os::ConvertToTick(span).m_Value;
}

static u32 OSTicksToSeconds(u64 s) {
    as::Context::current()->done();
    nn::os::Tick tick = {static_cast<int64_t>(s)};
    return nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000000;
}

static void OSTicksToCalendarTime(u64 time, s16& year, s8& month, s8& day) {
    as::Context::current()->done();
    nn::time::PosixTime posix = {static_cast<int64_t>(time + 9 * 60 * 60) / (24 * 60 * 60) + 25569};
    nn::time::CalendarTime calendar;
    nn::time::ToCalendarTime(&calendar, nullptr, posix);
    year = calendar.year;
    month = calendar.month;
    day = calendar.day;
}

// The script API of namespace `sys` (the namespace itself is registered elsewhere).
static as::RegisterGlobalProperty s_STOP("sys", "const as_s32 STOP", &sys::SYSTEM_FLAG_STOP);
static as::RegisterGlobalProperty s_BERO("sys", "const as_s32 BERO", &sys::SYSTEM_FLAG_BERO);
static as::RegisterGlobalProperty s_EVENT("sys", "const as_s32 EVENT", &sys::SYSTEM_FLAG_EVENT);
static as::RegisterGlobalProperty s_ITEMGET("sys", "const as_s32 ITEMGET", &sys::SYSTEM_FLAG_ITEMGET);
static as::RegisterGlobalProperty s_MENU("sys", "const as_s32 MENU", &sys::SYSTEM_FLAG_MENU);
static as::RegisterGlobalProperty s_PAUSE("sys", "const as_s32 PAUSE", &sys::SYSTEM_FLAG_PAUSE);
static as::RegisterGlobalProperty s_DebugPause("sys", "const as_s32 DebugPause", &sys::SYSTEM_FLAG_DEBUG_PAUSE);
static as::RegisterGlobalProperty s_Btl("sys", "const as_s32 Btl", &sys::SYSTEM_FLAG_BTL);
static as::RegisterGlobalProperty s_BtlUnit("sys", "const as_s32 BtlUnit", &sys::SYSTEM_FLAG_BTL_UNIT);
static as::RegisterGlobalFunction s_SetSystemFlag("sys", asFUNCTION(SetSystemFlag), "void SetSystemFlag(as_u32 flag, bool is_on)");
static as::RegisterGlobalFunction s_CheckSystemFlag("sys", asFUNCTION(CheckSystemFlag), "bool CheckSystemFlag(as_u32 flag)");
static as::RegisterGlobalFunction s_SetSystemFlag_Event("sys", asFUNCTION(SetSystemFlag_Event), "void SetSystemFlag_Event(bool is_on )");
static as::RegisterGlobalFunction s_GetCounter("sys", asFUNCTION(GetCounter), "int GetCounter()");
static as::RegisterGlobalFunction s_SetFieldTimeStepScale("sys", asFUNCTION(SetFieldTimeStepScale), "void SetFieldTimeStepScale(as_f32 scale)");
static as::RegisterGlobalFunction s_GetLanguageIETF("sys", asFUNCTION(GetLanguageIETF), "string GetLanguageIETF()");
static as::RegisterGlobalFunction s_IsLanguageAsia("sys", asFUNCTION(IsLanguageAsia), "bool IsLanguageAsia()");
static as::RegisterGlobalFunction s_ReturnTitle("sys", asFUNCTION(ReturnTitle), "void ReturnTitle()");
static as::RegisterGlobalFunction s_ReturnStaffCredit("sys", asFUNCTION(ReturnStaffCredit), "void ReturnStaffCredit()");
static as::RegisterGlobalFunction s_SetUserInactivityDetectionTimeExtended("sys", asFUNCTION(SetUserInactivityDetectionTimeExtended), "void SetUserInactivityDetectionTimeExtended(bool isExtended)");
static as::RegisterGlobalFunction s_CinemaIn("sys", asFUNCTION(CinemaIn), "void CinemaIn()");
static as::RegisterGlobalFunction s_CinemaOut("sys", asFUNCTION(CinemaOut), "void CinemaOut()");
static as::RegisterGlobalFunction s_CinemaInQuick("sys", asFUNCTION(CinemaInQuick), "void CinemaInQuick()");
static as::RegisterGlobalFunction s_CinemaOutQuick("sys", asFUNCTION(CinemaOutQuick), "void CinemaOutQuick()");
static as::RegisterGlobalFunction s_IsCinemaOut("sys", asFUNCTION(IsCinemaOut), "bool IsCinemaOut()");
static as::RegisterGlobalFunction s_HouseIn("sys", asFUNCTION(HouseIn), "void HouseIn()");
static as::RegisterGlobalFunction s_HouseOut("sys", asFUNCTION(HouseOut), "void HouseOut()");
static as::RegisterGlobalFunction s_HouseInQuick("sys", asFUNCTION(HouseInQuick), "void HouseInQuick()");
static as::RegisterGlobalFunction s_HouseOutQuick("sys", asFUNCTION(HouseOutQuick), "void HouseOutQuick()");
static as::RegisterGlobalFunction s_IsHouseOut("sys", asFUNCTION(IsHouseOut), "bool IsHouseOut()");
static as::RegisterGlobalFunction s_RequestGameOver("sys", asFUNCTION(RequestGameOver), "void RequestGameOver()");
static as::RegisterGlobalFunction s_GetCurrentTime("sys", asFUNCTION(GetCurrentTime), "void GetCurrentTime(as_s16& year, as_s8& month, as_s8& day, as_s8& hour, as_s8& minute, as_s8& second)");
static as::RegisterGlobalFunction s_GetCurrentTimeToDays("sys", asFUNCTION(GetCurrentTimeToDays), "int GetCurrentTimeToDays()");
static as::RegisterGlobalFunction s_GetDaysToDate("sys", asFUNCTION(GetDaysToDate), "void GetDaysToDate(as_s16& year, as_s8& month, as_s8& day, as_u64 days)");
static as::RegisterGlobalFunction s_OSGetTime("sys", asFUNCTION(OSGetTime), "as_u64 OSGetTime()");
static as::RegisterGlobalFunction s_OSSecondsToTicks("sys", asFUNCTION(OSSecondsToTicks), "as_u64 OSSecondsToTicks(as_u64 s)");
static as::RegisterGlobalFunction s_OSTicksToSeconds("sys", asFUNCTION(OSTicksToSeconds), "uint32_t OSTicksToSeconds(as_u64 s)");
static as::RegisterGlobalFunction s_OSTicksToCalendarTime("sys", asFUNCTION(OSTicksToCalendarTime), "void OSTicksToCalendarTime(as_u64 time, as_s16& year, as_s8& month, as_s8& day)");
