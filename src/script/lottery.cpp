// The script namespace `lottery`: the lottery shop's state in the pouch (lottery::Lottery).

#include <stddef.h>

#include "as/context.h"
#include "as/register.h"
#include "lottery/lottery.h"
#include "pouch/pouch.h"

using lottery::Lottery;
using pouch::g_PouchData;

/** Whether all flags `v` of the lottery are set. */
static bool IsFlgOn(u16 v) {
    as::Context::current()->done();
    return (v & ~g_PouchData->lottery.flag) == 0;
}

/** Sets flags of the lottery. */
static void FlgOn(u16 v) {
    g_PouchData->lottery.flag |= v;
    as::Context::current()->done();
}

/** Clears flags of the lottery. */
static void FlgOff(u16 v) {
    g_PouchData->lottery.flag &= ~v;
    as::Context::current()->done();
}

/** All flags of the lottery. */
static u16 GetFlg() {
    as::Context::current()->done();
    return g_PouchData->lottery.flag;
}

/** Replaces all flags of the lottery. */
static void SetFlg(u16 v) {
    g_PouchData->lottery.flag = v;
    as::Context::current()->done();
}

/** The time kept for today's draw of the lottery. */
static u64 GetTodayTime() {
    as::Context::current()->done();
    return g_PouchData->lottery.todaytime;
}

/** Sets the time kept for today's draw of the lottery. */
static void SetTodayTime(u64 v) {
    g_PouchData->lottery.todaytime = v;
    as::Context::current()->done();
}

/** The number drawn today. */
static s16 GetTodayNum() {
    as::Context::current()->done();
    return g_PouchData->lottery.todaynum;
}

/** Sets the number drawn today. */
static void SetTodayNum(s16 v) {
    g_PouchData->lottery.todaynum = v;
    as::Context::current()->done();
}

/** When Mario bought his lottery ticket. */
static u64 GetBuyTime() {
    as::Context::current()->done();
    return g_PouchData->lottery.buytime;
}

/** Sets when Mario bought his lottery ticket. */
static void SetBuyTime(u64 v) {
    g_PouchData->lottery.buytime = v;
    as::Context::current()->done();
}

/** The number on Mario's lottery ticket. */
static s16 GetBuyNum() {
    as::Context::current()->done();
    return g_PouchData->lottery.buynum;
}

/** Sets the number on Mario's lottery ticket. */
static void SetBuyNum(s16 v) {
    g_PouchData->lottery.buynum = v;
    as::Context::current()->done();
}

/** The winning number for the first prize. */
static s16 GetFirst() {
    as::Context::current()->done();
    return g_PouchData->lottery.first;
}

/** Sets the winning number for the first prize. */
static void SetFirst(s16 v) {
    g_PouchData->lottery.first = v;
    as::Context::current()->done();
}

/** The winning number for the second prize. */
static s16 GetSecond() {
    as::Context::current()->done();
    return g_PouchData->lottery.second;
}

/** Sets the winning number for the second prize. */
static void SetSecond(s16 v) {
    g_PouchData->lottery.second = v;
    as::Context::current()->done();
}

/** The winning number for the third prize. */
static s16 GetThird() {
    as::Context::current()->done();
    return g_PouchData->lottery.third;
}

/** Sets the winning number for the third prize. */
static void SetThird(s16 v) {
    g_PouchData->lottery.third = v;
    as::Context::current()->done();
}

/** The winning number for the fourth prize. */
static s16 GetForth() {
    as::Context::current()->done();
    return g_PouchData->lottery.forth;
}

/** Sets the winning number for the fourth prize. */
static void SetForth(s16 v) {
    g_PouchData->lottery.forth = v;
    as::Context::current()->done();
}

/** When the lottery was last checked in the way `index` (LOTTERY_ACCESS_TYPE_*). Guess: from the names. */
static u64 GetAccessTime(s32 index) {
    as::Context::current()->done();
    return g_PouchData->lottery.accesstime[index];
}

