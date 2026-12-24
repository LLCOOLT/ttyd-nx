// The script namespace `msg::pm2`: talking to characters, selection windows and battle messages.

#include <stdint.h>
#include <stdio.h>
#include <functional>
#include <string>
#include <vector>
#include <string.h>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "msg/handle.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "msg/pm2.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "ui/hud/message_window.h"
#include "ui/hud/selector.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/chr/handle.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/handles.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/handle.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"

// PrintValues, PrintCallbackFunc, WindowParam and the cores (PrintCore, AddCore, AddInsertCore,
// SelectCore) are declared in msg/pm2.h; the message windows in ui/hud/message_window.h.

namespace msg {
namespace pm2 {

// The script function a Print*Callback message calls when it closes.
std::string g_CallbackFunc = "";
// Where the balloon's tail points (TogeSetPos, TogeNoneSetPos2D).
// FAKE: `used` keeps its stores (see KEEP_STORES).
__attribute__((used)) math::Vec3 g_TogePos;
// The voice the next message speaks with (SetVoice).
std::string g_Voice = "";
// The sound a selection window plays when it closes (SettingSelectCloseSE).
std::string g_SelectCloseSE = "";
// Message indices the field's update walks.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) std::vector<s32> g_MessageIndices;

/** Closes every message window of the battle. */
void CloseBattleMessages() {
    if (g_MessageIndices.size() == 0) {
        return;
    }
    for (s32 window : g_MessageIndices) {
        ui::hud::ForceCloseMessage(window);
    }
    g_MessageIndices.clear();
    g_MessageIndices.shrink_to_fit();
}

}  // namespace pm2
}  // namespace msg

// FAKE: a pointer to push_back that nothing uses. It keeps the compiler from passing the index by value, and
// leaves a copy of the function that the game does not have.
__attribute__((used)) static void (std::vector<s32>::* const s_KeepMessageIndexPushBack)(const s32&) =
    &std::vector<s32>::push_back;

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
// FAKE: `used` keeps their stores, which link-time optimisation would delete.
#define KEEP_STORES __attribute__((used))
KEEP_STORES static f32 s_VoicePan;
KEEP_STORES static s32 s_SelectCursorDisable = -1;
KEEP_STORES static s32 s_SelectCursorDefault;
// A byte, not a bool: the Select natives test it with `== 1` and copy the byte.
KEEP_STORES static u8 s_SelectCancelPlusMinus;
KEEP_STORES static u32 s_TogeFlags;
// Where the next message window goes (IndexSet*: one of the fixed positions).
KEEP_STORES static s32 s_Index;
// The coins and casino medals (Monte) a selection window shows by each choice. Separate variables, as
// the game stores each on its own.
KEEP_STORES static s32 s_SelectCoin0, s_SelectCoin1, s_SelectCoin2, s_SelectCoin3, s_SelectCoin4,
    s_SelectCoin5, s_SelectCoin6, s_SelectCoin7;
KEEP_STORES static s32 s_SelectMonte0, s_SelectMonte1, s_SelectMonte2, s_SelectMonte3, s_SelectMonte4,
    s_SelectMonte5, s_SelectMonte6, s_SelectMonte7;

namespace msg {
namespace pm2 {

// Constants that the scripts read.
const s32 MSGCB_TYPE_START = 0;
const s32 MSGCB_TYPE_END = 1;
const s32 MSGCB_TYPE_BEFOREKEY = 2;
const s32 MSGCB_TYPEE_AFTERKEY = 3;
const s32 MSGCB_TYPE_LINEFEED = 4;
const s32 MSGCB_TYPE_CELL = 5;

}  // namespace pm2
}  // namespace msg

/** Sets the speaker's motions while it talks and while the message waits. */
static void SetTalkPose(as::string& talk, const as::string& stay) {
    s32 window = as::Context::current()->m_InheritWork[0].refInt();
    ui::hud::SetMessageTalkPose(window, talk.c_str(), stay.c_str());
    as::Context::current()->done();
}

/** Sets the voice the next message speaks with. */
static void SetVoice(const as::string& voice) {
    const as::basic_string& text = voice;
    msg::pm2::g_Voice.assign(text.data(), text.size());
    as::Context::current()->done();
}

/** Lets the next message speak without a voice. */
static void DisableVoice() {
    msg::pm2::g_Voice = "Disable";
    as::Context::current()->done();
}

/** Gives the next message its usual voice. */
static void EnableVoice() {
    msg::pm2::g_Voice = "Enable";
    as::Context::current()->done();
}

/** Sets how far left or right the next voice is heard. */
static void SetVoicePan(f32 pan) {
    s_VoicePan = pan;
    as::Context::current()->done();
}

/** Sets the answer that cannot be chosen in the next selection. */
static void SettingSelectCursorDisable(s32 cursorDisable) {
    s_SelectCursorDisable = cursorDisable;
    as::Context::current()->done();
}

/** Sets the answer the cursor starts on in the next selection. */
static void SettingSelectCursorDefault(s32 cursorDefault) {
    s_SelectCursorDefault = cursorDefault;
    as::Context::current()->done();
}

/** Lets the plus and minus buttons cancel the next selection. */
static void SettingSelectCancelPlusMinus() {
    s_SelectCancelPlusMinus = true;
    as::Context::current()->done();
}

/** Sets the sound the next selection makes when it closes. */
static void SettingSelectCloseSE(const as::string& closeSE) {
    const as::basic_string& text = closeSE;
    msg::pm2::g_SelectCloseSE.assign(text.data(), text.size());
    as::Context::current()->done();
}

/** Sets the coin prices beside the answers of the next selection. */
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

/** Sets the prices in casino medals beside the answers of the next selection. */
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

/** The tail flags a Print native keeps in its work, as PrintCore takes them. */
static inline u32* TogeFlags(s32& toge) {
    return reinterpret_cast<u32*>(&toge);
}

/** Ends a native that waits on a message: called again until `closed`. */
static inline void EndPrint(s32 closed) {
    as::Context* context = as::Context::current();
    if (!closed) {
        context->wait();
        return;
    }
    context->done();
}

/** Shows the message `msg` and waits until it closes. */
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
        // FAKE: no code; keeps `index` at hand across the call.
        FAKE_VALUE(index);
    }
    bool first = as::Context::running()->isFirstCall();
    math::Vec3 pos(x, y, z);
    s32 closed = msg::pm2::PrintCore(first, &result, &state, TogeFlags(toge), index, &pos, false,
                                     label, nullptr, nullptr, wld::chr::ChrHandle(), msg::pm2::PrintValues(),
                                     voice.c_str(), "会話", "静止", pan);
    EndPrint(closed);
}

/**
 * Runs the script function the last Print*Callback native named, "void <name>(int type)", in the map's
 * script. The message calls it with a MSGCB_TYPE_*.
 */
