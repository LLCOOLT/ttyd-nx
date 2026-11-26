#pragma once

// The field's players (RTTI wld::fld::player::Manager, derived from wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/player/handle.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace player {

// The player's settings (the object at Manager + 0x50; the class is not mapped).
struct PlayerParam {
    // 0x71008f49f0: back to the values a field starts with. Not decompiled.
    void reset();

    // The mobj in front of the player (player::GetFrontMobj).
    PlayerHandle getFrontMobj();  // 0x71008f4540

    u8 pad_0[0x60];
    std::string m_CaseMonoshiriLabel;  // 0x60: the label of the case's monoshiri (GetCaseMonoshiriLabel)
    u8 pad_78[0x90 - 0x78];
    f32 m_ShellTime;  // 0x90: while positive the partner of type 1 cannot start its ability
    u8 pad_94[0xb0 - 0x94];
    chr::ChrHandle m_AccessWait;  // 0xb0: the character the player waits to access
    bool m_AccessWaiting;  // 0xd0: the player waits to access m_AccessWait
    u8 pad_d1[0xd4 - 0xd1];
    s32 m_YAccessType;  // 0xd4: what the Y button does (ACCESS_Y_*)
    u8 pad_d8[0x11c - 0xd8];
    bool m_DisableAAccessFromPartyAbility;  // 0x11c
    u8 pad_11d[0x138 - 0x11d];
    u8 m_YAccess;  // 0x138: non-zero while the Y button access is offered
};

// The PlayerParam::m_YAccessType that cancels the ship mode (player::IsAccessYShipCancel).
const s32 ACCESS_Y_SHIP_CANCEL = 12;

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
