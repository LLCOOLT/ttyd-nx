// The field's state machine: wld::fld::StateManager and its states.

#include "wld/fld/state.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "as/context.h"
#include "as/manager.h"
#include "eft/manager.h"
#include "eft/resource.h"
#include "fade/fade.h"
#include "fake.h"
#include "fs/manager.h"
#include "gfx/camera.h"
#include "gfx/capture_floor.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "mem/manager.h"
#include "msg/manager.h"
#include "msg/message_file.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/oe/oe_PerformanceApi.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "save/data/pouch.h"
#include "save/manager.h"
#include "scene/startup_data.h"
#include "script/field.h"
#include "script/game.h"
#include "snd/battle.h"
#include "snd/data/data.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
#include "snd/fnd/vec3.h"
#include "snd/fx/fx_eq.h"
#include "snd/fx/fx_fft.h"
#include "snd/game.h"
#include "snd/gogo_s.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "ui/hud/hud.h"
#include "wld/cam/listener.h"
#include "wld/cam/manager.h"
#include "ui/hud/items.h"
#include "ui/hud/win_model.h"
#include "ui/manager.h"
#include "wld/base/seq.h"
#include "wld/btl/battle.h"
#include "wld/btl/map/map.h"
#include "wld/btl/mobj/manager.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_caption.h"
#include "wld/chr/color.h"
#include "wld/chr/pera_model.h"
#include "wld/fld/constants.h"
#include "wld/fld/data.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/battle_entries.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/system_event.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/system.h"

namespace gfx {
// FAKE: a helper in src/gfx/grid_light_probe.cpp.
void SetProbeLevelId(GridLightProbe* probes, const char* id);
}  // namespace gfx

namespace wld {
namespace btl {
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_BattleAllocator;
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) void* g_BattleHeap;
}  // namespace btl
}  // namespace wld

namespace pouch {
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> s_GswEventTable;
}  // namespace pouch

