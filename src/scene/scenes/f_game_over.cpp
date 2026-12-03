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

void RunScript(ScriptThread& thread, const char* name, const char* decl) {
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
    case 1:
        if (!wld::res::g_ResManager->isLoaded() || !wld::fld::g_Manager->isMapReady()) {
            return true;
        }
        wld::fld::g_Manager->disposMap();
        m_Step = 2;
        return true;
    case 2:
        save::g_Manager->m_Pouch->check(save::data::Pouch::SLOT_CURRENT, nullptr);
        m_Step = 3;
        return true;
    case 3:
        RunScript(m_Thread, "gameover_save", "void save::gameover_saving()");
        m_Step = 4;
        return true;
    case 4:
        if (IsRunning(m_Thread)) {
            return true;
        }
        snd::slot::SetVolume("SE_Group", 0.0f, 500.0f);
        snd::slot::SetVolume("SE_Voice", 0.0f, 500.0f);
        RunScript(m_Thread, "gameover_event", "void gameover::start()");
        m_Step = 5;
        return true;
    case 5: {
        if (IsRunning(m_Thread)) {
            return true;
        }
        ui::Manager* hud = ui::g_Manager;
        if (hud->m_Explain == nullptr) {
            hud->m_Explain = new ui::hud::Explain(hud);
        }
        ui::hud::Selector* selector = new ui::hud::Selector(hud);
        msg::pm2::InsertValues values;
        selector->setup("Gameover_Select", &values, 7);
        selector->m_Cells[0]->m_Texts[1].assign("Gameover_Select_Explain1");
        selector->m_Cells[1]->m_Texts[1].assign("Gameover_Select_Explain2");
        selector->m_Cells[2]->m_Texts[1].assign("Gameover_Select_Explain3");
        m_Object = selector;
        m_Step = 6;
        return true;
    }
    case 6: {
        ui::hud::Selector* selector = static_cast<ui::hud::Selector*>(m_Object);
        if (selector == nullptr || selector->m_State != 4) {
            return true;
        }
        s32 choice = selector->getChoice();
        if (choice == 0) {
            save::g_Manager->m_Pouch->revertTemp();
            m_Step = 7;
        } else if (choice == 1) {
            m_Step = 14;
        } else {
            m_Step = 16;
        }
        return true;
    }
    case 7:
        if (m_Object != nullptr) {
            static_cast<ui::hud::Selector*>(m_Object)->close();
            m_Object = nullptr;
        }
        RunScript(m_Thread, "gameover_event", "void gameover::from_save()");
        m_Step = 8;
        return true;
    case 8:
        if (IsRunning(m_Thread)) {
            return true;
        }
        save::g_Manager->m_Pouch->revert();
        save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_CURRENT, nullptr);
        fade::g_Manager->setNextRun(1, "black_out", 0);
        m_Step = 9;
        return true;
    case 9:
    case 10:
    case 11:
    case 12:
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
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
        if (m_Object != nullptr) {
            static_cast<ui::hud::Selector*>(m_Object)->close();
            m_Object = nullptr;
        }
        RunScript(m_Thread, "gameover_event", "void gameover::to_boot()");
        m_Step = 17;
        return true;
    case 17:
        if (IsRunning(m_Thread)) {
            return true;
        }
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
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
            s32 slot = pouch::g_PouchData->saveSlot;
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
