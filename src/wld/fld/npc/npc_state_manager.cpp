// An NPC's state machine (wld::fld::npc::NpcStateManager).

#include <memory>

#include "wld/fld/npc/state.h"

// Kept (possibly original): instantiated here, the file that has the code in the game.
template class wld::base::StateManager<wld::fld::npc::Npc, wld::fld::npc::NpcStateId>;

namespace wld {
namespace fld {
namespace npc {

NpcStateManager::NpcStateManager(Npc* npc) : StateManager(npc, NPC_STATE_NUM) {
    m_Npc = npc;
    m_States[NPC_STATE_DISPOS_PREPARE] = std::make_unique<state::DisposPrepare>("DisposPrepare", NPC_STATE_DISPOS_PREPARE);
    m_States[NPC_STATE_PREPARE] = std::make_unique<state::Prepare>("Prepare", NPC_STATE_PREPARE);
    m_States[NPC_STATE_ENTRY_WAIT] = std::make_unique<state::EntryWait>("EntryWait", NPC_STATE_ENTRY_WAIT);
    m_States[NPC_STATE_ENTRY] = std::make_unique<state::Entry>("Entry", NPC_STATE_ENTRY);
    m_States[NPC_STATE_NORMAL] = std::make_unique<state::Normal>("Normal", NPC_STATE_NORMAL);
    m_States[NPC_STATE_BLOCK] = std::make_unique<state::Block>("Block", NPC_STATE_BLOCK);
    m_States[NPC_STATE_REACTION] = std::make_unique<state::Reaction>("Reaction", NPC_STATE_REACTION);
    m_States[NPC_STATE_FIND_PLAYER] = std::make_unique<state::FindPlayer>("FindPlayer", NPC_STATE_FIND_PLAYER);
    m_States[NPC_STATE_LOST_PLAYER] = std::make_unique<state::LostPlayer>("LostPlayer", NPC_STATE_LOST_PLAYER);
    m_States[NPC_STATE_RETURN] = std::make_unique<state::Return>("Return", NPC_STATE_RETURN);
    m_States[NPC_STATE_ENCOUNT] = std::make_unique<state::Encount>("Encount", NPC_STATE_ENCOUNT);
    m_States[NPC_STATE_ESCAPED] = std::make_unique<state::Escaped>("Escaped", NPC_STATE_ESCAPED);
    m_States[NPC_STATE_EXIT] = std::make_unique<state::Exit>("Exit", NPC_STATE_EXIT);
    m_States[NPC_STATE_EXIT_BY_FIRST_ATTACK] = std::make_unique<state::ExitByFirstAttack>("ExitByFirstAttack", NPC_STATE_EXIT_BY_FIRST_ATTACK);
    m_States[NPC_STATE_EXIT_BY_DASH_ATTACK] = std::make_unique<state::ExitByDashAttack>("ExitByDashAttack", NPC_STATE_EXIT_BY_DASH_ATTACK);
    m_States[NPC_STATE_DRAW] = std::make_unique<state::Draw>("Draw", NPC_STATE_DRAW);
    m_States[NPC_STATE_TALKABLE] = std::make_unique<state::Talkable>("Talkable", NPC_STATE_TALKABLE);
    m_States[NPC_STATE_TALKING] = std::make_unique<state::Talking>("Talking", NPC_STATE_TALKING);
    m_States[NPC_STATE_ZOMBIE] = std::make_unique<state::Zombie>("Zombie", NPC_STATE_ZOMBIE);
    m_States[NPC_STATE_PAUSE] = std::make_unique<state::Pause>("Pause", NPC_STATE_PAUSE);
    m_States[NPC_STATE_DAMAGE] = std::make_unique<state::Damage>("Damage", NPC_STATE_DAMAGE);
    m_States[NPC_STATE_FALL] = std::make_unique<state::Fall>("Fall", NPC_STATE_FALL);
    m_States[NPC_STATE_EVENT] = std::make_unique<state::Event>("Event", NPC_STATE_EVENT);
    m_States[NPC_STATE_DEAD] = std::make_unique<state::Dead>("Dead", NPC_STATE_DEAD);
    m_States[NPC_STATE_EVENT_WAIT] = std::make_unique<state::EventWait>("EventWait", NPC_STATE_EVENT_WAIT);
    m_States[NPC_STATE_RANGE_ACTION] = std::make_unique<state::RangeAction>("RangeAction", NPC_STATE_RANGE_ACTION);
    m_States[NPC_STATE_REACTION_WIND] = std::make_unique<state::ReactionWind>("ReactionWind", NPC_STATE_REACTION_WIND);
}

NpcStateManager::~NpcStateManager() {}

}  // namespace npc
}  // namespace fld
}  // namespace wld
