// The Bound state of a battle item (wld::btl::item::state::Bound): the coin bounds away from
// where it came out, bounces until it settles, and is then got.

#include <algorithm>
#include <cmath>
#include <cstring>

#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/hud/hud.h"
#include "wld/btl/battle.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/state.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

Bound::Bound(const char* name, s32 id) : ItemState(name, id) {}

// Throws the item off with its entry speed and height. It bounces for at most 60 frames.
// 0x7100799f58
void Bound::enter(Item* item) {
    item->getBound().start(item->m_EntrySpeed, 0.0f, item->m_EntryHeight);
    item->getBound().time = 60.0f;
    item->m_ModelLoads.m_Model->getObj()->m_CastStencilShadow = false;
    item->m_MoveMode = 0;
}

// 0x7100799fd0
void Bound::update(Item* item) {
    // m_MoveMode counts the frames since the item was got; it hides after the fourth.
    if (item->m_MoveMode == 0) {
        chr::Bound& bound = item->getBound();
        math::Vec3& position = item->m_Position;
        f32 frames = item->m_Owner->m_Clock->m_Frames;
        f32 speed;
        if (!(frames > 0.0f)) {
            speed = bound.speed;
        } else {
            // The bound of chr::Bound::update, a frame at a time.
            math::Vec3 pos = position;
            f32 speedY = bound.speedY;
            do {
                f32 step = std::fminf(frames, 1.0f);
                f32 fall = bound.gravity * step;
                if (speedY >= 0.0f) {
                    speedY -= fall * 0.07f;
                } else {
                    speedY -= 0.07f / fall;
                }
                bound.speedY = speedY;
                f32 y = pos.get_y() + step * speedY;
                position._v = pos._v;
                position.set_y(y);
                if (!(speedY < 0.0f) || !(y <= 0.0f)) {
                    speed = bound.speed;
                } else {
                    // It hits the floor: it bounces back up with part of its speed.
                    item->m_BoundCount++;
                    snd::se::PlayPos("", static_cast<const fld::item::ItemData*>(item->m_Data)->boundSE,
                                     pos.get_x(), y, pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                    speedY = std::fabs(bound.speedY) * ((bound.bounce * 0.5f) / item->m_Weight);
                    bound.speedY = speedY;
                    f32 drag = item->m_Weight * bound.damping * 1.75f;
                    speed = bound.speed / drag;
                    bound.speed = speed;
                    if (speedY < step * 0.1f) {
                        bound.speedY = 0.0f;
                    }
                }
                math::Vec3 moved = position;
                math::MoveDir(moved, step * speed, bound.dir);
                position = moved;
                pos = moved;
                speed = bound.speed;
                if (speed < step * 0.1f) {
                    speed = 0.0f;
                    bound.speed = 0.0f;
                }
                speedY = bound.speedY;
                if (speedY > 0.0f) {
                    item->m_StatusFlags = (item->m_StatusFlags & ~(chr::STATUS_JUMP | chr::STATUS_FALL)) | chr::STATUS_JUMP;
                } else if (speedY < 0.0f) {
                    item->m_StatusFlags = (item->m_StatusFlags & ~(chr::STATUS_JUMP | chr::STATUS_FALL)) | chr::STATUS_FALL;
                } else {
                    item->m_StatusFlags &= ~(chr::STATUS_JUMP | chr::STATUS_FALL);
                }
                frames -= 1.0f;
            } while (frames > 0.0f);
            frames = item->m_Owner->m_Clock->m_Frames;
        }
        // FAKE: the bound again through the address of the whole buffer (not getBound's first word),
        // so GVN does not merge it with the loop's: main forms it in this block.
        chr::Bound& end = *reinterpret_cast<chr::Bound*>(&item->m_BoundBuffer);
        end.time -= frames;
        if (((end.chr->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) != 0 || speed > 0.0f) &&
            !(end.time <= 0.0f)) {
            return;
        }

        // It has settled (or run out of time): it is got.
        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_FLD_Coin_Touch",
                      math::Vec3(position), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        if (item->m_GetOnLand) {
            const char* id = static_cast<const fld::item::ItemData*>(item->m_Data)->id;
            if (std::strcmp(id, "ITEM_USE_COIN") == 0) {
                snd::se::Play("", "SE_SYS_Coin_Get", snd::Fade(0.0f), 0.0f, 1.0f);
                id = static_cast<const fld::item::ItemData*>(item->m_Data)->id;
            }
            pouch::g_PouchData->getItem(id);
            if (item->m_Landed) {
                item->m_MoveMode = 1;
                item->hide();
                return;
            }
        }
        if (item->m_MoveMode != 0) {
            item->hide();
            return;
        }
    } else {
        if (item->m_MoveMode < 4) {
            item->m_MoveMode++;
            return;
        }
        ::ui::hud::StatusFlashCoin();
    }
    item->m_StateManager.change(ITEM_STATE_IDLE);
    item->m_ExistState = 2;
}

// 0x710079a3c0
void Bound::postCollision(Item* item) {}

// 0x710079a3c4
void Bound::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
