#pragma once

// What most script natives need of the rest of the game: the headers of the field, the characters, the input,
// the HUD and the collision, and a few globals and functions that have no header of their own.

#include <arm_neon.h>
#include <string.h>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "as/handle.h"
#include "as/string.h"
#include "global/collision_result.h"
#include "hid/base_pad.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/os/os_ReaderWriterLock.h"
#include "nn/os/os_TimerEvent.h"
#include "nn/settings/settings_Language.h"
#include "sys/time/manager.h"
#include "types.h"
#include "util/handle.h"
#include "wld/handle.h"

// The field and its characters: include/wld/fld, include/wld/chr.
#include "wld/fld/cases/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"

namespace sys {

// The game's language and its IETF tag, as last made by sys::GetLanguageIETF.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) nn::settings::Language g_Language;
extern __attribute__((visibility("hidden"))) nn::settings::LanguageCode g_LanguageCode;

/**
 * Sets or clears system flags: setting one also takes it out of g_SystemFlagsIgnored and updates the script
 * contexts' flags; clearing one ignores it.
 */
void SetSystemFlag(u32 flags, bool on);

namespace time {

// The time manager, as kept with the other start-up objects (g_Manager holds it too).
extern Manager* g_TimeManager;

}  // namespace time
}  // namespace sys

// The handles to field characters and maps that natives take by value (the script types chr::Handle,
// player::Handle, npc::Handle, item::Handle and gmap::Handle). Only declared.
namespace wld {
namespace chr {
class Chr;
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
class Gmap;
class GmapHandle;
}  // namespace gmap
}  // namespace fld
}  // namespace wld

#include "hid/manager.h"
#include "ui/hud/selector.h"
#include "ui/manager.h"

// The allocator the map scripts' natives take their work from.
// Kept (possibly original): hidden visibility, the original reaches it directly.
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_ScriptAllocator;

/**
 * The value from `start` to `end` at `time` of `duration` on curve `type` (0 is linear), looping when `loop`
 * is set.
 */
f32 IntplValue(f32 start, f32 end, s32 type, s32 time, s32 duration, bool loop);

namespace fs {
class ElfFile;
}

#include "wld/fld/maplink/manager.h"
#include "collision/manager.h"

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
// The scripts' own names for the handles of the field (chr::Handle, npc::Handle, party::Handle).
namespace chr {
class Handle;
}  // namespace chr
namespace npc {
class Handle;
}  // namespace npc
namespace party {
class Handle;
}  // namespace party

namespace snd {
/** Whether the sound groups pushed last are loaded. */
bool IsGroupLoaded();
}  // namespace snd

namespace as {
// The script engine the manager creates at start-up; end_00's dictionaries look up the type of their key array
// in it.
extern asIScriptEngine* g_ScriptEngine;
}  // namespace as

#include "snd/actor.h"

namespace collision {
namespace object {
class ObjRoot;
}  // namespace object
}  // namespace collision

#include "wld/fld/cases/script_checks.h"
#include "ui/hud/counter.h"
