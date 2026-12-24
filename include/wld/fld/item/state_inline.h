#pragma once

// The pieces that several of a field item's states and types share: the start of the vanishing, Mario touching
// the item, the fall into water, the bound sound and the ceiling.

#include <cstring>

#include "pouch/pouch.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "ui/hud/hud.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace item {

// The bit of Chr::m_StatusFlags that keeps Mario from touching the item.
const u32 ITEM_STATUS_NO_TOUCH = chr::STATUS_NO_TOUCH;
// The material of the floor under the item that makes it fall into water.
const u32 ITEM_WATER_FALL_MATERIAL = collision::hit::MATERIAL_WATERDEEP;
// The bits of Chr::m_HitPlaceFlags and m_ReactionFlags that block a touch.
const u32 ITEM_TOUCH_BLOCK_MASK =
    collision::hit::HIT_PLACE_FLAG_HAMMER_IMPACT_RANGE | collision::hit::HIT_PLACE_FLAG_HAMMER_SHAKE_RANGE;

/** The field's clock runs (the frame is not paused). */
inline bool IsFieldClockRunning() {
    return sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate > 0.0f;
}

/**
 * Starts the vanishing of a dropped item: 340 frames (or its own SetVanishMsec time) before it
 * blinks for 150 frames with a period of 2.
 */
inline void StartVanish(Item* item) {
    Item::Vanish& vanish = item->m_Vanish;
    vanish.timer.elapsed = 0;
    vanish.active = item->m_VanishType == VANISH_TYPE_TIME;
    if (vanish.active) {
        f32 frames = item->m_VanishFrames;
        f32 limit = frames > 0.0f ? frames : 340.0f;
        vanish.blink.start = 150;
        vanish.blink.interval = 2;
        vanish.hideFrame = 1;
        vanish.timer.limit = static_cast<s32>(limit);
        vanish.blinkTimer.elapsed = 0;
        vanish.blinkTimer.limit = 0;
        item->m_HouseOut = true;
    } else {
        std::memset(&vanish.timer, 0, sizeof(Item::Vanish) - offsetof(Item::Vanish, timer));
    }
}

/**
 * IsTouchedByMario past its block test: Wait::update makes that test itself, on the flags it read
 * before the vanish update.
 */
inline bool IsTouchedByMarioUnblocked(Item* item) {
    if ((item->m_StatusFlags & ITEM_STATUS_NO_TOUCH) != 0) {
        return false;
    }
    if ((item->m_ItemFlags & ITEM_FLG_NO_GET) != 0) {
        return false;
    }
    // In the plane mode Mario takes only the items got at once and those of the kind ITEM_KIND_USE_NORMAL, unless the
    // item takes any state.
    if ((item->m_ItemFlags & ITEM_FLG_FORCE_TOUCH_GET) == 0 && item->m_GetEventType != GET_EVENT_NONE) {
        player::Player* mario = player::g_Manager->find("mario");
        if (mario != nullptr) {
            if (!mario->canAct()) {
                return false;
            }
            if (mario->isState(player::STATE_PLANE_MODE) && item->m_Data->kind != ITEM_KIND_USE_NORMAL) {
                return false;
            }
        }
    }
    return (item->m_HitPlaceFlags & item->m_ReactionFlags) != 0;
}

/** Mario touches the item, in a state that lets him take it. */
inline bool IsTouchedByMario(Item* item) {
    if ((item->m_HitPlaceFlags & item->m_ReactionFlags & ITEM_TOUCH_BLOCK_MASK) != 0) {
        return false;
    }
    return IsTouchedByMarioUnblocked(item);
}

/**
 * The item can be taken this frame: no other get event runs, Mario lives and the status
 * window is not opening.
 */
inline bool CanGetNow(Item* item) {
    if (item->m_GetEventType != GET_EVENT_NONE && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_ITEMGET) != 0) {
        return false;
    }
    if (pouch::g_PouchData->hp < 1) {
        return false;
    }
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if ((win.flags & ui::hud::WIN_HIDDEN) == 0) {
        if (win.openStep != 0 && win.openStep < 200) {
            return false;
        }
        if (win.openRequested) {
            return false;
        }
    }
    return true;
}

/** Mario takes the item: it is got, leaves the ground and goes to its type's get state. */
inline void GetByTouch(Item* item) {
    item->getItem(true, true);
    if (item->m_GroundInfo != nullptr) {
        item->m_GroundInfo->isResolved = false;
    }
    if (item->m_HitObj != nullptr) {
        item->m_HitObj->isResolved = false;
    }
    item->m_GroundHitIndex = -1;
    item->m_TypeHandler->startGet(item);
}

/** Takes the item by touch when Mario touches it and it can be taken now. */
inline bool CheckTouchGet(Item* item) {
    if (!IsTouchedByMario(item)) {
        return false;
    }
    if (!CanGetNow(item)) {
        return true;
    }
    GetByTouch(item);
    return true;
}

/** The item stands on water: it falls in (true). */
inline bool CheckWaterFall(Item* item) {
    if (item->getFootMaterial() != ITEM_WATER_FALL_MATERIAL) {
        return false;
    }
    item->m_StateManager->change(ITEM_STATE_WATER_FALL);
    return true;
}

/** Plays the item's bound sound (item::SetBoundSE) on the floor it landed on. */
void PlayBoundSE(Item* item);

/** The item hit a ceiling while rising: its jump goes on as a fall. */
inline void CheckCeiling(Item* item) {
    u32 hits = item->m_HitPlaceFlags;
    if (item->m_Position.get_y() > item->m_SetPos.get_y() && (hits & collision::hit::HIT_PLACE_FLAG_ONCEIL) != 0) {
        std::memcpy(item->m_Jump.params, item->m_Jump.data->fallParams, sizeof(item->m_Jump.params));
        item->m_Jump.step = 0;
        item->m_Jump.falling = true;
    }
}

/** The item's state machine does not run while one of its system flags is active. */
inline bool IsSystemStopped(Item* item) {
    return (sys::GetActiveSystemFlags() & item->m_SystemFlag) != 0;
}

}  // namespace item
}  // namespace fld
}  // namespace wld