namespace wld {
namespace fld {

namespace {
/** No fiber. */
sys::fiber::Fiber* NoFiber() {
    return nullptr;
}
}  // namespace

// FAKE: set by a call, since the game clears the pointer in code as it starts.
sys::fiber::Fiber* g_ExitFiber = NoFiber();

namespace {
// The enemies of the battle that starts. Only StateFieldEncount fills the names and the data; nothing reads them, and
// nothing uses the handles.
const s32 BATTLE_NPC_MAX = 64;
npc::NpcHandle s_BattleNpcHandles[BATTLE_NPC_MAX];
// FAKE: the array's destructor, an empty function that the game has and our compiler does not write.
__attribute__((used)) void s_BattleNpcHandlesDtor() __asm__("__cxx_global_array_dtor");
void s_BattleNpcHandlesDtor() {}
as::ContextHandle s_MajinaiContext;  // the event of the charm's extra coins
s32 s_BattleNpcCount = 0;
const char* s_BattleNpcNames[BATTLE_NPC_MAX];
npc::NpcData* s_BattleNpcData[BATTLE_NPC_MAX];
snd::fnd::Vec3 s_SavedListenerPos;  // where the sounds were heard from before the battle
// Whether Mario stays stopped after the battle (PouchData::battleEntryFlag).
// FAKE: `used`, so that it stays a variable.
s32 s_BattleEncountStop = 0;
bool s_BattleHideParty = false;  // the partner was hidden before the battle
math::Vec3 s_SavedPartyPos;      // and where it was
f32 s_SavedSeVolume = 0.0f;
bool s_HasStolenItem = false;  // an item was stolen in the battle

// The battle stages from the smallest to the largest (pouch::PouchData::batStageSet).
const char* const s_BattleStageNames[4] = {"bti_01", "bti_02", "bti_03", "bti_04"};
}  // namespace

namespace wld {
namespace btl {
namespace unit {
as::ContextHandle RunEvent(const char* name, const char* func, s32 priority);
}  // namespace unit
}  // namespace btl
}  // namespace wld

namespace {

/** The steps of StateEnterField. */
enum EnterFieldStep {
    ENTER_STEP_WAIT_SCRIPTS = 0,  // the scripts of the last map are built; loads the new ones
    ENTER_STEP_COURSE_SOUND = 1,  // only when the course changes, with the next step
    ENTER_STEP_COURSE_TEXTURES = 2,  // releases the last course's textures
    ENTER_STEP_MAP_TEXTURES = 3,
    ENTER_STEP_WAIT_MAP_TEXTURES = 4,
    ENTER_STEP_MODELS = 5,
    ENTER_STEP_WAIT_MODELS = 6,  // then sets the map up
    ENTER_STEP_WAIT_MAP = 7,
    ENTER_STEP_DISPOS = 8,  // enters the characters
    ENTER_STEP_WAIT_DISPOS = 9,
    ENTER_STEP_EFFECTS = 10,
    ENTER_STEP_CAPTURE_FLOOR = 11,
    ENTER_STEP_ENTER_EVENT = 12,  // starts Mario's way in
    ENTER_STEP_LISTENER = 13,
    ENTER_STEP_WAIT_FADE = 14,
    ENTER_STEP_START = 15,  // the sound listeners are on again; the field runs
};

/** The steps of StateExitField. */
enum ExitFieldStep {
    EXIT_STEP_SELECT = 0,  // by the link and where it leads
    EXIT_STEP_WAIT_LINK_IN_COURSE = 1,  // these three when the next map is of the same stage and course
    EXIT_STEP_RELEASE_IN_COURSE = 2,
    EXIT_STEP_WAIT_SCRIPTS_IN_COURSE = 3,
    EXIT_STEP_WAIT_LINK = 4,  // these three when it is not
    EXIT_STEP_RELEASE = 5,
    EXIT_STEP_WAIT_SCRIPTS = 6,
    EXIT_STEP_SAVE = 7,  // the save to the temporary slot, and the real one where the link asks for it
    EXIT_STEP_ENTER_FIELD = 8,
    EXIT_STEP_SKIP = 9,  // nothing goes to the steps from here to RELEASE_AND_STOP, nor to STOP
    EXIT_STEP_CANCEL = 10,
    EXIT_STEP_RELEASE_AND_STOP = 11,
    EXIT_STEP_GOAL = 12,  // the end of a 2D stage
    EXIT_STEP_ENTER_FIELD_2 = 13,
    EXIT_STEP_STOP = 14,
};

/** The steps of StateBattle. */
enum BattleStep {
    BATTLE_STEP_START = 0,
    BATTLE_STEP_WAIT_FADE = 1,
    BATTLE_STEP_STAGE = 2,  // hides the field and sets the stage up
    BATTLE_STEP_WAIT_TEXTURES = 3,
    BATTLE_STEP_INIT = 4,  // hands the encounter to the battle
    BATTLE_STEP_WAIT_READY = 5,
    BATTLE_STEP_BATTLE = 6,
    BATTLE_STEP_WAIT_START = 7,  // comes before BATTLE
    BATTLE_STEP_END = 8,  // half a second after the battle; the enemies get its result
    BATTLE_STEP_WAIT_FIELD = 9,
    BATTLE_STEP_COIN_CHARM = 10,  // the charm's extra coins
    BATTLE_STEP_CLOSE_CURTAIN = 11,  // nothing goes to it
    BATTLE_STEP_END_TO_IDLE = 12,  // for the battles entered without a field
    BATTLE_STEP_BACK = 13,  // to the field, or to the game over
};

/** The steps of StateGameOverForBattle and StateGameOverForField. */
enum GameOverStep {
    GAME_OVER_STEP_START = 0,
    GAME_OVER_STEP_WAIT_SCRIPT = 1,
    GAME_OVER_STEP_END = 2,
};

/** The steps of StateEnterFieldViewer. */
enum ViewerStep {
    VIEWER_STEP_LOAD_SOUND = 0,
    VIEWER_STEP_WAIT_SOUND = 1,
    VIEWER_STEP_START = 2,
};

/** The steps of StateFieldEncount. */
enum EncountStep {
    ENCOUNT_STEP_START = 0,
    ENCOUNT_STEP_BATTLE = 10,
};

}  // namespace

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

/** Loads the field's sounds and starts the map viewer. */
void StateEnterFieldViewer::update() {
    switch (m_Step) {
    case VIEWER_STEP_LOAD_SOUND:
        snd::GroupCtrlPush("field", "field");
        m_Step = VIEWER_STEP_WAIT_SOUND;
        break;
    case VIEWER_STEP_WAIT_SOUND:
        if (snd::IsGroupLoaded()) {
            m_Step = VIEWER_STEP_START;
        }
        break;
    case VIEWER_STEP_START:
        m_Field->setupViewerMap();
        m_Field->m_StateManager->change(STATE_IDLE);
        break;
    }
}

/** The game over after a battle: runs the script, ends the battle and stops all sounds. */
void StateGameOverForBattle::update() {
    switch (m_Step) {
    case GAME_OVER_STEP_START:
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_BTL;
        as::g_Manager->stopScripts(false);
        g_Manager->m_SystemEvent->run("void player_gameover_battle()");
        break;
    case GAME_OVER_STEP_WAIT_SCRIPT:
        if (m_Field->m_SystemEvent->isRunning()) {
            return;
        }
        EndBattle();
        g_Manager->m_InBattle = false;
        g_Manager->m_NpcManager->m_BattleEntries.clear();
        g_IsInBattle = false;
        snd::bgm::Stop(0.0f);
        snd::envbgm::Stop(0.0f);
        snd::env::Stop(0.0f, false);
        snd::wind::Stop(0.0f);
        snd::se::StopAll(snd::Fade(0.0f));
        snd::slot::SetVolume("BGM", 1.0f, 0.0f);
        snd::slot::SetVolumeExEx("BGM", 1.0f, 0.0f);
        break;
    case GAME_OVER_STEP_END:
        m_Field->m_SystemEvent->m_Entries.clear();
        m_Field->m_GameOverEnd = true;
        return;
    default:
        return;
    }
    m_Step++;
}

/** Starts the system event script `name`. */
static inline void RunSystemEvent(SystemEvent* event, const char* name) {
    event->run(name);
}

/** The game over in the field: stops Mario and runs the script. If he has HP again after it, the game goes on. */
void StateGameOverForField::update() {
    player::Player* mario = player::GetMario();
    switch (m_Step) {
    case GAME_OVER_STEP_START: {
        player::Player* p = player::GetMario();
        p->m_StopWait->requestStop(p, "gameover", as::ContextHandle(), true, true, 100, true, true,
                                   true, true);
        RunSystemEvent(g_Manager->m_SystemEvent.get(), player::GetMario()->m_GameOverFunc.c_str());
        break;
    }
    case GAME_OVER_STEP_WAIT_SCRIPT:
        if (m_Field->m_SystemEvent->isRunning()) {
            return;
        }
        if (mario->m_DisableGameOver || mario->m_SystemCtrl->type == player::SYSTEM_CTRL_DAMAGE ||
            ((pouch::g_PouchData->hp > 0 ||
              (mario->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) == 0) &&
             !mario->m_GameOver)) {
            m_Field->m_StateManager->change(STATE_FIELD_MAIN);
            return;
        }
        snd::bgm::Stop(0.0f);
        snd::envbgm::Stop(0.0f);
        snd::env::Stop(0.0f, false);
        snd::wind::Stop(0.0f);
        snd::se::StopAll(snd::Fade(0.0f));
        break;
    case GAME_OVER_STEP_END:
        m_Field->m_SystemEvent->m_Entries.clear();
        m_Field->m_GameOverEnd = true;
        return;
    default:
        return;
    }
    m_Step++;
}

/** Keeps the effects of a category loaded, in the first free place. */
static inline void LoadResidentEffect(const char* category) {
    if (category == nullptr || category[0] == '\0') {
        return;
    }
    eft::ResourceManager* eftRes = eft::g_Manager->m_Resources;
    for (s32 i = 0; i < eft::ResourceManager::RESIDENT_MAX; i++) {
        if (eftRes->m_ResidentIndices[i] < 0) {
            eft::DataTable* data = eftRes->m_Manager->m_DataTable;
            s32 index = -1;
            const char* const* categories = static_cast<const char* const*>(data->m_Categories);
            for (u32 j = 0; static_cast<s32>(j) < static_cast<s32>(data->m_CategoryCount); j++) {
                if (std::strcmp(categories[j], category) == 0) {
                    index = j;
                    break;
                }
            }
            if (index >= 0) {
                eft::Resource* resource = eftRes->find(index);
                if (resource == nullptr || resource->m_IsReleasable) {
                    eftRes->m_ResidentIndices[i] = index;
                    eftRes->load(category);
                }
            }
            break;
        }
    }
}

/** Whether all textures are loaded. */
static inline bool IsAllLoaded(const std::vector<gfx::TextureLibrary::Entry>& entries) {
    return std::all_of(entries.begin(), entries.end(),
                       [](const gfx::TextureLibrary::Entry& entry) { return entry.m_IsLoaded; });
}

/** Whether all message files are loaded. */
static inline bool IsAllReady(const std::vector<msg::MessageFile*>& messages) {
    return std::all_of(messages.begin(), messages.end(),
                       [](msg::MessageFile* file) { return file->isFlag(fs::File::FLAG_READY); });
}

/** Whether the exit's fiber is the running one. */
static inline bool IsExitFiberAlive() {
    sys::fiber::Fiber* wanted = g_ExitFiber;
    if (wanted == nullptr) {
        return false;
    }
    const sys::fiber::FiberList& fibers = sys::fiber::g_Manager->m_Fibers;
    return std::find_if(fibers.begin(), fibers.end(), [&](const std::unique_ptr<sys::fiber::Fiber>& fiber) {
               return wanted == fiber.get();
           }) != fibers.end();
}

/** Stops the state's listener from following the view. */
static inline void DisableListener(cam::MainCamera* camera) {
    camera->m_Listener.m_Disable = true;
    camera->m_Listener.m_SmoothMove = false;
}

/** Loads the common textures named like the model up to its '_', if that file exists. */
static inline bool LoadModelTextures(StateEnterField* state, const char* model) {
    s32 missing = 1;
    {
        std::string name(model);
        size_t pos = name.find('_');
        if (pos != std::string::npos) {
            name.erase(pos);
            bool exists;
            {
                char path[128];
                std::snprintf(path, sizeof(path), "contents:/graphics/textures/common/%s.bntx", name.c_str());
                exists = fs::g_Manager->exists(path);
                if (exists) {
                    gfx::g_Manager->m_TextureLibrary->loadMap(0, path);
                }
            }
            if (exists) {
                state->m_Step = ENTER_STEP_WAIT_MAP_TEXTURES;
                missing = 0;
            }
        }
    }
    // FAKE: keeps the result a number; it would become a bool.
    FAKE_VALUE(missing);
    return missing == 0;
}

/** Loads the map step by step and lets the player in. */
void StateEnterField::update() {
    switch (m_Step) {
    case ENTER_STEP_WAIT_SCRIPTS: {
        as::Manager* scripts = as::g_Manager;
        scripts->m_ScriptMutex.Lock();
        for (as::Script* s = scripts->m_Scripts; s != nullptr; s = s->m_Next) {
            if (s->m_BuildState < 1) {
                scripts->m_ScriptMutex.Unlock();
                return;
            }
        }
        scripts->m_ScriptMutex.Unlock();
        if (!snd::IsGroupLoaded()) {
            return;
        }
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return;
        }
        if (!as::g_Manager->m_ThreadBuild) {
            if (as::g_Manager->m_Building) {
                return;
            }
            as::g_Manager->m_ThreadBuild = true;
        }
        as::g_Manager->m_CompileTime = 0;
        as::g_Manager->m_BindTime = 0;
        snd::HoldListener();
        m_Field->loadScripts();
        if (pouch::g_PouchData->titleSeq != 1) {
            fade::g_Manager->startNowLoading(80.0f);
        }
        if (!pouch::g_Switch->getGswf("GSWF_LAS_EVT_MINNANOKOE")) {
            pouch::GswEvent event;
            if (std::strcmp(pouch::g_PouchData->courseName.c_str(), snd::g_GogoS->m_DisposName.c_str()) != 0) {
                if (!(event.CompareSE(as::string("STG0_02")) &&
                      std::strcmp(pouch::g_PouchData->courseName.c_str(), "muj") == 0)) {
                    snd::GroupCtrlPop("course");
                    m_Step = ENTER_STEP_COURSE_SOUND;
                    return;
                }
            }
        }
        m_Step = ENTER_STEP_MAP_TEXTURES;
        return;
    }
    case ENTER_STEP_COURSE_SOUND: {
        if (!snd::IsGroupLoaded()) {
            return;
        }
        // FAKE: CompareNo works on the global pouch and never reads its object; the game passes none.
        const pouch::GswEvent* event;
        if (event->CompareNo(as::string("STG0_02").c_str()) + 1U < 2 &&
            std::strcmp(pouch::g_PouchData->courseName.c_str(), "muj") == 0) {
            m_Step = ENTER_STEP_COURSE_TEXTURES;
            return;
        }
        snd::GroupCtrlPush("course", pouch::g_PouchData->courseName.c_str());
        snd::GogoS* gogo = snd::g_GogoS;
        const char* course = pouch::g_PouchData->courseName.c_str();
        gogo->m_DisposName = course;
        m_Step = ENTER_STEP_COURSE_TEXTURES;
        return;
    }
    case ENTER_STEP_COURSE_TEXTURES: {
        if (!snd::IsGroupLoaded()) {
            return;
        }
        gfx::TextureLibrary* texLib = gfx::g_Manager->m_TextureLibrary;
        for (gfx::TextureLibrary::Entry& entry : texLib->m_MapEntries) {
            entry.m_File->m_Manager->release(entry.m_File);
        }
        texLib->m_MapEntries.clear();
        m_Step = ENTER_STEP_MAP_TEXTURES;
    }
    // fallthrough
    case ENTER_STEP_MAP_TEXTURES: {
        fs::ElfFile* mapIds = g_Wld->m_MapIdData.getAs<res::ResElf>()->m_File;
        const char* mapName = pouch::g_PouchData->mapName.c_str();
        const gmap::MapData* data = static_cast<const gmap::MapData*>(
            mapIds->getSymbol("wld::fld::data::s_data"));
        while (data != nullptr && data->m_Name != nullptr) {
            if (std::strcmp(data->m_Name, mapName) == 0) {
                if (LoadModelTextures(this, data->m_ModelName)) {
                    return;
                }
                break;
            }
            data++;
        }
        char path[128];
        std::snprintf(path, sizeof(path), "contents:/graphics/textures/common/%s.bntx",
                      pouch::g_PouchData->courseName.c_str());
        gfx::g_Manager->m_TextureLibrary->loadMap(0, path);
        m_Step = ENTER_STEP_WAIT_MAP_TEXTURES;
    }
    // fallthrough
    case ENTER_STEP_WAIT_MAP_TEXTURES: {
        if (!IsAllLoaded(gfx::g_Manager->m_TextureLibrary->m_MapEntries)) {
            return;
        }
        m_Step = ENTER_STEP_MODELS;
    }
    // fallthrough
    case ENTER_STEP_MODELS: {
        m_Field->loadModels();
        snd::GroupCtrlPush("field", pouch::g_PouchData->mapName.c_str());
        const gmap::MapData* groupData = gmap::FindMapData(g_Manager->m_MapData->m_MapId, "");
        if (groupData != nullptr) {
            LoadResidentEffect(groupData->m_CourseId);
            LoadResidentEffect(groupData->m_EffectGroup);
        }
        const char* courseId = g_Manager->m_MapData->m_CourseId;
        const char* texBase = g_Manager->m_MapData->m_ModelName;
        {
            std::map<std::string, std::string> jonMap = {
                {"jon_01", "jon_00"},
                {"jon_02", "jon_00"},
                {"jon_03", "jon_00"},
                {"jon_04", "jon_00"},
                {"jon_05", "jon_00"},
            };
            auto it = jonMap.find(texBase);
            if (it != jonMap.end()) {
                texBase = it->second.c_str();
            }
            char path[128];
            std::snprintf(path, sizeof(path), "contents:/graphics/textures/dispos/%s.bntx", texBase);
            gfx::g_Manager->m_TextureLibrary->loadDispos(4, path);
            std::snprintf(path, sizeof(path), "contents:/graphics/textures/dispos/%s.detail.bntx", texBase);
            gfx::g_Manager->m_TextureLibrary->loadDispos(5, path);
            if (std::strcmp(g_Manager->m_MapData->m_MapId, "las_06") == 0) {
                std::snprintf(path, sizeof(path), "contents:/graphics/textures/dispos/%s.bntx", g_Manager->m_MapData->m_MapId);
                gfx::g_Manager->m_TextureLibrary->loadDispos(4, path);
                std::snprintf(path, sizeof(path), "contents:/graphics/textures/dispos/%s.detail.bntx", g_Manager->m_MapData->m_MapId);
                gfx::g_Manager->m_TextureLibrary->loadDispos(5, path);
            }
            std::snprintf(path, sizeof(path), "contents:/graphics/textures/dispos/%s_btl.bntx", courseId);
            gfx::g_Manager->m_TextureLibrary->loadDispos(6, path);
            std::snprintf(path, sizeof(path), "contents:/graphics/textures/dispos/%s_btl.detail.bntx",
                          courseId);
            gfx::g_Manager->m_TextureLibrary->loadDispos(7, path);
        }
        m_Step = ENTER_STEP_WAIT_MODELS;
        return;
    }
    case ENTER_STEP_WAIT_MODELS: {
        for (::wld::res::Res& res : ::wld::res::g_ResManager->m_Lists[::wld::res::RES_CATEGORY_MAP_SCRIPT]) {
            if (!res.isLoaded()) {
                return;
            }
        }
        for (::wld::res::Res& res : ::wld::res::g_ResManager->m_Lists[::wld::res::RES_CATEGORY_MAP]) {
            if (!res.isLoaded()) {
                return;
            }
        }
        if (!snd::IsGroupLoaded()) {
            return;
        }
        if (!IsAllReady(msg::g_Manager->m_SlotFiles)) {
            return;
        }
        if (!IsAllLoaded(gfx::g_Manager->m_TextureLibrary->m_DisposEntries)) {
            return;
        }
        if (as::g_Manager->m_ThreadBuild) {
            if (as::g_Manager->m_Building) {
                return;
            }
            as::g_Manager->m_ThreadBuild = false;
        }
        snd::EnterField();
        m_Field->setupMap();
        m_Step = ENTER_STEP_WAIT_MAP;
        return;
    }
    case ENTER_STEP_WAIT_MAP:
        if (m_Field->isMapLoading()) {
            return;
        }
        m_Step = ENTER_STEP_DISPOS;
        // fallthrough
    case ENTER_STEP_DISPOS:
        sys::SetSystemFlag(sys::SYSTEM_FLAG_BERO, true);
        m_Field->disposMap();
        m_Step = ENTER_STEP_WAIT_DISPOS;
        // fallthrough
    case ENTER_STEP_WAIT_DISPOS: {
        fld::Manager* fldMgr = g_Wld->m_FldManager;
        for (chr::Chr& c : fldMgr->m_MobjManager->m_ChrList) {
            if (!c.m_StateReady) {
                return;
            }
        }
        for (chr::Chr& c : fldMgr->m_NpcManager->m_ChrList) {
            if (!c.m_StateReady) {
                return;
            }
        }
        for (chr::Chr& c : fldMgr->m_ItemManager->m_ChrList) {
            if (!c.m_StateReady) {
                return;
            }
        }
        if (IsExitFiberAlive()) {
            return;
        }
        if (!eft::g_Manager->m_Resources->m_Pending.empty()) {
            return;
        }
        m_Step = ENTER_STEP_EFFECTS;
    }
    // fallthrough
    case ENTER_STEP_EFFECTS: {
        if (g_Manager->m_EffectElf != nullptr) {
            g_Manager->disposEffects(g_Manager->m_EffectElf->m_File);
        }
        if (pouch::g_PouchData->titleSeq != 1) {
            fade::Manager* fades = fade::g_Manager;
            if (fades->m_NowLoading != nullptr) {
                sys::proc::g_Manager->release(fades->m_NowLoading);
            }
            fades->m_NowLoading = nullptr;
        }
        {
            gfx::Manager* graphics = gfx::g_Manager;
            gfx::SceneDrawEvent ev;
            graphics->m_Renderer->sendEvent(gfx::Renderer::EVENT_END_FILTERS, &ev);
        }
        nn::oe::SetCpuBoostMode(nn::oe::CpuBoostMode_Normal);
        gfx::g_Manager->startup();
        if (gfx::CaptureFloor* floor = gfx::g_Manager->m_Renderer->find<gfx::CaptureFloor>("CaptureFloor")) {
            floor->findFloorMobjs();
        }
        m_Step = ENTER_STEP_CAPTURE_FLOOR;
    }
    // fallthrough
    case ENTER_STEP_CAPTURE_FLOOR: {
        if (gfx::CaptureFloor* floor = gfx::g_Manager->m_Renderer->find<gfx::CaptureFloor>("CaptureFloor")) {
            if (floor->m_State != 0) {
                return;
            }
            floor->initializeTextures();
        }
        m_Step = ENTER_STEP_ENTER_EVENT;
    }
    // fallthrough
    case ENTER_STEP_ENTER_EVENT:
        if (!ui::hud::winModelIsLoaded()) {
            return;
        }
        snd::g_GogoS->PrepareField();
        g_Manager->m_MaplinkManager->enterEvent();
        m_Wait = 8.0f;
        m_Step = ENTER_STEP_LISTENER;
        return;
    case ENTER_STEP_LISTENER: {
        if (!snd::IsGroupLoaded()) {
            return;
        }
        for (s32 i = 0; i <= g_Wld->m_CamManager->m_Level; i++) {
            DisableListener(g_Wld->m_CamManager->m_States[i]);
            cam::SetListenerPos(g_Wld, i, 0.0f, -100000.0f, 0.0f);
        }
        snd::HoldListener();
        m_Step = ENTER_STEP_WAIT_FADE;
    }
    // fallthrough
    case ENTER_STEP_WAIT_FADE: {
        if ((fade::g_Manager->m_Fades[0] != nullptr && fade::g_Manager->m_Fades[0]->m_Type != fade::FADE_TYPE_IN) ||
            (fade::g_Manager->m_Fades[1] != nullptr && fade::g_Manager->m_Fades[1]->m_Type != fade::FADE_TYPE_IN) ||
            (fade::g_Manager->m_Fades[3] != nullptr && fade::g_Manager->m_Fades[3]->m_Type != fade::FADE_TYPE_IN) ||
            (fade::g_Manager->m_Fades[4] != nullptr && fade::g_Manager->m_Fades[4]->m_Type != fade::FADE_TYPE_IN) ||
            (fade::g_Manager->m_Fades[5] != nullptr && fade::g_Manager->m_Fades[5]->m_Type != fade::FADE_TYPE_IN)) {
            f32& wait = m_Wait;
            wait -= 1.0f;
            if (wait > 0.0f) {
                return;
            }
        }
        for (npc::Npc*& npc : g_Manager->m_NpcManager->getNpcList()) {
            npc->m_ModelDir = npc->m_Dir;
            npc->applyDir(true, false);
        }
        m_Wait = 2.0f;
        m_Step = ENTER_STEP_START;
        return;
    }
    case ENTER_STEP_START: {
        f32& wait = m_Wait;
        if (wait > 0.0f) {
            wait -= 1.0f;
            return;
        }
        for (s32 i = 0; i <= g_Wld->m_CamManager->m_Level; i++) {
            g_Wld->m_CamManager->m_States[i]->m_Listener.m_Disable = false;
        }
        snd::ResumeListener();
        ::wld::res::g_ResManager->unloadCategory(::wld::res::RES_CATEGORY_MAP_CACHE, false);
        m_Field->m_StateManager->change(STATE_FIELD_MAIN);
        fs::g_Manager->autoPreLoad();
        return;
    }
    default:
        return;
    }
}

namespace {

// The link asks for a real save (its option), with the "saving" mark on the screen.
bool s_SaveEffectOption = false;

}  // namespace

/** Leaves the map step by step: the exit's script, the fade, and the next map. */
void StateExitField::update() {
    switch (m_Step) {
    case EXIT_STEP_ENTER_FIELD:
    case EXIT_STEP_ENTER_FIELD_2:
        m_Field->m_StateManager->change(STATE_ENTER_FIELD);
        break;
    case EXIT_STEP_SELECT: {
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
            const char* stage = pouch::g_PouchData->stageName.c_str();
            const char* course = pouch::g_PouchData->courseName.c_str();
            m_Step = EXIT_STEP_WAIT_LINK;
            if (data->m_StageId != nullptr && data->m_CourseId != nullptr &&
                strcmp(data->m_StageId, stage) == 0 &&
                strcmp(data->m_CourseId, course) == 0) {
                m_Step = EXIT_STEP_WAIT_LINK_IN_COURSE;
            } else {
                m_Step = EXIT_STEP_WAIT_LINK;
            }
            break;
        }
        case maplink::LINK_TYPE_GOAL:
            m_Step = EXIT_STEP_GOAL;
            break;
        default:
            break;
        }
        break;
    }
    case EXIT_STEP_WAIT_LINK_IN_COURSE: {
        s32 linkStep = g_Manager->m_MaplinkManager->m_Step;
        if (linkStep == maplink::Manager::STEP_CANCEL_END) {
            m_Field->changeState(STATE_FIELD_MAIN);
        } else if (linkStep == maplink::Manager::STEP_IDLE || linkStep == maplink::Manager::STEP_EXIT_END) {
            {
                gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
                gfx::SceneDrawEvent ev;
                renderer->sendEvent(gfx::Renderer::EVENT_BEGIN_FILTERS, &ev);
            }
            m_Step = EXIT_STEP_RELEASE_IN_COURSE;
        }
        break;
    }
    case EXIT_STEP_RELEASE_IN_COURSE: {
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
        if (maplink::LinkNode* exitLink = g_Manager->m_MaplinkManager->getExitLink()) {
            const char* next = exitLink->nextMapOrNull();
            pouch::PouchData* pouch = pouch::g_PouchData;
            if (strcmp(next, "gor_01") != 0 && strcmp(pouch->mapName.c_str(), "gor_01") != 0) {
                pouch->badgeShopWork.badgeTableFlag |= 1;
            }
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
        m_Step = EXIT_STEP_WAIT_SCRIPTS_IN_COURSE;
        break;
    }
    case EXIT_STEP_WAIT_SCRIPTS_IN_COURSE:
    case EXIT_STEP_WAIT_SCRIPTS: {
        if (as::g_Manager->m_ThreadBuild) {
            if (as::g_Manager->m_Building) {
                return;
            }
            as::g_Manager->m_ThreadBuild = false;
        }
        // FAKE: CompareNo works on the global pouch and never reads its object; the game passes none.
        const pouch::GswEvent* event;
        if (event->CompareNo(as::string("STG8_15").c_str()) == 0 &&
            pouch::g_Switch->getGswf("GSWF_LAS_29_FIRST")) {
            m_Field->changeState(STATE_ENTER_FIELD);
            return;
        }
        m_Step = EXIT_STEP_SAVE;
        break;
    }
    case EXIT_STEP_WAIT_LINK: {
        s32 linkStep = g_Manager->m_MaplinkManager->m_Step;
        if (linkStep == maplink::Manager::STEP_IDLE || linkStep == maplink::Manager::STEP_EXIT_END ||
            linkStep == maplink::Manager::STEP_CANCEL_END) {
            {
                gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
                gfx::SceneDrawEvent ev;
                renderer->sendEvent(gfx::Renderer::EVENT_BEGIN_FILTERS, &ev);
            }
            m_Step = EXIT_STEP_RELEASE;
        }
        break;
    }
    case EXIT_STEP_RELEASE: {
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
        maplink::LinkNode* nextLink = g_Manager->m_MaplinkManager->getExitLink();
        if (nextLink != nullptr) {
            const gmap::MapData* data =
                gmap::FindMapData(nextLink->nextMapOrNull(), g_Manager->m_MapData->m_Group);
            bool changed = strcmp(data->m_StageId, pouch::g_PouchData->stageName.c_str()) != 0;
            g_Manager->releaseMapModels(changed);
        }
        g_Manager->clearNpcGroups();
        if (maplink::LinkNode* exitLink = g_Manager->m_MaplinkManager->getExitLink()) {
            const char* next = exitLink->nextMapOrNull();
            pouch::PouchData* pouch = pouch::g_PouchData;
            if (strcmp(next, "gor_01") != 0 && strcmp(pouch->mapName.c_str(), "gor_01") != 0) {
                pouch->badgeShopWork.badgeTableFlag |= 1;
            }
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
        m_Step = EXIT_STEP_WAIT_SCRIPTS;
        break;
    }
    case EXIT_STEP_SAVE: {
        g_ExitFiber = sys::fiber::g_Manager->create([](sys::fiber::Fiber*) {
            save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_TEMP, nullptr);
            if (!s_SaveEffectOption) {
                return;
            }
            // Timed by the first timer, which has the real time.
            s64 startTick = sys::time::g_TimeManager->m_Timers[0].m_TotalTicks;
            ui::hud::Manager* manager = ui::g_Manager;
            ui::hud::SaveEffect* current = manager->m_SaveEffect;
            if (current != nullptr) {
                current->m_Destroy = true;
            }
            auto startSaveEffect = [](ui::hud::Manager* manager) {
                ui::hud::SaveEffect* effect = new ui::hud::SaveEffect(manager, false);
                manager->m_Items.push_back(*effect);
                manager->m_SaveEffect = effect;
                effect->m_Pos = math::Vec2(0.0f, 0.0f);
                if (effect->m_Prepared && effect->m_Layer.m_Model != nullptr) {
                    effect->m_Layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 100.0f)._v;
                }
            };
            startSaveEffect(manager);
            for (s32 i = 0; i < 4; i++) {
                nn::os::SwitchToFiber(nullptr);
            }
            save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_CURRENT, nullptr);
            while (!save::g_Manager->m_Storage->m_Tasks->isIdle()) {
                nn::os::SwitchToFiber(nullptr);
            }
            // At least two seconds (and a bit) of the effect.
            for (;;) {
                s64 elapsed = nn::os::ConvertToTimeSpan(
                                  nn::os::Tick(sys::time::g_TimeManager->m_Timers[0].m_TotalTicks - startTick))
                                  .GetNanoSeconds();
                if (elapsed > 2000999999) {
                    break;
                }
                nn::os::SwitchToFiber(nullptr);
            }
            manager = ui::g_Manager;
            ui::hud::SaveEffect* effect = manager->m_SaveEffect;
            if (effect == nullptr) {
                startSaveEffect(manager);
                effect = manager->m_SaveEffect;
            }
            effect->m_EndRequested = true;
            manager->m_SaveEffect = nullptr;
        });
        m_Step = EXIT_STEP_ENTER_FIELD;
        break;
    }
    case EXIT_STEP_SKIP:
        m_Step = EXIT_STEP_ENTER_FIELD_2;
        break;
    case EXIT_STEP_CANCEL:
        m_Field->m_StateManager->change(STATE_FIELD_MAIN);
        break;
    case EXIT_STEP_RELEASE_AND_STOP: {
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        if (fade != nullptr && !fade->isEnd()) {
            return;
        }
        g_Manager->releaseMap();
        m_Field->m_StateManager->change(STATE_EXIT);
        break;
    }
    case EXIT_STEP_STOP:
        m_Field->m_StateManager->change(STATE_EXIT);
        break;
    case EXIT_STEP_GOAL: {
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        // Kept (possibly original): __builtin_expect: the change of state below is the rare case.
        if (fade != nullptr && __builtin_expect(!fade->isEnd(), 1)) {
            return;
        }
        s32 linkStep = g_Manager->m_MaplinkManager->m_Step;
        if (linkStep == maplink::Manager::STEP_IDLE || linkStep == maplink::Manager::STEP_EXIT_END ||
            linkStep == maplink::Manager::STEP_CANCEL_END) {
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

/** Whether the menu may open: no window is opening. */
static inline bool canOpenFieldMenu() {
    if ((ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN) != 0) {
        return true;
    }
    if (ui::hud::g_WinWork.openStep != 0 && ui::hud::g_WinWork.openStep < 200) {
        return false;
    }
    if (ui::hud::g_WinWork.openRequested) {
        return false;
    }
    return true;
}

/** The hint button alone, and not turned off. */
static bool IsHintButton(player::Player& player) {
    return (player.m_Key.keys.trigger & player::KEYS_MENU_ALONE) == player::KEY_PARTY_HINT &&
           (player.m_Key.disabled & player::KEY_PARTY_HINT) == 0;
}

/** The field runs: watches for the game over, the menu, a battle and the exit of the map. */
void StateFieldMain::update() {
    player::Player* player = player::g_Manager->find("mario");
    if (!player->m_DisableGameOver && player->m_SystemCtrl->type != player::SYSTEM_CTRL_DAMAGE) {
        if ((pouch::g_PouchData->hp <= 0 &&
             (player->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0) ||
            player->m_GameOver) {
            player->m_StyleFlags &= ~chr::STYLE_BLINK;
            player->m_HouseOut = true;
            player->m_Blink.mode = player::BLINK_MODE_END;
            player->m_Blink.timer = 0;
            player->m_Blink.enabled = false;
            player->m_Blink.frame = 0;
            player->m_Blink.interval = 0;
            player->m_Blink.period = 0;
            m_Field->m_StateManager->change(STATE_GAME_OVER_FOR_FIELD);
            return;
        }
    }
    s32 step = g_Manager->m_MaplinkManager->m_Step;
    Manager* field = m_Field;
    if (step == maplink::Manager::STEP_EXIT_START) {
        field->m_StateManager->change(STATE_EXIT_FIELD);
        return;
    }
    if (pouch::g_PouchData->hp >= 1 &&
        (field->m_BattleStarting || !field->m_NpcManager->m_BattleEntries.empty())) {
        field->m_BattleStarting = true;
        m_Field->m_StateManager->change(STATE_FIELD_ENCOUNT);
        player::Player* mario = g_Manager->m_PlayerManager->find("mario");
        mario->m_StatusFlags &= ~(chr::STATUS_AIRBORNE | player::STATUS_JUMP_STARTED);
        const char* name = mario->m_Style->m_JumpDataName;
        const chr::JumpData* data = static_cast<const chr::JumpData*>(
            g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
        if (data != nullptr) {
            for (; data->name != nullptr; data++) {
                if (std::strcmp(data->name, name) == 0) {
                    break;
                }
            }
            if (data->name == nullptr) {
                data = nullptr;
            }
        }
        mario->m_Jump.data = data;
        return;
    }
    if (player->m_Koopa2D || player->m_MinigameMode) {
        return;
    }
    if (player->m_ForcePartyHint) {
        party::StartHintCommand();
        return;
    }
    if (player->isEnableCallPartyHint() && IsHintButton(*player)) {
        party::StartHintCommand();
        return;
    }
    if (player->isStartPartyAbility()) {
        g_Manager->m_PartyManager->checkCancelAction();
        return;
    }
    if (player->isEnableQuickMenu() && canOpenFieldMenu()) {
        ui::g_Manager->m_PartySelect->open();
        return;
    }
    if (player->isEnableMenu() && canOpenFieldMenu()) {
        ui::hud::Incoming* incoming = ui::g_Manager->m_MailNotice;
        // While the notice of a new mail opens or shows, the menu opens at that mail.
        std::string item =
            (incoming->m_State & ~1) == ui::hud::INCOMING_STATE_OPENING ? incoming->m_Items[0].m_Id : std::string("");
        if (!item.empty()) {
            // FAKE: an as::string is a std::string with the script's own constructors.
            ui::g_Manager->openItemMenu(reinterpret_cast<const as::string&>(item));
        } else {
            ui::g_Manager->openMenu(0);
        }
        return;
    }
    if (player->isEnableShortcut1()) {
        ui::g_Manager->openPartyMenu();
        return;
    }
    if (player->isEnableShortcut2() && canOpenFieldMenu()) {
        ui::g_Manager->openItemMenu();
        return;
    }
    if (player->isEnableShortcut3() && canOpenFieldMenu()) {
        ui::g_Manager->openBadgeMenu();
        return;
    }
    if (player->isEnableShortcut4() && canOpenFieldMenu()) {
        ui::g_Manager->openJournalMenu();
        return;
    }
    if (player->isEnableStatusShow()) {
        ui::hud::g_StatusWork.checkClosed = true;
        return;
    }
    if (!player->m_NoActCheck && player->m_SystemCtrl->type == player::SYSTEM_CTRL_NONE) {
        player->canAct();
    }
}

/** A battle starts: stops Mario, puts its enemies in their Encount state and changes to the battle's music. */
void StateFieldEncount::update() {
    switch (m_Step) {
    case ENCOUNT_STEP_START: {
        m_Field->m_PlayerManager->encountStop(true, "mario");
        m_Step = ENCOUNT_STEP_BATTLE;

        npc::Manager* npcMgr = m_Field->m_NpcManager;
        s32 count = npc::GetBattleEntryNum(npcMgr);
        s_BattleNpcCount = count < BATTLE_NPC_MAX ? count : BATTLE_NPC_MAX;
        for (s32 i = 0; i < s_BattleNpcCount; i++) {
            npc::Npc* npc = static_cast<npc::Npc*>(npc::GetBattleEntry(npcMgr, i).get());
            s_BattleNpcNames[i] = npc->m_BattleSetId.c_str();
            s_BattleNpcData[i] = npc->m_Data;
        }

        npc::ChangeStateBattleEntries(npcMgr, npc::NPC_STATE_ENCOUNT);

        f32 fadeIn = snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f;
        f32 fadeInSe = snd::data::GetDefineData("SND_FADE_BATTLE_IN_SE")->value.f;

        if (s_BattleNpcCount != 0) {
            npc::Npc* encountNpc = static_cast<npc::Npc*>(pouch::g_PouchData->encount.entry.handle.get());

            // Where the music starts: 0 as usual, 1 for Mario's first strike, 2 for the enemy's or one of Mario's on spikes.
            s32 start = 0;
            switch (npcMgr->m_BattleEncountType) {
            case btl::ENCOUNTTYPE_STAMP:
            case btl::ENCOUNTTYPE_KURURIN_STAMP:
            case btl::ENCOUNTTYPE_JYABARA_STAMP:
            case btl::ENCOUNTTYPE_HAMMER:
            case btl::ENCOUNTTYPE_KAITEN_HAMMER:
            case btl::ENCOUNTTYPE_ULTRA_HAMMER:
            case btl::ENCOUNTTYPE_KOURA:
            case btl::ENCOUNTTYPE_BOMB:
                start = 1;
                break;
            case btl::ENCOUNTTYPE_HAMMER_TOGE:
            case btl::ENCOUNTTYPE_KAITEN_HAMMER_TOGE:
            case btl::ENCOUNTTYPE_ULTRA_HAMMER_TOGE:
            case btl::ENCOUNTTYPE_BOMB_TOGE:
            case btl::ENCOUNTTYPE_STAMP_TOGE:
            case btl::ENCOUNTTYPE_MONSTER_ATTACK:
                start = 2;
                break;
            }

            btl::g_BattleWork->m_ContinueFieldBGM = false;
            btl::g_BattleWork->m_ContinueFieldEnv = false;

            // FAKE: CompareNo works on the global pouch and never reads its object; the game passes none.
            const pouch::GswEvent* event;
            if (static_cast<u32>(event->CompareNo(as::string("STG2_23").c_str())) < 2 &&
                event->CompareNo(as::string("STG2_24").c_str()) == -1) {
                btl::g_BattleWork->m_ContinueFieldBGM = true;
                snd::Battle::EnterBattle(snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f);
                btl::g_BattleWork->m_ContinueFieldEnv = true;
                snd::g_GogoS->SetVolumeForCrossFade(0, 0.0f, snd::data::GetDefineData("SND_FADE_NORMAL")->value.f);
                snd::g_GogoS->SetVolumeForCrossFade(1, 1.0f, snd::data::GetDefineData("SND_FADE_NORMAL")->value.f);
            } else {
                u32 hash = snd::fnd::CalcCrc32("STG9_00", 0);
                s32 stg9 = *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted,
                                                                pouch::s_GswEventTable.m_Count, hash, "STG9_00", 0))
                                ->m_Data -
                           1;
                if (event->get_no() == stg9) {
                    btl::g_BattleWork->m_ContinueFieldBGM = true;
                    snd::Battle::EnterBattle(snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f);
                } else {
                    const char* bgm = encountNpc->m_BattleSetData.m_Bgm;
                    if (bgm == nullptr || *bgm == '\0') {
                        snd::bgm::Pause(fadeIn);
                        snd::g_Battle->Play("BGM_ZAKO_BATTLE1", start);
                        snd::Battle::EnterBattle(0.0f);
                    } else {
                        const snd::BattleData* data = snd::data::GetBattleData(bgm);
                        if (data != nullptr && data->continueFieldBgm != 0) {
                            btl::g_BattleWork->m_ContinueFieldBGM = true;
                            snd::Battle::EnterBattle(snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f);
                            f32 volume = snd::data::GetDefineData("SND_VOLUME_BATTLE_LAS")->value.f;
                            f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_IN_LAS")->value.f;
                            snd::slot::SetVolumeExEx("BGM", volume, fade);
                            btl::g_BattleWork->m_ContinueFieldEnv = true;
                        } else {
                            snd::bgm::Pause(fadeIn);
                            snd::g_Battle->Play(encountNpc->m_BattleSetData.m_Bgm, start);
                            snd::Battle::EnterBattle(0.0f);
                        }
                    }
                }
            }
        }
        snd::envbgm::Mute(fadeIn);
        snd::env::Stop(fadeInSe, false);
        snd::wind::Stop(fadeInSe);
        snd::PauseFieldSE(fadeInSe);
        s_SavedListenerPos =
            snd::g_Manager->GetListenerHandle(-1).Get<snd::Listener>()->GetPos();
        return;
    }
    case ENCOUNT_STEP_BATTLE: {
        npc::Manager* npcMgr = m_Field->m_NpcManager;
        pouch::PouchData* pouchData = pouch::g_PouchData;
        pouchData->encount.entry.type = 0;
        pouchData->encount.entry.attackMode = 0;
        pouchData->encount.entry.flag = 0;
        pouchData->encount.entry.type = npcMgr->m_BattleEncountType;
        pouchData->encount.entry.attackMode = npcMgr->m_BattleAttackMode;
        pouchData->encount.entry.flag = npcMgr->m_BattleAttackFlag;
        m_Field->changeState(STATE_BATTLE);
        return;
    }
    }
}

/** The field's music levels saved by snd::Battle::EnterBattle, restored over `fade`. */
static inline void RestoreBattleSound(f32 fade) {
    snd::Battle* battle = snd::g_Battle;
    snd::slot::SetVolume("BGM", battle->m_SavedBgmVolume, fade);
    snd::g_GogoS
        ->SetMonoBgmEffectParam(battle->m_SavedMonoBgmRate, battle->m_SavedMonoBgmLpf, fade);
    snd::g_GogoS
        ->SetMonoPeraEffectParam(battle->m_SavedMonoPeraRate, battle->m_SavedMonoPeraLpf, fade);
    snd::slot::SetLPF("AMB_Master", battle->m_SavedAmbLpf, fade);
}

void EndBattle() {
    player::Player* player = g_Manager->m_PlayerManager->find("mario");
    party::Party* party = g_Manager->m_PartyManager->m_Following;
    btl::g_BattleWork->end();
    nannpc::ReleaseWithCount();
    pouch::g_PouchData->inBattle = false;

    btl::g_BattleAllocator.Finalize();
    btl::g_BattleAllocator.Initialize(btl::g_BattleHeap, 0x200000);

    as::Manager* scripts = as::g_Manager;
    scripts->m_FrameRunCtrl = 0;
    for (s32 i = 0; i < as::PRIORITY_COUNT; i++) {
        scripts->m_ScriptMutex.Lock();
        for (as::Context* ctx = scripts->m_ContextLists[i]; ctx != nullptr; ctx = ctx->m_Next) {
            as::Context* context = as::ContextHandle(ctx).get();
            if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
                context->m_FrameRunCtrl = 0;
            }
        }
        scripts->m_ScriptMutex.Unlock();
    }

    if (player != nullptr) {
        player->show();
        player->m_DisableMoveStickX = false;
        player->m_DisableMoveStickY = false;
        if (!(player->m_Flags->event & player::EVENT_BATTLE)) {
            const char* paramName = pouch::g_PouchData->encount.battleInfo.m_Result == btl::BATTLERESULT_ESCAPE
                                        ? "MARIO_ESCAPE_MUTEKI_TIME"
                                        : "MARIO_WIN_MUTEKI_TIME";
            player->startBlink(static_cast<s32>(GetParameter(paramName, 0)->m_Float));
        }
        if (s_BattleEncountStop == 0) {
            g_Manager->m_PlayerManager->encountStop(false, "mario");
        }
        chr::color::SetBadgeColor(chr::ChrHandle(player));

        s32 goldCount = 0;
        std::string* badges = pouch::g_PouchData->equipBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
                goldCount++;
            }
        }
        chr::pera_model::SetEffectEnable(&player->m_ModelLoads,
                                         gfx::models::PeraChara::EFFECT_TYPE_GOLD, goldCount > 0);

        if (player->m_Pera->m_Type == chr::PERA_ROLL) {
            if (player->m_ModelLoads.m_MotionSource != nullptr &&
                std::strcmp(player->m_ModelLoads.m_MotionName.c_str(), "ロールモード") != 0) {
                player->m_ModelLoads.m_MotionName = "ロールモード";
                player->m_ModelLoads.reload();
            }
            player->changeAnime("静止", 0, 0.0f, false, false);
            player->m_Direction.setPeraType(chr::PeraType_NoFlip);
            player->m_Rot.set_y(0.0f);
            player::RollWork& roll = player->getStateManager()->m_Roll;
            roll.lctAngleX = 0.0f;
            roll.lctAngleZ = 0.0f;
            roll.dirLeft = false;
            roll.dir = player->m_Dir;
            roll.reset(player);
            player->getStateManager()->m_Roll.updateLct(player);
            player::StickSpin& spin = player->getStateManager()->m_RollSpin;
            spin.turned = 0.0f;
            spin.active = false;
            spin.done = false;
            spin.frames = 0.0f;
        }
    }

    if (party != nullptr && !s_BattleHideParty) {
        party->show();
    }
    g_IsInBattle = false;

    snd::g_GogoS->RestoreSurround();
    snd::g_GogoS->RestoreEffect();
    snd::Handle(snd::g_GogoS->m_FxEQ).DynamicCast<snd::fx::FxEQ>()->SetData("FXEQ");
    snd::Handle(snd::g_GogoS->m_FxEQ2).DynamicCast<snd::fx::FxEQ>()->SetData("FXEQ");
    snd::Handle(snd::g_GogoS->m_FxFFT).DynamicCast<snd::fx::FxFFT>()->Apply();

    f32 fadeOut = snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f;
    f32 fadeOutSe = snd::data::GetDefineData("SND_FADE_BATTLE_OUT_SE")->value.f;

    // FAKE: CompareNo and get_no never read their object, and the game passes none (as in
    // StateExitField::update).
    const pouch::GswEvent* event;
    bool isStg2Event = static_cast<u32>(event->CompareNo(as::string("STG2_23").c_str())) < 2 &&
                       event->CompareNo(as::string("STG2_24").c_str()) == -1;

    if (isStg2Event) {
        f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f;
        RestoreBattleSound(fade);
        snd::g_GogoS
            ->SetVolumeForCrossFade(0, 1.0f, snd::data::GetDefineData("SND_FADE_NORMAL")->value.f);
        snd::g_GogoS
            ->SetVolumeForCrossFade(1, 0.0f, snd::data::GetDefineData("SND_FADE_NORMAL")->value.f);
        snd::envbgm::ResumeMute(0.0f);
        snd::env::Resume();
        snd::wind::Resume();
        snd::envbgm::ResumePause(fadeOut);
        snd::ResumeFieldSE(fadeOutSe);
        if (snd::bgm::IsPaused()) {
            snd::bgm::ResumePause(fadeOut);
        }
    } else {
        s32 stg9;
        {
            u32 hash = snd::fnd::CalcCrc32("STG9_00", 0);
            stg9 = *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted,
                                                        pouch::s_GswEventTable.m_Count, hash,
                                                        "STG9_00", 0))
                        ->m_Data;
        }
        s32 lastNo = stg9 - 1;
        if (event->get_no() == lastNo) {
            f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f;
            RestoreBattleSound(fade);
            snd::envbgm::ResumeMute(0.0f);
            snd::env::Resume();
            snd::wind::Resume();
            snd::envbgm::ResumePause(fadeOut);
            snd::ResumeFieldSE(fadeOutSe);
        } else if (!g_Manager->m_RequestGameOver) {
            btl::BattleSetData* setData = btl::g_BattleWork->m_FieldBattleInfo->m_SetData;
            if (event->CompareNo(as::string("STG8_15").c_str()) != 0 ||
                std::strcmp(setData->m_Group->m_Id, "las_29_black_peach_1") != 0) {
                snd::bgm::ResumePause(fadeOut);
            }
            f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f;
            RestoreBattleSound(fade);
            snd::envbgm::ResumeMute(0.0f);
            snd::env::Resume();
            snd::wind::Resume();
            snd::envbgm::ResumePause(fadeOut);
            snd::ResumeFieldSE(fadeOutSe);
            if (btl::g_BattleWork->m_ContinueFieldBGM) {
                f32 lasFade = snd::data::GetDefineData("SND_FADE_BATTLE_OUT_LAS")->value.f;
                snd::slot::SetVolumeExEx("BGM", 1.0f, lasFade);
            }
        }
    }

    sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_BTL;
    res::g_ResManager->unloadCategory(res::RES_CATEGORY_BATTLE, false);
    g_Wld->m_GfxObj->endBattle();
    eft::g_Manager->popCategory();

    GfxObj* gfxObj = g_Wld->m_GfxObj;
    gfxObj->m_MemoryPoolSets[1].reset();
    gfxObj->m_Scenes[1].m_SceneObj->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[1].m_SceneObj2d->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[1].m_Scene2dEarly->m_MemoryPoolSet = nullptr;

    pouch::PouchData* pouchData = pouch::g_PouchData;
    // A partner beaten in the battle comes out of it with 1 HP; place 0 is no partner.
    for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
        if (pouchData->party[i].hp < 1) {
            s16 maxHp = pouchData->party[i].maxHp;
            pouchData->party[i].hp = maxHp > 0 ? 1 : maxHp;
        }
    }

    party = g_Manager->m_PartyManager->m_Following;
    if (party == nullptr || btl::g_BattleWork->m_FieldBattleInfo == nullptr) {
        return;
    }

    s32 partyKind = btl::g_BattleWork->m_FieldBattleInfo->m_EndPartyKind;
    s32 curKind = party->m_PartyMemberType;
    bool wasDrawn = party->isVisible();
    if (partyKind == 0 || curKind == partyKind) {
        return;
    }

    u32 statusFlags = party->m_StatusFlags;
    if (party->m_Data->script != nullptr && party->m_SubCommand.get() != nullptr) {
        as::g_Manager->stopContext(party->m_SubCommand, true);
    }
    party->forceCancelAction();
    as::Context* stay = party->m_StayEvent.get();
    if (stay != nullptr && stay->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(party->m_StayEvent, true);
        party->m_StayEvent.reset();
    }
    party->resetAction(false);

    as::Context* partyEvent = player != nullptr ? player->m_PartyEvent.get() : nullptr;
    if (partyEvent != nullptr && partyEvent->m_State == as::Context::STATE_RUNNING) {
        as::ContextHandle& partyEventHandle = player->m_PartyEvent;
        as::g_Manager->stopContext(partyEventHandle, true);
        partyEventHandle.reset();
        player->startPartyHelloImmediate();
    }

    std::string stopName = "";
    bool hasStop = false;
    // A stop request is carried over unless a damage event is running.
    if (party->m_StopRequest.get()) {
        as::Context* damage = party->m_DamageEvent.get();
        if (damage == nullptr || damage->m_State != as::Context::STATE_RUNNING) {
            stopName = party->m_StopNames.size() == 0 ? "" : party->m_StopNames.back();
            hasStop = true;
        }
    }

    f32 dir = party->m_Dir;
    math::Vec3 pos = (statusFlags & chr::STATUS_GROUND) ? s_SavedPartyPos : player->m_Position;

    g_Manager->m_PartyManager->removeParty(party);

    auto updatePouchParty = []() {
        party::Manager* partyMgr = g_Manager->m_PartyManager;
        pouch::PouchData* pData = pouch::g_PouchData;
        pData->followingParty = 0;
        pData->exParty = 0;
        // The first partner found of each kind wins (the slots were cleared above).
        for (party::Party* p : partyMgr->m_PartyList) {
            if (p != nullptr) {
                if (p == partyMgr->m_Following) {
                    s32 id = pouch::GetPartyId(p->m_Name);
                    if (pData->followingParty == 0) {
                        pData->followingParty = id;
                        pData->followerPartyId = id;
                    }
                } else {
                    s32 id = pouch::GetExPartyId(p->m_Name);
                    if (pData->exParty == 0) {
                        pData->exParty = id;
                    }
                }
            }
        }
    };

    updatePouchParty();
    g_Manager->m_PartyManager->remove(party);
    if (pouch::g_PouchData->followingParty == 0) {
        pouch::g_PouchData->followingParty = partyKind;
        pouch::g_PouchData->followerPartyId = partyKind;
    }

    g_Manager->m_PartyManager->m_ScriptEntry = true;
    party::Manager* partyMgr = g_Manager->m_PartyManager;
    const char* partyName = static_cast<u32>(partyKind) >= pouch::PARTY_COUNT ? "不明" : party::g_PartyNames[partyKind];
    auto* partyData = data::FindPartyData(partyName);
    party::PartyHandle newPartyHandle = partyMgr->create(party::EntryParam{partyName, partyData});
    g_Manager->m_PartyManager->addParty(newPartyHandle.get(), false);
    updatePouchParty();

    {
        party::Party* newParty = newPartyHandle.get();
        // FAKE: the position is put together in the order in which the game does it, with a read of m_Position.z that
        // it does not need (as in party::Manager::create).
        math::Vec3 tmp = pos;
        tmp.set_z(newParty->m_Position.get_z());
        FAKE_VALUE_FP(tmp._v);
        newParty->m_Position._v = __builtin_shufflevector(tmp._v, pos._v, 0, 1, 6, 3);
        newParty->m_SetPos._v = __builtin_shufflevector(tmp._v, newParty->m_Position._v, 0, 1, 6, 3);
        newParty->m_SetPosPrev._v = __builtin_shufflevector(tmp._v, newParty->m_SetPos._v, 0, 1, 6, 3);
        newParty->markPositionChanged();
    }
    newPartyHandle->updateAttached();
    newPartyHandle->resetFollow(true);
    newPartyHandle->show();
    if (hasStop) {
        newPartyHandle.get()->stop(false, false, stopName);
    }
    newPartyHandle->m_Dir = dir;
    newPartyHandle->applyDir(true, false);

    // The new partner stays away while Mario is a tube, a plane or a boat, or when the last one was not seen.
    if (player->m_Pera->m_Type == chr::PERA_ROLL ||
        (player->m_StateManager->m_Current != nullptr &&
         player->m_StateManager->m_Current->m_Id == player::STATE_PLANE_MODE) ||
        player->m_Pera->m_Type == chr::PERA_SHIP || !wasDrawn) {
        player->startPartyByeImmediate();
        newPartyHandle->hide();
    }
}

