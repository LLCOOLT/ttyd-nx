#pragma once

// The field's partner manager (RTTI wld::fld::party::Manager, a wld::chr::Manager).

#include <list>

#include "types.h"
#include "wld/chr/manager.h"

namespace wld {
namespace fld {
namespace party {

class Party;

class Manager : public chr::Manager {
public:
    void startCloudWind();             // 0x710055d4f0
    void addCloudWindTime(f32 time);   // 0x710055d680
    // A copy of the partners on the field (inlined into the party natives).
    std::list<Party*> getPartyList() const;
    // The partners that are set up and not being removed (0x710055c26c).
    std::list<Party*> getActivePartyList();
    // The partner called `name`, or null (0x710055c3d0).
    Party* find(const char* name);

    u8 pad_18[0x50 - 0x18];
    // The partners on the field.
    std::list<Party*> m_PartyList;  // 0x50
    // 0x710055ca58: every partner in the field is free to start its ability. Not decompiled.
    bool canStartAbility();

    // The partner following Mario (GetFollowingPartyHandle), null when none does.
    Party* m_Following;             // 0x68
    u8 pad_70[0x74 - 0x70];
    // Cloud wind (Flurrie's gust): the full time, the time left and the strongest power.
    f32 m_CloudWindTimeMax;         // 0x74
    f32 m_CloudWindTime;            // 0x78
    u8 pad_7c[0x80 - 0x7c];
    f32 m_CloudWindPowerMax;        // 0x80
};

// The partner manager, while a field is loaded (0x7102579af8). Hidden: main reaches it directly
// from the natives.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace party
}  // namespace fld
}  // namespace wld
