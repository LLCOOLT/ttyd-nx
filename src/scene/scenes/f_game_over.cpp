// scene::scenes::F_GameOver: the game over. It runs the game over's script on an empty map and lets the player go back
// to the last save or to the title.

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
#include "ui/hud/win_root.h"
#include "ui/hud/items.h"
#include "ui/hud/select_window.h"
#include "ui/hud/selector.h"
#include "ui/manager.h"
#include "wld/cam/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"
#include "scene/manager.h"

namespace scene {
namespace scenes {

namespace {

/** Whether the script of the game-over screen still runs. */
bool IsRunning(const ScriptThread& thread) {
    // FAKE: the thread is read as an as::ContextHandle, which has its layout.
    as::Context* context = reinterpret_cast<const as::ContextHandle&>(thread).get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** Puts camera state `state` on the road or off it (as the cam natives' UseRoad). */
void UseRoad(wld::cam::MainCamera* state, bool use) {
    if (state->m_UseRoad != use) {
        state->m_UseRoad = use;
        if (use) {
            state->reset(-1);
        }
    }
}

/** The cell of the choice `choice` in the window: the number of choices before it that are offered (`choices`). */
u32 CellOf(u32 choices, s32 choice) {
    u32 cell = 0;
    for (s32 i = 0; i < choice; i++) {
        cell += (choices >> i) & 1;
    }
    return cell;
}

/**
 * Opens the game over's choices (with their explanation window) in `object` when there is a save to go back to; false
 * when there is none.
 */
bool OpenSelector(void*& object) {
    msg::pm2::InsertValues values;
    u64 hasTemp = save::g_Manager->m_Pouch->m_HasTemp;
    bool missing = save::g_Manager->m_Pouch->m_IsMissing;
    if (!hasTemp && missing) {
        return false;
    }
    ui::hud::Manager* hud = ui::g_Manager;
    if (hud->m_Explain == nullptr) {
        ui::hud::Explain* explain = new ui::hud::Explain(hud);
        hud->m_Items.push_back(*explain);
        hud->m_Explain = explain;
    }
    // The choices offered: back to the last save (with a temporary save only), the
    // file's save (when there is one) and the title.
    u32 choices = hasTemp | (missing ? 0 : 2) | 4;
    hud = ui::g_Manager;
    ui::hud::Selector* selector = new ui::hud::Selector(hud);
    hud->m_Items.push_back(*selector);
    object = selector;
    selector->setup("Gameover_Select", &values, choices);
    // The explanations of the choices offered, in order.
    if (CellOf(choices, 1) != 0) {
        static_cast<ui::hud::Selector*>(object)->m_Cells[CellOf(choices, 0)]->m_Texts[1].assign("Gameover_Select_Explain1");
    }
    selector = static_cast<ui::hud::Selector*>(object);
    if (choices & 2) {
        selector->m_Cells[CellOf(choices, 1)]->m_Texts[1].assign("Gameover_Select_Explain2");
        selector = static_cast<ui::hud::Selector*>(object);
    }
    selector->m_Cells[CellOf(choices, 2)]->m_Texts[1].assign("Gameover_Select_Explain3");
    static_cast<ui::hud::Selector*>(object)->m_ShowsExplain = true;
    // A skipped game over opens its choices at once.
    bool skip = pouch::g_PouchData->gameoverIsSkip;
    selector = static_cast<ui::hud::Selector*>(object);
    if (skip) {
        s32 printWait = msg::g_Manager->m_DefaultPrintWait;
        selector->m_CellsActive = true;
        selector->m_StateActive = true;
        selector->m_Decided = true;
        selector->m_Answered = false;
        selector->m_DecideWait = 39;
        selector->m_SkipOpenAnim = true;
        selector->m_AnswerWait = printWait;
    } else {
        s32 wait = msg::g_Manager->m_KeyLockFrames;
        if (wait < 0) {
            wait = 2;
        }
        s32 printWait = msg::g_Manager->m_DefaultPrintWait;
        selector->m_CellsActive = true;
        selector->m_StateActive = true;
        selector->m_Decided = true;
        selector->m_Answered = false;
        selector->m_DecideWait = wait;
        selector->m_SkipOpenAnim = false;
        selector->m_AnswerWait = printWait;
    }
    return true;
}

}  // namespace

/** Creates the scene under the scene manager. */
Scene* F_GameOver::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<F_GameOver>(name, 0x32, manager);
}

/** Removes the scene's files and its messages, puts the sound back to normal and lets the music fade out. */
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

/** The game over's steps: its scripts, the choice, and the change of scene. */
bool F_GameOver::exec() {
    switch (m_Step) {
    case STEP_LOAD: {
        g_Wld->startGame();
        wld::res::PushCategory(RES_CATEGORY_SCENE);
        wld::res::g_ResManager->load<wld::res::ResScript>("contents:/script/wld/fld/evt/evt_save.bin", false, true);
        wld::res::g_ResManager->load<wld::res::ResScript>("contents:/script/wld/fld/evt/evt_gameover.bin", false, true);
        pouch::g_PouchData->entryMode = 0;
        wld::fld::g_Manager->m_SceneMap = true;
        wld::fld::g_Manager->enterMap("sys_02", nullptr);
        wld::fld::g_Manager->loadScripts();
        wld::fld::g_Manager->setupMap();
        wld::fld::g_Manager->m_StateManager->change(wld::fld::STATE_IDLE);
        UseRoad(g_Wld->m_CamManager->m_States[0], true);
        g_Wld->m_GfxObj->createMemoryPoolSet(wld::GfxObj::CATEGORY_FLD);
        gfx::SceneObj* fadeScene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>("fade_scene");
        if (fadeScene != nullptr) {
            fadeScene->m_MemoryPoolSet = g_Wld->m_GfxObj->getSceneObj()->m_MemoryPoolSet;
        }
        m_Step = STEP_WAIT_LOAD;
        return true;
    }
    case STEP_WAIT_LOAD: {
        if (!wld::res::g_ResManager->isLoaded() || wld::fld::g_Manager->isMapLoading()) {
            return true;
        }
        wld::fld::g_Manager->disposMap();
        // Every camera state's listener follows again.
        for (s32 i = 0; i <= g_Wld->m_CamManager->m_Level; i++) {
            g_Wld->m_CamManager->m_States[i]->m_Listener.m_Disable = false;
        }
        save::g_Manager->m_Pouch->check(5, nullptr);
        m_Step = STEP_SAVE;
        [[fallthrough]];
    }
    case STEP_SAVE:
        if (!save::g_Manager->m_Storage->m_Tasks->isIdle()) {
            return true;
        }
        m_IsMissing = false;
        if (save::g_Manager->m_Pouch->m_IsMissing) {
            m_IsMissing = true;
            m_Step = STEP_WAIT_SAVE;
            return true;
        }
        {
            as::ContextHandle context = as::g_Manager->createNamedContext("gameover_save", as::ScriptHandle(),
                                                                          "void save::gameover_saving()", 0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
            m_Thread.serial = context.m_Serial;
            m_Thread.index = context.m_Index;
            m_Thread.object = context.get();
        }
        m_Step = STEP_WAIT_SAVE;
        [[fallthrough]];
    case STEP_WAIT_SAVE:
        if (IsRunning(m_Thread)) {
            return true;
        }
        snd::slot::SetVolume("SE_Group", 1.0f, 100.0f);
        snd::slot::SetVolume("SE_Voice", 1.0f, 100.0f);
        {
            as::ContextHandle context = as::g_Manager->createNamedContext("gameover_event", as::ScriptHandle(),
                                                                          "void gameover::start()", 0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
            m_Thread.serial = context.m_Serial;
            m_Thread.index = context.m_Index;
            m_Thread.object = context.get();
        }
        pouch::g_PouchData->gameoverIsSkip = false;
        m_Step = STEP_WAIT_EVENT;
        [[fallthrough]];
    case STEP_WAIT_EVENT:
        if (IsRunning(m_Thread) && !pouch::g_PouchData->gameoverIsSkip) {
            return true;
        }
        m_Step = STEP_OPEN_SELECTOR;
        [[fallthrough]];
    case STEP_OPEN_SELECTOR:
        if (!OpenSelector(m_Object)) {
            if (!IsRunning(m_Thread)) {
                m_Step = STEP_PREPARE_NEXT;
                m_NextStep = STEP_TITLE;
            }
            return true;
        }
        m_Step = STEP_SELECT;
        return true;
    case STEP_SELECT: {
        if (IsRunning(m_Thread)) {
            return true;
        }
        ui::hud::Selector* selector = static_cast<ui::hud::Selector*>(m_Object);
        if (selector->m_State != ui::hud::Selector::STATE_CLOSED) {
            return true;
        }
        s32 choice = selector->getChoice();
        if (choice < 0) {
            return true;
        }
        if (choice == 0) {
            m_Step = STEP_REVERT;
            m_NextStep = STEP_FROM_TEMP;
        } else if (choice == 1) {
            m_Step = STEP_REVERT;
            m_NextStep = STEP_FROM_FILE;
        } else if (choice == 2) {
            m_Step = STEP_PREPARE_NEXT;
            m_NextStep = STEP_TITLE;
        }
        return true;
    }
    case STEP_REVERT: {
        if (m_NextStep == STEP_FROM_TEMP) {
            // Back to the temporary save: the play time goes on.
            s64 playTime = pouch::g_PouchData->playTime;
            save::g_Manager->m_Pouch->revertTemp();
            pouch::g_PouchData->playTime = playTime;
            pouch::g_PouchData->startMode = pouch::START_AUTO_SAVE;
        } else {
            save::g_Manager->m_Pouch->revert();
            pouch::g_PouchData->entryMode = 0;
            pouch::g_PouchData->startMode = pouch::START_LOAD_GAME;
        }
        save::data::Pouch* pouch = save::g_Manager->m_Pouch;
        s32 slot = pouch::g_PouchData->config.saveSlot;
        // Not SLOT_TEMP or SLOT_CURRENT.
        if ((slot & ~1) != save::data::Pouch::SLOT_TEMP) {
            pouch->m_Slot = slot;
            pouch->m_WriteSlot = slot;
        }
        save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_TEMP, nullptr);
        if (!pouch::g_PouchData->nextFadeInfo.name.empty()) {
            fade::g_Manager->setNextRun(0, pouch::g_PouchData->nextFadeInfo.name.c_str(),
                                        pouch::g_PouchData->nextFadeInfo.msec);
        }
        m_Step = STEP_PREPARE_NEXT;
        return true;
    }
    case STEP_PREPARE_NEXT:
        m_Step = STEP_WAIT_GRAPHICS;
        [[fallthrough]];
    case STEP_WAIT_GRAPHICS:
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return true;
        }
        m_Step = m_NextStep;
        return true;
    case STEP_FROM_TEMP:
    case STEP_FROM_FILE: {
        as::ContextHandle context = as::g_Manager->createNamedContext("gameover_event", as::ScriptHandle(),
                                                                      "void gameover::from_save()", 0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
        m_Thread.serial = context.m_Serial;
        m_Thread.index = context.m_Index;
        m_Thread.object = context.get();
    }
        m_Step = STEP_WAIT_FROM_SAVE;
        [[fallthrough]];
    case STEP_WAIT_FROM_SAVE:
        if (IsRunning(m_Thread)) {
            return true;
        }
        if (m_Object != nullptr) {
            static_cast<ui::hud::Selector*>(m_Object)->close();
        }
        m_Object = nullptr;
        if (ui::hud::Manager* hud = ui::g_Manager; hud->m_Explain != nullptr) {
            hud->m_Explain->close();
            hud->m_Explain = nullptr;
        }
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        wld::fld::g_Manager->m_SceneMap = false;
        m_Step = STEP_TO_FIELD;
        return true;
    case STEP_TITLE:
        save::g_Manager->m_Pouch->initSlot();
        {
            as::ContextHandle context = as::g_Manager->createNamedContext("gameover_event", as::ScriptHandle(),
                                                                          "void gameover::to_title()", 0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
            m_Thread.serial = context.m_Serial;
            m_Thread.index = context.m_Index;
            m_Thread.object = context.get();
        }
        m_Step = STEP_WAIT_TITLE;
        [[fallthrough]];
    case STEP_WAIT_TITLE:
        if (IsRunning(m_Thread)) {
            return true;
        }
        if (m_Object != nullptr) {
            static_cast<ui::hud::Selector*>(m_Object)->close();
        }
        m_Object = nullptr;
        if (ui::hud::Manager* hud = ui::g_Manager; hud->m_Explain != nullptr) {
            hud->m_Explain->close();
            hud->m_Explain = nullptr;
        }
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        wld::fld::g_Manager->m_SceneMap = false;
        m_Step = STEP_TO_TITLE;
        return true;
    case STEP_TO_TITLE:
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return true;
        }
        m_Manager->m_NextLabel = "*タイトル";
        m_Manager->m_ChangeRequest = true;
        return false;
    case STEP_BOOT: {
        if (m_Object != nullptr) {
            static_cast<ui::hud::Selector*>(m_Object)->close();
        }
        m_Object = nullptr;
        if (ui::hud::Manager* hud = ui::g_Manager; hud->m_Explain != nullptr) {
            hud->m_Explain->close();
            hud->m_Explain = nullptr;
        }
        {
            as::ContextHandle context = as::g_Manager->createNamedContext("gameover_event", as::ScriptHandle(),
                                                                          "void gameover::to_boot()", 0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
            m_Thread.serial = context.m_Serial;
            m_Thread.index = context.m_Index;
            m_Thread.object = context.get();
        }
        {
            // Run at once: the boot menu comes next.
            as::ContextHandle context;
            context.m_Serial = m_Thread.serial;
            context.m_Index = m_Thread.index;
            as::g_Manager->executeContext(context);
        }
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        wld::fld::g_Manager->m_SceneMap = false;
        m_Step = STEP_TO_BOOT;
        return true;
    }
    case STEP_TO_BOOT:
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return true;
        }
        m_Manager->m_NextLabel = "起動メニューに戻る";
        m_Manager->m_ChangeRequest = true;
        return false;
    case STEP_TO_FIELD: {
        // Back to the field: the map and link saved, or the prologue's start when there is no
        // save to continue from.
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {  // the delayed graphics work has to finish
            return true;
        }
        if (!m_IsMissing || m_NextStep == STEP_FROM_TEMP) {
            m_Manager->m_Params->set("mapId", pouch::g_PouchData->mapName.c_str());
            m_Manager->m_Params->set("linkId", pouch::g_PouchData->beroName.c_str());
        } else {
            s32 slot = pouch::g_PouchData->config.saveSlot;
            pouch::g_PouchData->initGame("DEMO", false);
            // Not SLOT_TEMP or SLOT_CURRENT.
            if ((slot & ~1) != save::data::Pouch::SLOT_TEMP) {
                save::data::Pouch* pouch = save::g_Manager->m_Pouch;
                pouch->m_Slot = slot;
                pouch->m_WriteSlot = slot;
            }
            m_Manager->m_Params->set("mapId", "aaa_00");
            m_Manager->m_Params->set("linkId", "prologue_from_the_start");
        }
        m_Manager->m_NextLabel = "*マップチェンジ";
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
    "起動メニューに戻る",
    "A_Boot",
    "*タイトル",
    "B_Title",
    "*マップチェンジ",
    "D_GamePlay",
};

SceneEntry s_Entry = {"F_GameOver", F_GameOver::Create, s_Menu, 3, 5};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

}  // namespace scenes
}  // namespace scene
