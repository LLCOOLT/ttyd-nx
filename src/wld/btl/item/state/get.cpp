// The Get state of a battle item (wld::btl::item::state::Get): the coin jumps up, and is got as it
// comes down.

#include <algorithm>
#include <cmath>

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

// Makes the coin that was got hop up; it waits 30 frames once it comes down again.
// 0x710079a7cc
void Get::enter(Item* item) {
    chr::Bound& bound = item->getBound();
    bound.fallGravity = 0.07f;
    bound.speedY = 0.8f;
    // The frames it waits once it starts to come down.
    bound.landCount = 30.0f;
    item->m_ModelLoads.m_Model->getObj()->m_CastStencilShadow = false;
}

// A frame of the hop. At its end the coins are added to Mario's (up to the most he can hold) with a
// sparkle and a sound, and the item goes away.
// 0x710079a82c
void Get::update(Item* item) {
    chr::Bound& bound = item->getBound();
    f32 frames = item->m_Owner->m_Clock->m_Frames;
    // The start position is read through the Chr base (main keeps the later reads of it separate).
    chr::Chr* chr = item;
    math::Vec3 pos = chr->m_Position;
    f32 speedY = bound.speedY;
    while (frames > 0.0f) {
        if (!(speedY > 0.0f)) {
            bound.landCount -= frames;
            break;
        }
        f32 step = std::fminf(frames, 1.0f);
        speedY -= step * bound.fallGravity;
        bound.speedY = speedY;
        pos.set_y(pos.get_y() + step * speedY);
        frames -= step;
    }
    if (speedY < 0.0f && bound.landCount < 0.0f) {
        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_FLD_Coin_Touch",
                      math::Vec3(item->m_Position), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        const math::Vec3& at = item->m_Position;
        snd::se::PlayPos("", "SE_ITEM_Coin_Get", at.get_x(), at.get_y(), at.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        pouch::PouchData* pouch = pouch::g_PouchData;
        s32 count = item->m_Count;
        if (pouch->coin == pouch::COIN_MAX && count > 0) {
            pouch::g_CoinOverflow = true;
        }
        s16 sum = pouch->coin + count;
        pouch->coin = std::min<s16>(std::max<s16>(sum, 0), pouch::COIN_MAX);
        item->m_ExistState = 2;
    } else {
        item->m_Position = pos;
    }
}

// 0x710079a9e8
void Get::postCollision(Item* item) {}

// 0x710079a9ec
void Get::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