static void MsgCallback(s32 type) {
    char decl[0x100];
    sprintf(decl, "void %s(int type)", msg::pm2::g_CallbackFunc.c_str());
    as::ContextHandle handle = as::g_Manager->createNamedContext(
        "msg_callback",
        wld::fld::g_Manager->m_GmapManager->getGmap()->m_ScriptRes.getAs<wld::res::ResScript>()->getScript(), decl, 0,
        wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    as::Context* context = handle.get();
    if (context == nullptr) {
        return;
    }
    context->m_ScriptContext->SetArgDWord(0, type);
    as::g_Manager->executeContext(handle);
}

/**
 * Fills the first `num` insert values from the natives' arguments: a string inserts the text with that
 * label, the other types their value as an s32.
 */
// FAKE: always_inline: the game has this helper inlined in its callers.
static inline __attribute__((always_inline)) void SetInsertValues(msg::pm2::InsertValues& values, s32 num, const as::Variable& insertFirst,
                                                                  const as::Variable& insertSecond, const as::Variable& insertThird, const as::Variable& insertFourth) {
    for (s32 i = 0; i < num; i++) {
        const as::Variable* arg;
        switch (i) {
        case 0:
            arg = &insertFirst;
            break;
        case 1:
            arg = &insertSecond;
            break;
        case 2:
            arg = &insertThird;
            break;
        case 3:
            arg = &insertFourth;
            break;
        default:
            arg = nullptr;
            break;
        }
        s32 value;
        switch (arg->m_Type) {
        case as::Variable::TYPE_HEX:
            value = static_cast<s32>(arg->m_Value.hex);
            break;
        default:
            value = arg->m_Value.i;
            break;
        case as::Variable::TYPE_FLOAT:
            value = static_cast<s32>(arg->m_Value.f);
            break;
        case as::Variable::TYPE_STRING:
            values.values[i] = msg::Message::Value(arg->m_Value.str->c_str());
            continue;
        case as::Variable::TYPE_BOOL:
            value = static_cast<s32>(arg->m_Value.boolean);
            break;
        }
        values.values[i] = msg::Message::Value(value);
    }
}

/** The address of a copy of `tail`. */
// FAKE: the game passes a copy of *pos in a place of its own on the stack. As a parameter passed by value the
// copy gets one; a local variable would share it.
static inline const math::Vec3* TailCopy(math::Vec3 tail) {
    return &tail;
}

/**
 * The body of the *Insert Print natives: on the first call the message takes the insert values from the
 * arguments, then it opens and the native waits until it closes.
 */
// FAKE: noinline: the game calls it out of line from its three natives. `pan` is the last parameter, because
// PrintCallbackInsert reads s_VoicePan only after it copies the voice's name.
__attribute__((noinline)) static s32 PrintInsertCore(bool first, const as::string& msg, u32* toge,
                                                     const math::Vec3* pos, msg::pm2::PrintCallbackFunc callback,
                                                     const char* speaker, wld::chr::ChrHandle chr, s32 num,
                                                     const as::Variable& insertFirst, const as::Variable& insertSecond,
                                                     const as::Variable& insertThird, const as::Variable& insertFourth,
                                                     std::string voice, f32 pan) {
    const char* label = msg.c_str();
    s32& result = as::Context::current()->m_InheritWork[0].refInt();
    s32& state = as::Context::current()->m_NativeWork.refInt();
    msg::pm2::PrintValues values = {};
    s32 index = 0;
    if (first) {
        result = 0;
        state = 0;
        index = s_Index;
        s_Index = 0;
        SetInsertValues(values.values, num, insertFirst, insertSecond, insertThird, insertFourth);
    }
    return msg::pm2::PrintCore(first, &result, &state, toge, index, TailCopy(*pos), msg::pm2::PRINT_FIELD, label,
                               callback, speaker, chr, values, voice, "会話", "静止", pan);
}

/**
 * The body of the field Print natives that name a speaker: on the first call the message takes the settings
 * the Toge*, Index* and voice natives made (and `callbackFunc`, when given, as the script function it
 * calls), then it opens and the native waits until it closes.
 */
// FAKE: always_inline: the game has this helper inlined in all callers.
static inline __attribute__((always_inline)) void PrintField(const as::string& msg, const as::string* callbackFunc,
                                                             bool speakerFromChr, const wld::chr::ChrHandle& chr,
                                                             const as::string* talk, const as::string* stay) {
    const char* label = msg.c_str();
    const char* speaker = speakerFromChr ? chr.get()->m_Name : nullptr;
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
        state = 0;
        if (callbackFunc != nullptr) {
            const as::basic_string& text = *callbackFunc;
            msg::pm2::g_CallbackFunc.assign(text.data(), text.size());
        }
        index = s_Index;
        toge = s_TogeFlags;
        s_TogeFlags = 0;
        x = msg::pm2::g_TogePos.get_x();
        y = msg::pm2::g_TogePos.get_y();
        z = msg::pm2::g_TogePos.get_z();
        msg::pm2::g_TogePos = math::Vec3();
        msg::pm2::g_Voice = "";
        s_VoicePan = 0.0f;
        s_Index = 0;
    }
    bool first = as::Context::running()->isFirstCall();
    math::Vec3 pos(x, y, z);
    s32 closed = msg::pm2::PrintCore(
        first, &result, &state, TogeFlags(toge), index, &pos, msg::pm2::PRINT_FIELD, label,
        callbackFunc != nullptr ? MsgCallback : nullptr, speaker, chr, msg::pm2::PrintValues(), voice.c_str(),
        talk != nullptr ? std::string(static_cast<const as::basic_string&>(*talk).data(),
                                      static_cast<const as::basic_string&>(*talk).size())
                        : std::string("会話"),
        stay != nullptr ? std::string(static_cast<const as::basic_string&>(*stay).data(),
                                      static_cast<const as::basic_string&>(*stay).size())
                        : std::string("静止"),
        pan);
    EndPrint(closed);
}

/** Shows the message `msg` and waits until it closes; it then calls the script function `callbackFunc`. */
static void PrintCallback(const as::string& msg, const as::string& callbackFunc) {
    PrintField(msg, &callbackFunc, false, wld::chr::ChrHandle(), nullptr, nullptr);
}

/**
 * Shows the message `msg` with values put into its text and waits until it closes; it then calls the script
 * function `callbackFunc`.
 */
static void PrintCallbackInsert(const as::string& msg, const as::string& callbackFunc, s32 num, as::Variable insertFirst,
                                as::Variable insertSecond, as::Variable insertThird, as::Variable insertFourth) {
    s32& toge = as::Context::current()->m_NativeWork2.refInt();
    f32& x = as::Context::current()->m_NativeWorks[0].refFloat();
    f32& y = as::Context::current()->m_NativeWorks[1].refFloat();
    f32& z = as::Context::current()->m_NativeWorks[2].refFloat();
    if (as::Context::running()->isFirstCall()) {
        const as::basic_string& text = callbackFunc;
        msg::pm2::g_CallbackFunc.assign(text.data(), text.size());
        toge = s_TogeFlags;
        s_TogeFlags = 0;
        x = msg::pm2::g_TogePos.get_x();
        y = msg::pm2::g_TogePos.get_y();
        z = msg::pm2::g_TogePos.get_z();
        msg::pm2::g_TogePos = math::Vec3();
    }
    bool first = as::Context::running()->isFirstCall();
    math::Vec3 pos(x, y, z);
    s32 closed = PrintInsertCore(first, msg, TogeFlags(toge), &pos, MsgCallback, nullptr,
                                 wld::chr::ChrHandle(), num, insertFirst, insertSecond, insertThird, insertFourth, msg::pm2::g_Voice, s_VoicePan);
    if (!closed) {
        as::Context::current()->wait();
        return;
    }
    msg::pm2::g_Voice = "";
    s_VoicePan = 0.0f;
    as::Context::current()->done();
}