/** Runs a fade on the field's channel, after the one that runs. */
static inline void RunFieldFade(const char* name, s32 msec) {
    fade::g_Manager->runOrNext(fade::CH_Field, name, msec, math::Vec3(0.0f, 0.0f, 0.0f));
}

/**
 * Who strikes first in the battle of `encount` and with what (FieldBattleInfo::m_FirstAttack), by how it was
 * touched.
 */
static inline s32 GetFirstAttack(const pouch::EncountEntry& encount) {
    if ((encount.flag & btl::ENCOUNTFLAG_NO_FASTATTACK) != 0) {
        return btl::FIRSTATTACK_NOTHING;
    }
    switch (encount.type) {
    case btl::ENCOUNTTYPE_STAMP:
        return btl::FIRSTATTACK_MARIO_NORMAL_JUMP;
    case btl::ENCOUNTTYPE_STAMP_TOGE:
        return btl::FIRSTATTACK_MARIO_NORMAL_JUMP;
    case btl::ENCOUNTTYPE_KURURIN_STAMP:
        return btl::FIRSTATTACK_MARIO_KURURIN_JUMP;
    case btl::ENCOUNTTYPE_JYABARA_STAMP:
        return btl::FIRSTATTACK_MARIO_JYABARA_JUMP;
    case btl::ENCOUNTTYPE_HAMMER_TOGE:
        return btl::FIRSTATTACK_MARIO_NORMAL_HAMMER;
    case btl::ENCOUNTTYPE_HAMMER:
        return btl::FIRSTATTACK_MARIO_NORMAL_HAMMER;
    case btl::ENCOUNTTYPE_KAITEN_HAMMER_TOGE:
        return btl::FIRSTATTACK_MARIO_KAITEN_HAMMER;
    case btl::ENCOUNTTYPE_KAITEN_HAMMER:
        return btl::FIRSTATTACK_MARIO_KAITEN_HAMMER;
    case btl::ENCOUNTTYPE_ULTRA_HAMMER_TOGE:
        return btl::FIRSTATTACK_MARIO_ULTRA_HAMMER;
    case btl::ENCOUNTTYPE_ULTRA_HAMMER:
        return btl::FIRSTATTACK_MARIO_ULTRA_HAMMER;
    case btl::ENCOUNTTYPE_BOMB_TOGE:
        return btl::FIRSTATTACK_PARTY_BOMB_ATTACK;
    case btl::ENCOUNTTYPE_BOMB:
        return btl::FIRSTATTACK_PARTY_BOMB_ATTACK;
    case btl::ENCOUNTTYPE_KOURA:
        return btl::FIRSTATTACK_PARTY_KOURA_ATTACK;
    case btl::ENCOUNTTYPE_MONSTER_ATTACK:
        return encount.attackMode;
    case btl::ENCOUNTTYPE_EPILOGUE:
        return encount.attackMode;
    default:
        return btl::FIRSTATTACK_NOTHING;
    }
}

