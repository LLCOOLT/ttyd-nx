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

/** The NPCs that are set up and not removed, as Manager::getNpcList makes them. */
static std::list<wld::fld::npc::Npc*> GetNpcList(wld::fld::npc::Manager* manager) {
    std::list<wld::fld::npc::Npc*> list;
    for (wld::chr::Chr& chr : manager->m_ChrList) {
        bool active = chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const wld::chr::ChrType* type = static_cast<const wld::chr::ChrType*>(chr.getDefaultParam());
            wld::fld::npc::Npc* npc = nullptr;
            if (type->isKindOf(wld::fld::npc::Npc::GetStaticType())) {
                npc = static_cast<wld::fld::npc::Npc*>(&chr);
            }
            list.push_back(npc);
        }
    }
    return list;
}

/** The character is set up and not removed. */
static bool IsActive(const wld::chr::Chr& chr) {
    return chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
}

/** The name of the animation of the NPC's damage: its own one, else "ダメージ". */
static const char* GetDamageAnimName(wld::fld::npc::Npc* npc) {
    bool empty = npc->m_DamageAnim.empty();
    const char* name = npc->m_DamageAnim.c_str();
    return empty ? "ダメージ" : name;
}

/**
 * Sets the system's event flag (sys::SetSystemFlag(4, on)) and holds the field's shown NPCs while it is set.
 * An enemy's main action is paused, and resumed when the flag is cleared, unless the enemy is in a reaction,
 * locked or kept out of the event wait. Another NPC that walks ("歩き"), runs ("走り") or plays its damage
 * animation stands still ("静止"), and the animation's name is kept: clearing the flag plays it again, unless
 * it was the damage one.
 */
static void SetSystemFlag_Event(bool on) {
    sys::SetSystemFlag(4, on);
    std::list<wld::fld::npc::Npc*> npcs = GetNpcList(wld::fld::g_Manager->m_NpcManager);
    for (wld::fld::npc::Npc*& npc : npcs) {
        if (npc->isHidden()) {
            continue;
        }
        if (npc->m_IsEnemy) {
            bool active = IsActive(*npc);
            if (on) {
                if (active && !npc->m_Dead && (npc->m_Undead || npc->m_ExitReason == 0) && npc->isVisible() &&
                    !npc->m_DisableEventWait && !npc->m_StateLocked &&
                    !npc->isState(wld::fld::npc::NPC_STATE_REACTION) &&
                    !npc->isState(wld::fld::npc::NPC_STATE_REACTION_WIND)) {
                    npc->pauseMainAction();
                }
            } else {
                if (active && !npc->m_Dead && (npc->m_Undead || npc->m_ExitReason == 0) && npc->isVisible() &&
                    !npc->m_DisableEventWait && !npc->m_StateLocked &&
                    !npc->isState(wld::fld::npc::NPC_STATE_REACTION) &&
                    !npc->isState(wld::fld::npc::NPC_STATE_REACTION_WIND)) {
                    npc->resumeMainAction();
                }
            }
        } else {
            if (on) {
                as::string anim(npc->m_ModelLoads.m_AnimeNames[0].c_str());
                if (anim == "歩き" || anim == "走り" ||
                    anim == GetDamageAnimName(npc)) {
                    npc->m_ModelLoads.m_SavedAnime = npc->m_ModelLoads.m_AnimeNames[0];
                    npc->changeAnime("静止", 0, 0.0f, false, false);
                } else {
                    npc->m_ModelLoads.m_SavedAnime.clear();
                }
            } else {
                const char* prevName = npc->m_ModelLoads.m_SavedAnime.c_str();
                if (prevName != nullptr && !as::string(prevName).empty() &&
                    as::string(prevName) != GetDamageAnimName(npc)) {
                    npc->changeAnime(prevName, 0, 0.0f, false, false);
                }
            }
        }
    }
    as::Context::current()->done();
}


/** Sets or clears system flags. */
static void SetSystemFlag(u32 flag, bool on) {
    sys::SetSystemFlag(flag, on);
    as::Context::current()->done();
}

/** Whether one of the system flags `flag` is set and counts. */
static bool CheckSystemFlag(u32 flag) {
    u32 flags = sys::g_SystemFlags;
    u32 ignored = sys::g_SystemFlagsIgnored;
    as::Context::current()->done();
    return (flags & flag & ~ignored) != 0;
}

/** The number of frames since the game started. */
static s32 GetCounter() {
    as::Context::current()->done();
    return sys::g_Counter;
}

/** Sets how fast time passes on the field. */
static void SetFieldTimeStepScale(f32 scale) {
    sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Scale = scale;
    as::Context::current()->done();
}