/** Shows the message `msg` as spoken by a character and waits until it closes. */
static void Print(wld::chr::ChrHandle handle, const as::string& msg) {
    const char* label = msg.c_str();
    const char* speaker = handle.get()->m_Name;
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
        s32 flags = s_TogeFlags;
        state = 0;
        toge = flags;
        x = msg::pm2::g_TogePos.get_x();
        y = msg::pm2::g_TogePos.get_y();
        z = msg::pm2::g_TogePos.get_z();
        index = s_Index;
        s_TogeFlags = 0;
        msg::pm2::g_TogePos = math::Vec3();
        msg::pm2::g_Voice = "";
        s_VoicePan = 0.0f;
        s_Index = 0;
    }
    bool first = as::Context::running()->isFirstCall();
    math::Vec3 pos(x, y, z);
    s32 closed = msg::pm2::PrintCore(first, &result, &state, TogeFlags(toge), index, &pos,
                                     msg::pm2::PRINT_FIELD, label, nullptr, speaker, handle, msg::pm2::PrintValues(),
                                     voice.c_str(), std::string("会話"), std::string("静止"), pan);
    EndPrint(closed);
}

/**
 * Shows the message `msg` as spoken by a character, with the motions `talk` and `stay` for talking and for
 * waiting.
 */
static void Print(wld::chr::ChrHandle handle, const as::string& msg, const as::string& talk,
                  const as::string& stay) {
    PrintField(msg, nullptr, true, handle, &talk, &stay);
}

/** Shows the message `msg` as spoken by a character; calls the script function `callbackFunc` as it closes. */
static void Print(wld::chr::ChrHandle handle, const as::string& msg, const as::string& callbackFunc) {
    PrintField(msg, &callbackFunc, true, handle, nullptr, nullptr);
}

/** Shows the message `msg` as spoken by the player. */
static void PrintPlayer(wld::fld::player::PlayerHandle handle, const as::string& msg) {
    Print(wld::chr::ChrHandle(handle), msg);
}

/**
 * Shows the message `msg` as spoken by the player, with the motions `talk` and `stay` for talking and for
 * waiting.
 */
static void PrintPlayer(wld::fld::player::PlayerHandle handle, const as::string& msg, const as::string& talk,
                        const as::string& stay) {
    Print(wld::chr::ChrHandle(handle), msg, talk, stay);
}

/** Shows the message `msg` as spoken by the player; calls the script function `callbackFunc` as it closes. */
static void PrintPlayer(wld::fld::player::PlayerHandle handle, const as::string& msg,
                        const as::string& callbackFunc) {
    Print(wld::chr::ChrHandle(handle), msg, callbackFunc);
}

/** Makes the message window of the NPC `handle` the one the following Add natives print to. */
static void ChangePrintTarget(wld::fld::npc::NpcHandle handle) {
    s32 window = ui::hud::FindMessageWindow(handle.get()->m_Name);
    if (window >= 0) {
        as::Context::current()->m_InheritWork[0].setInt(window);
    }
    as::Context::current()->done();
}

/** Gives the message window `window` the voice and pan the voice natives set, once. */
static inline void TakeVoice(s32& window) {
    if (!msg::pm2::g_Voice.empty()) {
        ui::hud::SetMessageVoice(window, msg::pm2::g_Voice.c_str());
        msg::pm2::g_Voice = "";
    }
    f32 pan = s_VoicePan;
    if (ui::hud::g_MessageWindowManager != nullptr) {
        msg::Message* message = ui::hud::g_MessageWindowManager->m_Windows[window].m_Message.get();
        if (message != nullptr) {
            message->m_VoicePan = pan;
        }
    }
    s_VoicePan = 0.0f;
}

/** Shows `msg` in the window that is still open and waits until it closes. */
static void PrintAdd(const as::string& msg) {
    const char* label = msg.c_str();
    s32& window = as::Context::current()->m_InheritWork[0].refInt();
    if (as::Context::running()->isFirstCall()) {
        TakeVoice(window);
        s_TogeFlags = 0;
    }
    s32 closed = msg::pm2::AddCore(as::Context::running()->isFirstCall(), &window, 0, label);
    EndPrint(closed);
}

/** Print with values put into the text. */
static void PrintInsert(const as::string& msg, s32 num, as::Variable insertFirst, as::Variable insertSecond, as::Variable insertThird,
                        as::Variable insertFourth) {
    s32& toge = as::Context::current()->m_NativeWork2.refInt();
    f32& x = as::Context::current()->m_NativeWorks[0].refFloat();
    f32& y = as::Context::current()->m_NativeWorks[1].refFloat();
    f32& z = as::Context::current()->m_NativeWorks[2].refFloat();
    std::string voice(msg::pm2::g_Voice.c_str());
    f32 pan = s_VoicePan;
    if (as::Context::running()->isFirstCall()) {
        toge = s_TogeFlags;
        s_TogeFlags = 0;
        x = msg::pm2::g_TogePos.get_x();
        y = msg::pm2::g_TogePos.get_y();
        z = msg::pm2::g_TogePos.get_z();
        msg::pm2::g_TogePos = math::Vec3();
        msg::pm2::g_Voice = "";
        s_VoicePan = 0.0f;
    }
    bool first = as::Context::running()->isFirstCall();
    math::Vec3 pos(x, y, z);
    s32 closed = PrintInsertCore(first, msg, TogeFlags(toge), &pos, nullptr, nullptr,
                                 wld::chr::ChrHandle(), num, insertFirst, insertSecond, insertThird, insertFourth, voice, pan);
    EndPrint(closed);
}

/** Shows `msg` as spoken by an NPC, with values put into the text. */
static void PrintNpcInsert(wld::fld::npc::NpcHandle handle, const as::string& msg, s32 num, as::Variable insertFirst,
                           as::Variable insertSecond, as::Variable insertThird, as::Variable insertFourth) {
    wld::fld::npc::Npc* npc = handle.get();
    s32& toge = as::Context::current()->m_NativeWork2.refInt();
    f32& x = as::Context::current()->m_NativeWorks[0].refFloat();
    f32& y = as::Context::current()->m_NativeWorks[1].refFloat();
    f32& z = as::Context::current()->m_NativeWorks[2].refFloat();
    // FAKE: no code; the name's address is worked out here and kept, not the NPC.
    const char* name = npc->m_Name;
    FAKE_VALUE(name);
    std::string voice(msg::pm2::g_Voice.c_str());
    f32 pan = s_VoicePan;
    if (as::Context::running()->isFirstCall()) {
        toge = s_TogeFlags;
        s_TogeFlags = 0;
        x = msg::pm2::g_TogePos.get_x();
        y = msg::pm2::g_TogePos.get_y();
        z = msg::pm2::g_TogePos.get_z();
        msg::pm2::g_TogePos = math::Vec3();
        msg::pm2::g_Voice = "";
        s_VoicePan = 0.0f;
    }
    bool first = as::Context::running()->isFirstCall();
    math::Vec3 pos(x, y, z);
    s32 closed = PrintInsertCore(first, msg, TogeFlags(toge), &pos, nullptr, npc->m_Name,
                                 wld::chr::ChrHandle(handle), num, insertFirst, insertSecond, insertThird, insertFourth, voice, pan);
    EndPrint(closed);
}

/** PrintAdd with values put into the text. */
static void PrintAddInsert(const as::string& msg, s32 num, as::Variable insertFirst, as::Variable insertSecond, as::Variable insertThird,
                           as::Variable insertFourth) {
    bool first = as::Context::running()->isFirstCall();
    const char* label = msg.c_str();
    s32& window = as::Context::current()->m_InheritWork[0].refInt();
    s32 closed;
    {
        msg::pm2::WindowParam param;
        param.label = label;
        if (first) {
            TakeVoice(window);
            s_TogeFlags = 0;
            SetInsertValues(param.values.values, num, insertFirst, insertSecond, insertThird, insertFourth);
        }
        closed = msg::pm2::AddInsertCore(first, &window, false, label, &param);
    }
    EndPrint(closed);
}

