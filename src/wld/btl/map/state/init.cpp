// The Init state of the battle map (wld::btl::map::state::Init).

#include <string>

#include "gfx/manager.h"
#include "gfx/util/model.h"
#include "nn/os/os_Tick.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/map/state.h"
#include "wld/btl/unit/state.h"

namespace wld {
namespace btl {
namespace map {
namespace state {

namespace {

/** What the map sends with gfx::Renderer::EVENT_MAP_READY: all zero, the name empty. */
struct MapSetupEvent {
    u8 pad_0[0x28];
    s32 pad_28;
    void* pad_30;
    std::string m_Name;  // 0x38
};

}  // namespace

/** The steps of the state. */
enum InitStep {
    INIT_STEP_LOAD = 0,      // waits for the frame's model budget, then starts the loads
    INIT_STEP_MODEL = 1,     // waits for the model
    INIT_STEP_SCRIPT = 2,    // starts the script's load
    INIT_STEP_ACTIONS = 3,   // waits for the script, then sets the actions up
    INIT_STEP_RUN = 4,       // runs the "init" action
    INIT_STEP_WAIT = 5,      // waits for it, then changes to the Main state
};

Init::Init(const char* name, s32 id) : MapState(name, id), m_Step(INIT_STEP_LOAD) {}

void Init::enter(Map* map) {
    m_Step = INIT_STEP_LOAD;
}

/**
 * Takes one of the battle's model setups of the frame, unless MODEL_SETUP_MAX were made or
 * MODEL_SETUP_TIME passed (as the units' and items' Init states).
 */
static bool StartModelSetup() {
    BattleWork* battle = g_BattleWork;
    if (battle->m_ModelSetupCount >= unit::MODEL_SETUP_MAX) {
        return false;
    }
    nn::os::Tick elapsed = {nn::os::GetSystemTick().m_Value - unit::g_FrameStartTick.m_Value};
    if (nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds >= unit::MODEL_SETUP_TIME) {
        return false;
    }
    battle->m_ModelSetupCount++;
    return true;
}

void Init::update(Map* map) {
    switch (m_Step) {
    case INIT_STEP_LOAD:
        if (!StartModelSetup()) {
            break;
        }
        map->load();
        m_Step = INIT_STEP_MODEL;
        // fall through
    case INIT_STEP_MODEL:
        if (map->m_ModelName != "" && !map->updateLoad()) {
            break;
        }
        gfx::util::SetupBattleStageTextures(map->m_ModelLoads.m_Model->getCurrentObj(), true);
        {
            gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
            MapSetupEvent event = {};
            renderer->sendEvent(gfx::Renderer::EVENT_MAP_READY, &event);
        }
        m_Step = INIT_STEP_SCRIPT;
        break;
    }
    if (m_Step == INIT_STEP_SCRIPT) {
        map->loadScript();
        m_Step = INIT_STEP_ACTIONS;
    }
    if (m_Step == INIT_STEP_ACTIONS) {
        res::Res* script = map->m_ScriptRes.get();
        if (script == nullptr || script->isLoaded()) {
            map->setupScript();
            m_Step = INIT_STEP_RUN;
        }
    }
    if (m_Step == INIT_STEP_RUN) {
        if (map->m_ScriptRes.get() != nullptr) {
            map->m_ActionScripts.run(MAP_ACTION_INIT, 0x80);
        }
        m_Step = INIT_STEP_WAIT;
    }
    if (m_Step == INIT_STEP_WAIT &&
        (map->m_ScriptRes.get() == nullptr || !map->m_ActionScripts.isRunning(MAP_ACTION_INIT))) {
        map->m_StateManager.change(MAP_STATE_MAIN);
    }
}

void Init::postCollision(Map* map) {}

void Init::exit(Map* map) {
    map->m_InitDone = true;
}

}  // namespace state
}  // namespace map
}  // namespace btl
}  // namespace wld
