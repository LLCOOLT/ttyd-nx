#pragma once

// The field's partner manager (RTTI wld::fld::party::Manager, a wld::chr::Manager).

#include <list>

#include "collision/fast_alloc.h"
#include "math/vector.h"
#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/handles.h"

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam
namespace fld {
namespace party {

class Party;
struct EntryParam;

class Manager : public chr::Manager {
public:
    explicit Manager(cam::RoadData* road);
    ~Manager() override;  // 0x710055b644
    void startCloudWind();             // 0x710055d4f0
    void addCloudWindTime(f32 time);   // 0x710055d680
    // A copy of the partners on the field (inlined into the party natives).
    std::list<Party*> getPartyList() const;
    // The partners that are set up and not being removed (0x710055c26c).
    std::list<Party*> getActivePartyList();
    // The partner called `name`, or null (0x710055c3d0).
    Party* find(const char* name);
    // Adds `party` to the partners on the field, as an extra partner when `ex`, and takes it out
    // (0x710055c878, 0x710055c664; party::AddParty, RemoveParty).
    void addParty(Party* party, bool ex);
    void removeParty(Party* party);
    // Whether `pos` lies in the fixed gust of the following partner (0x710055da54).
    bool isInCloudWindFix(const math::Vec3& pos);
    // Whether `pos` lies in the gust as far as it has grown (0x710055d808).
    bool isInCloudWind(const math::Vec3& pos);
    // Unlinks the partner `chr` and gives its slot back (slot 4; 0x710055c4ec).
    void remove(chr::Chr* chr) override;
    // The debug text over the partners (slot 5; 0x710055b87c).
    void drawDebugName() override;
    // Slot 9 (0x710055c4e8): empty.
    virtual void updateLast();
    // Takes every partner out and deletes them (fld::Manager::releaseMap; 0x710055cbbc).
    void removeAll();
    // Makes a partner from `param` (0x710055cd28).
    PartyHandle create(const EntryParam& param);
    // Makes the partners the pouch has out (fld::Manager::disposMap; 0x710055cebc).
    void entryPouchParty();
    // Cancels the partner's action when the field's main state asks (0x710055d1d4).
    void checkCancelAction();

    // The pool the partners are made in (RTTI util::FastAllocLite<wld::fld::party::Party, 0>).
    util::FastAllocLite<Party, 0> m_PartyAlloc;  // 0x28
    // The partners on the field.
    std::list<Party*> m_PartyList;  // 0x50
    // 0x710055ca58: every partner in the field is free to start its ability. Not decompiled.
    bool canStartAbility();

    // The partner following Mario (GetFollowingPartyHandle), null when none does.
    Party* m_Following;             // 0x68
    // Set by party::Entry as it makes a partner (provisional name).
    bool m_ScriptEntry;             // 0x70
    u8 pad_71[0x74 - 0x71];
    // Cloud wind (Flurrie's gust): the full time, the time left and the strongest power.
    f32 m_CloudWindTimeMax;         // 0x74
    f32 m_CloudWindTime;            // 0x78
    // The power of a full gust, and the strongest the gust may grow to now (startCloudWind
    // shrinks it until the gust no longer hits the map).
    f32 m_CloudWindPower;           // 0x7c
    f32 m_CloudWindPowerMax;        // 0x80
};
static_assert(sizeof(Manager) == 0x88, "Manager layout");
static_assert(offsetof(Manager, m_PartyAlloc) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_CloudWindPowerMax) == 0x80, "Manager layout");

// The partner manager, while a field is loaded (0x7102579af8). Hidden: main reaches it directly
// from the natives.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

// Builds the partners' hint list from the hint table (0x7100aa3180; in src/unknown/7100aa3148.cpp).
void LoadHintData();
// Loads the hints' script, party_hint.bin, in the current resource category (inlined into
// fld::Manager::loadScripts; in src/unknown/7100aa3148.cpp, where the handle is).
void LoadHintScript();

}  // namespace party
}  // namespace fld
}  // namespace wld
