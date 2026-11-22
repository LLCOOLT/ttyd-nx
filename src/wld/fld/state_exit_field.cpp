// The field's state machine: wld::fld::StateManager and its states (0x710054d1c0-0x710055483c).

#include "wld/fld/state_exit_field.h"

namespace wld {
namespace fld {

StateManager::StateManager(Manager* field, u32 num) : SeqManager(num) {
    m_Seqs[STATE_ERROR] = new StateError(field);
    m_Seqs[STATE_IDLE] = new StateIdle(field);
    m_Seqs[STATE_ENTER_FIELD] = new StateEnterField(field);
    m_Seqs[STATE_ENTER_FIELD_VIEWER] = new StateEnterFieldViewer(field);
    m_Seqs[STATE_FIELD_MAIN] = new StateFieldMain(field);
    m_Seqs[STATE_EXIT_FIELD] = new StateExitField(field);
    m_Seqs[STATE_FIELD_ENCOUNT] = new StateFieldEncount(field);
    m_Seqs[STATE_BATTLE] = new StateBattle(field);
    m_Seqs[STATE_GAME_OVER_FOR_BATTLE] = new StateGameOverForBattle(field);
    m_Seqs[STATE_GAME_OVER_FOR_FIELD] = new StateGameOverForField(field);
    m_Seqs[STATE_MENU] = new StateMenu(field);
    m_Seqs[STATE_ESCAPE_MAP] = new StateEscapeMap(field);
    m_Seqs[STATE_PAPERYZE] = new StatePaperyze(field);
    m_Seqs[STATE_EXIT] = new StateExit(field);
    g_ExitFiber = nullptr;
    change(STATE_IDLE);
}

void StateIdle::update() {}

}  // namespace fld
}  // namespace wld

template class wld::base::SeqManager<wld::fld::StateId>;
