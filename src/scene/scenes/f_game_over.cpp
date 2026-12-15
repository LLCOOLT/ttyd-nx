#include "scene/scenes/f_game_over.h"

#include "as/context.h"
#include "as/manager.h"
#include "fade/fade.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "msg/manager.h"
#include "pouch/pouch.h"
#include "save/manager.h"
#include "save/data/pouch.h"
#include "snd/bgm.h"
#include "snd/custom_bgm.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "ui/hud/hud_3.h"
#include "ui/hud/items.h"
#include "ui/hud/select_window.h"
#include "ui/hud/selector.h"
#include "ui/manager.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"
#include "scene/manager.h"

namespace scene {
namespace scenes {

namespace {

bool IsRunning(const ScriptThread& thread) {
    as::Context* context = as::ContextHandle::Find(thread.index, thread.serial);
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

__attribute__((always_inline)) /* FAKE: main inlines every call, docs/FAKES.md */ void RunScript(ScriptThread& thread, const char* name, const char* decl) {
    as::ContextHandle context = as::g_Manager->createNamedContext(name, as::ScriptHandle(), decl, 0, 0x8000, 2);
    thread.serial = context.m_Serial;
    thread.index = context.m_Index;
    thread.object = context.get();
}

}  // namespace

Scene* F_GameOver::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<F_GameOver>(name, 0x32, manager);
}

F_GameOver::~F_GameOver() {
    wld::res::g_ResManager->unloadCategory(RES_CATEGORY_SCENE, false);
    wld::res::g_ResManager->popCategory();
    // The fade's scene keeps the memory of the scene's render objects no longer.
    gfx::SceneObj* fadeScene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>("fade_scene");
    if (fadeScene != nullptr) {
        fadeScene->m_MemoryPoolSet = nullptr;
    }
    msg::g_Manager->deleteMessages();
    msg::g_Manager->releaseMapSlot();
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
    snd::g_GogoS->m_BGM->Clear(500.0f);
}

// 0x710045ab00
bool F_GameOver::exec() {
    switch (m_Step) {
    case 0: {
        g_Wld->startGame();
        wld::res::PushCategory(RES_CATEGORY_SCENE);
        wld::res::g_ResManager->load<wld::res::ResScript>("contents:/script/wld/fld/evt/evt_save.bin", true, false);
        wld::res::g_ResManager->load<wld::res::ResScript>("contents:/script/wld/fld/evt/evt_gameover.bin", true, false);
        wld::fld::g_Manager->enterMap("sys_02", nullptr);
        wld::fld::g_Manager->loadScripts();
        wld::fld::g_Manager->setupMap();
        g_Wld->m_GfxObj->createMemoryPoolSet(wld::GfxObj::CATEGORY_FLD);
        gfx::SceneObj* fadeScene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>("fade_scene");
        if (fadeScene != nullptr) {
            fadeScene->m_MemoryPoolSet =
                g_Wld->m_GfxObj->m_MemoryPoolSets[wld::GfxObj::CATEGORY_FLD].get();
        }
        m_Step = 1;
        return true;
    }
    case 1: {
        if (!wld::res::g_ResManager->isLoaded() || !wld::fld::g_Manager->isMapReady()) {
            return true;
        }
        wld::fld::g_Manager->disposMap();
        u8* gfxObj = reinterpret_cast<u8*>(g_Wld->m_GfxObj);
        s32 modelCount = *reinterpret_cast<const s32*>(gfxObj + 0x2d4);
        if (modelCount >= 0) {
            u8* const* models = *reinterpret_cast<u8* const* const*>(gfxObj + 0x238);
            for (s32 i = 0; i <= modelCount; i++) {
                models[i][0x610] = 0;
            }
        }
        save::g_Manager->m_Pouch->check(5, nullptr);
        m_Step = 2;
        [[fallthrough]];
    }
    case 2:
        if (!save::g_Manager->m_Storage->m_Tasks->isIdle()) {
            return true;
        }
        m_Flag = false;
        if (save::g_Manager->m_Pouch->m_IsMissing) {
            m_Flag = true;
            m_Step = 3;
            return true;
        }
        RunScript(m_Thread, "gameover_save", "void save::gameover_saving()");
        m_Step = 3;
        [[fallthrough]];
    case 3:
        if (IsRunning(m_Thread)) {
            return true;
        }
        snd::slot::SetVolume("SE_Group", 1.0f, 100.0f);
        snd::slot::SetVolume("SE_Voice", 1.0f, 100.0f);
        RunScript(m_Thread, "gameover_event", "void gameover::start()");
        pouch::g_PouchData->gameoverIsSkip = false;
        m_Step = 4;
        [[fallthrough]];
    case 4:
        if (IsRunning(m_Thread) && !pouch::g_PouchData->gameoverIsSkip) {
            return true;
        }
        m_Step = 5;
        [[fallthrough]];
    case 5: {
        msg::pm2::InsertValues values;
        if (!save::g_Manager->m_Pouch->m_HasTemp && save::g_Manager->m_Pouch->m_IsMissing) {
            if (!IsRunning(m_Thread)) {
                m_Step = 8;
                m_SubStep = 14;
            }
            return true;
        }
        ui::Manager* hud = ui::g_Manager;
        if (hud->m_Explain == nullptr) {
            hud->m_Explain = new ui::hud::Explain(hud);
        }
        ui::hud::Selector* selector = new ui::hud::Selector(hud);
        selector->setup("Gameover_Select", &values, 7);
        selector->m_Cells[0]->m_Texts[1].assign("Gameover_Select_Explain1");
        selector->m_Cells[1]->m_Texts[1].assign("Gameover_Select_Explain2");
        selector->m_Cells[2]->m_Texts[1].assign("Gameover_Select_Explain3");
        m_Object = selector;
        m_Step = 6;
        return true;
    }
    case 6: {
        if (IsRunning(m_Thread)) {
            return true;
        }
        ui::hud::Selector* selector = static_cast<ui::hud::Selector*>(m_Object);
        if (selector->m_State != 4) {
            return true;
        }
        s32 choice = selector->getChoice();
        if (choice < 0) {
            return true;
        }
        if (choice == 0) {
            m_Step = 7;
            m_SubStep = 10;
        } else if (choice == 1) {
            m_Step = 7;
            m_SubStep = 11;
        } else if (choice == 2) {
            m_Step = 8;
            m_SubStep = 14;
        }
        return true;
    }
    case 7:
        if (m_SubStep == 10) {
            s64 playTime = pouch::g_PouchData->playTime;
            save::g_Manager->m_Pouch->revertTemp();
            pouch::g_PouchData->playTime = playTime;
            m_Step = 9;
        } else {
            save::g_Manager->m_Pouch->revert();
            pouch::g_PouchData->entryMode = 0;
            pouch::g_PouchData->startMode = 1;
            s32 slot = pouch::g_PouchData->config.saveSlot;
            if ((slot & ~1) != 4) {
                save::g_Manager->m_Pouch->m_Slot = slot;
                save::g_Manager->m_Pouch->m_WriteSlot = slot;
            }
            save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_TEMP, nullptr);
            if (!pouch::g_PouchData->nextRunName.empty()) {
                fade::g_Manager->setNextRun(0, pouch::g_PouchData->nextRunName.c_str(),
                                            pouch::g_PouchData->nextRunMsec);
            }
            m_Step = 8;
        }
        return true;
    case 8:
        m_Step = 9;
        [[fallthrough]];
    case 9:
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return true;
        }
        m_Step = m_SubStep;
        return true;
    case 10:
    case 11:
        RunScript(m_Thread, "gameover_event", "void gameover::from_save()");
        m_Step = 12;
        if (IsRunning(m_Thread)) {
            return true;
        }
        [[fallthrough]];
    case 12:
        if (IsRunning(m_Thread)) {
            return true;
        }
        if (m_Object != nullptr) {
            static_cast<ui::hud::Selector*>(m_Object)->close();
            m_Object = nullptr;
        }
        if (ui::g_Manager->m_Explain != nullptr) {
            ui::g_Manager->m_Explain->close();
            ui::g_Manager->m_Explain = nullptr;
        }
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        wld::fld::g_Manager->m_SceneMap = false;
        m_Step = 13;
        return true;
    case 14:
        if (m_Object != nullptr) {
            static_cast<ui::hud::Selector*>(m_Object)->close();
            m_Object = nullptr;
        }
        save::g_Manager->m_Pouch->initSlot();
        RunScript(m_Thread, "gameover_event", "void gameover::to_title()");
        m_Step = 15;
        return true;
    case 15:
        if (IsRunning(m_Thread)) {
            return true;
        }
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        m_Manager->m_NextLabel = "B_Title";
        m_Manager->m_ChangeRequest = true;
        return false;
    case 16:
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return true;
        }
        m_Manager->m_NextLabel = "B_Title";
        m_Manager->m_ChangeRequest = true;
        return false;
    case 17: {
        if (m_Object != nullptr) {
            static_cast<ui::hud::Selector*>(m_Object)->close();
            m_Object = nullptr;
        }
        if (ui::g_Manager->m_Explain != nullptr) {
            ui::g_Manager->m_Explain->close();
            ui::g_Manager->m_Explain = nullptr;
        }
        RunScript(m_Thread, "gameover_event", "void gameover::to_boot()");
        as::Context* context = as::ContextHandle::Find(m_Thread.index, m_Thread.serial);
        m_Thread.object = context;
        if (context->m_State == as::Context::STATE_RUNNING) {
            as::g_Manager->executeContext(context, false, {}, false);
        }
        as::g_Manager->executeInherited();
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        wld::fld::g_Manager->m_SceneMap = false;
        m_Step = 18;
        return true;
    }
    case 18:
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return true;
        }
        m_Manager->m_NextLabel = "A_Boot";
        m_Manager->m_ChangeRequest = true;
        return false;
    case 0xd: {
        // Back to the field: the map and link saved, or the prologue's start when there is no
        // save to continue from.
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {  // the delayed graphics work has to finish
            return true;
        }
        Params* params = m_Manager->m_Params.get();
        if (!m_Flag || m_SubStep == 10) {
            params->set("mapId", pouch::g_PouchData->mapName.c_str());
            params->set("linkId", pouch::g_PouchData->beroName.c_str());
        } else {
            s32 slot = pouch::g_PouchData->config.saveSlot;
            pouch::g_PouchData->initGame("DEMO", false);
            if ((slot & ~1) != 4) {
                save::g_Manager->m_Pouch->m_Slot = slot;
                save::g_Manager->m_Pouch->m_WriteSlot = slot;
            }
            params->set("mapId", "aaa_00");
            params->set("linkId", "prologue_from_the_start");
        }
        m_Manager->m_NextLabel = "D_GamePlay";
        m_Manager->m_ChangeRequest = true;
        return false;
    }
    default:
        break;
    }
    return true;
}

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトル", "B_Title",
    "*マップチェンジ", "D_GamePlay",
};

SceneEntry s_Entry = {"F_GameOver", F_GameOver::Create, s_Menu, 3, 5};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

}  // namespace scenes
}  // namespace scene
