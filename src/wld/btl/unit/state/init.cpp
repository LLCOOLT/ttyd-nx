// The Init state of a battle unit's model (wld::btl::unit::state::Init).

#include "nn/os/os_Tick.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/state.h"

namespace wld {
namespace btl {
namespace unit {
namespace state {

Init::Init(const char* name, s32 id) : ModelState(name, id) {}

void Init::enter(Model* model) {
    m_Step = 0;
}

void Init::update(Model* model) {
    if (m_Step != 0) {
        return;
    }
    if (!model->m_ModelLoads.m_Set->isDone()) {
        return;
    }
    BattleWork* battle = g_BattleWork;
    if (battle->m_ModelSetupCount >= MODEL_SETUP_MAX) {
        return;
    }
    nn::os::Tick elapsed = {nn::os::GetSystemTick().m_Value - g_FrameStartTick.m_Value};
    if (nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds >= MODEL_SETUP_TIME) {
        return;
    }
    battle->m_ModelSetupCount++;
    model->setup();
    model->show();
    model->m_StateManager.change(static_cast<ModelStateId>(model->m_NextState));
}

void Init::postCollision(Model* model) {}

void Init::exit(Model* model) {
    model->m_StateReady = true;
}

}  // namespace state
}  // namespace unit
}  // namespace btl
}  // namespace wld
