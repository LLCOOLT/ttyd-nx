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

/** The manager of the partners in the field. */
class Manager : public chr::Manager {
public:
    explicit Manager(cam::RoadData* road);
    ~Manager() override;
    void startCloudWind();
    void addCloudWindTime(f32 time);
    /** A copy of the partners on the field. */
    std::list<Party*> getPartyList() const;
    /** The partners that are set up and not being removed. */
    std::list<Party*> getActivePartyList();
    /** The partner called `name`, or null. */
    Party* find(const char* name);
    /**
     * Adds `party` to the partners on the field, as an extra partner when `ex`, and takes it out
     * (party::AddParty, RemoveParty).
     */
    void addParty(Party* party, bool ex);
    void removeParty(Party* party);
    /** Whether `pos` lies in the fixed gust of the following partner. */
    bool isInCloudWindFix(const math::Vec3& pos);
    /** Whether `pos` lies in the gust as far as it has grown. */
    bool isInCloudWind(const math::Vec3& pos);
    /** Unlinks the partner `chr` and gives its slot back (slot 4). */
    void remove(chr::Chr* chr) override;
    /** The debug text over the partners (slot 5). */
    void drawDebugName() override;
    /** Slot 9: empty. */
    virtual void updateLast();
    /** Takes every partner out and deletes them (fld::Manager::releaseMap). */
    void removeAll();
    /** Makes a partner from `param`. */
    PartyHandle create(const EntryParam& param);
    /** Makes the partners the pouch has out (fld::Manager::disposMap). */
    void entryPouchParty();
    /** Cancels the partner's action when the field's main state asks. */
    void checkCancelAction();

    // The pool the partners are made in (RTTI util::FastAllocLite<wld::fld::party::Party, 0>).
    util::FastAllocLite<Party, 0> m_PartyAlloc;  // 0x28
    // The partners on the field.
    std::list<Party*> m_PartyList;  // 0x50
    /** Every partner in the field is free to start its ability. */
    bool canStartAbility();

    // The partner following Mario (GetFollowingPartyHandle), null when none does.
    Party* m_Following;             // 0x68
    // Set by party::Entry as it makes a partner.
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

// The partner manager, while a field is loaded. Hidden: main reaches it directly from the natives.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

/** Builds the partners' hint list from the hint table (in src/wld/fld/party/party_hint.cpp). */
void LoadHintData();
/**
 * Loads the hints' script, party_hint.bin, in the current resource category (in src/wld/fld/party/party_hint.cpp,
 * where the handle is).
 */
void LoadHintScript();

}  // namespace party
}  // namespace fld
}  // namespace wld
