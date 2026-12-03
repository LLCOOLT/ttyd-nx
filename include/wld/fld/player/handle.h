#pragma once

// The script type player::Handle (0x20 bytes; RTTI wld::fld::player::PlayerHandle). Its vtable
// (0x7100ebe738) is defined outside the natives.

#include "types.h"
#include "wld/chr/handle.h"
#include "wld/fld/handles.h"
#include "wld/fld/player/player.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace player {

// The script type player::Handle: wld/fld/handles.h. Its constructors:
inline PlayerHandle::PlayerHandle(Player* player) : Handle<Player>(player) {}
inline PlayerHandle::PlayerHandle(Player* player, typename util::Handle<Player>::DeferredTag tag)
    : Handle<Player>(player, tag) {}
inline PlayerHandle::PlayerHandle(const PlayerHandle& h) : Handle<Player>(h.get()) {}
inline PlayerHandle::PlayerHandle(const chr::ChrHandle& h) : Handle<Player>(chr::DynamicCast<Player>(h.get())) {}

// The player called `name` (0x71003f7cd0); "me" names `owner`.
PlayerHandle GetHandle(const char* name, PlayerHandle owner);

}  // namespace player
}  // namespace fld
}  // namespace wld