/**
 * Gives a selection window the settings the SettingSelect* natives made: the coins and casino medals
 * each time, the cursor, cancel and close sound on the first call.
 */
// FAKE: always_inline: the game has this helper inlined in all Select* callers.
static inline __attribute__((always_inline)) void TakeSelectSettings(msg::pm2::WindowParam& param) {
    param.coins[0] = s_SelectCoin0;
    param.monte[0] = s_SelectMonte0;
    s_SelectCoin0 = 0;
    s_SelectMonte0 = 0;
    param.coins[1] = s_SelectCoin1;
    param.monte[1] = s_SelectMonte1;
    s_SelectCoin1 = 0;
    s_SelectMonte1 = 0;
    param.coins[2] = s_SelectCoin2;
    param.monte[2] = s_SelectMonte2;
    s_SelectCoin2 = 0;
    s_SelectMonte2 = 0;
    param.coins[3] = s_SelectCoin3;
    param.monte[3] = s_SelectMonte3;
    s_SelectCoin3 = 0;
    s_SelectMonte3 = 0;
    param.coins[4] = s_SelectCoin4;
    param.monte[4] = s_SelectMonte4;
    s_SelectCoin4 = 0;
    s_SelectMonte4 = 0;
    param.coins[5] = s_SelectCoin5;
    param.monte[5] = s_SelectMonte5;
    s_SelectCoin5 = 0;
    s_SelectMonte5 = 0;
    param.coins[6] = s_SelectCoin6;
    param.monte[6] = s_SelectMonte6;
    s_SelectCoin6 = 0;
    s_SelectMonte6 = 0;
    param.coins[7] = s_SelectCoin7;
    param.monte[7] = s_SelectMonte7;
    s_SelectCoin7 = 0;
    s_SelectMonte7 = 0;
    if (as::Context::running()->isFirstCall()) {
        if (s_SelectCursorDefault != 0) {
            param.cursorDefault = s_SelectCursorDefault;
            s_SelectCursorDefault = 0;
        }
        if (s_SelectCursorDisable != -1) {
            param.cursorDisable = s_SelectCursorDisable;
            s_SelectCursorDisable = -1;
        }
        if (s_SelectCancelPlusMinus == true) {
            param.cancelPlusMinus = s_SelectCancelPlusMinus;
            s_SelectCancelPlusMinus = false;
        }
        if (!msg::pm2::g_SelectCloseSE.empty()) {
            param.closeSE = msg::pm2::g_SelectCloseSE;
            msg::pm2::g_SelectCloseSE.clear();
        }
    }
}

/** Ends a Select native: the choice once made, -1 while it waits. */
static inline s32 EndSelect(s32 chosen, const s32& result) {
    as::Context* context = as::Context::current();
    if (!chosen) {
        context->wait();
        return -1;
    }
    context->done();
    return result;
}

/** Lets the player choose one of the answers of `msg`; `sel0` to `sel7` tell which of them show. */
static s32 SelectFilter(const as::string& msg, bool sel0, bool sel1, bool sel2, bool sel3, bool sel4, bool sel5,
                        bool sel6, bool sel7) {
    s32 result;
    s32& window = as::Context::current()->m_InheritWork[1].refInt();
    msg::pm2::WindowParam param;
    param.selectable[0] = sel0;
    param.selectable[1] = sel1;
    param.selectable[2] = sel2;
    param.selectable[3] = sel3;
    param.selectable[4] = sel4;
    param.selectable[5] = sel5;
    param.selectable[6] = sel6;
    param.selectable[7] = sel7;
    TakeSelectSettings(param);
    bool first = as::Context::running()->isFirstCall();
    const char* label = msg.c_str();
    static const math::Vec3 s_Pos = nn::util::Vector3f::ConstantZero;
    math::Vec3 at = s_Pos;
    s32 chosen = msg::pm2::SelectCore(first, &window, &result, 0, label, -1, &param, &at);
    if (as::Context::running()->isFirstCall()) {
        // If the script is stopped, the window is emptied.
        as::Context* context = as::Context::current();
        std::function<void()> onAbort = [&window]() {
            if (ui::hud::g_MessageWindowManager != nullptr) {
                ui::hud::g_MessageWindowManager->m_Windows[window].clearAll();
            }
        };
        context->m_AbortHandler = onAbort;
    }
    return EndSelect(chosen, result);
}

/** Lets the player choose one of the answers of `msg` and gives its index. */
static s32 Select(const as::string& msg) {
    return SelectFilter(msg, true, true, true, true, true, true, true, true);
}

/** Lets the player choose one of the answers of `msg`, with the window at `pos`, and gives its index. */
static s32 Select(const as::string& msg, const math::Vec3& pos) {
    s32 result;
    s32& window = as::Context::current()->m_InheritWork[1].refInt();
    msg::pm2::WindowParam param;
    TakeSelectSettings(param);
    bool first = as::Context::running()->isFirstCall();
    const char* label = msg.c_str();
    math::Vec3 at = pos;
    s32 chosen = msg::pm2::SelectCore(first, &window, &result, 0, label, -1, &param, &at);
    if (as::Context::running()->isFirstCall()) {
        as::Context* context = as::Context::current();
        std::function<void()> onAbort = [&window]() {
            if (ui::hud::g_MessageWindowManager != nullptr) {
                ui::hud::g_MessageWindowManager->m_Windows[window].clearAll();
            }
        };
        context->m_AbortHandler = onAbort;
    }
    return EndSelect(chosen, result);
}

/** Lets the player choose one of the answers of `msg`, with values put into the text, and gives its index. */
static s32 SelectInsert(const as::string& msg, s32 num, as::Variable insertFirst, as::Variable insertSecond, as::Variable insertThird,
                        as::Variable insertFourth) {
    s32 result;
    s32& window = as::Context::current()->m_InheritWork[1].refInt();
    msg::pm2::WindowParam param;
    param.label = msg.c_str();
    SetInsertValues(param.values.values, num, insertFirst, insertSecond, insertThird, insertFourth);
    TakeSelectSettings(param);
    bool first = as::Context::running()->isFirstCall();
    const char* label = msg.c_str();
    static const math::Vec3 s_Pos = nn::util::Vector3f::ConstantZero;
    math::Vec3 at = s_Pos;
    s32 chosen = msg::pm2::SelectCore(first, &window, &result, 0, label, -1, &param, &at);
    if (as::Context::running()->isFirstCall()) {
        as::Context* context = as::Context::current();
        std::function<void()> onAbort = [&window]() {
            if (ui::hud::g_MessageWindowManager != nullptr) {
                ui::hud::g_MessageWindowManager->m_Windows[window].clearAll();
            }
        };
        context->m_AbortHandler = onAbort;
    }
    return EndSelect(chosen, result);
}

/** Lets the message in window `window` print on (the first call); whether it is still printing. */
static inline bool ContinueWindow(s32& window) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::MessageWindowManager* manager = ui::hud::g_MessageWindowManager;
        if (manager != nullptr) {
            ui::hud::MessageWindow& slot = manager->m_Windows[window];
            if (slot.m_Owner != nullptr) {
                slot.m_Request = ui::hud::MessageWindow::REQUEST_CONTINUE;
                slot.m_Flags |= ui::hud::MessageWindow::FLAG_BUSY;
                (*slot.m_Owner)->m_ContinueTime = pouch::g_PouchData->fieldTime;
                msg::Message* message = slot.m_Message.get();
                if (message != nullptr && message->m_State == msg::Message::STATE_IDLE) {
                    message->m_State = msg::Message::STATE_PRINT;
                }
            }
        }
    }
    s32 w = window;
    return ui::hud::g_MessageWindowManager->m_Windows[w].m_Flags & ui::hud::MessageWindow::FLAG_BUSY;
}