/** Whether the textures of group 1, the map's and those of the objects on it, are loaded. */
static inline bool IsQueueReady(const gfx::TextureLibrary* texLib) {
    auto isQueueReady = [](const std::vector<gfx::TextureLibrary::Entry>& entries) {
        return std::all_of(entries.begin(), entries.end(), [](const gfx::TextureLibrary::Entry& entry) {
            return entry.m_Group != 1 || entry.m_IsLoaded;
        });
    };
    bool mapReady = isQueueReady(texLib->m_MapEntries);
    bool disposReady = isQueueReady(texLib->m_DisposEntries);
    return mapReady & disposReady;
}

/** The reverb of a battle stage of size `stageSet`. */
static inline const char* GetReverbName(s16 stageSet) {
    switch (stageSet) {
    case 0:
        return "Rev_BTL_Small";
    case 1:
        return "Rev_BTL_Middle";
    case 2:
        return "Rev_BTL_Large";
    default:
        return "Rev_BTL_Max";
    }
}

/** The battle from its loading to the way back into the field, by how it ended. */
void StateBattle::update() {
    switch (m_Step) {
    case BATTLE_STEP_START: {
        pouch::PouchData* pouchData = pouch::g_PouchData;
        if (pouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
            pouchData->countDown.flags |= pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED;
        }
        if (pouchData->encount.entry.type == btl::ENCOUNTTYPE_EPILOGUE) {
            RunFieldFade("black_out", 500);
        } else {
            RunFieldFade("OFF_d_maku_down", 0);
        }

        npc::Npc* encountNpc = static_cast<npc::Npc*>(pouchData->encount.entry.handle.get());
        // FAKE: CompareNo and get_no work on the global pouch and never read their object; the game passes none.
        const pouch::GswEvent* event;
        if (static_cast<u32>(event->CompareNo(as::string("STG2_23").c_str())) <= 1 &&
            event->CompareNo(as::string("STG2_24").c_str()) == -1) {
            snd::se::Play("", "SE_BTL_CMN_mri_BattleStart", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            s32 stg9 = pouch::GetGswEventNo("STG9_00", -1);
            if (event->get_no() != stg9 && encountNpc->m_BattleSetData.m_Bgm != nullptr &&
                encountNpc->m_BattleSetData.m_Bgm[0] != '\0') {
                const snd::BattleData* btlData = snd::data::GetBattleData(encountNpc->m_BattleSetData.m_Bgm);
                if (btlData != nullptr && btlData->continueFieldBgm != 0 &&
                    strcmp(encountNpc->m_BattleSetData.m_Group->m_Id, "las_05_01") != 0) {
                    snd::se::Play("", "SE_BTL_CMN_las_BattleStart", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
        }

        s32 fadeStg9 = pouch::GetGswEventNo("STG9_00", -1);
        if (event->get_no() != fadeStg9) {
            f32 fadeIn = snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f;
            snd::slot::SetVolume("SE_Group", 0.0f, fadeIn);
            s_SavedSeVolume = snd::slot::GetVolumeExEx("SE_Group");
            snd::slot::SetVolumeExEx("SE_Group", 1.0f,
                                     snd::data::GetDefineData("SND_FADE_BATTLE_IN")->value.f);
        }

        switch (pouch::g_PouchData->encount.entry.type) {
        case btl::ENCOUNTTYPE_STAMP:
        case btl::ENCOUNTTYPE_KURURIN_STAMP:
        case btl::ENCOUNTTYPE_JYABARA_STAMP:
        case btl::ENCOUNTTYPE_HAMMER:
        case btl::ENCOUNTTYPE_KAITEN_HAMMER:
        case btl::ENCOUNTTYPE_ULTRA_HAMMER:
        case btl::ENCOUNTTYPE_KOURA:
        case btl::ENCOUNTTYPE_BOMB: {
            btl::ui::UICaption* caption = btl::ui::DynamicCast<btl::ui::UICaption>(
                btl::g_BattleWork->m_UIManager->m_UIs[btl::ui::UI_INDEX_CAPTION].get());
            caption->startSuccess();
            break;
        }
        case btl::ENCOUNTTYPE_MONSTER_ATTACK: {
            btl::ui::UICaption* caption = btl::ui::DynamicCast<btl::ui::UICaption>(
                btl::g_BattleWork->m_UIManager->m_UIs[btl::ui::UI_INDEX_CAPTION].get());
            caption->startReceived();
            break;
        }
        default:
            break;
        }

        bool stop = pouch::g_PouchData->battleEntryFlag;
        m_Wait = 0.0f;
        s_BattleEncountStop = stop;
        m_Step = BATTLE_STEP_WAIT_FADE;
        break;
    }
    case BATTLE_STEP_WAIT_FADE: {
        f32 wait = pouch::g_PouchData->fieldTimeStep + m_Wait;
        m_Wait = wait;
        if (fade::g_Manager->m_Fades[fade::CH_Field] != nullptr &&
            !fade::g_Manager->m_Fades[fade::CH_Field]->isEnd()) {
            return;
        }
        fade::g_Manager->clear(fade::CH_Skip);
        m_Step = BATTLE_STEP_STAGE;
        break;
    }
    case BATTLE_STEP_STAGE: {
        pouch::PouchData* pouchData = pouch::g_PouchData;
        player::Player* player = g_Manager->m_PlayerManager->find("mario");
        party::Party* party = g_Manager->m_PartyManager->m_Following;
        sys::SetSystemFlag(sys::SYSTEM_FLAG_BTL, true);
        g_Manager->m_BattleStarting = false;
        pouch::g_PouchData->inBattle = true;
        g_Manager->m_InBattle = true;
        g_IsInBattle = true;

        as::Manager* scripts = as::g_Manager;
        // The scripts of every kind (bit 0 to RUN_CTRL_MENU) rest during the battle.
        scripts->m_FrameRunCtrl = 0x7f;
        for (s32 i = 0; i < as::PRIORITY_COUNT; i++) {
            scripts->m_ScriptMutex.Lock();
            for (as::Context* ctx = scripts->m_ContextLists[i]; ctx != nullptr; ctx = ctx->m_Next) {
                if (ctx->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
                    as::g_HandleTable[ctx->m_HandleIndex].ptr == ctx &&
                    ctx->m_State == as::Context::STATE_RUNNING) {
                    ctx->m_FrameRunCtrl = 0x7f;
                }
            }
            scripts->m_ScriptMutex.Unlock();
        }

        if (player != nullptr) {
            player->hide();
        }
        if (party != nullptr) {
            s_BattleHideParty = !party->isVisible();
            party->hide();
            as::Context* dmg = party->m_DamageEvent.get();
            s_SavedPartyPos = (dmg != nullptr && dmg->m_State == as::Context::STATE_RUNNING)
                                  ? party->m_ValidHomePos
                                  : party->m_Position;
        }

        g_Wld->m_GfxObj->createMemoryPoolSet(GfxObj::CATEGORY_BTL);
        g_Wld->m_GfxObj->beginBattle();
        eft::g_Manager->pushCategory(g_Wld->m_GfxObj->m_Scenes[1].m_SceneObj,
                                     g_Wld->m_GfxObj->m_Scenes[1].m_SceneObj2d,
                                     g_Wld->m_GfxObj->m_Scenes[1].m_Scene2dEarly);

        npc::Npc* encountNpc = static_cast<npc::Npc*>(pouch::g_PouchData->encount.entry.handle.get());
        const btl::BgSetAttackData* bgSet = encountNpc->m_BattleSetData.m_BgSetAttack;
        {
            gfx::Manager* gfxManager = gfx::g_Manager;
            const char* stageName = s_BattleStageNames[pouchData->batStageSet];
            std::shared_ptr<gfx::LightProbeManager> probes = gfxManager->m_Renderer->m_Manager->m_LightProbes;
            gfx::SetProbeLevelId(probes.get(), stageName);
        }

        // The battle stage's render settings and map objects: the ones of the stage set, or of its variant
        // "<stage>_<id>" where the start-up data has one.
        auto setupStage = [&]() {
            char defaultStage[0x100];
            char stageBuf[0x100];
            stageBuf[0] = '\0';
            const char* baseName = s_BattleStageNames[pouchData->batStageSet];
            std::memcpy(defaultStage, baseName, std::strlen(baseName) + 1);
            const char* optStage = nullptr;
            if (bgSet->m_StageId != nullptr && bgSet->m_StageId[0] != '\0') {
                std::sprintf(stageBuf, "%s_%s", s_BattleStageNames[pouchData->batStageSet], bgSet->m_StageId);
                bool exists;
                {
                    std::string customStage(stageBuf);
                    exists = scene::g_StartupData->hasProperty(scene::StartupData::KIND_RENDER_PARAMS,
                                                               customStage.c_str(), customStage.size());
                }
                if (exists) {
                    g_Wld->m_GfxObj->loadSettings(GfxObj::CATEGORY_BTL, stageBuf, nullptr, true);
                } else {
                    g_Wld->m_GfxObj->loadSettings(GfxObj::CATEGORY_BTL, defaultStage, nullptr, true);
                }
                optStage = stageBuf;
            } else {
                g_Wld->m_GfxObj->loadSettings(GfxObj::CATEGORY_BTL, defaultStage, nullptr, true);
            }
            g_Wld->m_GfxObj->setupMapGfx(GfxObj::CATEGORY_BTL, s_BattleStageNames[pouchData->batStageSet],
                                         defaultStage, optStage);
        };
        setupStage();
        m_Step = BATTLE_STEP_WAIT_TEXTURES;
    }
        // fallthrough
    case BATTLE_STEP_WAIT_TEXTURES: {
        gfx::TextureLibrary* texLib = gfx::g_Manager->m_TextureLibrary;
        if (!IsQueueReady(texLib)) {
            return;
        }
        if (!IsAllLoaded(texLib->m_DisposEntries)) {
            return;
        }
        m_Step = BATTLE_STEP_INIT;
    }
        // fallthrough
    case BATTLE_STEP_INIT: {
        pouch::PouchData* pouchData = pouch::g_PouchData;
        npc::Npc* encountNpc = static_cast<npc::Npc*>(pouchData->encount.entry.handle.get());
        const btl::BgSetAttackData* bgSet = encountNpc->m_BattleSetData.m_BgSetAttack;
        g_Wld->m_GfxObj->getCamera3d()->m_Controller->setMode(1);
        btl::g_BattleAllocator.Finalize();
        btl::g_BattleAllocator.Initialize(btl::g_BattleHeap, 0x200000);
        for (s32 i = 0; i < WORK_BLOCK_NUM; i++) {
            if (g_WorkBlocks[i].ptr != nullptr && g_WorkBlocks[i].lifetime == WORK_BLOCK_BATTLE) {
                mem::g_Manager->Free(g_WorkBlocks[i].ptr);
                g_WorkBlocks[i].ptr = nullptr;
                g_WorkBlocks[i].lifetime = WORK_BLOCK_FREE;
            }
        }

        const char* reverbName = GetReverbName(pouchData->batStageSet);
        snd::g_GogoS->SetupEffect(reverbName);
        snd::effect::SetParam(0, snd::effect::PARAM_RETURN_GAIN, 1.0f, 0.0f);
        snd::g_GogoS->ChangeSurround("DEFAULT_BATTLE", "VIBRATION_BATTLE");
        snd::Handle(snd::g_GogoS->m_FxEQ).DynamicCast<snd::fx::FxEQ>()->SetData("FXEQ_Battle");
        snd::Handle(snd::g_GogoS->m_FxEQ2).DynamicCast<snd::fx::FxEQ>()->SetData("FXEQ_Battle");
        snd::Handle(snd::g_GogoS->m_FxFFT).DynamicCast<snd::fx::FxFFT>()->Apply();
        snd::slot::SetVolume("SE_Voice_Audience", 1.0f, 0.0f);
        snd::slot::SetVolume("SE_Voice_Audience_Chara", 1.0f, 0.0f);

        btl::FieldBattleInfo* info = &pouchData->encount.battleInfo;
        info->reserved_0 = 0;
        {
            std::string nullParty = "UNITKIND_NULL";
            info->m_PartyKind = nullParty;
        }
        info->m_FirstAttack = btl::FIRSTATTACK_NOTHING;
        info->reserved_0 = 0;
        info->m_SetData = nullptr;
        info->m_Result = btl::BATTLERESULT_NO_RESULT;
        info->m_StoredCoin = 0;
        info->m_ArenaMatch = 0;
        info->m_RuleKeepResult = 0;
        info->m_RuleParam = 0;
        info->m_RuleParam2 = 0;
        s32 following = pouch::g_PouchData->followingParty;
        if (!(following < 1)) {
            std::string partyKind = btl::g_BattleWork->getPartyKind(following);
            if (!pouch::g_PouchData->party[following].away) {
                info->m_PartyKind = partyKind;
            }
        }
        info->m_FirstAttack = GetFirstAttack(pouchData->encount.entry);
        info->m_SetData = &encountNpc->m_BattleSetData;
        info->m_ArenaMatch = encountNpc->m_BattleSetData.m_RuleType;
        info->m_RuleParam = encountNpc->m_BattleSetData.m_RuleParam0;
        info->m_RuleParam2 = encountNpc->m_BattleSetData.m_RuleParam1;
        const char* stageModel = bgSet->m_StageModelName;
        if (stageModel != nullptr && stageModel[0] != '\0') {
            info->m_StageModelName = stageModel;
        } else {
            info->m_StageModelName = s_BattleStageNames[pouchData->batStageSet];
        }
        info->m_SubStageModelName = bgSet->m_SubStageModelName;
        btl::g_BattleWork->init(info);
        m_Step = BATTLE_STEP_WAIT_READY;
    }
        // fallthrough
    case BATTLE_STEP_WAIT_READY: {
        btl::BattleWork* work = btl::g_BattleWork;
        if (!work->m_MapManager->m_Main->m_StateReady) {
            return;
        }
        if (work->m_MapManager->m_Sub != nullptr && !work->m_MapManager->m_Sub->m_StateReady) {
            return;
        }
        for (chr::Chr& chr : work->m_MobjManager->m_ChrList) {
            if (!chr.m_StateReady) {
                return;
            }
        }
        if (!work->m_UIManager->isReady()) {
            return;
        }
        btl::g_BattleWork->start();
        m_Step = BATTLE_STEP_WAIT_START;
    }
        // fallthrough
    case BATTLE_STEP_WAIT_START:
        if (btl::g_BattleWork->m_SeqInit != btl::BTLSEQ_INIT_END) {
            return;
        }
        m_Step = BATTLE_STEP_BATTLE;
        // fallthrough
    case BATTLE_STEP_BATTLE:
        if (g_Manager->m_RequestGameOver) {
            btl::BattleSetData* set =
                pouch::g_PouchData->encount.battleInfo.m_SetData;
            if ((set->m_Flags & btl::BATTLESET_FLAG_LOSS_ALLOWED) != 0) {
                m_Wait = 0.0f;
                m_Step = BATTLE_STEP_END;
                return;
            }
            m_Step = BATTLE_STEP_BACK;
            return;
        }
        if ((btl::g_BattleWork->m_BattleFlags & btl::BATTLEFLAG_END) == 0) {
            return;
        }
        m_Wait = 0.0f;
        m_Step = BATTLE_STEP_END;
        if (pouch::g_PouchData->battleEntryFlag) {
            m_Step = BATTLE_STEP_END_TO_IDLE;
        }
        break;
    case BATTLE_STEP_END: {
        f32 wait = pouch::g_PouchData->fieldTimeStep + m_Wait;
        m_Wait = wait;
        if (!(wait > 30.0f)) {
            return;
        }
        EndBattle();
        snd::Listener* listener =
            static_cast<snd::Listener*>(snd::g_Manager->GetListenerHandle(-1).GetPtr());
        listener->SetPos(s_SavedListenerPos);
        snd::g_Manager->SetListenerOffset(s_SavedListenerPos.x, s_SavedListenerPos.y,
                                          s_SavedListenerPos.z);

        pouch::PouchData* pouchData = pouch::g_PouchData;
        s_HasStolenItem = false;
        btl::BattleSetData* set = pouchData->encount.battleInfo.m_SetData;
        for (s32 i = 0; i < 8; i++) {
            if (set->m_StolenItem[i] != "ITEM_NULL") {
                s_HasStolenItem = true;
            }
        }
        for (npc::Npc* npc : m_Field->m_NpcManager->getNpcList()) {
            if (npc->m_IsEnemy) {
                npc->m_ReactionCooldown = 60.0f;
            }
        }
        if (pouchData->encount.battleInfo.m_Result == btl::BATTLERESULT_WIN) {
            if (s_HasStolenItem) {
                m_Field->m_NpcManager->setBattleResult(btl::BATTLERESULT_ESCAPE);
            } else {
                m_Field->m_NpcManager->setBattleResult(btl::BATTLERESULT_WIN);
            }
        } else if (pouchData->encount.battleInfo.m_Result == btl::BATTLERESULT_ESCAPE) {
            m_Field->m_NpcManager->setBattleResult(btl::BATTLERESULT_ESCAPE);
        }
        g_Manager->m_InBattle = false;
        g_Manager->m_NpcManager->m_BattleEntries.clear();
        g_IsInBattle = false;
        m_Field->m_NpcManager->onBattleEnd();
        sys::SetSystemFlag(sys::SYSTEM_FLAG_BTL, true);
        m_Step = BATTLE_STEP_WAIT_FIELD;
        break;
    }
    case BATTLE_STEP_WAIT_FIELD: {
        as::Manager* scripts = as::g_Manager;
        scripts->m_ScriptMutex.Lock();
        for (as::Script* script = scripts->m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState <= 0) {
                scripts->m_ScriptMutex.Unlock();
                return;
            }
        }
        scripts->m_ScriptMutex.Unlock();
        if (!snd::IsGroupLoaded() || !gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return;
        }
        pouch::PouchData* pouchData = pouch::g_PouchData;
        if (pouchData->countDown.flags & pouch::COUNTDOWN_RUNNING) {
            pouchData->countDown.flags &= ~(pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED);
        }
        bool runMajinai = false;
        if (pouchData->majinaiEffect == btl::MAJINAI_COIN_UP &&
            pouchData->encount.battleInfo.m_Result == btl::BATTLERESULT_WIN &&
            !s_HasStolenItem) {
            if (pouchData->encount.flags.majinaiCoinUpDisabled) {
                pouchData->encount.flags.majinaiCoinUpDisabled = false;
            } else {
                runMajinai = true;
            }
        } else {
            pouchData->encount.flags.majinaiCoinUpDisabled = false;
        }

        // FAKE: get_no works on the global pouch and never reads the object; the game passes none.
        const pouch::GswEvent* event;
        s32 stg9 = pouch::GetGswEventNo("STG9_00", -1);
        if (event->get_no() != stg9) {
            snd::slot::SetVolume("SE_Group", 1.0f,
                                 snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f);
            snd::slot::SetVolumeExEx("SE_Group", s_SavedSeVolume,
                                     snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f);
            snd::slot::SetVolume("AMB_Master", 1.0f,
                                 snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f);
        }
        s32 stg9Again = pouch::GetGswEventNo("STG9_00", -1);
        if (event->get_no() != stg9Again) {
            RunFieldFade("black_in", 1000);
        }
        if (runMajinai) {
            u8 count = --pouch::g_PouchData->majinaiCount;
            pouch::g_PouchData->majinaiLeft = -1;
            pouch::g_PouchData->majinaiEffect = 0;
            if (count == 0) {
                btl::g_BattleWork->m_BattleFlags |= btl::BATTLEFLAG_MAJINAI_EFFECT_END;
            }
            pouchData->encount.flags.battleFlag = true;
            s_MajinaiContext = btl::unit::RunEvent("marioAttackEvent_MajinaiCoinUp",
                                                   "marioAttackEvent_MajinaiCoinUp", 0);
            as::g_Manager->executeContext(s_MajinaiContext);
            m_Step = BATTLE_STEP_COIN_CHARM;
        } else {
            sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_BTL;
            m_Step = BATTLE_STEP_BACK;
        }
        break;
    }
    case BATTLE_STEP_COIN_CHARM: {
        as::Context* ctx = s_MajinaiContext.get();
        if (ctx != nullptr && ctx->m_State == as::Context::STATE_RUNNING) {
            return;
        }
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_BTL;
        m_Step = BATTLE_STEP_BACK;
        break;
    }
    case BATTLE_STEP_CLOSE_CURTAIN: {
        RunFieldFade("OFF_d_maku_down", 200);
        m_Step = BATTLE_STEP_END_TO_IDLE;
        break;
    }
    case BATTLE_STEP_END_TO_IDLE: {
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        if (fade != nullptr && !fade->isEnd()) {
            return;
        }
        EndBattle();
        // FAKE: get_no works on the global pouch and never reads the object; the game passes none.
        const pouch::GswEvent* event;
        s32 stg9 = pouch::GetGswEventNo("STG9_00", -1);
        if (event->get_no() != stg9) {
            snd::slot::SetVolume("SE_Group", 1.0f,
                                 snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f);
            snd::slot::SetVolume("AMB_Master", 1.0f,
                                 snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f);
        }
        g_Manager->m_InBattle = false;
        g_Manager->m_NpcManager->m_BattleEntries.clear();
        g_IsInBattle = false;
        m_Field->m_StateManager->change(STATE_IDLE);
        break;
    }
    case BATTLE_STEP_BACK: {
        as::Manager* scripts = as::g_Manager;
        scripts->m_ScriptMutex.Lock();
        for (as::Script* script = scripts->m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState <= 0) {
                scripts->m_ScriptMutex.Unlock();
                return;
            }
        }
        scripts->m_ScriptMutex.Unlock();
        if (!snd::IsGroupLoaded() || !gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return;
        }
        pouch::PouchData* pouchData = pouch::g_PouchData;
        btl::BattleSetData* set = btl::g_BattleWork->m_FieldBattleInfo->m_SetData;
        // FAKE: get_no works on the global pouch and never reads the object; the game passes none.
        const pouch::GswEvent* event;
        s32 stg9 = pouch::GetGswEventNo("STG9_00", -1);
        if (event->get_no() != stg9) {
            snd::slot::SetVolume("SE_Group", 1.0f,
                                 snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f);
            snd::slot::SetVolume("AMB_Master", 1.0f,
                                 snd::data::GetDefineData("SND_FADE_BATTLE_OUT")->value.f);
        }
        StateId next;
        if (g_Manager->m_RequestGameOver ||
            (pouchData->encount.battleInfo.m_Result == btl::BATTLERESULT_LOSE && (set->m_Flags & btl::BATTLESET_FLAG_LOSS_ALLOWED) == 0)) {
            next = STATE_GAME_OVER_FOR_BATTLE;
        } else {
            next = STATE_FIELD_MAIN;
        }
        m_Field->changeState(next);
        break;
    }
    default:
        break;
    }
}

}  // namespace fld
}  // namespace wld

// Kept (possibly original): instantiated here, the file that has the code in the game.
template class wld::base::SeqManager<wld::fld::StateId>;
