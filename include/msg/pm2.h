#pragma once

// What the script namespace msg::pm2 (the message natives, src/script/msg/pm2.cpp) shares with the cores that
// open and fill the HUD's message windows (src/ui/hud/selector.cpp and the cores).

#include <stddef.h>
#include <string>

#include "math/vector.h"
#include "msg/message.h"
#include "types.h"
#include "wld/chr/handle.h"

namespace msg {
namespace pm2 {

/** The values and whether the native set them. */
struct PrintValues {
    // Defined in src/msg/message.cpp, like InsertValues'.
    PrintValues();

    InsertValues values;
};

// What a message calls when it closes (the Print*Callback natives), with the MSGCB_TYPE_* of the
// moment.
using PrintCallbackFunc = void (*)(s32 type);

/** What the message is for: the field natives pass PRINT_FIELD, the battle ones PRINT_BATTLE. */
const s32 PRINT_FIELD = 0;
const s32 PRINT_BATTLE = 2;

/**
 * Opens the message `label` the first time, then tells whether it has closed. `result`, `state` and `toge`
 * are the native's work variables, `pos` where the tail points. A battle message (PRINT_BATTLE) passes
 * the speaking unit's index in `speaker`.
 */
s32 PrintCore(bool first, s32* result, s32* state, u32* toge, s32 index, const math::Vec3* pos, s32 kind,
               const char* label, PrintCallbackFunc callback, const char* speaker, wld::chr::ChrHandle chr,
               PrintValues values, std::string voice, std::string talk, std::string stay, f32 voicePan);

/**
 * Parts of PrintCore (src/msg/message.cpp): points the tail of `message` at the battle unit `unit` names (the
 * counterpart of msg::Message::setTargetChr), points it at a position, and finds where the tail of a message
 * that `unit` speaks points, from the unit.
 */
// FAKE: invented functions: the original has their code only inside PrintCore.
void SetTargetUnit(msg::Message& message, const wld::btl::unit::UnitHandle& unit);
void PointTogeAt(msg::Message* message, math::Vec3 pos);
void GetUnitTogeOffset(const wld::btl::unit::BTLUNIT* unit, f32* x, f32* y, f32* z);

/**
 * What the Add and Select natives pass to a message window (0x1c8 bytes).
 */
struct WindowParam {
    const char* label = nullptr;  // 0x000
    s32 windowType = 0;           // 0x008: ui::hud::MessageWindow::TYPE_*
    s32 reserved = -1;            // 0x00c: SelectCore stores the row of the cursor here; nothing reads it
    PrintValues values;           // 0x010
    bool selectable[8] = {true, true, true, true, true, true, true, true};  // 0x158: the choices offered
    s32 coins[8] = {};            // 0x160: the coins shown by each choice (SettingSelectCoin)
    s32 monte[8] = {};            // 0x180: the Pianta tokens (SettingSelectMonte)
    s32 cursorDefault = 0;        // 0x1a0: the choice the cursor starts on
    s32 cursorDisable = -1;       // 0x1a4: the choice shown disabled, -1 for none
    bool cancelPlusMinus = false; // 0x1a8: Plus and Minus cancel as B does
    std::string closeSE = "";     // 0x1b0
};
static_assert(sizeof(WindowParam) == 0x1c8, "WindowParam layout");
static_assert(offsetof(WindowParam, closeSE) == 0x1b0, "WindowParam layout");

/**
 * Adds the text `label` to the message open in `*window` the first time, then tells whether it is done;
 * AddInsertCore also takes the values of the text's tags. Bit 0 of `kind` (`raw`, and SelectCore's `reserved`)
 * says that `label` is the text itself, as in PrintCore; the natives always pass 0.
 */
s32 AddCore(bool first, s32* window, s32 kind, const char* label);
s32 AddInsertCore(bool first, s32* window, bool raw, const char* label, const WindowParam* param);
/**
 * Opens the selection `label` in a message window the first time, then tells whether a choice was made
 * (`*result`).
 */
s32 SelectCore(bool first, s32* window, s32* result, s32 reserved, const char* label, s32 cursor,
               const WindowParam* param, const math::Vec3* pos);

/** Closes the message windows the battle's Print natives opened. */
void CloseBattleMessages();

}  // namespace pm2
}  // namespace msg
