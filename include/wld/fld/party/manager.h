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
    /** Finds how strong Flurrie's gust may grow before it hits the map, and starts its time at 0. */
    void startCloudWind();
    /** Lets the gust blow `time` longer; it grows with the time, as far as the map lets it. */
    void addCloudWindTime(f32 time);
    /** A copy of the partners on the field. */
    std::list<Party*> getPartyList() const;
    /** The partners that are set up and not being removed. */
    std::list<Party*> getActivePartyList();
    /** The partner called `name`, or null. */
    Party* find(const char* name);
    /**
     * Adds `party` to the partners on the field (party::AddParty, AddExParty): behind the last one when `last`, else
     * right behind Mario.
     */
    void addParty(Party* party, bool last);
    /** Takes `party` out; the partner behind it follows whom it followed (party::RemoveParty). */
    void removeParty(Party* party);
    /** Whether `pos` lies in Flurrie's gust at the size m_CloudWindPower gives, whatever its time. */
    bool isInCloudWindFix(const math::Vec3& pos);
    /** Whether `pos` lies in Flurrie's gust as far as it has grown. */
    bool isInCloudWind(const math::Vec3& pos);
    /** Unlinks the partner `chr` and gives its slot back. */
    void remove(chr::Chr* chr) override;
    /** The debug text over the partners. */
    void drawDebugName() override;
    /** Empty. */
    virtual void updateLast();
    /** Takes every partner out and deletes them (fld::Manager::releaseMap). */
    void removeAll();
    /** Makes a partner from `param`. */
    PartyHandle create(const EntryParam& param);
    /** Makes the partners the pouch has out (fld::Manager::disposMap). */
    void entryPouchParty();
    /**
     * Puts the partner that is out into the Command state when the field's main state asks; an ability of Flurrie's
     * is stopped first.
     */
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
    // Flurrie's gust: the time it takes to grow to its full size, and how long it has blown.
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

// The partner manager, while a field is loaded.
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
