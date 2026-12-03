// The field's state machine: wld::fld::StateManager and its states (0x710054d1c0-0x710055483c).

#include "wld/fld/state_exit_field.h"

#include "as/context.h"
#include "as/manager.h"
#include "eft/manager.h"
#include "fade/fade.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/oe/oe_PerformanceApi.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "save/manager.h"
#include "script/game.h"
#include "snd/battle.h"
#include "snd/data/data.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
#include "snd/fx/fx_eq.h"
#include "snd/fx/fx_fft.h"
#include "snd/game.h"
#include "snd/gogo_s.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "ui/hud/hud.h"
#include "ui/hud/items.h"
#include "ui/hud/win_model.h"
#include "ui/manager.h"
#include "wld/btl/battle.h"
#include "wld/chr/color.h"
#include "wld/chr/pera_model.h"
#include "wld/fld/data.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/system_event.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"

struct FieldData {
    const char* m_Id;
    f32 m_Float;
    const char* m_String;
};
const FieldData* GetParameter(const char* id, s32 offset);

namespace wld {
namespace btl {
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_BattleAllocator;
extern void* g_BattleHeap;
}  // namespace btl
}  // namespace wld

namespace pouch {
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> s_GswEventTable;
}  // namespace pouch

namespace ui {
namespace hud {
bool OpenPartyMenu();
bool OpenItemMenu();
bool OpenBadgeMenu();
bool OpenJournalMenu();
}  // namespace hud
}  // namespace ui