/** Lets the open message go on and waits until it closes. */
static void Continue() {
    s32& window = as::Context::current()->m_InheritWork[0].refInt();
    if (as::Context::running()->isFirstCall()) {
        TakeVoice(window);
    }
    bool busy = ContinueWindow(window);
    EndPrint(!busy);
}

/** Closes the message `msg` and waits until it is gone. */
static void Close(const as::string& msg) {
    bool first = as::Context::running()->isFirstCall();
    const char* name = msg.c_str();
    if (first) {
        ui::hud::CloseMessage(name);
    }
    as::Context::current()->done();
}

/** Whether the message `msg` is closed. */
static bool IsClose(const as::string& msg) {
    bool closed = ui::hud::IsMessageClosed(msg.c_str());
    as::Context::current()->done();
    return closed;
}

/**
 * The body of the Print natives of a partner: as PrintField, but the tail settings stay in place for the
 * next message.
 */
// FAKE: always_inline: the game has this helper inlined in all callers.
static inline __attribute__((always_inline)) void PrintPartner(const as::string& msg, const as::string* callbackFunc,
                                                               bool exParty, const as::string* talk,
                                                               const as::string* stay) {
    const char* label = msg.c_str();
    s32& result = as::Context::current()->m_InheritWork[0].refInt();
    s32& state = as::Context::current()->m_NativeWork.refInt();
    as::string voice(msg::pm2::g_Voice.c_str());
    f32 pan = s_VoicePan;
    s32 index = 0;
    if (as::Context::running()->isFirstCall()) {
        result = 0;
        state = 0;
        if (callbackFunc != nullptr) {
            const as::basic_string& text = *callbackFunc;
            msg::pm2::g_CallbackFunc.assign(text.data(), text.size());
        }
        msg::pm2::g_Voice = "";
        index = s_Index;
        s_VoicePan = 0.0f;
        s_Index = 0;
    }
    const char* speaker;
    wld::fld::party::Party* party;
    if (exParty) {
        u32 ex = pouch::g_PouchData->exParty - pouch::PARTY_COUNT;
        if (callbackFunc != nullptr) {
            u32 partyIdx = pouch::g_PouchData->exParty;
            if (partyIdx >= pouch::PARTY_COUNT) {
                speaker = "不明";
            } else {
                speaker = wld::fld::party::g_PartyNames[partyIdx];
            }
        } else {
            if (ex >= wld::fld::party::EX_PARTY_NAME_COUNT) {
                speaker = "不明";
            } else {
                speaker = wld::fld::party::g_ExPartyNames[ex];
            }
        }
        party = wld::fld::g_Manager->m_PartyManager->find(speaker);
    } else {
        u32 partyIdx = pouch::g_PouchData->followingParty;
        if (partyIdx >= pouch::PARTY_COUNT) {
            speaker = "不明";
        } else {
            speaker = wld::fld::party::g_PartyNames[partyIdx];
        }
        party = wld::fld::g_Manager->m_PartyManager->m_Following;
    }
    wld::chr::ChrHandle chr(party);
    bool first = as::Context::running()->isFirstCall();
    math::Vec3 pos = msg::pm2::g_TogePos;
    s32 closed = msg::pm2::PrintCore(
        first, &result, &state, &s_TogeFlags, index, &pos, msg::pm2::PRINT_FIELD, label,
        callbackFunc != nullptr ? MsgCallback : nullptr, speaker, chr, msg::pm2::PrintValues(), voice.c_str(),
        talk != nullptr ? (exParty ? std::string(static_cast<const as::basic_string&>(*talk).data(),
                                                 static_cast<const as::basic_string&>(*talk).size())
                                   : std::string(talk->c_str()))
                        : std::string("会話"),
        stay != nullptr ? (exParty ? std::string(static_cast<const as::basic_string&>(*stay).data(),
                                                 static_cast<const as::basic_string&>(*stay).size())
                                   : std::string(stay->c_str()))
                        : std::string("静止"),
        pan);
    if (!exParty || callbackFunc == nullptr) {
        if (!closed) {
            as::Context::running()->wait();
            return;
        }
        s_TogeFlags = 0;
        msg::pm2::g_TogePos = math::Vec3();
        as::Context::current()->done();
    } else {
        EndPrint(closed);
    }
}

/** Has the partner say `msg`, with the motions `talk` and `stay`. */
// FAKE: noinline: the game calls it out of line, and clang would inline it.
__attribute__((noinline)) static void PrintParty(const as::string& msg, const as::string& talk, const as::string& stay) {
    PrintPartner(msg, nullptr, false, &talk, &stay);
}

/** Shows the message `msg` as spoken by the partner, with the usual motions. */
static void PrintParty(const as::string& msg) {
    PrintParty(msg, "会話", "静止");
}

/** Shows the message `msg` as spoken by the partner; calls the script function `callbackFunc` as it closes. */
static void PrintPartyCallback(const as::string& msg, const as::string& callbackFunc) {
    PrintPartner(msg, &callbackFunc, false, nullptr, nullptr);
}

/** The suffix of the following party member's messages, by party id. */
// FAKE: used. Otherwise link-time optimisation sees the table is never written and turns it into
// one of relative offsets; the game indexes absolute pointers.
__attribute__((used)) static const char* s_PartyMessageSuffix[] = {
    "",
    "_kur",
    "_nok",
    "_bom",
    "_yos",
    "_win",
    "_viv",
    "_chu",
};

/** The message of the following party member (msg + its suffix) is built here, and the battle partner's. */
static char s_PartyMessage[0x40];
static char s_BattlePartyMessage[0x40];

/** The suffix of the battle partner's messages, by TransPartyId, whose order is not that of the party ids. */
static const char* const s_BattlePartyMessageSuffix[] = {
    "_kur",
    "_nok",
    "_yos",
    "_win",
    "_viv",
    "_bom",
    "_chu",
};

/** A party member's version of a message (`suffix` from s_PartyMessageSuffix). */
static as::string PartyMessage(const as::string& msg, const char* suffix) {
    return msg + suffix;
}

/** PrintAdd with the partner's own version of the message `msg`. */
static void PrintAddPartyAuto(const as::string& msg) {
    const char* suffix = s_PartyMessageSuffix[pouch::g_PouchData->followingParty];
    PrintAdd(PartyMessage(msg, suffix));
}

/** Shows the partner's own version of the message `msg`: its label ends in the partner's suffix. */
static void PrintPartyAuto(const as::string& msg, const as::string& talk, const as::string& stay) {
    const char* text = msg.c_str();
    s32 party = pouch::g_PouchData->followingParty;
    strcpy(s_PartyMessage, text);
    strcat(s_PartyMessage, s_PartyMessageSuffix[party]);
    PrintParty(as::string(s_PartyMessage), talk, stay);
}

/** Shows the partner's own version of the message `msg`, with his usual motions. */
static void PrintPartyAuto(const as::string& msg) {
    PrintPartyAuto(msg, "会話", "静止");
}

/** Shows the message `msg` as spoken by the extra partner. */
static void PrintExParty(const as::string& msg) {
    PrintPartner(msg, nullptr, true, nullptr, nullptr);
}

/**
 * Shows the message `msg` as spoken by the extra partner, with the motions `talk` and `stay` for talking and
 * for waiting.
 */
static void PrintExParty(const as::string& msg, const as::string& talk, const as::string& stay) {
    PrintPartner(msg, nullptr, true, &talk, &stay);
}

