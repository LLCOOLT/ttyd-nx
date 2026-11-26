// The script namespace `msg::pm2`: talking to characters, selection windows and battle messages.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include <string>
#include <vector>
#include <string.h>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "msg/handle.h"
#include "msg/message.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "ui/hud/selector.h"

#define HIDDEN __attribute__((visibility("hidden")))

namespace msg {
namespace pm2 {

// The values a message's text inserts (Message::m_Values), as the Print natives pass them on.
// The destructor is out of line in main (0x710029a3dc).
struct InsertValues {
    ~InsertValues();

    Message::Value values[8] = {0, 0, 0, 0, 0, 0, 0, 0};
};

// The values and whether the native set them.
struct PrintValues {
    InsertValues values;
    bool set;
};

// What a message calls when it closes (the Print*Callback natives).
using PrintCallbackFunc = void (*)();

// Opens the message `label` the first time, then tells whether it has closed (0x710096de30).
// `result`, `state` and `toge` are the native's work variables, `pos` where the tail points.
bool PrintCore(bool first, s32* result, s32* state, u32* toge, s32 index, const math::Vec3* pos, bool direct,
               const char* label, PrintCallbackFunc callback, const char* speaker, wld::chr::ChrHandle chr,
               PrintValues values, std::string voice, std::string talk, std::string stay, f32 voicePan);

}  // namespace pm2
}  // namespace msg

namespace msg {
namespace pm2 {

// The script function a Print*Callback message calls when it closes (0x71025af6f8).
std::string g_CallbackFunc = "";
// Where the balloon's tail points (TogeSetPos, TogeNoneSetPos2D; 0x71025af710).
__attribute__((used)) math::Vec3 g_TogePos;  // FAKE: see READ_BY_UNDECOMPILED
// The voice the next message speaks with (SetVoice; 0x71025af720).
std::string g_Voice = "";
// The sound a selection window plays when it closes (SettingSelectCloseSE; 0x71025af738).
std::string g_SelectCloseSE = "";
// Message indices the field's update walks (0x71025af750).
std::vector<s32> g_MessageIndices;

}  // namespace pm2
}  // namespace msg

// How the next balloon's tail is placed (TogeNone, TogeLeft, TogeSetPos, ...).
const u32 TOGE_NONE = 0x1;         // no tail
const u32 TOGE_POS = 0x2;          // points at g_TogePos
const u32 TOGE_2D = 0x1000000;     // g_TogePos is a screen position
const u32 TOGE_SIDE = 0x400000;
const u32 TOGE_CORNER = 0x800000;
const u32 TOGE_UP = 0x20000000;    // the balloon is above its speaker
const u32 TOGE_RIGHT = 0x40000000;
const u32 TOGE_FIXED = 0x80000000; // a fixed side (left unless TOGE_RIGHT)

// The settings the natives make for the next message.
// FAKE: `used` keeps their stores while the natives that read them (Print*, Select*) are not
// decompiled; without readers link-time optimisation deletes the stores.
#define READ_BY_UNDECOMPILED __attribute__((used))
READ_BY_UNDECOMPILED static f32 s_VoicePan;
READ_BY_UNDECOMPILED static s32 s_SelectCursorDisable = -1;
READ_BY_UNDECOMPILED static s32 s_SelectCursorDefault;
READ_BY_UNDECOMPILED static bool s_SelectCancelPlusMinus;
READ_BY_UNDECOMPILED static u32 s_TogeFlags;
// Where the next message window goes (IndexSet*: one of the fixed positions).
READ_BY_UNDECOMPILED static s32 s_Index;
// The coins and Monte (star points) a selection window shows by each choice.
// Separate variables: the natives store each with its own adrp, which an array merges into stp.
READ_BY_UNDECOMPILED static s32 s_SelectCoin0, s_SelectCoin1, s_SelectCoin2, s_SelectCoin3, s_SelectCoin4,
    s_SelectCoin5, s_SelectCoin6, s_SelectCoin7;
READ_BY_UNDECOMPILED static s32 s_SelectMonte0, s_SelectMonte1, s_SelectMonte2, s_SelectMonte3, s_SelectMonte4,
    s_SelectMonte5, s_SelectMonte6, s_SelectMonte7;