namespace wld {
namespace fld {

namespace {
s32 s_BattleNpcCount = 0;
const char* s_BattleNpcNames[64];
npc::NpcData* s_BattleNpcData[64];
snd::fnd::Vec3 s_SavedListenerPos;
s32 s_BattleEncountStop = 0;
bool s_BattleHideParty = false;
math::Vec3 s_SavedPartyPos;
}  // namespace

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

namespace {

bool s_SaveEffectOption = false;

}  // namespace

// 0x710054ef44
void StateExitField::update() {
    switch (m_Step) {
    case 8:
    case 13:
        m_Field->m_StateManager->change(STATE_ENTER_FIELD);
        break;
    case 0: {
        Manager* fld = g_Manager;
        maplink::LinkNode* link = fld->m_MaplinkManager->getExitLink();
        s32 type = link->getType();
        switch (type) {
        case maplink::LINK_TYPE_BERO:
        case maplink::LINK_TYPE_BERO_BG:
        case maplink::LINK_TYPE_BERO_DOOR_BG:
        case maplink::LINK_TYPE_DOKAN:
        case maplink::LINK_TYPE_DOKAN_BG:
        case maplink::LINK_TYPE_DOOR:
        case maplink::LINK_TYPE_EVENT:
        case maplink::LINK_TYPE_PITFALL:
        case maplink::LINK_TYPE_PITFALL_BG:
        case maplink::LINK_TYPE_STAIR_UP:
        case maplink::LINK_TYPE_STAIR_DOWN: {
            fld->pushDeathGroupLog();
            const gmap::MapData* data = gmap::FindMapData(
                g_Manager->m_MaplinkManager->getExitLink()->nextMapOrNull(), g_Manager->m_MapData->m_Group);
            m_Step = 4;
            if (data->m_StageId != nullptr && data->m_CourseId != nullptr &&
                strcmp(data->m_StageId, pouch::g_PouchData->stageName.c_str()) == 0 &&
                strcmp(data->m_CourseId, pouch::g_PouchData->courseName.c_str()) == 0) {
                m_Step = 1;
            }
            break;
        }
        case maplink::LINK_TYPE_GOAL:
            m_Step = 12;
            break;
        default:
            break;
        }
        break;
    }
    case 1: {
        s32 linkStep = g_Manager->m_MaplinkManager->m_Step;
        if (linkStep == 0 || linkStep == 10) {
            gfx::SceneDrawEvent ev;
            gfx::g_Manager->m_Renderer->sendEvent(gfx::Renderer::EVENT_BEGIN_FILTERS, &ev);
            m_Step = 2;
        } else if (linkStep == 13) {
            m_Field->changeState(STATE_FIELD_MAIN);
        }
        break;
    }
    case 2: {
        if (!as::g_Manager->m_ThreadBuild) {
            if (as::g_Manager->m_Building) {
                return;
            }
            as::g_Manager->m_ThreadBuild = true;
        }
        as::g_Manager->m_DiscardTime = 0;
        if (g_Manager->m_DisableCpuBoost) {
            g_Manager->m_DisableCpuBoost = false;
        } else {
            nn::oe::SetCpuBoostMode(nn::oe::CpuBoostMode_FastLoad);
        }
        g_Manager->clearSwitchGroups();
        g_Manager->clearNpcGroups();
        pouch::PouchData* pouch = pouch::g_PouchData;
        maplink::LinkNode* exitLink = g_Manager->m_MaplinkManager->getExitLink();
        if (exitLink != nullptr && strcmp(exitLink->nextMapOrNull(), "gor_01") == 0 &&
            strcmp(pouch->mapName.c_str(), "gor_01") == 0) {
            pouch->badgeShopWork.badgeTableFlag |= 1;
        }
        s_SaveEffectOption = false;
        if (g_Manager->m_MaplinkManager->getExitLink() != nullptr) {
            s_SaveEffectOption = g_Manager->m_MaplinkManager->m_ExitLink.m_Option;
            if (s_SaveEffectOption) {
                pouch::g_Switch->clearGroup("Shop");
            }
        }
        g_Manager->releaseMap();
        g_Manager->loadNextMap();
        m_Step = 3;
        break;
    }
    case 3:
    case 6: {
        if (as::g_Manager->m_ThreadBuild) {
            if (as::g_Manager->m_Building) {
                return;
            }
            as::g_Manager->m_ThreadBuild = false;
        }
        // FAKE: CompareNo works on the global pouch and never reads its object; main passes none.
        const pouch::GswEvent* event;
        if (event->CompareNo(as::string("STG8_15").c_str()) == 0 &&
            pouch::g_Switch->getGswf("GSWF_LAS_29_FIRST")) {
            m_Field->changeState(STATE_ENTER_FIELD);
            return;
        }
        m_Step = 7;
        break;
    }
    case 4: {
        s32 linkStep = g_Manager->m_MaplinkManager->m_Step;
        if (linkStep == 0 || linkStep == 10 || linkStep == 13) {
            gfx::SceneDrawEvent ev;
            gfx::g_Manager->m_Renderer->sendEvent(gfx::Renderer::EVENT_BEGIN_FILTERS, &ev);
            m_Step = 5;
        }
        break;
    }
    case 5: {
        if (!as::g_Manager->m_ThreadBuild) {
            if (as::g_Manager->m_Building) {
                return;
            }
            as::g_Manager->m_ThreadBuild = true;
        }
        as::g_Manager->m_DiscardTime = 0;
        if (g_Manager->m_DisableCpuBoost) {
            g_Manager->m_DisableCpuBoost = false;
        } else {
            nn::oe::SetCpuBoostMode(nn::oe::CpuBoostMode_FastLoad);
        }
        const gmap::MapData* data = gmap::FindMapData(
            g_Manager->m_MaplinkManager->getExitLink()->nextMapOrNull(), g_Manager->m_MapData->m_Group);
        g_Manager->releaseMapModels(strcmp(data->m_StageId, pouch::g_PouchData->stageName.c_str()) != 0);
        g_Manager->clearNpcGroups();
        pouch::PouchData* pouch = pouch::g_PouchData;
        maplink::LinkNode* exitLink = g_Manager->m_MaplinkManager->getExitLink();
        if (exitLink != nullptr && strcmp(exitLink->nextMapOrNull(), "gor_01") == 0 &&
            strcmp(pouch->mapName.c_str(), "gor_01") == 0) {
            pouch->badgeShopWork.badgeTableFlag |= 1;
        }
        g_Manager->recordMapChange();
        s_SaveEffectOption = false;
        if (g_Manager->m_MaplinkManager->getExitLink() != nullptr) {
            s_SaveEffectOption = g_Manager->m_MaplinkManager->m_ExitLink.m_Option;
            if (s_SaveEffectOption) {
                pouch::g_Switch->clearGroup("Shop");
            }
        }
        g_Manager->releaseMap();
        g_Manager->loadNextMap();
        m_Step = 6;
        break;
    }
    case 7: {
        sys::fiber::Fiber* fiber = new sys::fiber::Fiber([](sys::fiber::Fiber*) {
            if (s_SaveEffectOption) {
                nn::os::SwitchToFiber(nullptr);
            }
        });
        fiber->Resume();
        if (fiber->IsAlive()) {
            sys::fiber::g_Fibers.emplace_back(fiber);
        } else {
            delete fiber;
        }
        g_ExitFiber = fiber;
        m_Step = 8;
        break;
    }
    case 9:
        m_Step = 13;
        break;
    case 10:
        m_Field->m_StateManager->change(STATE_FIELD_MAIN);
        break;
    case 11: {
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        if (fade != nullptr && !fade->isEnd()) {
            return;
        }
        g_Manager->releaseMap();
        m_Field->m_StateManager->change(STATE_EXIT);
        break;
    }
    case 14:
        m_Field->m_StateManager->change(STATE_EXIT);
        break;
    case 12: {
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        if (fade != nullptr && !fade->isEnd()) {
            return;
        }
        s32 linkStep = g_Manager->m_MaplinkManager->m_Step;
        if (linkStep == 0 || linkStep == 10 || linkStep == 13) {
            g_Manager->recordMapChange();
            g_Manager->releaseMap();
            g_Manager->loadNextMap();
            m_Field->changeState(STATE_ENTER_FIELD);
        }
        break;
    }
    default:
        break;
    }
}

namespace party {
void StartHintCommand();
}  // namespace party

// 0x710054f8fc
void StateFieldMain::update() {
    player::Player* player = player::g_Manager->find("mario");
    if (!player->m_DisableGameOver && player->m_SystemCtrl->type != player::SYSTEM_CTRL_DAMAGE) {
        if ((pouch::g_PouchData->hp <= 0 && (player->m_DrawFlags & 0x80) != 0) ||
            player->m_GameOver) {
            player::Blink& blink = player->getBlink();
            blink.enabled = false;
            player->setHouseOut();
            player->m_StyleFlags &= ~0x10u;
            blink.mode = 1;
            blink.timer = 0;
            blink.frame = 0;
            blink.interval = 0;
            blink.period = 0;
            m_Field->m_StateManager->change(STATE_GAME_OVER_FOR_FIELD);
            return;
        }
    }
    if (g_Manager->m_MaplinkManager->m_Step == 7) {
        m_Field->m_StateManager->change(STATE_EXIT_FIELD);
        return;
    }
    if (pouch::g_PouchData->hp >= 1 &&
        (m_Field->m_BattleStarting || !m_Field->m_NpcManager->m_BattleEntries.empty())) {
        m_Field->m_BattleStarting = true;
        m_Field->m_StateManager->change(STATE_FIELD_ENCOUNT);
        player::Player* mario = player::g_Manager->find("mario");
        mario->m_StatusFlags &= ~0x180u;
        const chr::JumpData* data = static_cast<const chr::JumpData*>(
            g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
        if (data != nullptr) {
            const char* name = mario->m_Style->m_JumpDataName;
            for (; data->name != nullptr; data++) {
                if (std::strcmp(data->name, name) == 0) {
                    break;
                }
            }
            if (data->name == nullptr) {
                data = nullptr;
            }
        }
        mario->m_JumpData = data;
        return;
    }
    if (player->m_Koopa2D || player->m_DisableMenu) {
        return;
    }
    if (player->m_ForceQuickMenu) {
        party::StartHintCommand();
        return;
    }
    if (player->isEnableCallPartyHint() && (player->m_Buttons & 0xfbe8) == 0x20 &&
        (player->m_DisabledButtons & 0x20) == 0) {
        party::StartHintCommand();
        return;
    }
    if (player->isStartPartyAbility()) {
        g_Manager->m_PartyManager->checkCancelAction();
        return;
    }
    if (player->isEnableQuickMenu() && ui::hud::winCanOpen()) {
        reinterpret_cast<ui::hud::PartySelect*>(ui::g_Manager->pad_d0)->open();
        return;
    }
    if (player->isEnableMenu() && ui::hud::winCanOpen()) {
        ui::hud::Incoming* incoming =
            reinterpret_cast<ui::hud::Incoming*>(ui::g_Manager->m_MailNotice);
        if ((incoming->m_State & ~1) == 2) {
            ui::g_Manager->openItemMenu(as::string(incoming->m_Items[0].m_Id.c_str()));
        } else {
            ui::g_Manager->openMenu(0);
        }
        return;
    }
    if (player->isEnableShortcut1()) {
        ui::hud::OpenPartyMenu();
        return;
    }
    if (player->isEnableShortcut2() && ui::hud::winCanOpen()) {
        ui::hud::OpenItemMenu();
        return;
    }
    if (player->isEnableShortcut3() && ui::hud::winCanOpen()) {
        ui::hud::OpenBadgeMenu();
        return;
    }
    if (player->isEnableShortcut4() && ui::hud::winCanOpen()) {
        ui::hud::OpenJournalMenu();
        return;
    }
    if (player->isEnableStatusShow()) {
        ui::hud::g_StatusWork.pad_98 = 1;
        return;
    }
    if (!player->m_DisableSysAnime && player->m_SystemCtrl->type == player::SYSTEM_CTRL_NONE) {
        player->canAct();
    }
}

// 0x710054fee8
void StateFieldEncount::update() {
    switch (m_Step) {
    case 0:
        break;
    case 10: {
        npc::Manager* npcMgr = m_Field->m_NpcManager;
        pouch::PouchData* pouchData = pouch::g_PouchData;
        pouchData->encountType = 0;
        pouchData->encountAttackMode = 0;
        pouchData->encountNo = 0;
        pouchData->encountType = npcMgr->m_BattleEncountType;
        pouchData->encountAttackMode = npcMgr->m_BattleAttackMode;
        pouchData->encountNo = npcMgr->m_BattleAttackFlag;
        m_Field->changeState(STATE_BATTLE);
        return;
    }
    default:
        return;
    }

    m_Field->m_PlayerManager->encountStop(true, "mario");
    m_Step = 10;

    npc::Manager* npcMgr = m_Field->m_NpcManager;
    s32 count = static_cast<s32>(npcMgr->m_BattleEntries.size());
    s_BattleNpcCount = count < 64 ? count : 64;
    for (s32 i = 0; i < s_BattleNpcCount; i++) {
        npc::Npc* npc = util::GetRegistered(npcMgr->m_BattleEntries.at(i).get());
        s_BattleNpcNames[i] = npc->m_BattleSetId.c_str();
        s_BattleNpcData[i] = npc->m_Data;
    }

    if (!npcMgr->m_BattleEntries.empty()) {
        for (std::vector<npc::NpcHandle>::iterator it = npcMgr->m_BattleEntries.begin() + 1;
             it != npcMgr->m_BattleEntries.end(); ++it) {
            it->get()->changeState(npc::NPC_STATE_ZOMBIE, false);
        }
    }

    f32 fadeIn = snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f;
    f32 fadeInSe = snd::data::GetDefineData("SND_FADE_BATTLE_IN_SE")->value.f;

    if (s_BattleNpcCount != 0) {
        npc::Npc* encountNpc = static_cast<npc::Npc*>(pouch::g_PouchData->encountHandle.get());

        s32 start = 0;
        switch (npcMgr->m_BattleEncountType) {
        case 0x1000:
        case 0x2000:
        case 0x4000:
        case 0x8000:
        case 0x40000:
        case 0x4000000:
            start = 2;
            break;
        case 0x20000:
        case 0x80000:
        case 0x100000:
        case 0x200000:
        case 0x400000:
        case 0x800000:
        case 0x1000000:
        case 0x2000000:
            start = 1;
            break;
        default:
            start = 0;
            break;
        }

        btl::g_BattleWork->m_ContinueFieldBGM = false;
        btl::g_BattleWork->m_ContinueFieldEnv = false;

        // FAKE: CompareNo works on the global pouch and never reads its object; main passes none.
        const pouch::GswEvent* event = nullptr;
        bool isStg2Event = false;
        if (static_cast<u32>(event->CompareNo(as::string("STG2_23").c_str())) < 2) {
            isStg2Event = event->CompareNo(as::string("STG2_24").c_str()) == -1;
        }

        if (isStg2Event) {
            btl::g_BattleWork->m_ContinueFieldBGM = true;
            snd::Battle::EnterBattle(snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f);
            btl::g_BattleWork->m_ContinueFieldEnv = true;
            snd::g_GogoS->SetVolumeForCrossFade(0, 0.0f, snd::data::GetDefineData("SND_FADE_NORMAL")->value.f);
            snd::g_GogoS->SetVolumeForCrossFade(1, 1.0f, snd::data::GetDefineData("SND_FADE_NORMAL")->value.f);
        } else {
            u32 hash = snd::fnd::CalcCrc32("STG9_00", 0);
            s32 stg9 = *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted,
                                                             pouch::s_GswEventTable.m_Count, hash, "STG9_00", 0))
                            ->m_Data;
            if (event->get_no() == stg9 - 1) {
                btl::g_BattleWork->m_ContinueFieldBGM = true;
                snd::Battle::EnterBattle(snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f);
            } else {
                const char* bgm = encountNpc->m_BattleBgm;
                if (bgm != nullptr && *bgm != '\0') {
                    const snd::data::DataList<snd::BattleData>* list =
                        static_cast<const snd::data::DataList<snd::BattleData>*>(
                            snd::g_BattleElf.DynamicCast<snd::data::DataFile>()->FindFunction(
                                "snd::data::s_battleDataList"));
                    if (list != nullptr) {
                        for (s32 i = 0; i < list->num; i++) {
                            if (strcmp(list->data[i].name, bgm) == 0) {
                                if (list->data[i].continueFieldBgm != 0) {
                                    btl::g_BattleWork->m_ContinueFieldBGM = true;
                                    snd::Battle::EnterBattle(snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f);
                                    f32 vol = snd::data::GetDefineData("SND_VOLUME_BATTLE_LAS")->value.f;
                                    f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_IN_LAS")->value.f;
                                    snd::slot::SetVolumeExEx("BGM", vol, fade);
                                    btl::g_BattleWork->m_ContinueFieldEnv = true;
                                    goto done_bgm;
                                }
                                break;
                            }
                        }
                    }
                    snd::bgm::Pause(fadeIn);
                    snd::g_Battle->Play(encountNpc->m_BattleBgm, start);
                    snd::Battle::EnterBattle(0.0f);
                    goto done_bgm;
                }
                snd::bgm::Pause(fadeIn);
                snd::g_Battle->Play("BGM_ZAKO_BATTLE1", start);
                snd::Battle::EnterBattle(0.0f);
            }
        }
    }
done_bgm:
    snd::envbgm::Mute(fadeIn);
    snd::env::Stop(fadeInSe, false);
    snd::wind::Stop(fadeInSe);
    snd::PauseFieldSE(fadeInSe);
    s_SavedListenerPos =
        snd::Manager::s_Instance->GetListenerHandle(-1).Get<snd::Listener>()->GetListenerPos();
}

// 0x7100550730
void EndBattle() {
    player::Player* player = g_Manager->m_PlayerManager->find("mario");
    party::Party* party = g_Manager->m_PartyManager->m_Following;
    btl::g_BattleWork->end();
    nannpc::ReleaseWithCount();
    reinterpret_cast<u8*>(pouch::g_PouchData)[0x49a5] = 0;

    btl::g_BattleAllocator.Finalize();
    btl::g_BattleAllocator.Initialize(btl::g_BattleHeap, 0x200000);

    as::g_Manager->m_FrameRunCtrl = 0;
    for (s32 i = 0; i < as::PRIORITY_COUNT; i++) {
        as::g_Manager->m_ScriptMutex.Lock();
        for (as::Context* ctx = as::g_Manager->m_ContextLists[i]; ctx != nullptr;
             ctx = ctx->m_Next) {
            if (ctx->m_State == as::Context::STATE_RUNNING) {
                ctx->m_HeldRunCtrl = 0;
            }
        }
        as::g_Manager->m_ScriptMutex.Unlock();
    }

    if (player != nullptr) {
        player->show();
        player->m_DisableMoveStickX = false;
        player->m_DisableMoveStickY = false;
        if (!(player->m_Flags->event & 0x400)) {
            const char* paramName = pouch::g_PouchData->battleResult == 4
                                        ? "MARIO_ESCAPE_MUTEKI_TIME"
                                        : "MARIO_WIN_MUTEKI_TIME";
            f32 mutekiTime = GetParameter(paramName, 0)->m_Float;
            player->m_StatusFlags |= chr::STATUS_MUTEKI;
            u32 frames = static_cast<u32>(mutekiTime);
            player->m_SystemCtrl->blinkCount = frames;
            if (!player->m_SystemCtrl->blinkBusy) {
                player::Blink& blink = player->getBlink();
                blink.mode = 3;
                s32 interval = frames < 61 ? 1 : 3;
                blink.interval = interval;
                blink.frame = 0;
                blink.period = interval * 2;
                blink.enabled = true;
            }
        }
        if (s_BattleEncountStop == 0) {
            g_Manager->m_PlayerManager->encountStop(false, "mario");
        }
        chr::color::SetBadgeColor(chr::ChrHandle(player));

        s32 goldCount = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (pouch::g_PouchData->equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
                goldCount++;
            }
        }
        chr::pera_model::SetEffectEnable(&player->m_ModelLoads,
                                         gfx::models::PeraChara::EFFECT_TYPE_GOLD, goldCount > 0);

        if (player->m_StateManager->m_Current->m_Id == player::STATE_RUN) {
            if (player->m_ModelLoads.m_MotionSource != nullptr &&
                player->m_ModelLoads.m_MotionName != "") {
                player->m_ModelLoads.m_MotionName = "";
                player->m_ModelLoads.reload();
            }
            player->changeAnime("静止", 0.0f, 0, false, false);
            player->m_Direction.setPeraType(3);
            player->m_MoveSpeed = 0.0f;
            player->m_Rot.set_y(0.0f);
            player->m_Rot.set_z(0.0f);
            player->m_StateManager->m_Roll.unused2c = 0.0f;
            player->m_StateManager->m_Roll.dir = player->m_Dir;
            player->m_StateManager->m_Roll.reset(player);
            player->m_StateManager->m_Roll.updateLct(player);
            player->m_StateManager->m_RollSpin.angle = 0.0f;
            player->m_StateManager->m_RollSpin.turned = 0.0f;
            player->m_StateManager->m_RollSpin.active = false;
            player->m_StateManager->m_RollSpin.frames = 0.0f;
            player->m_StateManager->m_RollSpin.done = false;
        }
    }

