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

class Manager : public chr::Manager {
public:
    explicit Manager(cam::RoadData* road);
    // The NPC called `name`, or null (0x7100549fe8).
    Npc* find(const char* name);
    // Makes an NPC from an entry record (0x710054a100; the npc::Entry natives).
    NpcHandle entry(const EntryData* data);

    // Declares the battle of `npc` (0x710054a30c).
    void entryBattle(Npc* npc, s32 arg1, s32 arg2, s32 mode);

    ~Manager() override;                // 0x7100548ec8
    void remove(chr::Chr* chr) override;  // 0x7100549164: back to the NPC pool
    void drawDebugName() override;      // 0x71005492dc
    // The NPCs that are set up and not removed (0x7100549e84).
    std::list<Npc*> getNpcList();
    // Lets the main actions of the NPCs go on after a battle (0x710054a6e0).
    void onBattleEnd();
    // Moves the NPCs of the battle to the state its result asks for (0x710054ae24).
    void setBattleResult(s32 result);

    // The NPCs' storage (slots of sizeof(Npc); remove gives them back).
    util::FastAllocLite<Npc, 0> m_Pool;  // 0x28
    // Zeroed by the constructor; its use is not traced.
    u32 m_Unk50;  // 0x50
    u8 pad_54[0x58 - 0x54];
    // The NPC whose battle btl::Start started.
    NpcHandle m_BattleNpc;  // 0x58
    // The NPCs that have started a battle the field has not entered yet (wld::fld::Manager::isBattle).
    // Clearing the list calls each handle's destructor through its vtable (D_GamePlay::exec,
    // 0x710064fdb8); an NPC in it does not leave the Zombie state.
    std::vector<NpcHandle> m_BattleEntries;  // 0x78
    // The NPC whose reaction runs; cleared by its Reaction state's enter (provisional name).
    Npc* m_ReactionNpc;  // 0x90
    u8 pad_98[0x9a - 0x98];
    // With Npc::m_DeleteOnEscaped, an NPC whose Escaped state ends is hidden and becomes a zombie
    // instead of going back to its previous state.
    bool m_DeleteEscaped;  // 0x9a
    u8 pad_9b;
    // The encounter of the declared battle, when btl::StartEx sets them (0: kept).
    s32 m_BattleEncountType;  // 0x9c
    s32 m_BattleAttackMode;   // 0xa0
    s32 m_BattleAttackFlag;   // 0xa4
    bool m_HideDisabled;      // 0xa8
    u8 pad_a9[0xb0 - 0xa9];
};
static_assert(sizeof(Manager) == 0xb0, "Manager layout");
static_assert(offsetof(Manager, m_Pool) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_HideDisabled) == 0xa8, "Manager layout");

// The NPC manager, while a field is loaded (0x7102578e78).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace npc
}  // namespace fld
}  // namespace wld
