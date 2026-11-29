// The field's state machine: wld::fld::StateManager and its states (0x710054d1c0-0x710055483c).

#include "wld/fld/state_exit_field.h"

#include "as/context.h"
#include "as/manager.h"
#include "script/game.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/system_event.h"

namespace wld {
namespace fld {

// 0x710054d1c0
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
        m_Field->setupViewerMap();
        m_Field->m_StateManager->change(STATE_IDLE);
        break;
    }
}

// 0x7100553440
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

// 0x7100553700
void StateGameOverForField::update() {
    player::Player* mario = player::GetMario();
    switch (m_Step) {
    case 0: {
        mario->m_StopWait->requestStop(mario, "gameover", as::ContextHandle(), true, true, 100, true, true,
                                       true, false);
        player::Player* player = player::GetMario();
        g_Manager->m_SystemEvent->run(std::string(player->m_GameOverFunc.c_str()));
        break;
    }
    case 1:
        if (m_Field->m_SystemEvent->isRunning()) {
            return;
        }
        // TODO: unless the player's game over is disabled, he is under the system's control
        // (mode 6) or is on the ground while not paused, the field's Main sequence of the scene
        // is changed back to its state 4 (the scene's state machine at m_Field + 0x10 is not
        // mapped).
        snd::bgm::Stop(0.0f);
        snd::envbgm::Stop(0.0f);
        snd::env::Stop(0.0f, false);
        snd::wind::Stop(0.0f);
        snd::se::StopAll(snd::Fade(0.0f));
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

// 0x710054d854
void StateEnterField::update() {
    // TODO: about 5.6 KB, a step machine on m_Step: pushes the "field" sound groups, waits for
    // the map's data and the map, sets the NPC groups up (npc::Manager::getNpcList), plays the
    // map's BGM and environment sounds from a map<string, string> of the map's sound names,
    // runs the map's entry script and changes to STATE_FIELD_MAIN.
}

// 0x710054ef44
void StateExitField::update() {
    // TODO: about 2.4 KB: stops the field's scripts and sounds, runs the exit fiber (the lambda
    // `$_0`, 0x710055450c: releases the map's characters and data on a sys::fiber::Fiber) and
    // waits for it, then goes to the next map or STATE_IDLE.
}

// 0x710054f8fc
void StateFieldMain::update() {
    // TODO: about 1.5 KB: the field's main loop: starts a pending battle (npc::Manager's
    // m_BattleEntries) by changing to STATE_FIELD_ENCOUNT, the game over (STATE_GAME_OVER_FOR_
    // FIELD) when the player's HP runs out, and the menu and map escapes.
}

// 0x710054fee8
void StateFieldEncount::update() {
    // TODO: about 2.1 KB: the encount effect for the first battle entry
    // (m_BattleEntries.at(0)), the first attack checks, then STATE_BATTLE.
}

// 0x7100550730
void EndBattle() {
    // TODO: about 4.3 KB: frees the battle, restores the field's characters, camera, sounds and
    // the player's state after a battle (also called by fld::Manager::releaseMap and
    // D_GamePlay::exec).
}

// 0x710055185c
void StateBattle::update() {
    // TODO: about 7 KB, a step machine on m_Step: sets the battle up from the battle entries,
    // runs it, then by its result (0x4fe8 of the battle: 1 won, 4 escaped, 6 ...) calls
    // npc::Manager::setBattleResult, clears m_BattleEntries, onBattleEnd, and EndBattle; the
    // caption of the battle's UI (btl::ui::DynamicCast<UICaption>) is shown on the 0x4000000
    // result.
}

}  // namespace fld
}  // namespace wld

template class wld::base::SeqManager<wld::fld::StateId>;