    if (party != nullptr && !s_BattleHideParty) {
        party->show();
    }
    s_BattleNpcCount = 0;

    snd::Game::s_Instance->RestoreSurround();
    snd::Game::s_Instance->RestoreEffect();
    snd::g_GogoS->m_FxEQ.DynamicCast<snd::fx::FxEQ>()->SetData("");
    snd::g_GogoS->m_FxEQ2.DynamicCast<snd::fx::FxEQ>()->SetData("");
    snd::g_GogoS->m_FxFFT.DynamicCast<snd::fx::FxFFT>()->Disable();

    f32 fadeOut = snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f;
    snd::data::GetDefineData("SND_FADE_BATTLE_OUT_SE");

    const pouch::GswEvent* event = nullptr;
    bool isStg2Event = false;
    if (static_cast<u32>(event->CompareNo(as::string("STG2_23").c_str())) < 2) {
        isStg2Event = event->CompareNo(as::string("STG2_24").c_str()) == -1;
    }

    if (isStg2Event) {
        f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f;
        snd::slot::SetVolume("BGM", 1.0f, fade);
        snd::g_GogoS->SetMonoBgmEffectParam(0.0f, 0.0f, fade);
        snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade);
        snd::slot::SetLPF("AMB_Master", 1.0f, fade);
        f32 normalFade = snd::data::GetDefineData("SND_FADE_NORMAL")->value.f;
        snd::g_GogoS->SetVolumeForCrossFade(0, 1.0f, normalFade);
        snd::g_GogoS->SetVolumeForCrossFade(1, 0.0f, normalFade);
        snd::envbgm::ResumeMute(0.0f);
        snd::env::Resume();
        snd::wind::Resume();
        snd::envbgm::ResumePause(fadeOut);
        snd::ResumeFieldSE(fadeOut);
        if (snd::bgm::IsPaused()) {
            snd::bgm::ResumePause(fadeOut);
        }
    } else {
        u32 hash = snd::fnd::CalcCrc32("STG9_00", 0);
        s32 stg9 = *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted,
                                                         pouch::s_GswEventTable.m_Count, hash,
                                                         "STG9_00", 0))
                        ->m_Data;
        if (event->get_no() == stg9 - 1) {
            f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f;
            snd::slot::SetVolume("BGM", 1.0f, fade);
            snd::g_GogoS->SetMonoBgmEffectParam(0.0f, 0.0f, fade);
            snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade);
            snd::slot::SetLPF("AMB_Master", 1.0f, fade);
            snd::envbgm::ResumeMute(0.0f);
            snd::env::Resume();
            snd::wind::Resume();
            snd::envbgm::ResumePause(fadeOut);
            snd::ResumeFieldSE(fadeOut);
        } else if (!g_Manager->m_InBattle) {
            btl::BattleSetData* setData = btl::g_BattleWork->m_FieldBattleInfo->m_SetData;
            if (event->CompareNo(as::string("STG8_15").c_str()) != 0 ||
                std::strcmp(setData->m_Name, "las_29_black_peach_1") != 0) {
                snd::bgm::ResumePause(fadeOut);
            }
            f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f;
            snd::slot::SetVolume("BGM", 1.0f, fade);
            snd::g_GogoS->SetMonoBgmEffectParam(0.0f, 0.0f, fade);
            snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade);
            snd::slot::SetLPF("AMB_Master", 1.0f, fade);
            snd::envbgm::ResumeMute(0.0f);
            snd::env::Resume();
            snd::wind::Resume();
            snd::envbgm::ResumePause(fadeOut);
            snd::ResumeFieldSE(fadeOut);
            if (btl::g_BattleWork->m_ContinueFieldEnv) {
                f32 lasFade = snd::data::GetDefineData("SND_FADE_BATTLE_OUT_LAS")->value.f;
                snd::slot::SetVolumeExEx("BGM", 1.0f, lasFade);
            }
        }
    }

    sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_BTL;
    res::g_ResManager->unloadCategory(1, true);
    g_Wld->m_GfxObj->endBattle();
    eft::g_Manager->popCategory();

    GfxObj* gfxObj = g_Wld->m_GfxObj;
    gfxObj->m_MemoryPoolSets[1].reset();
    gfxObj->m_Scenes[1].m_SceneObj->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[1].m_SceneObj2d->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[1].m_Scene2dEarly->m_MemoryPoolSet = nullptr;

    pouch::PouchData* pouchData = pouch::g_PouchData;
    for (s32 i = 0; i < pouch::PARTY_COUNT; i++) {
        if (pouchData->party[i].hp < 1) {
            s16 maxHp = pouchData->party[i].maxHp;
            pouchData->party[i].hp = maxHp > 0 ? 1 : maxHp;
        }
    }

    if (party == nullptr || btl::g_BattleWork->m_FieldBattleInfo == nullptr) {
        return;
    }

    s32 partyKind = btl::g_BattleWork->m_FieldBattleInfo->m_Unk4D0;
    s32 curKind = party->m_PartyMemberType;
    bool wasDrawn = party->isDrawn();
    if (partyKind == 0 || curKind == partyKind) {
        return;
    }

    u32 statusFlags = party->m_StatusFlags;
    if (party->m_ActionContext.get() != nullptr && party->m_Action.get()) {
        as::g_Manager->stopContext(party->m_ActionContext, true);
    }
    party->forceCancelAction();
    if (party->m_CancelAction.get() != nullptr) {
        as::g_Manager->stopContext(party->m_CancelAction, true);
        party->m_CancelAction.reset();
    }
    party->resetAction(false);

    if (player != nullptr && player->m_PartyEvent.get() != nullptr) {
        as::g_Manager->stopContext(player->m_PartyEvent, true);
        player->m_PartyEvent.reset();
        player->startPartyHelloImmediate();
    }

    std::string stopName;
    bool hasStop = false;
    if ((party->m_StopRequest.get() || party->m_StopWaitGround.get() ||
         party->m_ActionWait.get()) &&
        (party->m_StopRequest.get() && party->m_StopWaitGround.get() &&
         party->m_ActionWait.get())) {
        if (party->m_Command.get() == nullptr) {
            if (!party->m_StopNames.empty()) {
                stopName = party->m_StopNames.back();
            }
            hasStop = true;
        }
    }

    f32 dir = party->m_Dir;
    math::Vec3 pos = (statusFlags & 1) ? s_SavedPartyPos : player->m_Position;

    party::Manager* partyMgr = g_Manager->m_PartyManager;
    partyMgr->removeParty(party);

    auto updatePouchParty = [&]() {
        pouch::PouchData* pData = pouch::g_PouchData;
        pData->followingParty = 0;
        pData->exParty = 0;
        s32 primary = 0;
        s32 extra = 0;
        for (party::Party* p : partyMgr->m_PartyList) {
            if (p != nullptr) {
                if (p == partyMgr->m_Following) {
                    s32 id = pouch::GetPartyId(p->m_Name);
                    if (primary == 0) {
                        pData->followingParty = id;
                        pData->followerPartyId = id;
                        primary = id;
                    }
                } else {
                    s32 id = pouch::GetExPartyId(p->m_Name);
                    if (extra == 0) {
                        pData->exParty = id;
                        extra = id;
                    }
                }
            }
        }
    };

    updatePouchParty();
    partyMgr->remove(party);
    if (pouch::g_PouchData->followingParty == 0) {
        pouch::g_PouchData->followingParty = partyKind;
        pouch::g_PouchData->followerPartyId = partyKind;
    }

    partyMgr->m_ScriptEntry = true;
    const char* partyName = static_cast<u32>(partyKind) < 8 ? party::g_PartyNames[partyKind] : "";
    party::EntryParam entry{};
    entry.name = partyName;
    entry.data = data::FindPartyData(partyName);
    entry.first = false;
    entry.follower = false;
    party::PartyHandle newPartyHandle = partyMgr->create(entry);
    partyMgr->addParty(newPartyHandle.get(), false);
    updatePouchParty();

    party::Party* newParty = newPartyHandle.get();
    newParty->m_Position = pos;
    newParty->m_SetPos = pos;
    newParty->m_SetPosPrev = pos;
    newParty->markPositionChanged();
    newParty->updateAttached();
    newParty->resetFollow(true);
    newParty->show();
    if (hasStop) {
        newParty->stop(false, false, stopName);
    }
    newParty->m_Dir = dir;
    newParty->applyDir(true, false);

    if (player->m_StateManager->m_Current->m_Id == player::STATE_RUN ||
        (player->m_StateManager->m_Current != nullptr &&
         player->m_StateManager->m_Current->m_Id == player::STATE_PLANE_MODE) ||
        player->m_StateManager->m_Current->m_Id == player::STATE_JUMP || !wasDrawn) {
        player->startPartyByeImmediate();
        newParty->hide();
    }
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
