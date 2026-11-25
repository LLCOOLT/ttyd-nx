// The field's state machine: wld::fld::StateManager and its states (0x710054d1c0-0x710055483c).

#include "wld/fld/state_exit_field.h"

#include "as/context.h"
#include "as/manager.h"
#include "script/game.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/system_event.h"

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

void StateEnterFieldViewer::update() {
    switch (m_Step) {
    case 0:
        snd::GroupCtrlPush("field", "field");
        m_Step = 1;
        break;
    case 1:
        if (snd::IsGroupLoaded()) {
            m_Step = 2;
        }
        break;
    case 2:
        m_Field->unloadMap();
        m_Field->m_StateManager->change(STATE_IDLE);
        break;
    }
}

void StateGameOverForBattle::update() {
    switch (m_Step) {
    case 0:
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_BTL;
        as::g_Manager->stopScripts(false);
        g_Manager->m_SystemEvent->run("void player_gameover_battle()");
        break;
    case 1:
        if (m_Field->m_SystemEvent->isRunning()) {
            return;
        }
        EndBattle();
        g_Manager->m_InBattle = false;
        g_Manager->m_NpcManager->m_BattleEntries.clear();
        g_BattleEntryPending = false;
        snd::bgm::Stop(0.0f);
        snd::envbgm::Stop(0.0f);
        snd::env::Stop(0.0f, false);
        snd::wind::Stop(0.0f);
        snd::se::StopAll(snd::Fade(0.0f));
        snd::slot::SetVolume("BGM", 1.0f, 0.0f);
        snd::slot::SetVolumeExEx("BGM", 1.0f, 0.0f);
        break;
    case 2:
        m_Field->m_SystemEvent->m_Entries.clear();
        m_Field->m_GameOverEnd = true;
        return;
    default:
        return;
    }
    m_Step++;
}

}  // namespace fld
}  // namespace wld

template class wld::base::SeqManager<wld::fld::StateId>;
