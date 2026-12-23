#pragma once

// What the script namespace msg::pm2 (the message natives, src/script/msg/pm2.cpp) shares with
// the cores that open and fill the HUD's message windows (src/ui/hud/selector.cpp and the cores
// at 0x710096de30-0x71009702a0).

#include <stddef.h>
#include <string>

#include "math/vector.h"
#include "msg/message.h"
#include "types.h"
#include "wld/chr/handle.h"

namespace msg {
namespace pm2 {

// InsertValues and ExpandText (0x710029f12c) are declared in msg/message.h only (this header
// once defined them a second time); ExpandText returns the number of UTF-16 units
// written (the HUD layers print that many).

// The values and whether the native set them.
struct PrintValues {
    // Out of line (src/msg/message.cpp) like InsertValues': inline, the optimiser reaches the first value of a
    // WindowParam from the param's own address, where main's AddCore keeps the values' address.
    PrintValues();

    InsertValues values;
};

// What a message calls when it closes (the Print*Callback natives), with the MSGCB_TYPE_* of the
// moment.
using PrintCallbackFunc = void (*)(s32 type);

// What the message is for: the field natives pass PRINT_FIELD, the battle ones PRINT_BATTLE.
const s32 PRINT_FIELD = 0;
const s32 PRINT_BATTLE = 2;

// Opens the message `label` the first time, then tells whether it has closed (0x710096de30).
// `result`, `state` and `toge` are the native's work variables, `pos` where the tail points.
// FIXME: a battle message (PRINT_BATTLE) passes the speaking unit's index in `speaker`.
s32 PrintCore(bool first, s32* result, s32* state, u32* toge, s32 index, const math::Vec3* pos, s32 kind,
               const char* label, PrintCallbackFunc callback, const char* speaker, wld::chr::ChrHandle chr,
               PrintValues values, std::string voice, std::string talk, std::string stay, f32 voicePan);

// Parts of PrintCore (src/msg/message.cpp): points the tail of `message` at the battle unit `unit` names (the
// counterpart of msg::Message::setTargetChr), points it at a position, and finds where the tail of a message that
// `unit` speaks points, from the unit.
// FAKE: names of ours for code main has inlined at the link only.
void SetTargetUnit(msg::Message& message, const wld::btl::unit::UnitHandle& unit);
void PointTogeAt(msg::Message* message, math::Vec3 pos);
void GetUnitTogeOffset(const wld::btl::unit::BTLUNIT* unit, f32* x, f32* y, f32* z);

// What the Add and Select natives pass to a message window (0x1c8 bytes). The constructor's 0 and
// -1 at 0x8 are not traced.
struct WindowParam {
    const char* label = nullptr;  // 0x000
    s32 reserved0 = 0;            // 0x008
    s32 reserved1 = -1;           // 0x00c
    PrintValues values;           // 0x010
    bool selectable[8] = {true, true, true, true, true, true, true, true};  // 0x158: the choices offered
    s32 coins[8] = {};            // 0x160: the coins shown by each choice (SettingSelectCoin)
    s32 monte[8] = {};            // 0x180: the star points (SettingSelectMonte)
    s32 cursorDefault = 0;        // 0x1a0
    s32 cursorDisable = -1;       // 0x1a4
    bool cancelPlusMinus = false; // 0x1a8
    std::string closeSE = "";     // 0x1b0
};
static_assert(sizeof(WindowParam) == 0x1c8, "WindowParam layout");
static_assert(offsetof(WindowParam, closeSE) == 0x1b0, "WindowParam layout");

// Adds the text `label` to the message open in `*window` the first time, then tells whether it is
// done (0x710096fb90), and the same with insert values (0x71009700a0).
// FIXME: the third argument (and SelectCore's fourth) is always 0; its type is not traced. AddCore's and
// SelectCore's are integers whose bit 0 says that `label` is the text itself, like PrintCore's `kind`.
s32 AddCore(bool first, s32* window, s32 kind, const char* label);
s32 AddInsertCore(bool first, s32* window, bool raw, const char* label, const WindowParam* param);
// Opens the selection `label` in a message window the first time, then tells whether a choice
// was made (`*result`; 0x71009702a0).
s32 SelectCore(bool first, s32* window, s32* result, s32 reserved, const char* label, s32 cursor,
               const WindowParam* param, const math::Vec3* pos);

// Closes the message windows the battle's Print natives opened (name invented; main has it
// inlined in BattleWork::end).
void CloseBattleMessages();

}  // namespace pm2
}  // namespace msg
