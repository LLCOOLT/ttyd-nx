#pragma once

// The HUD's counter windows (coins, shine sprites, star pieces) and the opening of the select window.

#include <string>

#include "types.h"
#include "ui/hud/select_window.h"

namespace ui {
namespace hud {

// The kinds of counter the HUD shows over the window natives (CounterWork::kind).
const s32 COUNTER_COIN = 0;
const s32 COUNTER_SHINE = 1;       // shine sprites (pouch superCoin)
const s32 COUNTER_STAR_PIECE = 2;

/**
 * The counter the window natives open: which entry of g_CounterEntries shows it, and the value it shows,
 * which runs towards the pouch's.
 */
struct CounterWork {
    s32 entry;
    s32 value;
    u32 frame;  // 0x8: the value moves on odd frames (CounterDisp)
    s32 kind;  // COUNTER_*
};
static_assert(sizeof(CounterWork) == 0x10, "CounterWork layout");
static_assert(offsetof(CounterWork, frame) == 0x8, "CounterWork layout");

struct CounterDesc;

/** One counter window of the HUD (0x68 bytes). */
struct CounterEntry {
    u32 flags;  // COUNTER_ENTRY_*
    s32 state;  // COUNTER_STATE_*
    s32 timer;
    s32 alpha;      // 0x0c: 0-255
    f32 scale;      // 0x10
    f32 offset;     // 0x14: the slide of the opening and closing
    s32 rect[4];    // 0x18: x, y, width and height (from the desc)
    const CounterDesc* desc;  // 0x28
    void* work;     // 0x30: the window's work (CounterWork for a counter)
    s32 priority;   // 0x38: draw priority
    u8 pad_3c[0x40 - 0x3c];
    std::string text;  // 0x40: cleared when the window opens; the help text of a help window
    union {
        u64 param;  // 0x58: cleared when the window opens (GC WinMgrEntry param)
        struct {
            s32 scroll;  // 0x58: the first help line shown (two at a time)
            s32 lines;   // 0x5c: the help text's lines
        };
    };
    u8 pad_60[0x68 - 0x60];
};
static_assert(sizeof(CounterEntry) == 0x68, "CounterEntry layout");
static_assert(offsetof(CounterEntry, desc) == 0x28, "CounterEntry layout");
static_assert(offsetof(CounterEntry, lines) == 0x5c, "CounterEntry layout");

/** How a counter window comes in and goes out (CounterDesc::openStyle). */
const s32 COUNTER_OPEN_SLIDE = 0;
const s32 COUNTER_OPEN_FADE = 1;
const s32 COUNTER_OPEN_AT_ONCE = 2;

/** What kind of window an entry is (the GameCube game's WinMgrDesc). */
struct CounterDesc {
    s32 openStyle;  // 0x00: COUNTER_OPEN_*
    s32 type;       // 0x04: window border style
    s32 margin;     // 0x08: frame margin
    s32 rect[4];    // 0x0c: copied to CounterEntry::rect
    u32 color;      // 0x1c: window color
    void (*main)(CounterEntry* entry);  // 0x20
    void (*disp)(CounterEntry* entry);  // 0x28
};
static_assert(sizeof(CounterDesc) == 0x30, "CounterDesc layout");
static_assert(offsetof(CounterDesc, disp) == 0x28, "CounterDesc layout");
const s32 COUNTER_ENTRY_COUNT = 32;
/** CounterEntry::flags. */
const u32 COUNTER_ENTRY_ACTIVE = 0x1;     // the entry is used
const u32 COUNTER_ENTRY_SHOWN = 0x2;
const u32 COUNTER_ENTRY_ANIMATING = 0x4;  // it comes in or goes out
const u32 COUNTER_ENTRY_CLOSING = 0x8;    // freed once it has gone out
/** CounterEntry::state. */
const s32 COUNTER_STATE_IDLE = 0;
const s32 COUNTER_STATE_OPEN = 1;
const s32 COUNTER_STATE_CLOSE = 2;

// The HUD's counter windows.
// Kept (possibly original): hidden visibility, the original reaches it directly.
extern __attribute__((visibility("hidden"))) CounterEntry* g_CounterEntries;

/** Opens the counter of `kind` and gives its work. */
void OpenCounter(s32 kind, CounterWork** work);
/**
 * Runs the item select window over the items `items` (indices into the item table, -1 ends the list),
 * creating it first when `create`; true once an item is chosen, given in `item` and `cursor`.
 */
s32 RunItemSelectWindow(bool create, void** work, const s32* items, s32* item, s32* cursor, std::string title);
/**
 * Opens the select window of kind `kind`. `addItem` is an item listed first, 0 for none; `canCancel` lets B
 * cancel; `closesOnDecide` closes the window after the choice; `restoreCursor` keeps the last window's cursor.
 */
SelectWork* OpenSelectWindow(const SelectValue& kind, s32 addItem, s32 canCancel, bool closesOnDecide,
                             bool restoreCursor);
/**
 * Opens the item select window over `items` (indices into the item table, -1 ends the list), with `addItem`
 * listed first when not empty.
 */
void OpenItemSelectWindow(const s32* items, std::string addItem);
/**
 * Opens the item select window of kind `type`, with `addItem` listed first when not empty, and gives its
 * work.
 */
void OpenItemSelectIndexWindow(void** work, s32 type, std::string addItem);
/**
 * Runs the select window of kind `type`, opening it first when `create`; true once a row is chosen, given in
 * `index` and its label in `label`.
 */
s32 RunSelectWindow(bool create, void** work, s32 type, s32* index, std::string* label, bool restoreCursor);
/** Runs the select window that window::SelectIndex_Create opened, with RunSelectWindow's results. */
s32 RunOpenedSelectWindow(bool create, void** work, s32* index, std::string* label);

}  // namespace hud
}  // namespace ui
