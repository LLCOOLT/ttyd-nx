// A partner's state machine (wld::fld::party::PartyStateManager).

#include <memory>

#include "wld/fld/party/state.h"

template class wld::base::State<wld::fld::party::Party>;
template class wld::base::StateManager<wld::fld::party::Party, wld::fld::party::PartyStateId>;

namespace wld {
namespace fld {
namespace party {

PartyStateManager::PartyStateManager(Party* party) : StateManager(party, STATE_NUM) {
    m_Party = party;
    m_States[STATE_INIT] = std::make_unique<state::Init>("Init", STATE_INIT);
    m_States[STATE_STAY] = std::make_unique<state::Stay>("Stay", STATE_STAY);
    m_States[STATE_WALK] = std::make_unique<state::Walk>("Walk", STATE_WALK);
    m_States[STATE_DASH] = std::make_unique<state::Dash>("Dash", STATE_DASH);
    m_States[STATE_JUMP] = std::make_unique<state::Jump>("Jump", STATE_JUMP);
    m_States[STATE_JUMP_DIR] = std::make_unique<state::JumpDir>("JumpDir", STATE_JUMP_DIR);
    m_States[STATE_FALL] = std::make_unique<state::Fall>("Fall", STATE_FALL);
    m_States[STATE_FALL_DIR] = std::make_unique<state::FallDir>("FallDir", STATE_FALL_DIR);
    m_States[STATE_LANDING] = std::make_unique<state::Landing>("Landing", STATE_LANDING);
    m_States[STATE_RETURN] = std::make_unique<state::Return>("Return", STATE_RETURN);
    m_States[STATE_STOP] = std::make_unique<state::Stop>("Stop", STATE_STOP);
    m_States[STATE_COMMAND] = std::make_unique<state::Command>("Command", STATE_COMMAND);
    m_States[STATE_COMMAND_HINT] = std::make_unique<state::CommandHint>("CommandHint", STATE_COMMAND_HINT);
    m_States[STATE_BEGIN_SLIT_MODE] = std::make_unique<state::BeginSlitMode>("BeginSlitMode", STATE_BEGIN_SLIT_MODE);
    m_States[STATE_END_SLIT_MODE] = std::make_unique<state::EndSlitMode>("EndSlitMode", STATE_END_SLIT_MODE);
    change(STATE_INIT);
}

PartyStateManager::~PartyStateManager() {}

}  // namespace party
}  // namespace fld
}  // namespace wld