namespace msg {
namespace pm2 {

// Script constants (registered by address).
const s32 MSGCB_TYPE_START = 0;
const s32 MSGCB_TYPE_END = 1;
const s32 MSGCB_TYPE_BEFOREKEY = 2;
const s32 MSGCB_TYPEE_AFTERKEY = 3;
const s32 MSGCB_TYPE_LINEFEED = 4;
const s32 MSGCB_TYPE_CELL = 5;

}  // namespace pm2
}  // namespace msg

static void SetTalkPose(as::string& talk, const as::string& stay) {
    s32 window = as::Context::current()->m_InheritWork[0].refInt();
    ui::hud::SetMessageTalkPose(window, talk.c_str(), stay.c_str());
    as::Context::current()->done();
}

static void SetVoice(const as::string& voice) {
    const as::basic_string& text = voice;
    msg::pm2::g_Voice.assign(text.data(), text.size());
    as::Context::current()->done();
}

static void DisableVoice() {
    msg::pm2::g_Voice = "Disable";
    as::Context::current()->done();
}

static void EnableVoice() {
    msg::pm2::g_Voice = "Enable";
    as::Context::current()->done();
}

static void SetVoicePan(f32 pan) {
    s_VoicePan = pan;
    as::Context::current()->done();
}

static void SettingSelectCursorDisable(s32 cursorDisable) {
    s_SelectCursorDisable = cursorDisable;
    as::Context::current()->done();
}

static void SettingSelectCursorDefault(s32 cursorDefault) {
    s_SelectCursorDefault = cursorDefault;
    as::Context::current()->done();
}

static void SettingSelectCancelPlusMinus() {
    s_SelectCancelPlusMinus = true;
    as::Context::current()->done();
}

static void SettingSelectCloseSE(const as::string& closeSE) {
    const as::basic_string& text = closeSE;
    msg::pm2::g_SelectCloseSE.assign(text.data(), text.size());
    as::Context::current()->done();
}

static void SettingSelectCoin(s32 coin0, s32 coin1, s32 coin2, s32 coin3, s32 coin4, s32 coin5, s32 coin6,
                              s32 coin7) {
    s_SelectCoin0 = coin0;
    s_SelectCoin1 = coin1;
    s_SelectCoin2 = coin2;
    s_SelectCoin3 = coin3;
    s_SelectCoin4 = coin4;
    s_SelectCoin5 = coin5;
    s_SelectCoin6 = coin6;
    s_SelectCoin7 = coin7;
    as::Context::current()->done();
}

static void SettingSelectMonte(s32 monte0, s32 monte1, s32 monte2, s32 monte3, s32 monte4, s32 monte5,
                               s32 monte6, s32 monte7) {
    s_SelectMonte0 = monte0;
    s_SelectMonte1 = monte1;
    s_SelectMonte2 = monte2;
    s_SelectMonte3 = monte3;
    s_SelectMonte4 = monte4;
    s_SelectMonte5 = monte5;
    s_SelectMonte6 = monte6;
    s_SelectMonte7 = monte7;
    as::Context::current()->done();
}

static void Print(const as::string& msg) {
    const char* label = msg.c_str();
    s32& result = as::Context::current()->m_InheritWork[0].refInt();
    s32& state = as::Context::current()->m_NativeWork.refInt();
    s32& toge = as::Context::current()->m_NativeWork2.refInt();
    f32& x = as::Context::current()->m_NativeWorks[0].refFloat();
    f32& y = as::Context::current()->m_NativeWorks[1].refFloat();
    f32& z = as::Context::current()->m_NativeWorks[2].refFloat();
    as::string voice(msg::pm2::g_Voice.c_str());
    f32 pan = s_VoicePan;
    s32 index = 0;
    if (as::Context::running()->isFirstCall()) {
        result = 0;
        index = s_Index;
        u32 flags = s_TogeFlags;
        s_TogeFlags = 0;
        state = 0;
        toge = flags;
        x = msg::pm2::g_TogePos.get_x();
        y = msg::pm2::g_TogePos.get_y();
        z = msg::pm2::g_TogePos.get_z();
        msg::pm2::g_TogePos = math::Vec3();
        msg::pm2::g_Voice = "";
        s_Index = 0;
        s_VoicePan = 0.0f;
    }
    bool first = as::Context::running()->isFirstCall();
    math::Vec3 pos(x, y, z);
    bool closed = msg::pm2::PrintCore(first, &result, &state, reinterpret_cast<u32*>(&toge), index, &pos, false,
                                      label, nullptr, nullptr, wld::chr::ChrHandle(), msg::pm2::PrintValues(),
                                      voice.c_str(), "会話", "静止", pan);
    as::Context* context = as::Context::current();
    if (!closed) {
        context->wait();
        return;
    }
    context->done();
}

