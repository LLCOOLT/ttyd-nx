// An item on the field: wld::fld::item::Item (0x7100457428-0x710045a84c).

#include "wld/fld/item/item.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "as/manager.h"
#include "dbg/mobj_key.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/item/state.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/player/manager.h"
#include "wld/manager.h"
#include "math/math.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"
#include "gfx/scene_obj.h"

namespace wld {
namespace fld {
namespace item {

namespace {

// The bit of Chr::m_StatusFlags that keeps the player from touching the item (it has no
// chr::STATUS_* name).
const u32 STATUS_NO_TOUCH = 0x10000;

// The field's clock runs (the frame is not paused).
inline bool IsFieldTimeRunning() {
    return sys::time::g_TimeManager->m_Timers[2].m_Rate > 0.0f;
}

// The entry `name` of the character module's jump table, or null.
inline const chr::JumpData* FindJumpData(const char* name) {
    const chr::JumpData* data = static_cast<const chr::JumpData*>(
        g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data != nullptr) {
        for (;; data++) {
            if (data->name == nullptr) {
                return nullptr;
            }
            if (std::strcmp(data->name, name) == 0) {
                break;
            }
        }
    }
    return data;
}

// Starts the jump `data` from its first frame.
inline void StartJump(Item* item, const chr::JumpData* data) {
    item->m_JumpData = data;
    item->m_Culled = false;
    item->m_JumpStarted = false;
    item->m_JumpFrame = 0;
    item->m_JumpParams[0] = data->params[0];
    item->m_JumpParams[1] = data->params[1];
    item->m_JumpParams[2] = data->params[2];
    item->m_JumpParams[3] = data->params[3];
}

// The direction (degrees, 0 along -Z, 90 along +X) of the vector (dx, dz) on the XZ plane, by
// the table of the arc tangent (FIXME: main reads the table inline; math::AtanDeg stands in).
inline f32 AngleXZ(f32 dx, f32 dz) {
    f32 ax = dx < 0.0f ? -dx : dx;
    f32 az = dz < 0.0f ? -dz : dz;
    f32 angle;
    if (ax <= az) {
        if (dz == 0.0f) {
            return 0.0f;
        }
        angle = math::AtanDeg(ax / az);
        if (dz >= 0.0f) {
            return dx < 0.0f ? angle + 180.0f : 180.0f - angle;
        }
        return dx >= 0.0f ? angle : 360.0f - angle;
    }
    angle = math::AtanDeg(az / ax);
    if (dx >= 0.0f) {
        return dz < 0.0f ? 90.0f - angle : angle + 90.0f;
    }
    return dz >= 0.0f ? 270.0f - angle : angle + 270.0f;
}

}  // namespace

// 0x7100457428
Item::Item(Manager* manager) : Chr(reinterpret_cast<chr::Owner*>(manager), nullptr) {
    m_StateManager = new ItemStateManager(this);
    m_Data = nullptr;
    m_Dispos = nullptr;
    m_Mobj = nullptr;
    m_ItemFlags = 0x3c;
    m_EntryStarted = false;
    m_EntryVector = math::Vec3::Zero();
    m_JumpGravity = 1.0f;
    m_Type = 2;
    m_TypeHandler = nullptr;
    m_EntryKind = 0;
    m_VanishState = 0;
    m_Vanish.active = false;
    m_Vanish.timer = {};
    m_Vanish.blink = {};
    m_Vanish.blinkTimer = {};
    m_Vanish.hideFrame = 0;
    m_GetEventType = 0;
    m_GetItem = false;
    m_NoGetCounter = 0;
    m_VanishFrames = 0.0f;
    m_FirstInvisible = false;
    m_CheckWaitFall = false;
    setWorkCount(0x10);
    m_UseWorkCount = true;
}

// 0x71004575c8
Item::~Item() {
    // TODO: write the body (the draft in da205d98 did not compile: cannot initialize a member subobject of type 'const char *' with an rvalue of type 'int').
}

// 0x71004577a8
void Item::updateVisibility() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_Camera3d' in 'gfx::SceneObj'; did you mean 'm_Camera'?).
}

// 0x71004578f4
void Item::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

// 0x7100457904
void Item::updateMove() {
    if (!m_UpdateEnabled) {
        return;
    }
    if (!m_Undisplayed) {
        if (!(m_ItemFlags & ITEM_FLAG_DISPLAY) && std::strncmp(getId(), "O_BOOK", 6) != 0) {
            m_Undisplayed = true;
        }
    } else if (m_ItemFlags & ITEM_FLAG_DISPLAY) {
        m_Undisplayed = false;
    }
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

// 0x7100457988
void Item::updateHit() {
    if (!m_UpdateEnabled) {
        return;
    }
    if (m_CorrectOverlapPlayer && player::GetMario()->m_Pera->m_Type != chr::PERA_BACKGROUND) {
        correctOverlap(player::GetMario(), 0.4f, 0.8f, false, false, false);
    }
    if (m_UpdateEnabled) {
        Chr::updateHit();
    }
    m_StateManager->postCollision();
}

// 0x7100457a50
void Item::onUpdateBegin() {}

// 0x7100457a54
const char* Item::getId() {
    return m_Data->id;
}

// 0x7100457a60
void Item::show() {
    m_Visible = true;
    m_HitShape->enabled = true;
    setCheckToHitMap(true);
    m_FirstInvisible = false;
}

// 0x7100457aa4
void Item::hide() {
    m_Visible = false;
    m_HitShape->enabled = false;
    setCheckToHitMap(false);
}

// 0x7100457ac0
void Item::changeState(ItemStateId id) {
    m_StateManager->change(id);
}

// 0x7100457b44
void Item::setup(const SetupParam* param) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 's_KindTypes').
}

// 0x7100458d84
void Item::runGetEvent(const char* name, bool async) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_Script' in 'wld::fld::gmap::Gmap').
}