/** The IETF tag of the game's language, such as "en-US". */
static as::string GetLanguageIETF() {
    as::Context::current()->done();
    sys::g_LanguageCode = nn::settings::LanguageCode::Make(sys::g_Language);
    return as::string(sys::g_LanguageCode.string);
}

/** Whether the game's language is an Asian one. */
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

/** Asks for the title screen. */
static void ReturnTitle() {
    wld::fld::g_Manager->m_ReturnTitle = true;
    as::Context::current()->done();
}

/** Asks for the staff credits. */
static void ReturnStaffCredit() {
    wld::fld::g_Manager->m_ReturnStaffCredit = true;
    as::Context::current()->done();
}

/** Sets whether the console waits longer before it dims the screen. */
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

/** Brings in the black bars of a cutscene. */
static void CinemaIn() {
    wld::fld::g_Manager->m_CinemaIn = true;
    as::Context::current()->done();
}

/** Takes the black bars away. */
static void CinemaOut() {
    wld::fld::g_Manager->m_CinemaOut = true;
    as::Context::current()->done();
}

/** Brings in the black bars at once. */
static void CinemaInQuick() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_CinemaIn = true;
    field->m_CinemaQuick = true;
    as::Context::current()->done();
}

/** Takes the black bars away at once. */
static void CinemaOutQuick() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_CinemaOut = true;
    field->m_CinemaQuick = true;
    as::Context::current()->done();
}

/** Whether the black bars are gone. */
static bool IsCinemaOut() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_CinemaIsOut;
}

/** Darkens the outside as Mario enters a house. */
static void HouseIn() {
    wld::fld::g_Manager->m_HouseIn = true;
    as::Context::current()->done();
}

/** Ends HouseIn as Mario leaves a house. */
static void HouseOut() {
    wld::fld::g_Manager->m_HouseOut = true;
    as::Context::current()->done();
}

/** HouseIn at once. */
static void HouseInQuick() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_HouseIn = true;
    field->m_HouseQuick = true;
    as::Context::current()->done();
}

/** HouseOut at once. */
static void HouseOutQuick() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_HouseOut = true;
    field->m_HouseQuick = true;
    as::Context::current()->done();
}

/** Whether the effect of HouseIn is over. */
static bool IsHouseOut() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_HouseIsOut;
}

/** Asks for the game over. */
static void RequestGameOver() {
    wld::fld::Manager* field = wld::fld::g_Manager;
    field->m_RequestGameOver = true;
    field->m_GameOverFrame = 0;
    as::Context::current()->done();
}

/** The date and time of the console. */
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

/** The date of the console as a number of days. */
static s32 GetCurrentTimeToDays() {
    as::Context::current()->done();
    nn::time::PosixTime now;
    nn::time::StandardUserSystemClock::GetCurrentTime(&now);
    nn::time::CalendarTime calendar;
    nn::time::CalendarAdditionalInfo info;
    nn::time::ToCalendarTime(&calendar, &info, now);
    return nn::time::DateToDays(calendar.year, calendar.month, calendar.day);
}

/** The date of a number of days. */
static void GetDaysToDate(s16& year, s8& month, s8& day, u64 days) {
    as::Context::current()->done();
    int y, m, d;
    nn::time::DaysToDate(&y, &m, &d, days);
    year = y;
    month = m;
    day = d;
}

/** The system's tick count. */
static u64 OSGetTime() {
    as::Context::current()->done();
    return nn::os::GetSystemTick().m_Value;
}

/** Seconds as system ticks. */
static u64 OSSecondsToTicks(u64 s) {
    as::Context::current()->done();
    nn::TimeSpan span = {static_cast<int64_t>(s * 1000000000)};
    return nn::os::ConvertToTick(span).m_Value;
}

/** System ticks as seconds. */
static u32 OSTicksToSeconds(u64 s) {
    as::Context::current()->done();
    nn::os::Tick tick = {static_cast<int64_t>(s)};
    return nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000000;
}

/** The date of `time`, in Japan's time zone. */
static void OSTicksToCalendarTime(u64 time, s16& year, s8& month, s8& day) {
    as::Context::current()->done();
    nn::time::PosixTime posix = {static_cast<int64_t>(time + 9 * 60 * 60) / (24 * 60 * 60) + 25569};
    nn::time::CalendarTime calendar;
    nn::time::ToCalendarTime(&calendar, nullptr, posix);
    year = calendar.year;
    month = calendar.month;
    day = calendar.day;
}

/** The script API of namespace `sys` (the namespace itself is registered elsewhere). */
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