HIDDEN void PrintCallback(const as::string& msg, const as::string& callbackFunc);

HIDDEN void PrintCallbackInsert(const as::string& msg, const as::string& callbackFunc, s32 num, as::Variable arg0, as::Variable arg1, as::Variable arg2, as::Variable arg3);

HIDDEN void Print(wld::chr::ChrHandle handle, const as::string& msg);

HIDDEN void Print(wld::chr::ChrHandle handle, const as::string& msg, const as::string& talk, const as::string& stay);

HIDDEN void Print(wld::chr::ChrHandle handle, const as::string& msg, const as::string& callbackFunc);

HIDDEN void PrintPlayer(wld::fld::player::PlayerHandle handle, const as::string& msg);

HIDDEN void PrintPlayer(wld::fld::player::PlayerHandle handle, const as::string& msg, const as::string& talk, const as::string& stay);

HIDDEN void PrintPlayer(wld::fld::player::PlayerHandle handle, const as::string& msg, const as::string& callbackFunc);

HIDDEN void ChangePrintTarget(wld::fld::npc::NpcHandle handle);

HIDDEN void PrintAdd(const as::string& msg);

HIDDEN void PrintInsert(const as::string& msg, s32 num, as::Variable arg0, as::Variable arg1, as::Variable arg2, as::Variable arg3);

HIDDEN void PrintNpcInsert(wld::fld::npc::NpcHandle handle, const as::string& msg, s32 num, as::Variable arg0, as::Variable arg1, as::Variable arg2, as::Variable arg3);

HIDDEN void PrintAddInsert(const as::string& msg, s32 num, as::Variable arg0, as::Variable arg1, as::Variable arg2, as::Variable arg3);

HIDDEN s32 SelectFilter(const as::string& msg, bool sel0, bool sel1, bool sel2, bool sel3, bool sel4, bool sel5, bool sel6, bool sel7);

static s32 Select(const as::string& msg) {
    return SelectFilter(msg, true, true, true, true, true, true, true, true);
}

HIDDEN s32 Select(const as::string& msg, const math::Vec3& pos);

HIDDEN s32 SelectInsert(const as::string& msg, s32 num, as::Variable arg0, as::Variable arg1, as::Variable arg2, as::Variable arg3);

HIDDEN void Continue();

static void Close(const as::string& msg) {
    bool first = as::Context::running()->isFirstCall();
    const char* name = msg.c_str();
    if (first) {
        ui::hud::CloseMessage(name);
    }
    as::Context::current()->done();
}

static bool IsClose(const as::string& msg) {
    bool closed = ui::hud::IsMessageClosed(msg.c_str());
    as::Context::current()->done();
    return closed;
}

HIDDEN void PrintParty(const as::string& msg, const as::string& talk, const as::string& stay);

static void PrintParty(const as::string& msg) {
    PrintParty(msg, "会話", "静止");
}

HIDDEN void PrintPartyCallback(const as::string& msg, const as::string& callbackFunc);

// The suffix of the following party member's messages, by party id (0x7100edc0c8).
// FAKE: used. Otherwise link-time optimisation sees the table is never written and turns it into
// one of relative offsets; the game indexes absolute pointers.
__attribute__((used)) static const char* s_PartyMessageSuffix[] = {
    "", "_kur", "_nok", "_bom", "_yos", "_win", "_viv", "_chu",
};

// The message of the following party member (msg + its suffix) is built here (0x71025b0b7c).
static char s_PartyMessage[0x100];

// The following party member's version of a message.
static as::string PartyMessage(const as::string& msg) {
    return msg + s_PartyMessageSuffix[pouch::g_PouchData->followingParty];
}