// 0x71004591d0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Item::runGetFuncForMobj() {
    // TODO: runs the get function of the map object m_Mobj ("%s_%s", "void %s(void)") in the
    // map's script with the map object as its owner, as runGetEvent does for the item.
    mobj::Mobj* mobj = static_cast<mobj::Mobj*>(m_Mobj);
    if (mobj == nullptr) {
        return;
    }
}

// 0x71004595c8
bool Item::getItem(bool useEffect, bool useSe) {
    m_TypeHandler->onGet(this);
    if (!(m_ItemFlags & ITEM_FLAG_CHECK_GET)) {
        m_GetItem = true;
    } else {
        m_GetItem = m_TypeHandler->canGet(m_Data, this);
    }
    if (useEffect && (m_ItemFlags & ITEM_FLAG_GET_EFFECT)) {
        playGetEffect(m_GetEventType != 0 && m_Type - 1u < 2, true);
    }
    if (useSe && (m_ItemFlags & ITEM_FLAG_GET_SE)) {
        if (m_GetItem) {
            if (IsFieldTimeRunning()) {
                m_TypeHandler->playGetSE(m_Data, true, 0, 0);
            }
        } else if (IsFieldTimeRunning() && sys::GetActiveSystemFlags() == 0) {
            m_TypeHandler->playGetSE(m_Data, false, 0, 0);
        }
    }
    if (!m_GetFlag.empty()) {
        pouch::g_Switch->setGswf(m_GetFlag.c_str(), true);
    }
    if (m_GetItem) {
        m_StatusFlags |= STATUS_NO_TOUCH | chr::STATUS_NO_HIT_MAP;
        if (m_Dispos != nullptr) {
            dbg::mobj::g_CollectedManager->collect(static_cast<const dbg::mobj::CollectKey*>(m_Dispos));
        }
        m_HouseOut = true;
    }
    m_ItemFlags |= ITEM_FLAG_GOT;
    if (!m_GetEventName.empty()) {
        runGetEvent(m_GetEventName.c_str(), true);
    }
    // The get function runs in the map's script as "get_async".
    if (!m_GetFunc.empty()) {
        // TODO: creates the context "%s_%s" of "get_async" for m_GetFunc with the item as its
        // owner (0x71004597e4-0x7100459aa4).
    }
    return m_GetItem;
}

// 0x7100459ac8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Item::playGetEffect(bool useEffect, bool useSe) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'handle'; did you mean 'Handle'?).
}

// 0x7100459c70
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Item::getItemManual() {
    // TODO: write the body (the draft in da205d98 returned a bool; the header declares void).
}

// 0x7100459d48
void Item::setEntryJump() {
    const char* name = std::strcmp(pouch::g_PouchData->courseName.c_str(), "moo") == 0 ? "coin_entry_moon" : "coin_entry";
    StartJump(this, FindJumpData(name));
    m_JumpGravity = Item::m_JumpGravity;
    m_StatusFlags = (m_StatusFlags & ~7u) | 6;
}

// 0x7100459e3c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Item::moveForward() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'UpdateJump' in namespace 'wld::chr').
}

// 0x710045a05c
void Item::moveEscapeBound() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'UpdateJump' in namespace 'wld::chr').
}

// 0x710045a234
void Item::setBoundJump() {
    const char* name = std::strcmp(pouch::g_PouchData->courseName.c_str(), "moo") == 0 ? "coin_one_moon" : "coin_one";
    StartJump(this, FindJumpData(name));
    m_Rot = math::Vec3::Zero();
    m_2ndRot = math::Vec3::Zero();
    m_MoveSpeed *= 0.75f;
}

// 0x710045a328
void Item::setEscapeJump() {
    StartJump(this, FindJumpData("super_star_entry"));
    player::Player* mario = player::GetMario();
    f32 angle = AngleXZ(m_Position.get_x() - mario->m_Position.get_x(),
                        m_Position.get_z() - mario->m_Position.get_z());
    m_Dir = 180.0f - angle;
}

// 0x710045a4f0
void Item::setDirAwayFromPlayer() {
    player::Player* mario = player::GetMario();
    m_Dir = AngleXZ(m_Position.get_x() - mario->m_Position.get_x(),
                    m_Position.get_z() - mario->m_Position.get_z());
}

// 0x710045a62c
void Item::Vanish::update(Item* item) {
    if (!active) {
        return;
    }
    if (sys::GetActiveSystemFlags() != 0) {
        item->m_HouseOut = true;
        return;
    }
    if (IsFieldTimeRunning()) {
        timer.elapsed++;
    }
    if (timer.elapsed < timer.limit) {
        return;
    }
    if (timer.elapsed - timer.limit < blink.start) {
        // Blinking: shown at one frame of the period, hidden at another.
        if (blinkTimer.elapsed == blinkTimer.limit) {
            item->m_HouseOut = false;
        } else if (blinkTimer.elapsed == hideFrame) {
            item->m_HouseOut = true;
        }
    } else {
        item->hide();
        item->changeState(ITEM_STATE_ZOMBIE);
    }
    blinkTimer.elapsed = blinkTimer.elapsed + 1 < blink.interval ? blinkTimer.elapsed + 1 : 0;
}

// 0x710045a770
void* Item::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

}  // namespace item
}  // namespace fld
}  // namespace wld
