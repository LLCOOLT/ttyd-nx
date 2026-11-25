#pragma once

// The field's players (RTTI wld::fld::player::Manager, derived from wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace player {

// The player's settings (the object at Manager + 0x50; the class is not mapped).
struct PlayerParam {
    // 0x71008f49f0: back to the values a field starts with. Not decompiled.
    void reset();

    u8 pad_0[0x90];
    f32 m_ShellTime;  // 0x90: while positive the partner of type 1 cannot start its ability
    u8 pad_94[0x11c - 0x94];
    bool m_DisableAAccessFromPartyAbility;  // 0x11c
};

class Manager : public chr::Manager {
public:
    // The player called `name` ("mario"), or null (0x7100522814).
    Player* find(const char* name);

    u8 pad_18[0x50 - 0x18];
    PlayerParam* m_Param;  // 0x50
    u8 pad_58[0x84 - 0x58];
    // How far past the front and the back a hammer model keeps its side (PeraCalculator_Hammer).
    f32 m_HammerPeraMargin;  // 0x84
    u8 pad_88[0x110 - 0x88];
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