static void PrintAddPartyAuto(const as::string& msg) {
    PrintAdd(PartyMessage(msg));
}

static void PrintPartyAuto(const as::string& msg, const as::string& talk, const as::string& stay) {
    const char* text = msg.c_str();
    s32 party = pouch::g_PouchData->followingParty;
    strcpy(s_PartyMessage, text);
    strcat(s_PartyMessage, s_PartyMessageSuffix[party]);
    PrintParty(as::string(s_PartyMessage), talk, stay);
}

static void PrintPartyAuto(const as::string& msg) {
    PrintPartyAuto(msg, "会話", "静止");
}

HIDDEN void PrintExParty(const as::string& msg);

HIDDEN void PrintExParty(const as::string& msg, const as::string& talk, const as::string& stay);

HIDDEN void PrintExPartyCallback(const as::string& msg, const as::string& callbackFunc);

static void TogeNoneSetPos2D(const math::Vec3& pos) {
    msg::pm2::g_TogePos = pos;
    s_TogeFlags = TOGE_NONE | TOGE_POS | TOGE_2D;
    as::Context::current()->done();
}

static void TogeNone() {
    msg::pm2::g_TogePos = math::Vec3();
    s_TogeFlags = TOGE_NONE;
    as::Context::current()->done();
}

HIDDEN void TogeNoneWhenOverlap(wld::chr::ChrHandle handle);

static void TogeLR(s32 dir) {
    if (dir == 1) {
        s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT;
    } else {
        s_TogeFlags |= TOGE_FIXED;
    }
    as::Context::current()->done();
}

static void TogeLeft() {
    s_TogeFlags |= TOGE_FIXED;
    as::Context::current()->done();
}

static void TogeRight() {
    s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT;
    as::Context::current()->done();
}

static void TogeLeftCorner() {
    s_TogeFlags |= TOGE_FIXED | TOGE_CORNER;
    as::Context::current()->done();
}

static void TogeRightCorner() {
    s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT | TOGE_CORNER;
    as::Context::current()->done();
}

static void TogeLeftSide() {
    s_TogeFlags |= TOGE_FIXED | TOGE_SIDE;
    as::Context::current()->done();
}

static void TogeRightSide() {
    s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT | TOGE_SIDE;
    as::Context::current()->done();
}

static void TogeUpLeft() {
    s_TogeFlags |= TOGE_FIXED | TOGE_UP;
    as::Context::current()->done();
}

static void TogeUpRight() {
    s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT | TOGE_UP;
    as::Context::current()->done();
}

static void TogeUpLeftCorner() {
    s_TogeFlags |= TOGE_FIXED | TOGE_UP | TOGE_CORNER;
    as::Context::current()->done();
}

static void TogeUpRightCorner() {
    s_TogeFlags = TOGE_FIXED | TOGE_RIGHT | TOGE_UP | TOGE_CORNER;
    as::Context::current()->done();
}

static void TogeSetPos(const math::Vec3& pos) {
    msg::pm2::g_TogePos = pos;
    s_TogeFlags |= TOGE_POS;
    as::Context::current()->done();
}

static void TogeSetPos2D(const math::Vec3& pos) {
    msg::pm2::g_TogePos = pos;
    s_TogeFlags |= TOGE_POS | TOGE_2D;
    as::Context::current()->done();
}

HIDDEN void TogeSetUpdate();

static void SetIndex(s32 index) {
    s_Index = index;
    as::Context::current()->done();
}

static void IndexSet1() {
    s_Index = 1;
    as::Context::current()->done();
}

static void IndexSet2() {
    s_Index = 2;
    as::Context::current()->done();
}

static void IndexSet3() {
    s_Index = 3;
    as::Context::current()->done();
}

static void IndexSet4() {
    s_Index = 4;
    as::Context::current()->done();
}

static void IndexSet5() {
    s_Index = 5;
    as::Context::current()->done();
}

static void IndexSet6() {
    s_Index = 6;
    as::Context::current()->done();
}

static void IndexSet7() {
    s_Index = 7;
    as::Context::current()->done();
}

static void IndexSet8() {
    s_Index = 8;
    as::Context::current()->done();
}

static void IndexSet9() {
    s_Index = 9;
    as::Context::current()->done();
}

