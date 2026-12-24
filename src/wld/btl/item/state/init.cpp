// The Init state of a battle item (wld::btl::item::state::Init).

#include "math/vector.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "util/handle.h"
#include "wld/btl/battle.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/state.h"
#include "wld/btl/unit/state.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

/** The steps of the state. */
enum InitStep {
    INIT_STEP_LOAD = 0,  // waits for the item's time and its model, then sets the model up
    INIT_STEP_SHOW = 1,  // shows the item with its effect
};

Init::Init(const char* name, s32 id) : ItemState(name, id) {}

void Init::enter(Item* item) {
    m_Step = INIT_STEP_LOAD;
}

/** dst = h. */
// FAKE: copies field by field, because the original reads and stores them in another order than an assignment.
static inline void CopyHandleObjectFirst(util::HandleBase& dst, const util::HandleBase& h) {
    util::HandlePtr* object = h.m_Object;
    u32 index = h.m_Index;
    u32 type = h.m_Type;
    u64 serial = h.m_Serial;
    dst.m_Index = index;
    dst.m_Serial = serial;
    dst.m_Type = type;
    dst.m_Object = object;
}

void Init::update(Item* item) {
    if (m_Step == INIT_STEP_LOAD) {
        // The item waits its entry frames, then its model, and is set up within the battle's
        // model budget of the frame (as the units' models' Init state).
        if (item->m_EntryFrame > 0.0f) {
            item->m_EntryFrame -= pouch::g_PouchData->fieldTimeStep;
            return;
        }
        if (!item->m_ModelLoads.m_Set->isDone()) {
            return;
        }
        BattleWork* battle = g_BattleWork;
        if (battle->m_ModelSetupCount >= unit::MODEL_SETUP_MAX) {
            return;
        }
        nn::os::Tick elapsed = {nn::os::GetSystemTick().m_Value - unit::g_FrameStartTick.m_Value};
        if (nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds >= unit::MODEL_SETUP_TIME) {
            return;
        }
        battle->m_ModelSetupCount++;
        item->setupModel();
        m_Step = INIT_STEP_SHOW;
        return;
    }
    if (m_Step != INIT_STEP_SHOW) {
        return;
    }
    item->show();
    const fld::item::ItemData* data = static_cast<const fld::item::ItemData*>(item->m_Data);
    if (data->btlEffect != nullptr) {
        effect::EffectHandle handle = effect::Entry(g_BattleWork->m_EffectManager, "itemEffect",
                                                    data->btlEffect, math::Vec3(), 1.0f, math::Vec3());
        effect::Effect* effect = handle.get();
        CopyHandleObjectFirst(effect->m_FollowItem, util::Handle<Item>(item));
        effect->m_FollowItemOn = true;
        effect->m_FollowItemPosOnly = true;
        effect->m_FollowItemIgnoreVisible = false;
    }
    item->m_StateManager.change(static_cast<ItemStateId>(item->m_NextState));
}

void Init::postCollision(Item* item) {}

void Init::exit(Item* item) {
    item->m_StateReady = true;
}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