/** Sets when the lottery was last checked in the way `index`. Guess: from the names. */
static void SetAccessTime(s32 index, u64 v) {
    as::Context::current()->done();
    g_PouchData->lottery.accesstime[index] = v;
}

/** The factory of the script type `Lottery`: the pouch's lottery. */
static Lottery* GetLottery() {
    return &g_PouchData->lottery;
}

namespace lottery {

/** When the lottery was last checked in the way `index` (LOTTERY_ACCESS_TYPE_*). Guess: from the names. */
u64 Lottery::get_accesstime(s32 index) const {
    return accesstime[index];
}

/** Sets when the lottery was last checked in the way `index`. */
void Lottery::set_accesstime(s32 index, u64 v) {
    accesstime[index] = v;
}

}  // namespace lottery

using namespace lottery;

/** The script API of namespace `lottery`. */
static as::RegisterGlobalFunction s_IsFlgOn("lottery", asFUNCTION(IsFlgOn), "bool IsFlgOn(as_u16 v)");
static as::RegisterGlobalFunction s_FlgOn("lottery", asFUNCTION(FlgOn), "void FlgOn(as_u16 v)");
static as::RegisterGlobalFunction s_FlgOff("lottery", asFUNCTION(FlgOff), "void FlgOff(as_u16 v)");
static as::RegisterGlobalFunction s_GetFlg("lottery", asFUNCTION(GetFlg), "as_u16 GetFlg()");
static as::RegisterGlobalFunction s_SetFlg("lottery", asFUNCTION(SetFlg), "void SetFlg(as_u16 v)");
static as::RegisterGlobalFunction s_GetTodayTime("lottery", asFUNCTION(GetTodayTime), "as_u64 GetTodayTime()");
static as::RegisterGlobalFunction s_SetTodayTime("lottery", asFUNCTION(SetTodayTime), "void SetTodayTime(as_u64 v)");
static as::RegisterGlobalFunction s_GetTodayNum("lottery", asFUNCTION(GetTodayNum), "as_s16 GetTodayNum()");
static as::RegisterGlobalFunction s_SetTodayNum("lottery", asFUNCTION(SetTodayNum), "void SetTodayNum(as_s16 v)");
static as::RegisterGlobalFunction s_GetBuyTime("lottery", asFUNCTION(GetBuyTime), "as_u64 GetBuyTime()");
static as::RegisterGlobalFunction s_SetBuyTime("lottery", asFUNCTION(SetBuyTime), "void SetBuyTime(as_u64 v)");
static as::RegisterGlobalFunction s_GetBuyNum("lottery", asFUNCTION(GetBuyNum), "as_s16 GetBuyNum()");
static as::RegisterGlobalFunction s_SetBuyNum("lottery", asFUNCTION(SetBuyNum), "void SetBuyNum(as_s16 v)");
static as::RegisterGlobalFunction s_GetFirst("lottery", asFUNCTION(GetFirst), "as_s16 GetFirst()");
static as::RegisterGlobalFunction s_SetFirst("lottery", asFUNCTION(SetFirst), "void SetFirst(as_s16 v)");
static as::RegisterGlobalFunction s_GetSecond("lottery", asFUNCTION(GetSecond), "as_s16 GetSecond()");
static as::RegisterGlobalFunction s_SetSecond("lottery", asFUNCTION(SetSecond), "void SetSecond(as_s16 v)");
static as::RegisterGlobalFunction s_GetThird("lottery", asFUNCTION(GetThird), "as_s16 GetThird()");
static as::RegisterGlobalFunction s_SetThird("lottery", asFUNCTION(SetThird), "void SetThird(as_s16 v)");
static as::RegisterGlobalFunction s_GetForth("lottery", asFUNCTION(GetForth), "as_s16 GetForth()");
static as::RegisterGlobalFunction s_SetForth("lottery", asFUNCTION(SetForth), "void SetForth(as_s16 v)");
static as::RegisterGlobalFunction s_GetAccessTime("lottery", asFUNCTION(GetAccessTime), "as_u64 GetAccessTime(int index)");
static as::RegisterGlobalFunction s_SetAccessTime("lottery", asFUNCTION(SetAccessTime), "void SetAccessTime(int index, as_u64 v)");
static as::RegisterObjectType s_Type_Lottery("lottery", "Lottery", 0, asOBJ_REF | asOBJ_NOCOUNT);
static as::RegisterObjectBehaviour s_Factory("lottery", "Lottery", asFUNCTION(GetLottery), "Lottery@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectProperty s_Prop_flag("lottery", "Lottery", "u16 flag", offsetof(Lottery, flag));
static as::RegisterObjectProperty s_Prop_todaytime("lottery", "Lottery", "u64 todaytime", offsetof(Lottery, todaytime));
static as::RegisterObjectProperty s_Prop_todaynum("lottery", "Lottery", "s16 todaynum", offsetof(Lottery, todaynum));
static as::RegisterObjectProperty s_Prop_buytime("lottery", "Lottery", "u64 buytime", offsetof(Lottery, buytime));
static as::RegisterObjectProperty s_Prop_buynum("lottery", "Lottery", "s16 buynum", offsetof(Lottery, buynum));
static as::RegisterObjectProperty s_Prop_first("lottery", "Lottery", "s16 first", offsetof(Lottery, first));
static as::RegisterObjectProperty s_Prop_second("lottery", "Lottery", "s16 second", offsetof(Lottery, second));
static as::RegisterObjectProperty s_Prop_third("lottery", "Lottery", "s16 third", offsetof(Lottery, third));
static as::RegisterObjectProperty s_Prop_forth("lottery", "Lottery", "s16 forth", offsetof(Lottery, forth));
static as::RegisterObjectMethod s_get_accesstime("lottery", "Lottery", asMETHOD(Lottery, get_accesstime), "as_u64 get_accesstime(int index) const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_set_accesstime("lottery", "Lottery", asMETHOD(Lottery, set_accesstime), "void set_accesstime(int index, as_u64 v) property", asCALL_THISCALL);
static as::RegisterGlobalProperty s_LOTTERY_ACCESS_TYPE_TALK("lottery", "const as_s32 LOTTERY_ACCESS_TYPE_TALK", &LOTTERY_ACCESS_TYPE_TALK);
static as::RegisterGlobalProperty s_LOTTERY_ACCESS_TYPE_KEIJIBAN("lottery", "const as_s32 LOTTERY_ACCESS_TYPE_KEIJIBAN", &LOTTERY_ACCESS_TYPE_KEIJIBAN);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_Init("lottery", "as_s32 LOTTERY_FLAG_Init", &LOTTERY_FLAG_Init);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_Buy("lottery", "as_s32 LOTTERY_FLAG_Buy", &LOTTERY_FLAG_Buy);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_Error("lottery", "as_s32 LOTTERY_FLAG_Error", &LOTTERY_FLAG_Error);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_ReBuy("lottery", "as_s32 LOTTERY_FLAG_ReBuy", &LOTTERY_FLAG_ReBuy);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_TodayFirst("lottery", "as_s32 LOTTERY_FLAG_TodayFirst", &LOTTERY_FLAG_TodayFirst);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_ATARI_1("lottery", "as_s32 LOTTERY_FLAG_ATARI_1", &LOTTERY_FLAG_ATARI_1);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_ATARI_2("lottery", "as_s32 LOTTERY_FLAG_ATARI_2", &LOTTERY_FLAG_ATARI_2);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_ATARI_3("lottery", "as_s32 LOTTERY_FLAG_ATARI_3", &LOTTERY_FLAG_ATARI_3);
static as::RegisterGlobalProperty s_LOTTERY_FLAG_ATARI_4("lottery", "as_s32 LOTTERY_FLAG_ATARI_4", &LOTTERY_FLAG_ATARI_4);