static void IndexSetUnderStatus() {
    s_Index = 10;
    as::Context::current()->done();
}

static void IndexSetInTecMonitor() {
    s_Index = 11;
    as::Context::current()->done();
}

static void IndexSetTutorialMail() {
    s_Index = 12;
    as::Context::current()->done();
}

HIDDEN void PrintBattle(s32 id, const as::string& msg);

HIDDEN void PrintBattle(s32 id, const as::string& msg, f32 waitFrame);

HIDDEN void PrintBattleAutoBlend(s32 id, const as::string& msg, bool isFirst);

HIDDEN void PrintBattleParty(const as::string& msg);

HIDDEN void ContinueBattleAutoBlend(s32 id);

HIDDEN s32 SelectBattleAutoBlend(s32 id, const as::string& msg);

// The script API.
static as::RegisterGlobalProperty s_MSGCB_TYPE_START("msg::pm2", "const as_s32 MSGCB_TYPE_START", &msg::pm2::MSGCB_TYPE_START);
static as::RegisterGlobalProperty s_MSGCB_TYPE_END("msg::pm2", "const as_s32 MSGCB_TYPE_END", &msg::pm2::MSGCB_TYPE_END);
static as::RegisterGlobalProperty s_MSGCB_TYPE_BEFOREKEY("msg::pm2", "const as_s32 MSGCB_TYPE_BEFOREKEY", &msg::pm2::MSGCB_TYPE_BEFOREKEY);
static as::RegisterGlobalProperty s_MSGCB_TYPEE_AFTERKEY("msg::pm2", "const as_s32 MSGCB_TYPEE_AFTERKEY", &msg::pm2::MSGCB_TYPEE_AFTERKEY);
static as::RegisterGlobalProperty s_MSGCB_TYPE_LINEFEED("msg::pm2", "const as_s32 MSGCB_TYPE_LINEFEED", &msg::pm2::MSGCB_TYPE_LINEFEED);
static as::RegisterGlobalProperty s_MSGCB_TYPE_CELL("msg::pm2", "const as_s32 MSGCB_TYPE_CELL", &msg::pm2::MSGCB_TYPE_CELL);
static as::RegisterGlobalFunction s_SetTalkPose("msg::pm2", asFUNCTION(SetTalkPose), "void SetTalkPose(string& talk, const string& stay)");
static as::RegisterGlobalFunction s_SetVoice("msg::pm2", asFUNCTION(SetVoice), "void SetVoice(const string& voice)");
static as::RegisterGlobalFunction s_DisableVoice("msg::pm2", asFUNCTION(DisableVoice), "void DisableVoice()");
static as::RegisterGlobalFunction s_EnableVoice("msg::pm2", asFUNCTION(EnableVoice), "void EnableVoice()");
static as::RegisterGlobalFunction s_SetVoicePan("msg::pm2", asFUNCTION(SetVoicePan), "void SetVoicePan(float pan)");
static as::RegisterGlobalFunction s_SettingSelectCursorDisable("msg::pm2", asFUNCTION(SettingSelectCursorDisable), "void SettingSelectCursorDisable(int cursorDisable=-1)");
static as::RegisterGlobalFunction s_SettingSelectCursorDefault("msg::pm2", asFUNCTION(SettingSelectCursorDefault), "void SettingSelectCursorDefault(int cursorDefault=0)");
static as::RegisterGlobalFunction s_SettingSelectCancelPlusMinus("msg::pm2", asFUNCTION(SettingSelectCancelPlusMinus), "void SettingSelectCancelPlusMinus()");
static as::RegisterGlobalFunction s_SettingSelectCloseSE("msg::pm2", asFUNCTION(SettingSelectCloseSE), "void SettingSelectCloseSE(const string& closeSE)");
static as::RegisterGlobalFunction s_SettingSelectCoin("msg::pm2", asFUNCTION(SettingSelectCoin), "void SettingSelectCoin(int coin0=0, int coin1=0, int coin2=0, int coin3=0, int coin4=0, int coin5=0, int coin6=0, int coin7=0)");
static as::RegisterGlobalFunction s_SettingSelectMonte("msg::pm2", asFUNCTION(SettingSelectMonte), "void SettingSelectMonte(int monte0=0, int monte1=0, int monte2=0, int monte3=0, int monte4=0, int monte5=0, int monte6=0, int monte7=0)");
static as::RegisterGlobalFunction s_Print("msg::pm2", asFUNCTIONPR(Print, (const as::string&), void), "void Print(const string& msg)");
static as::RegisterGlobalFunction s_PrintCallback("msg::pm2", asFUNCTION(PrintCallback), "void PrintCallback(const string& msg, const string& callback_func)");
static as::RegisterGlobalFunction s_PrintCallbackInsert("msg::pm2", asFUNCTION(PrintCallbackInsert), "void PrintCallbackInsert(const string& msg, const string& callback_func, int num, as::Variable arg0=0, as::Variable arg1=0, as::Variable arg2=0, as::Variable arg3=0)");
static as::RegisterGlobalFunction s_Print2("msg::pm2", asFUNCTIONPR(Print, (wld::chr::ChrHandle, const as::string&), void), "void Print(chr::Handle handle, const string& msg)");
static as::RegisterGlobalFunction s_Print3("msg::pm2", asFUNCTIONPR(Print, (wld::chr::ChrHandle, const as::string&, const as::string&, const as::string&), void), "void Print(chr::Handle, const string& msg, const string& talk, const string& stay)");
static as::RegisterGlobalFunction s_Print4("msg::pm2", asFUNCTIONPR(Print, (wld::chr::ChrHandle, const as::string&, const as::string&), void), "void Print(chr::Handle handle, const string& msg, const string& callback_func)");
static as::RegisterGlobalFunction s_PrintPlayer("msg::pm2", asFUNCTIONPR(PrintPlayer, (wld::fld::player::PlayerHandle, const as::string&), void), "void PrintPlayer(player::Handle, const string& msg)");
static as::RegisterGlobalFunction s_PrintPlayer2("msg::pm2", asFUNCTIONPR(PrintPlayer, (wld::fld::player::PlayerHandle, const as::string&, const as::string&, const as::string&), void), "void PrintPlayer(player::Handle, const string& msg, const string& talk, const string& stay)");
static as::RegisterGlobalFunction s_PrintPlayer3("msg::pm2", asFUNCTIONPR(PrintPlayer, (wld::fld::player::PlayerHandle, const as::string&, const as::string&), void), "void PrintPlayer(player::Handle, const string& msg, const string& callback_func)");
static as::RegisterGlobalFunction s_ChangePrintTarget("msg::pm2", asFUNCTION(ChangePrintTarget), "void ChangePrintTarget(npc::Handle)");
static as::RegisterGlobalFunction s_PrintAdd("msg::pm2", asFUNCTION(PrintAdd), "void PrintAdd(const string& msg)");
static as::RegisterGlobalFunction s_PrintInsert("msg::pm2", asFUNCTION(PrintInsert), "void PrintInsert(const string& msg, int num, as::Variable arg0=0, as::Variable arg1=0, as::Variable arg2=0, as::Variable arg3=0)");
static as::RegisterGlobalFunction s_PrintNpcInsert("msg::pm2", asFUNCTION(PrintNpcInsert), "void PrintNpcInsert(npc::Handle, const string& msg, int num, as::Variable arg0=0, as::Variable arg1=0, as::Variable arg2=0, as::Variable arg3=0)");
static as::RegisterGlobalFunction s_PrintAddInsert("msg::pm2", asFUNCTION(PrintAddInsert), "void PrintAddInsert(const string& msg, int num, as::Variable arg0=0, as::Variable arg1=0, as::Variable arg2=0, as::Variable arg3=0)");
static as::RegisterGlobalFunction s_SelectFilter("msg::pm2", asFUNCTION(SelectFilter), "int SelectFilter(const string& msg, bool sel0=true, bool sel1=true, bool sel2=true, bool sel3=true, bool sel4=true, bool sel5=true, bool sel6=true, bool sel7=true)");
static as::RegisterGlobalFunction s_Select("msg::pm2", asFUNCTIONPR(Select, (const as::string&), s32), "int Select(const string& msg)");
static as::RegisterGlobalFunction s_Select2("msg::pm2", asFUNCTIONPR(Select, (const as::string&, const math::Vec3&), s32), "int Select(const string& msg, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SelectInsert("msg::pm2", asFUNCTION(SelectInsert), "int SelectInsert(const string& msg, int num, as::Variable arg0=0, as::Variable arg1=0, as::Variable arg2=0, as::Variable arg3=0)");
static as::RegisterGlobalFunction s_Continue("msg::pm2", asFUNCTION(Continue), "void Continue()");
static as::RegisterGlobalFunction s_Close("msg::pm2", asFUNCTION(Close), "void Close(const string& msg)");
static as::RegisterGlobalFunction s_IsClose("msg::pm2", asFUNCTION(IsClose), "bool IsClose(const string& msg)");
static as::RegisterGlobalFunction s_PrintParty("msg::pm2", asFUNCTIONPR(PrintParty, (const as::string&, const as::string&, const as::string&), void), "void PrintParty(const string& msg, const string& talk, const string& stay)");
static as::RegisterGlobalFunction s_PrintParty2("msg::pm2", asFUNCTIONPR(PrintParty, (const as::string&), void), "void PrintParty(const string& msg)");
static as::RegisterGlobalFunction s_PrintPartyCallback("msg::pm2", asFUNCTION(PrintPartyCallback), "void PrintPartyCallback(const string& msg, const string& callback_func)");
static as::RegisterGlobalFunction s_PrintAddPartyAuto("msg::pm2", asFUNCTION(PrintAddPartyAuto), "void PrintAddPartyAuto(const string& msg)");
static as::RegisterGlobalFunction s_PrintPartyAuto("msg::pm2", asFUNCTIONPR(PrintPartyAuto, (const as::string&, const as::string&, const as::string&), void), "void PrintPartyAuto(const string& msg, const string& talk, const string& stay)");
static as::RegisterGlobalFunction s_PrintPartyAuto2("msg::pm2", asFUNCTIONPR(PrintPartyAuto, (const as::string&), void), "void PrintPartyAuto(const string& msg)");
static as::RegisterGlobalFunction s_PrintExParty("msg::pm2", asFUNCTIONPR(PrintExParty, (const as::string&), void), "void PrintExParty(const string& msg)");
static as::RegisterGlobalFunction s_PrintExParty2("msg::pm2", asFUNCTIONPR(PrintExParty, (const as::string&, const as::string&, const as::string&), void), "void PrintExParty(const string& msg, const string& talk, const string& stay)");
static as::RegisterGlobalFunction s_PrintExPartyCallback("msg::pm2", asFUNCTION(PrintExPartyCallback), "void PrintExPartyCallback(const string& msg, const string& callback_func)");
static as::RegisterGlobalFunction s_TogeNoneSetPos2D("msg::pm2", asFUNCTION(TogeNoneSetPos2D), "void TogeNoneSetPos2D(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_TogeNone("msg::pm2", asFUNCTION(TogeNone), "void TogeNone()");
static as::RegisterGlobalFunction s_TogeNoneWhenOverlap("msg::pm2", asFUNCTION(TogeNoneWhenOverlap), "void TogeNoneWhenOverlap(chr::Handle handle)");
static as::RegisterGlobalFunction s_TogeLR("msg::pm2", asFUNCTION(TogeLR), "void TogeLR(as_s32 dir)");
static as::RegisterGlobalFunction s_TogeLeft("msg::pm2", asFUNCTION(TogeLeft), "void TogeLeft()");
static as::RegisterGlobalFunction s_TogeRight("msg::pm2", asFUNCTION(TogeRight), "void TogeRight()");
static as::RegisterGlobalFunction s_TogeLeftCorner("msg::pm2", asFUNCTION(TogeLeftCorner), "void TogeLeftCorner()");
static as::RegisterGlobalFunction s_TogeRightCorner("msg::pm2", asFUNCTION(TogeRightCorner), "void TogeRightCorner()");
static as::RegisterGlobalFunction s_TogeLeftSide("msg::pm2", asFUNCTION(TogeLeftSide), "void TogeLeftSide()");
static as::RegisterGlobalFunction s_TogeRightSide("msg::pm2", asFUNCTION(TogeRightSide), "void TogeRightSide()");
static as::RegisterGlobalFunction s_TogeUpLeft("msg::pm2", asFUNCTION(TogeUpLeft), "void TogeUpLeft()");
static as::RegisterGlobalFunction s_TogeUpRight("msg::pm2", asFUNCTION(TogeUpRight), "void TogeUpRight()");
static as::RegisterGlobalFunction s_TogeUpLeftCorner("msg::pm2", asFUNCTION(TogeUpLeftCorner), "void TogeUpLeftCorner()");
static as::RegisterGlobalFunction s_TogeUpRightCorner("msg::pm2", asFUNCTION(TogeUpRightCorner), "void TogeUpRightCorner()");
static as::RegisterGlobalFunction s_TogeSetPos("msg::pm2", asFUNCTION(TogeSetPos), "void TogeSetPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_TogeSetPos2D("msg::pm2", asFUNCTION(TogeSetPos2D), "void TogeSetPos2D(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_TogeSetUpdate("msg::pm2", asFUNCTION(TogeSetUpdate), "void TogeSetUpdate()");
static as::RegisterGlobalFunction s_SetIndex("msg::pm2", asFUNCTION(SetIndex), "void SetIndex(as_s32 index)");
static as::RegisterGlobalFunction s_IndexSet1("msg::pm2", asFUNCTION(IndexSet1), "void IndexSet1()");
static as::RegisterGlobalFunction s_IndexSet2("msg::pm2", asFUNCTION(IndexSet2), "void IndexSet2()");
static as::RegisterGlobalFunction s_IndexSet3("msg::pm2", asFUNCTION(IndexSet3), "void IndexSet3()");
static as::RegisterGlobalFunction s_IndexSet4("msg::pm2", asFUNCTION(IndexSet4), "void IndexSet4()");
static as::RegisterGlobalFunction s_IndexSet5("msg::pm2", asFUNCTION(IndexSet5), "void IndexSet5()");
static as::RegisterGlobalFunction s_IndexSet6("msg::pm2", asFUNCTION(IndexSet6), "void IndexSet6()");
static as::RegisterGlobalFunction s_IndexSet7("msg::pm2", asFUNCTION(IndexSet7), "void IndexSet7()");
static as::RegisterGlobalFunction s_IndexSet8("msg::pm2", asFUNCTION(IndexSet8), "void IndexSet8()");
static as::RegisterGlobalFunction s_IndexSet9("msg::pm2", asFUNCTION(IndexSet9), "void IndexSet9()");
static as::RegisterGlobalFunction s_IndexSetUnderStatus("msg::pm2", asFUNCTION(IndexSetUnderStatus), "void IndexSetUnderStatus()");
static as::RegisterGlobalFunction s_IndexSetInTecMonitor("msg::pm2", asFUNCTION(IndexSetInTecMonitor), "void IndexSetInTecMonitor()");
static as::RegisterGlobalFunction s_IndexSetTutorialMail("msg::pm2", asFUNCTION(IndexSetTutorialMail), "void IndexSetTutorialMail()");
static as::RegisterGlobalFunction s_PrintBattle("msg::pm2", asFUNCTIONPR(PrintBattle, (s32, const as::string&), void), "void PrintBattle(as_s32 id, const string& msg)");
static as::RegisterGlobalFunction s_PrintBattle2("msg::pm2", asFUNCTIONPR(PrintBattle, (s32, const as::string&, f32), void), "void PrintBattle(as_s32 id, const string& msg, as_f32 wait_frame)");
static as::RegisterGlobalFunction s_PrintBattleAutoBlend("msg::pm2", asFUNCTION(PrintBattleAutoBlend), "void PrintBattleAutoBlend(as_s32 id, const string& msg, bool is_first=false)");
static as::RegisterGlobalFunction s_PrintBattleParty("msg::pm2", asFUNCTION(PrintBattleParty), "void PrintBattleParty(const string& msg)");
static as::RegisterGlobalFunction s_ContinueBattleAutoBlend("msg::pm2", asFUNCTION(ContinueBattleAutoBlend), "void ContinueBattleAutoBlend(as_s32 id)");
static as::RegisterGlobalFunction s_SelectBattleAutoBlend("msg::pm2", asFUNCTION(SelectBattleAutoBlend), "int SelectBattleAutoBlend(as_s32 id, const string& msg)");
