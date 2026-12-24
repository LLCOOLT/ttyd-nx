#pragma once

// The field's map object manager (RTTI wld::fld::mobj::Manager, a wld::chr::Manager).

#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/chr/manager.h"

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam
namespace fld {
namespace mobj {

class Mobj;

/** The manager of the field's map objects. */
class Manager : public chr::Manager {
public:
    explicit Manager(cam::RoadData* road);
    ~Manager() override;

    /**
     * Updates the map objects, then their debug text, unless the manager is stopped; then their debug info
     * when m_DrawDebugInfo.
     */
    void update() override;
    /** Unlinks `chr` and gives its slot back. */
    void remove(chr::Chr* chr) override;
    /** The names of the map objects in range over them, those at one place in one list. */
    void drawDebugName() override;

    /** Runs the "exit" function of every map object that is set up and not removed (the field's releaseMap). */
    void runExit();

    // The map objects' slots (sizeof(Mobj) bytes each).
    util::FastAllocLite<Mobj, 0> m_MobjAlloc;  // 0x28
    u8 reserved_50;
    // Draws every map object's debug info (Mobj::drawDebugInfo) after the update.
    bool m_DrawDebugInfo;  // 0x51
    u8 pad_52[0x54 - 0x52];
    f32 m_DrawDebugRange = 800.0f;  // 0x54
    f32 m_DrawDebugHeight = 10.0f;  // 0x58
    // Meant for the partners' field abilities (mobj::SetDisableAccessFromPartyAbility): while it is set, no map
    // object reacts to any hit (Mobj::canReact).
    bool m_AccessFromPartyDisabled;  // 0x5c
};
static_assert(sizeof(Manager) == 0x60, "Manager layout");
static_assert(offsetof(Manager, m_MobjAlloc) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_AccessFromPartyDisabled) == 0x5c, "Manager layout");

// The map object manager, while a field is loaded.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace mobj
}  // namespace fld
}  // namespace wld
