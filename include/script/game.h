#pragma once

// Game code outside the script natives that the natives call. None of it is decompiled yet, and
// its areas have no headers of their own: these declarations move there when they are written.
// Addresses are given for each; invented names are recorded in docs/NAME_PROVENANCE.md. Globals
// that main reaches directly from other units are declared hidden.

#include <arm_neon.h>
#include <string>

#include "math/vector.h"
#include "nn/mem/mem_StandardAllocator.h"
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

// Bits of the button masks of hid::Manager, in the order the script's hid natives test them.
const u32 PAD_A = 1u << 0;
const u32 PAD_B = 1u << 1;
const u32 PAD_X = 1u << 2;
const u32 PAD_Y = 1u << 3;
const u32 PAD_STICK_L = 1u << 4;
const u32 PAD_STICK_R = 1u << 5;
const u32 PAD_MINUS = 1u << 6;
const u32 PAD_PLUS = 1u << 7;
const u32 PAD_START = 1u << 8;
const u32 PAD_SELECT = 1u << 9;
const u32 PAD_ZL = 1u << 10;
const u32 PAD_ZR = 1u << 11;
const u32 PAD_L = 1u << 12;
const u32 PAD_R = 1u << 13;
const u32 PAD_TOUCH = 1u << 14;
const u32 PAD_UP = 1u << 15;
const u32 PAD_DOWN = 1u << 16;
const u32 PAD_LEFT = 1u << 17;
const u32 PAD_RIGHT = 1u << 18;
const u32 PAD_LS_UP = 1u << 19;
const u32 PAD_LS_DOWN = 1u << 20;
const u32 PAD_LS_LEFT = 1u << 21;
const u32 PAD_LS_RIGHT = 1u << 22;
const u32 PAD_RS_UP = 1u << 23;
const u32 PAD_RS_DOWN = 1u << 24;
const u32 PAD_RS_LEFT = 1u << 25;
const u32 PAD_RS_RIGHT = 1u << 26;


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
    u8 pad_18[0x2c1 - 0x18];
    // maps: the console is in handheld mode.
    bool m_IsHandheld;
    u8 pad_2c2[0x3f0 - 0x2c2];
    // maps: the buttons the script's hid natives test (PAD_*): held, repeating, just pressed and
    // just released, in the same bit order as Buttons.
    u32 m_PadHold;
    u32 m_PadRepeat;
    u32 m_PadTrigger;
    u32 m_PadRelease;
    // maps: the left stick's x and y, then the right stick's.
    float32x4_t m_Sticks;
};

// 0x7102525058.
extern Manager* g_Manager;

}  // namespace hid

// The ui classes the natives use.
#include "ui/hud/selector.h"
#include "ui/manager.h"

// ---- maps: classes of other areas that the map and miscellaneous natives use ----------------

// The allocator the map scripts' natives take their work from (0x710254cb90). Hidden: main reaches
// it directly from the natives.
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_ScriptAllocator;

// The value from `start` to `end` at `time` of `duration` on curve `type` (0 is linear), looping
// when `loop` is set (0x71003fdf70).
f32 IntplValue(f32 start, f32 end, s32 type, s32 time, s32 duration, bool loop);

// The field's map links (RTTI wld::fld::maplink::Manager, wld::fld::maplink::LinkNode): the doors,
// pipes and exits of the map. Only what the natives use is mapped.
namespace wld {
namespace fld {
namespace maplink {

class LinkNode {
public:
    // The link's name, or null when it has none.
    const char* nameOrNull() const {
        const char* name = m_Name.c_str();
        return *name != 0 ? name : nullptr;
    }

    u8 pad_0[0x10];
    std::string m_Name;
    u8 pad_28[0x78 - 0x28];
    std::string m_Kind;
    u8 pad_90[0xe0 - 0x90];
    std::string m_Dir;
};

class Manager {
public:
    u8 pad_0[0x18];
    LinkNode* m_Links[0x80];
    size_t m_Count;
};

}  // namespace maplink
}  // namespace fld
}  // namespace wld


// The collision test of a segment against the field's collision (0x7100212f34, beside the
// CCollisionScene code). Only what the natives use is mapped.
struct CollisionResult {
    void* m_Object = nullptr;
    f32 m_Distance = __FLT_MAX__;
    u8 pad_c[0x10 - 0xc];
    void* m_Shape = nullptr;
    u8 pad_18[0x30 - 0x18];
    u16 m_Material = 0xfffe;
    u8 pad_32[0x40 - 0x32];
    math::Vec3 m_Normal;
    math::Vec3 m_Pos;
    math::Vec3 m_Contact;
};

struct CollisionSegment {
    CollisionSegment(const math::Vec3& start, const math::Vec3& end) {
        m_Start = start;
        m_End = end;
    }

    math::Vec3 m_Start;
    math::Vec3 m_End;
};

class CCollisionScene {
public:
    // True when `segment` hits something of the kinds in `mask`; `result` gets the nearest hit.
    bool checkSegment(CollisionResult* result, const CollisionSegment& segment, const void* ignore, u64 mask);
};

// The collision kinds the field's floor tests use.
const u64 COLLISION_MASK_FLOOR = 0x0210b6c004318b15;

// The field's collision (0x7102525078).
extern CCollisionScene* g_CollisionScene;
// btl: classes of other areas that the battle natives use.
#include "wld/handle.h"
// Script value types the battle natives take or return; the battle code only passes them on.
namespace as {
class ContextHandle;  // script type as::ContextHandle
class Variable;       // script type as::Variable
}  // namespace as
namespace eft {
class Handle;  // script type eft::Handle
}  // namespace eft
namespace snd {
class VoiceHandle;  // script type snd::VoiceHandle
}  // namespace snd
// Handles registered under the script namespaces of the field (chr, npc, party); their C++
// classes are not known yet.
namespace chr {
class Handle;
}  // namespace chr
namespace npc {
class Handle;
}  // namespace npc
namespace party {
class Handle;
}  // namespace party