/**
 * Shows the message `msg` as spoken by the extra partner; calls the script function `callbackFunc` as it
 * closes.
 */
static void PrintExPartyCallback(const as::string& msg, const as::string& callbackFunc) {
    PrintPartner(msg, &callbackFunc, true, nullptr, nullptr);
}

/** The next balloon has no tail and stands at the screen position `pos`. */
static void TogeNoneSetPos2D(const math::Vec3& pos) {
    msg::pm2::g_TogePos = pos;
    s_TogeFlags = TOGE_NONE | TOGE_POS | TOGE_2D;
    as::Context::current()->done();
}

/** The next balloon has no tail. */
static void TogeNone() {
    msg::pm2::g_TogePos = math::Vec3();
    s_TogeFlags = TOGE_NONE;
    as::Context::current()->done();
}

/** No tail when the speaker's head is above the screen's border (UI_PARAM_TOGE_CHECK_BORDER_Y). */
static void TogeNoneWhenOverlap(wld::chr::ChrHandle handle) {
    wld::chr::ChrHandle chr(handle);
    if (msg::g_Manager->isTogeOverLimit(chr)) {
        TogeNone();
    }
    as::Context::current()->done();
}

/** Puts the tail of the next balloon to the right for `dir` 1, else to the left. */
static void TogeLR(s32 dir) {
    if (dir == 1) {
        s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT;
    } else {
        s_TogeFlags |= TOGE_FIXED;
    }
    as::Context::current()->done();
}

