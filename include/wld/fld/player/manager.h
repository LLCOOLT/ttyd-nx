#pragma once

// The field's players (RTTI wld::fld::player::Manager, derived from wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace player {

class Manager : public chr::Manager {
public:
    // The player called `name` ("mario"), or null (0x7100522814).
    Player* find(const char* name);

    u8 pad_18[0x110 - 0x18];
    f32 m_SleepMsec;  // 0x110 (GetSleepMsec)
};

// The player manager, while a field is loaded (0x7102578e60).
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

// Mario, the player most `player` natives act on.
inline Player* GetMario() {
    return g_Manager->find("mario");
}

}  // namespace player
}  // namespace fld
}  // namespace wld
