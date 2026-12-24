// The Fall state of a battle item (wld::btl::item::state::Fall): the coin falls to the floor,
// bounces on it and is got once it has settled.

#include <algorithm>
#include <cmath>

#include "fake.h"
#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/state.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

// The height of the ground in front of the stage, among the audience (in battle units).
static const f32 AUDIENCE_GROUND_Y = -50.0f;

Fall::Fall(const char* name, s32 id) : ItemState(name, id) {}

void Fall::enter(Item* item) {
    chr::Bound& bound = item->getBound();
    bound.fallGravity = 0.07f;
    bound.speedY = 0.0f;
    bound.landCount = 0.0f;
    bound.groundY = item->m_FallGroundY;
    item->m_ModelLoads.m_Model->getObj()->m_CastStencilShadow = false;
}

void Fall::update(Item* item) {
    chr::Bound& bound = item->getBound();
    chr::Chr* chr = item;
    math::Vec3 start = chr->m_Position;
    math::Vec3 pos = start;
    f32 frames = item->m_Owner->m_Clock->m_Frames;
    if (frames > 0.0f) {
        do {
            f32 step = std::fminf(frames, 1.0f);
            bound.speedY -= bound.fallGravity * step;
            pos.set_y(pos.get_y() + step * bound.speedY);
            frames -= step;
        } while (frames > 0.0f);
    }

    f32 speedY = bound.speedY;
    if (speedY < 0.0f && pos.get_y() < item->m_FirstBoundPos.get_y()) {
        // It lands: on the audience's area in front of the stage, or on the floor.
        snd::se::PlayPos("", "SE_BTL_CMN_Coin_Landing", start.get_x(), start.get_y(), start.get_z(), snd::Fade(0.0f),
                         0.0f, 1.0f);
        BattleWork* battle = g_BattleWork;
        float32x4_t land;
        f32 audienceY;
        if (battle->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
            audienceY = ui::g_DispScale * AUDIENCE_GROUND_Y;
            land = nn::util::neon::VectorSetLanes(pos.get_x(), audienceY, 0.0f);
        } else {
            land = nn::util::neon::VectorSetLanes(pos.get_x(), 0.0f, 0.0f);
            audienceY = ui::g_DispScale * AUDIENCE_GROUND_Y;
        }
        land = vsetq_lane_f32(pos.get_z(), land, 2);
        item->m_FirstBoundPos._v = land;
        item->m_BoundCount++;
        bound.landCount += 1.0f;
        pos.set_y((battle->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) ? audienceY : 0.0f);
        bound.speedY *= -0.5f;
        speedY = bound.speedY;
    }

    if (item->m_BoundCount >= 1 && speedY < 0.1f) {
        // It has settled: it is got.
        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_FLD_Coin_Touch",
                      math::Vec3(item->m_Position), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        const math::Vec3& at = item->m_Position;
        snd::se::PlayPos("", "SE_BTL_ITEM_Coin_Get", at.get_x(), at.get_y(), at.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        if (item->m_GetOnLand) {
            pouch::PouchData* pouch = pouch::g_PouchData;
            s32 count = item->m_Count;
            if (pouch->coin == pouch::COIN_MAX && count > 0) {
                pouch::g_CoinOverflow = true;
            }
            s16 sum = pouch->coin + count;
            pouch->coin = std::min<s16>(std::max<s16>(sum, 0), pouch::COIN_MAX);
        }
        item->m_StateManager.change(ITEM_STATE_IDLE);
        item->m_ExistState = chr::EXIST_STATE_REMOVED;
    }
    item->m_Position = pos;
}

void Fall::postCollision(Item* item) {}

void Fall::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