/** Puts the tail of the next balloon to the left. */
static void TogeLeft() {
    s_TogeFlags |= TOGE_FIXED;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon to the right. */
static void TogeRight() {
    s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon into the left corner. */
static void TogeLeftCorner() {
    s_TogeFlags |= TOGE_FIXED | TOGE_CORNER;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon into the right corner. */
static void TogeRightCorner() {
    s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT | TOGE_CORNER;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon on the left side. */
static void TogeLeftSide() {
    s_TogeFlags |= TOGE_FIXED | TOGE_SIDE;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon on the right side. */
static void TogeRightSide() {
    s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT | TOGE_SIDE;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon on top, to the left. */
static void TogeUpLeft() {
    s_TogeFlags |= TOGE_FIXED | TOGE_UP;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon on top, to the right. */
static void TogeUpRight() {
    s_TogeFlags |= TOGE_FIXED | TOGE_RIGHT | TOGE_UP;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon into the upper left corner. */
static void TogeUpLeftCorner() {
    s_TogeFlags |= TOGE_FIXED | TOGE_UP | TOGE_CORNER;
    as::Context::current()->done();
}

/** Puts the tail of the next balloon into the upper right corner. This one drops the flags set before. */
static void TogeUpRightCorner() {
    s_TogeFlags = TOGE_FIXED | TOGE_RIGHT | TOGE_UP | TOGE_CORNER;
    as::Context::current()->done();
}

/** Points the tail of the next balloon at a place of the map. */
static void TogeSetPos(const math::Vec3& pos) {
    msg::pm2::g_TogePos = pos;
    s_TogeFlags |= TOGE_POS;
    as::Context::current()->done();
}

/** Points the tail of the next balloon at a place of the screen. */
static void TogeSetPos2D(const math::Vec3& pos) {
    msg::pm2::g_TogePos = pos;
    s_TogeFlags |= TOGE_POS | TOGE_2D;
    as::Context::current()->done();
}

/** Applies the Toge* settings to the open window `slot`. */
static void UpdateToge(ui::hud::MessageWindow& slot) {
    using ui::hud::MessageWindow;
    slot.m_TogeStyle = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED;
    if (slot.m_Message.get() != nullptr) {
        switch (s_TogeFlags & ~(TOGE_FIXED | TOGE_RIGHT | TOGE_UP | TOGE_2D | TOGE_SIDE | TOGE_CORNER)) {
        case 0:
            slot.m_TogeStyle = MessageWindow::TOGE_STYLE_AUTO | MessageWindow::TOGE_STYLE_SHOW |
                               MessageWindow::TOGE_STYLE_FIXED;
            break;
        case TOGE_NONE:
            slot.m_TogeStyle = 0;
            break;
        case TOGE_POS:
            slot.m_TogeStyle = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                               MessageWindow::TOGE_STYLE_RIGHT;
            slot.m_TogePos = msg::pm2::g_TogePos;
            slot.m_Message->m_Toge.setTarget(slot.m_TogePos);
            break;
        case TOGE_NONE | TOGE_POS:
            slot.m_TogeStyle = MessageWindow::TOGE_STYLE_FIXED;
            slot.m_TogePos = msg::pm2::g_TogePos;
            slot.m_Message->m_Toge.setTarget(slot.m_TogePos);
            break;
        }
        u32 flags = s_TogeFlags;
        u16 style;
        if (flags & TOGE_FIXED) {
            style = (flags & TOGE_RIGHT) ? MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                               MessageWindow::TOGE_STYLE_RIGHT
                                         : MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED;
            if (flags & TOGE_UP) {
                style |= MessageWindow::TOGE_STYLE_UP;
            }
            if (flags & TOGE_CORNER) {
                style |= MessageWindow::TOGE_STYLE_CORNER;
            }
            slot.m_TogeStyle = style;
            if (flags & TOGE_SIDE) {
                style |= MessageWindow::TOGE_STYLE_SIDE;
                slot.m_TogeStyle = style;
            }
        } else {
            style = slot.m_TogeStyle;
        }
        bool hide = false;
        if (!(flags & TOGE_2D)) {
            if (style == 0) {
                slot.m_Message->m_Toge.m_Visible = false;
                hide = true;
            }
        } else {
            style |= MessageWindow::TOGE_STYLE_2D;
            slot.m_TogeStyle = style;
        }
        if (!hide) {
            // The fixed side of the tail (msg::Toge::m_Fix) for the style.
            bool corner = style & MessageWindow::TOGE_STYLE_CORNER;
            const u32 upFixed = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                MessageWindow::TOGE_STYLE_UP;
            const u32 right = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                              MessageWindow::TOGE_STYLE_RIGHT;
            const u32 autoFixed = MessageWindow::TOGE_STYLE_AUTO | MessageWindow::TOGE_STYLE_SHOW |
                                  MessageWindow::TOGE_STYLE_FIXED;
            const u32 fixed = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED;
            if ((style & upFixed) == upFixed) {
                if ((style & right) == right) {
                    msg::Message* message = slot.m_Message.get();
                    if (corner) {
                        message->m_Toge.m_Fix = msg::Toge::FIX_UP_RIGHT;
                    } else {
                        message->m_Toge.m_Fix = msg::Toge::FIX_UP_MIDDLE_RIGHT;
                    }
                } else if ((style & fixed) == fixed) {
                    msg::Message* message = slot.m_Message.get();
                    if (corner) {
                        message->m_Toge.m_Fix = msg::Toge::FIX_UP_LEFT;
                    } else {
                        message->m_Toge.m_Fix = msg::Toge::FIX_UP_MIDDLE_LEFT;
                    }
                }
            } else if ((style & right) == right) {
                if (corner) {
                    slot.m_Message->m_Toge.m_Fix = msg::Toge::FIX_RIGHT;
                } else {
                    bool side = style & MessageWindow::TOGE_STYLE_SIDE;
                    msg::Message* message = slot.m_Message.get();
                    if (side) {
                        message->m_Toge.m_Fix = msg::Toge::FIX_SIDE_RIGHT;
                    } else {
                        message->m_Toge.m_Fix = msg::Toge::FIX_MIDDLE_RIGHT;
                    }
                }
            } else if ((style & autoFixed) == autoFixed) {
                slot.m_Message->m_Toge.m_Fix = msg::Toge::FIX_AUTO;
            } else if ((style & fixed) == fixed) {
                if (corner) {
                    slot.m_Message->m_Toge.m_Fix = msg::Toge::FIX_LEFT;
                } else {
                    bool side = style & MessageWindow::TOGE_STYLE_SIDE;
                    msg::Message* message = slot.m_Message.get();
                    if (side) {
                        message->m_Toge.m_Fix = msg::Toge::FIX_SIDE_LEFT;
                    } else {
                        message->m_Toge.m_Fix = msg::Toge::FIX_MIDDLE_LEFT;
                    }
                }
            }
        }
        slot.m_Message.get()->m_Toge.setDir(0);
        slot.m_Message.get()->m_Toge.setDir(1);
    }
}

/** The Toge* settings made since the message opened, applied to its window now. */
static void TogeSetUpdate() {
    using ui::hud::MessageWindow;
    s32 window = as::Context::current()->m_InheritWork[0].refInt();
    ui::hud::MessageWindowManager* manager = ui::hud::g_MessageWindowManager;
    MessageWindow& slot = manager->m_Windows[window];
    if (manager != nullptr) {
        if ((slot.m_Flags & MessageWindow::FLAG_OPEN) && slot.m_Request != 0 && slot.m_Owner != nullptr &&
            (*slot.m_Owner)->m_Label != nullptr) {
            UpdateToge(slot);
        }
    }
    s_TogeFlags = 0;
    as::Context::current()->done();
}

/** Puts the next message window at the fixed place `index`. */
static void SetIndex(s32 index) {
    s_Index = index;
    as::Context::current()->done();
}

/** Puts the next message window at place 1. */
static void IndexSet1() {
    s_Index = 1;
    as::Context::current()->done();
}

/** Puts the next message window at place 2. */
static void IndexSet2() {
    s_Index = 2;
    as::Context::current()->done();
}

/** Puts the next message window at place 3. */
static void IndexSet3() {
    s_Index = 3;
    as::Context::current()->done();
}

/** Puts the next message window at place 4. */
static void IndexSet4() {
    s_Index = 4;
    as::Context::current()->done();
}

/** Puts the next message window at place 5. */
static void IndexSet5() {
    s_Index = 5;
    as::Context::current()->done();
}

/** Puts the next message window at place 6. */
static void IndexSet6() {
    s_Index = 6;
    as::Context::current()->done();
}

/** Puts the next message window at place 7. */
static void IndexSet7() {
    s_Index = 7;
    as::Context::current()->done();
}

/** Puts the next message window at place 8. */
static void IndexSet8() {
    s_Index = 8;
    as::Context::current()->done();
}

/** Puts the next message window at place 9. */
static void IndexSet9() {
    s_Index = 9;
    as::Context::current()->done();
}

/** Puts the next message window under the status bar. */
static void IndexSetUnderStatus() {
    s_Index = 10;
    as::Context::current()->done();
}

/** Puts the next message window on TEC's monitor. */
static void IndexSetInTecMonitor() {
    s_Index = 11;
    as::Context::current()->done();
}

/** Puts the next message window where the mail tutorial needs it. */
static void IndexSetTutorialMail() {
    s_Index = 12;
    as::Context::current()->done();
}

using wld::btl::unit::BTLUNIT;
using wld::btl::unit::UNITPARTS;

/** The part of `unit` that talks: its talk body, else its body. */
static inline UNITPARTS* GetTalkParts(BTLUNIT* unit) {
    s32 id = unit->m_TalkBodyId;
    if (id == -1) {
        for (UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & wld::btl::unit::PARTSATTR_Body) {
                id = parts->getId();
                break;
            }
        }
    }
    UNITPARTS* parts = unit->getParts(id);
    // FAKE: no code; keeps the tests for missing `parts`, which the call below would otherwise make unneeded.
    FAKE_VALUE(parts);
    return parts;
}

/** Puts the blend's pose back on the talking part of `unit` while its automatic blend runs. */
static inline void KeepAutoBlendPose(BTLUNIT* unit) {
    if (unit->m_AnimeAutoBlend) {
        GetTalkParts(unit)->changeTalkPose(unit->m_AnimeAutoBlendPose, 0, false);
    }
}

/** The speaker argument of a battle message: the speaking unit's index. */
static inline const char* BattleSpeaker(s32 index) {
    return reinterpret_cast<const char*>(static_cast<intptr_t>(index));
}

/**
 * The message index work of the plain PrintBattle: `indexVar` becomes an integer (as refInt), and the
 * speaker index and the window's work are taken again just before its type is set.
 */
// FAKE: Variable::refInt written out around an empty statement, so that the window's address and the index
// are ready between the clearing and the store of the type.
static inline s32& RefBattleIndex(as::Variable& indexVar, as::Variable& windowVar, s32 index, s64& idx, s32*& window) {
    indexVar.clear();
    idx = index;
    FAKE_VALUE(idx);
    window = &windowVar.m_Value.i;
    indexVar.m_Type = as::Variable::TYPE_INT;
    return indexVar.m_Value.i;
}

/**
 * The frame count of a PrintBattle that waits: `frameVar` becomes a float (as refFloat), and the speaker index
 * and the window's work are taken again just before its type is set.
 */
// FAKE: as RefBattleIndex, with refFloat.
static inline f32& RefBattleFrame(as::Variable& frameVar, as::Variable& windowVar, s32 index, s64& idx, s32*& window) {
    frameVar.clear();
    idx = index;
    FAKE_VALUE(idx);
    window = &windowVar.m_Value.i;
    frameVar.m_Type = as::Variable::TYPE_FLOAT;
    return frameVar.m_Value.f;
}

/**
 * The work of the battle Print natives: on the first call the message takes the settings of the Toge*,
 * Index* and voice natives, then it opens as unit `index`'s and its window is added to g_MessageIndices,
 * waiting until it closes (or for `waitFrame` frames when `HasWaitFrame`).
 */
// FAKE: always_inline: the game has this helper inlined in all battle Print callers.
template <bool AutoBlend, bool IsParty, bool HasWaitFrame>
static inline __attribute__((always_inline)) void PrintBattleCore(s32 index, const char* label, bool isFirst,
                                                                  f32 waitFrame) {
    const bool Plain = !AutoBlend && !IsParty && !HasWaitFrame;
    as::Variable& windowVar = as::Context::current()->m_InheritWork[0];
    s32& window0 = windowVar.refInt();
    as::Variable& stateVar = as::Context::current()->m_NativeWork;
    s32& state0 = stateVar.refInt();
    as::Variable& togeVar = as::Context::current()->m_NativeWork2;
    s32& toge0 = togeVar.refInt();
    f32& x = as::Context::current()->m_NativeWorks[0].refFloat();
    f32& y = as::Context::current()->m_NativeWorks[1].refFloat();
    // FAKE: no code; PrintBattleParty makes its index a 64-bit one here, between the context for `z` and its
    // refFloat.
    as::Context* zContext = as::Context::current();
    s32 partyIndex = index;
    if (IsParty) {
        FAKE_VALUE(partyIndex);
    }
    s64 partyIdx = partyIndex;
    f32& z = zContext->m_NativeWorks[2].refFloat();
    s32 localIndex = 0;
    s32& otherIndex = (IsParty || AutoBlend || Plain) ? localIndex : as::Context::current()->m_NativeWorks[3].refInt();
    // AutoBlend's natives fetch the context for the message index here, but take the index after `idx`.
    as::Context* msgContext = AutoBlend ? as::Context::current() : nullptr;
    // FAKE: no code; without a waiting time the index is made a 64-bit one here and not just before
    // PrintCore.
    s64 idx = IsParty ? partyIdx : index;
    if (AutoBlend) {
        FAKE_VALUE(idx);
    }
    s32* plainWindow = nullptr;
    s32& plainIndex =
        Plain ? RefBattleIndex(as::Context::current()->m_NativeWorks[3], windowVar, index, idx, plainWindow) : otherIndex;
    // The plain PrintBattle takes the work references from the variables again here.
    s32& window1 = Plain ? *plainWindow : window0;
    s32& state1 = Plain ? stateVar.m_Value.i : state0;
    s32& toge1 = Plain ? togeVar.m_Value.i : toge0;
    s32& msgIndex = AutoBlend ? msgContext->m_NativeWorks[3].refInt() : plainIndex;
    as::string voice(msg::pm2::g_Voice.c_str());
    f32 pan = s_VoicePan;
    s32 localPhase = 0;
    f32 localFrame = 0.0f;
    s32& phase = HasWaitFrame ? as::Context::current()->m_NativeWorks[4].refInt() : localPhase;
    s32* waitWindow = nullptr;
    f32& frame = HasWaitFrame
                     ? RefBattleFrame(as::Context::current()->m_NativeWorks[5], windowVar, index, idx, waitWindow)
                     : localFrame;
    // The PrintBattle that waits takes the work references again here, as the plain one does above.
    s32& window = HasWaitFrame ? *waitWindow : window1;
    s32& state = HasWaitFrame ? stateVar.m_Value.i : state1;
    s32& toge = HasWaitFrame ? togeVar.m_Value.i : toge1;
    const char* speaker = reinterpret_cast<const char*>(static_cast<intptr_t>(idx));
    s32 unitIdx = static_cast<s32>(idx);
    BTLUNIT* unit = (AutoBlend || IsParty) ? wld::btl::g_BattleWork->getUnit(unitIdx) : nullptr;
    if (IsParty) {
        strcpy(s_BattlePartyMessage, label);
        strcat(s_BattlePartyMessage, s_BattlePartyMessageSuffix[wld::btl::TransPartyId(unit->m_Kind)]);
        label = s_BattlePartyMessage;
    }
    if (as::Context::running()->isFirstCall()) {
        u32 flags = s_TogeFlags;
        s_TogeFlags = 0;
        s32 idxVal = s_Index;
        window = 0;
        state = 0;
        math::Vec3 togePos = msg::pm2::g_TogePos;
        toge = flags;
        x = togePos.get_x();
        y = togePos.get_y();
        z = togePos.get_z();
        msgIndex = idxVal;
        msg::pm2::g_TogePos = math::Vec3();
        msg::pm2::g_Voice = "";
        s_VoicePan = 0.0f;
        s_Index = 0;
        if (HasWaitFrame) {
            phase = 0;
            frame = 0.0f;
        }
        if (AutoBlend) {
            unit->m_AnimeAutoBlendEnabled = true;
            unit->m_AnimeAutoBlendFirst = isFirst;
        }
    }
    if (!AutoBlend && !IsParty) {
        unit = wld::btl::g_BattleWork->getUnit(unitIdx);
    }
    if (HasWaitFrame) {
        frame += pouch::g_PouchData->fieldTimeStep;
    }
    if (!HasWaitFrame || phase == 0) {
        s32 closed;
        {
            bool first = as::Context::running()->isFirstCall();
            math::Vec3 pos(x, y, z);
            closed = msg::pm2::PrintCore(first, &window, &state, TogeFlags(toge), msgIndex, &pos,
                                         msg::pm2::PRINT_BATTLE, label, nullptr, speaker, wld::chr::ChrHandle(),
                                         msg::pm2::PrintValues(), voice.c_str(), "会話", "静止", pan);
        }
        if (as::Context::running()->isFirstCall()) {
            msg::pm2::g_MessageIndices.push_back(window);
        }
        if (!closed) {
            KeepAutoBlendPose(unit);
            as::Context::running()->wait();
            return;
        }
        if (HasWaitFrame) {
            // The game does not test m_AnimeAutoBlend here.
            GetTalkParts(unit)->changeTalkPose(unit->m_AnimeAutoBlendPose, 0, false);
            phase = 1;
            as::Context::running()->wait();
            return;
        }
        if (AutoBlend) {
            unit->m_AnimeAutoBlendEnabled = false;
        }
        as::Context::current()->done();
    } else if (phase == 1) {
        KeepAutoBlendPose(unit);
        f32 elapsed = frame;
        as::Context* context = as::Context::current();
        if (elapsed < waitFrame) {
            context->wait();
        } else {
            context->done();
        }
    }
}

/** Shows the message `msg` as spoken by the battle unit `id` and waits until it closes. */
static void PrintBattle(s32 id, const as::string& msg) {
    s32 index = wld::btl::BattleTransID(as::Context::current(), id);
    const char* label = msg.c_str();
    PrintBattleCore<false, false, false>(index, label, false, 0.0f);
}

/** The message, then `waitFrame` frames more (counted from the first call). */
static void PrintBattle(s32 id, const as::string& msg, f32 waitFrame) {
    s32 index = wld::btl::BattleTransID(as::Context::current(), id);
    const char* label = msg.c_str();
    PrintBattleCore<false, false, true>(index, label, false, waitFrame);
}

/**
 * Shows the message `msg` as spoken by the battle unit `id`, with the unit's motions blended into each other.
 */
static void PrintBattleAutoBlend(s32 id, const as::string& msg, bool isFirst) {
    s32 index = wld::btl::BattleTransID(as::Context::current(), id);
    const char* label = msg.c_str();
    PrintBattleCore<true, false, false>(index, label, isFirst, 0.0f);
}

/** The partner's version of the message (msg + its suffix). */
static void PrintBattleParty(const as::string& msg) {
    s32 index = wld::btl::BattleTransID(as::Context::current(), wld::btl::unit::BTLID_PARTY);
    const char* text = msg.c_str();
    PrintBattleCore<false, true, false>(index, text, false, 0.0f);
}

/** Lets the open battle message go on, with blended motions. */
static void ContinueBattleAutoBlend(s32 id) {
    s32 index = wld::btl::BattleTransID(as::Context::current(), id);
    BTLUNIT* unit = wld::btl::g_BattleWork->getUnit(index);
    s32& window = as::Context::current()->m_InheritWork[0].refInt();
    if (as::Context::running()->isFirstCall()) {
        TakeVoice(window);
        unit->m_AnimeAutoBlendEnabled = true;
    }
    if (ContinueWindow(window)) {
        KeepAutoBlendPose(unit);
        as::Context::current()->wait();
        return;
    }
    unit->m_AnimeAutoBlendEnabled = false;
    as::Context::current()->done();
}

/** Lets the player choose an answer in battle, with blended motions. */
static s32 SelectBattleAutoBlend(s32 id, const as::string& msg) {
    s32 index = wld::btl::BattleTransID(as::Context::current(), id);
    BTLUNIT* unit = wld::btl::g_BattleWork->getUnit(index);
    if (as::Context::running()->isFirstCall()) {
        unit->m_AnimeAutoBlendEnabled = true;
    }
    s32 result = SelectFilter(msg, true, true, true, true, true, true, true, true);
    if (result >= 0) {
        unit->m_AnimeAutoBlendEnabled = false;
    }
    return result;
}

/** The script API. */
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
