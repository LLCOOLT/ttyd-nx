// The Get state of a battle item (wld::btl::item::state::Get): the coin jumps up, and is got as it
// comes down.

#include <algorithm>

#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/state.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

Get::Get(const char* name, s32 id) : ItemState(name, id) {}

// 0x710079a7cc
void Get::enter(Item* item) {
    chr::Bound& bound = item->getBound();
    bound.fallGravity = 0.07f;
    bound.speedY = 0.8f;
    // The frames it waits once it starts to come down.
    bound.landCount = 30.0f;
    item->m_ModelLoads.m_Model->getObj()->m_CastStencilShadow = false;
}

// 0x710079a82c
void Get::update(Item* item) {
    chr::Bound& bound = item->getBound();
    math::Vec3 pos = item->m_Position;
    f32 speedY = bound.speedY;
    f32 frames = item->m_Owner->m_Clock->m_Frames;
    while (frames > 0.0f) {
        if (speedY <= 0.0f) {
            bound.landCount -= frames;
            break;
        }
        f32 step = std::min(frames, 1.0f);
        frames -= step;
        speedY -= step * bound.fallGravity;
        bound.speedY = speedY;
        pos.set_y(pos.get_y() + step * speedY);
    }
    if (speedY >= 0.0f || bound.landCount >= 0.0f) {
        item->m_Position = pos;
        return;
    }

    effect::Entry(1.0f, g_BattleWork->m_EffectManager, "", "Eff_CMN_FLD_Coin_Touch", item->m_Position,
                  math::Vec3::Zero());
    const math::Vec3& at = item->m_Position;
    snd::se::PlayPos("", "SE_ITEM_Coin_Get", at.get_x(), at.get_y(), at.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
    s16 coin = pouch::g_PouchData->coin;
    if (coin == pouch::COIN_MAX && item->m_Count > 0) {
        pouch::g_CoinOverflow = true;
    }
    s16 sum = coin + static_cast<s16>(item->m_Count);
    pouch::g_PouchData->coin = std::min<s16>(std::max<s16>(sum, 0), pouch::COIN_MAX);
    item->m_ExistState = 2;
}

// 0x710079a9e8
void Get::postCollision(Item* item) {}

// 0x710079a9ec
void Get::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
