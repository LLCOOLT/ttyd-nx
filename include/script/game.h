#pragma once

// Game code outside the script natives that the natives call. None of it is decompiled yet, and
// its areas have no headers of their own: these declarations move there when they are written.
// Addresses are given for each; invented names are recorded in docs/NAME_PROVENANCE.md. Globals
// that main reaches directly from other units are declared hidden.

#include "nn/settings/settings_Language.h"
#include "sys/time/manager.h"
#include "types.h"

// The field and its characters: include/wld/fld, include/wld/chr.
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"

namespace sys {

// The game's language (0x710251c740) and its IETF tag, as last made by sys::GetLanguageIETF
// (0x710251c748).
extern __attribute__((visibility("hidden"))) nn::settings::Language g_Language;
extern __attribute__((visibility("hidden"))) nn::settings::LanguageCode g_LanguageCode;

// Sets or clears system flags (0x71003298a0): setting one also takes it out of
// g_SystemFlagsIgnored and updates the script contexts' flags; clearing one ignores it.
void SetSystemFlag(u32 flags, bool on);

namespace time {

// The time manager, as kept with the other start-up objects (0x7102525028; g_Manager holds it too).
extern Manager* g_TimeManager;

// The timer whose scale sys::SetFieldTimeStepScale sets.
const s32 TIMER_FIELD = 2;

}  // namespace time
}  // namespace sys

// ui: handles to field characters and maps, which script natives take by value (script types chr::Handle,
// player::Handle, npc::Handle, item::Handle, gmap::Handle; RTTI names). Only declared.
namespace wld {
namespace chr {
class ChrHandle;
}  // namespace chr
namespace fld {
namespace player {
class PlayerHandle;
}  // namespace player
namespace npc {
class NpcHandle;
}  // namespace npc
namespace item {
class ItemHandle;
}  // namespace item
namespace gmap {
class GmapHandle;
}  // namespace gmap
}  // namespace fld
}  // namespace wld

// ui: the game's input manager, as far as the debug natives read it.
namespace hid {

// One bit per button (the game's own order, not nn::hid's).
struct Buttons {
    u32 a : 1;
    u32 b : 1;
    u32 x : 1;
    u32 y : 1;
    u32 pad_4 : 6;
    u32 zL : 1;
    u32 zR : 1;
    u32 l : 1;
    u32 r : 1;
    u32 pad_14 : 1;
    u32 up : 1;
    u32 down : 1;
    u32 left : 1;
    u32 right : 1;
    u32 lsUp : 1;
    u32 lsDown : 1;
    u32 lsLeft : 1;
    u32 lsRight : 1;
    u32 rsUp : 1;
    u32 rsDown : 1;
    u32 rsLeft : 1;
    u32 rsRight : 1;
    u32 pad_27 : 5;
};

// The input manager (RTTI hid::Manager; 0x4a0 bytes, constructed at start-up by 0x7100311c18).
class Manager {
public:
    u8 pad_0[0x8];
    Buttons m_Hold;     // held this frame
    Buttons m_Repeat;   // held, with key repeat
    Buttons m_Trigger;  // pressed this frame
    Buttons m_Release;  // released this frame
};

// 0x7102525058.
extern Manager* g_Manager;

}  // namespace hid

// The ui classes the natives use.
#include "ui/hud/selector.h"
#include "ui/manager.h"
