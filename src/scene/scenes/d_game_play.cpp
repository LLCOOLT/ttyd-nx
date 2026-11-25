#include "scene/scenes/d_game_play.h"

#include <string.h>

#include "msg/manager.h"
#include "pouch/pouch.h"
#include "snd/bgm.h"
#include "snd/custom_bgm.h"
#include "snd/snd.h"
#include "sys/time/manager.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "scene/manager.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"

namespace scene {
namespace scenes {

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトル", "B_Title",
    "*スタッフクレジット", "E_StaffCredit",
    "*ゲームオーバー", "F_GameOver",
    "再入場（デバッグ時の使用禁止）", "<restart>",
};

SceneEntry s_Entry = {"D_GamePlay", D_GamePlay::Create, s_Menu, 5, 5};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

char g_MapId[0x100];
char g_LinkId[0x100];

// The side pouch::PouchData::requestSide names for Peach.
static const u8 SIDE_PEACH = 1;

D_GamePlay::D_GamePlay(Manager* manager) : Scene(manager) {
    // FAKE: the base constructor already clears the step; main stores it again after the vtable.
    m_Step = 0;
    const char* mapId = manager->m_Params->get("mapId");
    const char* linkId = m_Manager->m_Params->get("linkId");
    if (mapId == nullptr || mapId[0] == '\0') {
        m_Manager->m_Params->set("mapId", "aaa_00");
        m_Manager->m_Params->set("linkId", "");
        mapId = m_Manager->m_Params->get("mapId");
        linkId = m_Manager->m_Params->get("linkId");
    } else if (linkId == nullptr || linkId[0] == '\0') {
        m_Manager->m_Params->set("linkId", "");
        linkId = m_Manager->m_Params->get("linkId");
    }
    strcpy(g_MapId, mapId);
    strcpy(g_LinkId, linkId);
    snd::GogoS* gogo = snd::g_GogoS;
    gogo->m_MasterVolume =
        pouch::g_PouchData->requestSide == SIDE_PEACH ? snd::data::GetDefineData("SND_VOLUME_PEACH")->value.f : 1.0f;
}

D_GamePlay::~D_GamePlay() {
    msg::g_Manager->deleteMessages();
    wld::Manager* world;
    if (!wld::fld::g_Manager->m_GameOverEnd && (world = g_Wld)->m_InGame) {
        snd::se::StopAll(snd::Fade(0.0f));
        pouch::g_PouchData->cameraShake = 2;
        if (world->m_Field != nullptr) {
            delete world->m_Field;
            world->m_Field = nullptr;
        }
        world->m_GfxObj->finalize();
        sys::time::Timer& timer = sys::time::g_TimeManager->m_Timers[1];
        if (timer.m_IsPaused) {
            timer.m_IsPaused = false;
        }
        world->m_InGame = false;
    }
    wld::fld::g_Manager->m_GameOverEnd = false;
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
    snd::g_GogoS->m_BGM->Clear(500.0f);
    snd::g_GogoS->m_MasterVolume = 1.0f;
}

Scene* D_GamePlay::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<D_GamePlay>(name, 0x32, manager);
}

}  // namespace scenes
}  // namespace scene
