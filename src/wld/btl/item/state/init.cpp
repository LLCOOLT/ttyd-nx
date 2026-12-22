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

Init::Init(const char* name, s32 id) : ItemState(name, id) {}

void Init::enter(Item* item) {
    m_Step = 0;
}

// FAKE: the handle copied with its object read first and the fields stored in assign()'s order
// (index, serial, type, object); a plain assignment orders the merged values the other way round
// (see docs/FAKES.md).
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

// 0x710079aa58
void Init::update(Item* item) {
    if (m_Step == 0) {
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
        if (battle->m_ModelSetupCount >= 100) {
            return;
        }
        nn::os::Tick elapsed = {nn::os::GetSystemTick().m_Value - unit::g_FrameStartTick.m_Value};
        if (nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds >= 10000000) {
            return;
        }
        battle->m_ModelSetupCount++;
        item->setupModel();
        m_Step = 1;
        return;
    }
    if (m_Step != 1) {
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
        effect->m_FollowItemScale = true;
        effect->m_FollowItemPosOnly = false;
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
