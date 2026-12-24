#pragma once

// The field's NPC manager (RTTI wld::fld::npc::Manager, a wld::chr::Manager).

#include <list>
#include <vector>

#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/handles.h"

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam
namespace fld {
namespace npc {

class Npc;
struct EntryData;

/** The manager of the field's NPCs and enemies, and of the battle they start. */
class Manager : public chr::Manager {
public:
    explicit Manager(cam::RoadData* road);
    /** The NPC called `name`, or null. */
    Npc* find(const char* name);
    /** Makes an NPC from an entry record (the npc::Entry natives). */
    NpcHandle entry(const EntryData* data);

    /**
     * Declares the battle of `npc`: how it was touched (btl::ENCOUNTTYPE_*), the enemy's first strike
     * (btl::FIRSTATTACK_*) and btl::ENCOUNTFLAG_*.
     */
    void entryBattle(Npc* npc, s32 encountType, s32 attackMode, s32 attackFlag);

    ~Manager() override;
    void remove(chr::Chr* chr) override;  // Back to the NPC pool
    void drawDebugName() override;
    /** The NPCs that are set up and not removed. */
    std::list<Npc*> getNpcList();
    /** Lets the main actions of the NPCs go on after a battle. */
    void onBattleEnd();
    /** Moves the NPCs of the battle to the state its result (btl::BATTLERESULT_*) asks for. */
    void setBattleResult(s32 result);

    // The NPCs' storage (slots of sizeof(Npc); remove gives them back).
    util::FastAllocLite<Npc, 0> m_Pool;  // 0x28
    // Zeroed by the constructor; its use is not traced.
    u32 reserved_50;  // 0x50
    u8 pad_54[0x58 - 0x54];
    // The NPC whose battle btl::Start started.
    NpcHandle m_BattleNpc;  // 0x58
    // The NPCs that have started a battle the field has not entered yet (wld::fld::Manager::isBattle).
    // Clearing the list calls each handle's destructor through its vtable (D_GamePlay::exec); an NPC in it
    // does not leave the Zombie state.
    std::vector<NpcHandle> m_BattleEntries;  // 0x78
    // The NPC whose reaction runs; cleared by its Reaction state's enter.
    Npc* m_ReactionNpc;  // 0x90
    u8 reserved_98[0x9a - 0x98];
    // With Npc::m_DeleteOnEscaped, an NPC whose Escaped state ends is hidden and becomes a zombie
    // instead of going back to its previous state.
    bool m_DeleteEscaped;  // 0x9a
    u8 pad_9b;
    // The encounter of the declared battle, when btl::StartEx sets them (0: kept).
    s32 m_BattleEncountType;  // 0x9c: btl::ENCOUNTTYPE_*
    s32 m_BattleAttackMode;   // 0xa0: btl::FIRSTATTACK_*
    s32 m_BattleAttackFlag;   // 0xa4: btl::ENCOUNTFLAG_*
    bool m_HideDisabled;      // 0xa8
    u8 pad_a9[0xb0 - 0xa9];
};
static_assert(sizeof(Manager) == 0xb0, "Manager layout");
static_assert(offsetof(Manager, m_Pool) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_HideDisabled) == 0xa8, "Manager layout");

// The NPC manager, while a field is loaded.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace npc
}  // namespace fld
}  // namespace wld
