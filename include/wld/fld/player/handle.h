#pragma once

// The script type player::Handle (0x20 bytes; RTTI wld::fld::player::PlayerHandle). Its vtable
// (0x7100ebe738) is defined outside the natives.

#include "types.h"
#include "wld/chr/handle.h"
#include "wld/fld/player/player.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace player {

}  // namespace player
}  // namespace fld
}  // namespace wld

// FAKE: util::Handle<Player>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::player::Player>;

namespace wld {
namespace fld {
namespace player {

class PlayerHandle : public Handle<Player> {
public:
    PlayerHandle() {}
    explicit PlayerHandle(Player* player) : Handle<Player>(player) {}
    PlayerHandle(const PlayerHandle& h) : Handle<Player>(h.get()) {}
    explicit PlayerHandle(const chr::ChrHandle& h) : Handle<Player>(chr::DynamicCast<Player>(h.get())) {}
    virtual ~PlayerHandle();
    PlayerHandle& operator=(const PlayerHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710053b244).
    chr::ChrHandle toChrHandle() const;
};

// The player called `name` (0x71003f7cd0); "me" names `owner`.
PlayerHandle GetHandle(const char* name, PlayerHandle owner);

}  // namespace player
}  // namespace fld
}  // namespace wld
