#pragma once

// The pieces of a field item's states and types that main inlines into several of them: the
// start of the vanishing, Mario touching the item, the fall into water, the bound sound and the
// ceiling.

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
const u32 ITEM_STATUS_NO_TOUCH = 0x10000;
// The material of the floor under the item that makes it fall into water.
const u32 ITEM_WATER_FALL_MATERIAL = 99;
// Bits of Chr::m_DrawFlags the item's states read after the collision: the item landed, hit a
// wall (EscapeBound turns it away from Mario) and hit a ceiling.
const u32 ITEM_HIT_FLOOR = 0x80;
const u32 ITEM_HIT_WALL = 0x100;
const u32 ITEM_HIT_CEILING = 0x200;
// The bits of Chr::m_DrawFlags and m_ReactionFlags that block a touch.
const u32 ITEM_TOUCH_BLOCK_MASK = 0x30000;

// The field's clock runs (the frame is not paused).
inline bool IsFieldClockRunning() {
    return sys::time::g_TimeManager->m_Timers[2].m_Rate > 0.0f;
}

// Starts the vanishing of a dropped item: 340 frames (or its own SetVanishMsec time) before it
// blinks for 150 frames with a period of 2.
inline void StartVanish(Item* item) {
    Item::Vanish& vanish = item->m_Vanish;
    vanish.timer.elapsed = 0;
    vanish.active = item->m_VanishState == 1;
    if (vanish.active) {
        f32 frames = item->m_VanishFrames;
        vanish.blink.start = 150;
        vanish.blink.interval = 2;
        vanish.hideFrame = 1;
        item->m_HouseOut = true;
        if (frames <= 0.0f) {
            frames = 340.0f;
        }
        vanish.timer.limit = static_cast<s32>(frames);
        vanish.blinkTimer.elapsed = 0;
        vanish.blinkTimer.limit = 0;
    } else {
        vanish.hideFrame = 0;
        vanish.timer = {};
        vanish.blink = {};
        vanish.blinkTimer = {};
    }
}

// Mario touches the item, in a state that lets him take it.
inline bool IsTouchedByMario(Item* item) {
    if ((item->m_DrawFlags & item->m_ReactionFlags & ITEM_TOUCH_BLOCK_MASK) != 0) {
        return false;
    }
    if ((item->m_StatusFlags & ITEM_STATUS_NO_TOUCH) != 0) {
        return false;
    }
    if ((item->m_ItemFlags & ITEM_FLAG_DISPLAY) != 0) {
        return false;
    }
    // In the plane mode Mario takes only the items used at once, unless the item takes any state.
    if ((item->m_ItemFlags & ITEM_FLAG_ANY_PLAYER_STATE) == 0 && item->m_GetEventType != 0) {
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
    return (item->m_ReactionFlags & item->m_DrawFlags) != 0;
}

// The item can be taken this frame: no other get event runs, Mario lives and the status
// window is not opening.
inline bool CanGetNow(Item* item) {
    if (item->m_GetEventType != 0 && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_ITEMGET) != 0) {
        return false;
    }
    if (pouch::g_PouchData->hp < 1) {
        return false;
    }
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if ((win.flags & ui::hud::WIN_HIDDEN) == 0) {
        if (win.openTimer != 0 && win.openTimer < 200) {
            return false;
        }
        if (win.openRequested) {
            return false;
        }
    }
    return true;
}

// Mario takes the item: it is got, leaves the ground and goes to its type's get state.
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

// Takes the item by touch when Mario touches it and it can be taken now.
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

// The item stands on water: it falls in (true).
inline bool CheckWaterFall(Item* item) {
    if (item->getFootMaterial() != ITEM_WATER_FALL_MATERIAL) {
        return false;
    }
    item->m_StateManager->change(ITEM_STATE_WATER_FALL);
    return true;
}

// Plays the item's bound sound (item::SetBoundSE) on the floor it landed on.
inline void PlayBoundSE(Item* item) {
    if (!item->m_BoundSE.empty()) {
        item->playMaterialSE(item->m_BoundSE.c_str(), nullptr, 0, false, 1.0f, 0.0f);
    }
}

// The item hit a ceiling while rising: its jump goes on as a fall.
inline void CheckCeiling(Item* item) {
    if (item->m_SetPos.get_y() < item->m_Position.get_y() && (item->m_DrawFlags & ITEM_HIT_CEILING) != 0) {
        const f32* params = item->m_JumpData->fallParams;
        item->m_JumpFrame = 0;
        item->m_JumpParams[0] = params[0];
        item->m_JumpParams[1] = params[1];
        item->m_JumpParams[2] = params[2];
        item->m_JumpParams[3] = params[3];
        item->m_Culled = true;
    }
}

// The item's state machine does not run while one of its system flags is active.
inline bool IsSystemStopped(Item* item) {
    return (sys::GetActiveSystemFlags() & item->m_SystemFlag) != 0;
}

}  // namespace item
}  // namespace fld
}  // namespace wld
