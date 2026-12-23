// The script namespace `btl::item`: natives that enter the battle's items (coins, hearts and the
// like a defeated enemy drops; wld::btl::item::Item) and move them.

#include <algorithm>
#include <cmath>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/models/default_obj.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/angle.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/handle.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/stage.h"
#include "wld/system.h"

using namespace wld::btl;
using wld::btl::item::Item;
using wld::btl::item::ItemHandle;

// The battle's item manager.
static inline item::Manager* GetItemManager() {
    return static_cast<item::Manager*>(g_BattleWork->m_ItemManager);
}

// The type of DivePosition from which the item stops at the floor (the rest is IntplSub's mode).
static const s32 DIVE_TYPE_FLOOR = 100;

// The height of the floor under the depth `z`: the audience's area behind the stage, else zero.
static inline f32 GetFloorY(f32 z) {
    StageData* stage = g_BattleWork->m_StageData;
    return z <= stage->m_Depth ? 0.0f : stage->m_AudienceAreaHeight;
}

// Makes an item on the battle stage. `name` is what scripts find it by, `id` says which item it is.
// 0x71007fab60
static ItemHandle Entry(const as::string& name, const as::string& id) {
    item::Manager* manager = GetItemManager();
    ItemHandle handle = manager->entry(0.0f, name.c_str(), id.c_str());
    as::Context::current()->done();
    return handle;
}

// Makes an item that falls onto the battle stage.
// 0x71007fac60
static ItemHandle EntryFall(const as::string& name, const as::string& id) {
    item::Manager* manager = GetItemManager();
    ItemHandle handle = manager->entryFall(0.0f, name.c_str(), id.c_str());
    as::Context::current()->done();
    return handle;
}

// Makes an item that falls onto the battle stage and is then picked up.
// 0x71007fad60
static ItemHandle EntryFallGet(const as::string& name, const as::string& id) {
    item::Manager* manager = GetItemManager();
    ItemHandle handle = manager->entryFallGet(0.0f, name.c_str(), id.c_str());
    as::Context::current()->done();
    return handle;
}

// Waits until an item has loaded.
// 0x71007fae60
static void WaitEntry(const ItemHandle& handle) {
    Item* item = handle.get();
    if (item != nullptr && !item->m_StateReady) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

// Removes an item from the battle stage.
// 0x71007fafb0
static void Delete(const ItemHandle& handle) {
    if (Item* item = handle.get()) {
        item->attach();
    }
    as::Context::current()->done();
}

// Sets the point where a falling item bounces first.
// 0x71007fb0b0
static void SetFirstBoundPos(const ItemHandle& handle, f32 x, f32 y, f32 z) {
    if (Item* item = handle.get()) {
        item->m_FirstBoundPos = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Sets the position of an item.
// 0x71007fb1b0
static void SetPosition(const ItemHandle& handle, f32 x, f32 y, f32 z) {
    if (Item* item = handle.get()) {
        item->m_Position = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Sets the position of an item.
// 0x71007fb2b0
static void SetPosition(const ItemHandle& handle, const math::Vec3& pos) {
    if (Item* item = handle.get()) {
        item->m_Position.set_x(pos.get_x());
        item->m_Position.set_y(pos.get_y());
        item->m_Position.set_z(pos.get_z());
    }
    as::Context::current()->done();
}

// The position of an item. Nothing is written when the item is gone.
// 0x71007fb3d0
static void GetPosition(const ItemHandle& handle, f32& x, f32& y, f32& z) {
    if (Item* item = handle.get()) {
        x = item->m_Position.get_x();
        y = item->m_Position.get_y();
        z = item->m_Position.get_z();
    }
    as::Context::current()->done();
}

// The position of an item, or zero when it is gone.
// 0x71007fb4e0
static math::Vec3 GetPosition(const ItemHandle& handle) {
    math::Vec3 pos;
    if (Item* item = handle.get()) {
        pos = item->m_Position;
    } else {
        pos = math::Vec3(0.0f, 0.0f, 0.0f);
        // FAKE: keeps SimplifyCFG from sinking the two result stores into one.
        FAKE_BARRIER();
    }
    as::Context::current()->done();
    return pos;
}

// Sets the size of an item.
// 0x71007fb5e0
static void SetScale(const ItemHandle& handle, f32 x, f32 y, f32 z) {
    if (Item* item = handle.get()) {
        item->m_Scale = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Sets the size of an item.
// 0x71007fb6e0
static void SetScale(const ItemHandle& handle, const math::Vec3& scale) {
    if (Item* item = handle.get()) {
        item->m_Scale.set_x(scale.get_x());
        item->m_Scale.set_y(scale.get_y());
        item->m_Scale.set_z(scale.get_z());
    }
    as::Context::current()->done();
}

// The size of an item. Nothing is written when the item is gone.
// 0x71007fb800
static void GetScale(const ItemHandle& handle, f32& x, f32& y, f32& z) {
    if (Item* item = handle.get()) {
        x = item->m_Scale.get_x();
        y = item->m_Scale.get_y();
        z = item->m_Scale.get_z();
    }
    as::Context::current()->done();
}

// Shows an item.
// 0x71007fb910
static void Show(const ItemHandle& handle) {
    if (Item* item = handle.get()) {
        item->show();
    }
    as::Context::current()->done();
}

// Hides an item.
// 0x71007fba10
static void Hide(const ItemHandle& handle) {
    if (Item* item = handle.get()) {
        item->hide();
    }
    as::Context::current()->done();
}

// Whether a falling item has bounced yet.
// 0x71007fbb10
static bool IsBound(const ItemHandle& handle) {
    Item* item = handle.get();
    bool bound = item != nullptr ? item->m_BoundCount > 0 : false;
    as::Context::current()->done();
    return bound;
}

// Whether an item still exists.
// 0x71007fbc10
static bool IsAlive(const ItemHandle& handle) {
    Item* item = handle.get();
    as::Context::current()->done();
    return item != nullptr;
}

// Sets the speed of an item's animation.
// 0x71007fbd10
static void SetAnimeSpeed(const ItemHandle& handle, f32 speed) {
    if (Item* item = handle.get()) {
        gfx::ModelAnim* anim = item->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = speed;
        }
    }
    as::Context::current()->done();
}

// Sets the frame of an item's animation.
// 0x71007fbe40
static void SetAnimeFrame(const ItemHandle& handle, f32 frame) {
    if (Item* item = handle.get()) {
        item->m_ModelLoads.m_Model->setAnimeFrame(frame, 0);
    }
    as::Context::current()->done();
}

// 0x71007fbf60
// The game drops the voice Play returns: the script always gets an empty handle back. The actor
// handle goes through a copy (main builds it on the stack after the flag's c_str).
static snd::VoiceHandle PlaySE(const ItemHandle& handle, const as::string& flag) {
    Item* item = handle.get();
    snd::VoiceHandle voice;
    if (item != nullptr) {
        const char* flagName = flag.c_str();
        snd::se::Play(item->m_Name, flagName, snd::Handle(item->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    as::Context::current()->done();
    return voice;
}

// Sets how fast an item moves along the ground.
// 0x71007fc0d0
static void SetMoveSpeed(const ItemHandle& handle, f32 spd) {
    if (Item* item = handle.get()) {
        item->m_MoveSpeed = spd;
    }
    as::Context::current()->done();
}

// Sets the upward speed of an item.
// 0x71007fc1c0
static void SetJumpSpeed(const ItemHandle& handle, f32 spd) {
    if (Item* item = handle.get()) {
        item->m_JumpSpeed = spd;
    }
    as::Context::current()->done();
}

// Sets how fast an item speeds up while falling.
// 0x71007fc2b0
static void SetFallAccel(const ItemHandle& handle, f32 spd) {
    if (Item* item = handle.get()) {
        item->m_FallAccel = spd;
    }
    as::Context::current()->done();
}

// Makes an item jump to a point and waits until it lands. `count` is the time in frames; with 0 it
// follows from the item's moving speed.
// 0x71007fc3a0
static void JumpPosition(const ItemHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Item* item = handle.get();
    as::Context* context = as::Context::current();
    if (item != nullptr) {
        if (context->isFirstCall()) {
            item->m_MoveMode = 1;
            if (count != 0.0f) {
                item->m_MoveFrame = count;
            }
            math::Vec3 pos = item->m_Position;
            item->m_MoveStartPosition = pos;
            item->m_MovePosition = pos;
            item->m_MoveTargetPosition = math::Vec3(ex, ey, ez);
            f32 dx = ex - pos.get_x();
            f32 dz = ez - pos.get_z();
            item->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
            f32 distance = std::sqrt(dx * dx + dz * dz);
            if (dx >= 0.0f) {
                item->m_MoveDirection = 1;
            } else if (dx < 0.0f) {
                item->m_MoveDirection = -1;
            }
            f32 frame = item->m_MoveFrame;
            f32 speed;
            f32 moved;
            if (!(frame != 0.0f)) {
                speed = item->m_MoveSpeed;
                frame = distance / speed;
                item->m_MoveFrame = frame;
                moved = speed * frame;
            } else {
                speed = distance / frame;
                moved = frame * speed;
                item->m_MoveSpeed = speed;
            }
            f32 rest = distance - moved;
            item->m_MoveDistance = rest;
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            item->m_JumpSpeed = (ey - pos.get_y()) / frame + frame * item->m_FallAccel * 0.5f;
            item->m_MoveSpeed = speed + rest / frame;
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            do {
                f32 t = std::fmin(step, 1.0f);
                f32 speed = item->m_JumpSpeed;
                item->m_MovePosition.set_y(item->m_MovePosition.get_y() + speed * t);
                item->m_JumpSpeed = speed - t * item->m_FallAccel;
                if (item->m_JumpSpeed < 0.0f &&
                    item->m_MovePosition.get_y() < item->m_MoveTargetPosition.get_y()) {
                    item->m_MovePosition.set_y(item->m_MoveTargetPosition.get_y());
                }
                f32 x = item->m_MovePosition.get_x();
                f32 z = item->m_MovePosition.get_z();
                MovePos(t * item->m_MoveSpeed, item->m_MoveAngle, &x, &z);
                item->m_MovePosition.set_x(x);
                item->m_MovePosition.set_z(z);
                item->m_MoveFrame -= t;
                if (item->m_MoveFrame <= 0.0f) {
                    break;
                }
                step -= t;
            } while (step > 0.0f);
        }
        item->m_Position = item->m_MovePosition;
        if (item->m_MoveFrame <= 0.0f) {
            item->m_Position = item->m_MoveTargetPosition;
            as::Context::current()->end(as::NATIVE_SUSPEND);
            return;
        }
        as::Context::running()->wait();
        return;
    }
    context->done();
}

// The jump on with the speeds it has, until it lands on the floor.
// 0x71007fc920
static void JumpContinue(const ItemHandle& handle) {
    Item* item = handle.get();
    as::Context* context = as::Context::current();
    if (item == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        item->m_MoveMode = 1;
        item->m_MovePosition = item->m_Position;
    }
    // The inner loop is rotated (its test at the bottom); the outer test is the guard.
    f32 step = pouch::g_PouchData->fieldTimeStep;
    while (step > 0.0f) {
        while (true) {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = item->m_JumpSpeed;
            item->m_JumpSpeed = speed - t * item->m_FallAccel;
            item->m_MovePosition.set_y(item->m_MovePosition.get_y() + speed * t);
            f32 x = item->m_MovePosition.get_x();
            f32 z = item->m_MovePosition.get_z();
            MovePos(t * item->m_MoveSpeed, item->m_MoveAngle, &x, &z);
            item->m_MovePosition.set_x(x);
            item->m_MovePosition.set_z(z);
            f32 floor = GetFloorY(z);
            if (item->m_MovePosition.get_y() < floor) {
                item->m_MovePosition.set_y(floor);
                item->m_Position = item->m_MovePosition;
                as::Context::current()->end(as::NATIVE_SUSPEND);
                return;
            }
            step -= t;
            if (!(step > 0.0f)) {
                break;
            }
        }
    }
    item->m_Position = item->m_MovePosition;
    as::Context::running()->wait();
}

// Lets an item fall to a point, without a jump first, and waits until it is there. `count` is the
// time in frames; with 0 it follows from the item's moving speed.
// 0x71007fcc50
static void FallPosition(const ItemHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Item* item = handle.get();
    as::Context* context = as::Context::current();
    if (item == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        math::Vec3 pos = item->m_Position;
        item->m_MoveMode = 1;
        item->m_MoveFrame = count;
        item->m_MovePosition = pos;
        item->m_MoveTargetPosition = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        item->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        item->m_MoveDistance = distance;
        f32 dy = ey - pos.get_y();
        if (dx >= 0.0f) {
            item->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            item->m_MoveDirection = -1;
        }
        f32 frame = item->m_MoveFrame;
        // The speed arm comes last (main's block order): `!(frame != 0)`, not `frame == 0`.
        if (!(frame != 0.0f)) {
            if (item->m_MoveSpeed == 0.0f) {
                item->m_MoveSpeed = 1.0f;
            }
            frame = distance / item->m_MoveSpeed;
            item->m_MoveFrame = frame;
            if (frame == 0.0f) {
                frame = 1.0f;
                item->m_MoveFrame = 1.0f;
            }
        } else {
            item->m_MoveSpeed = distance / frame;
        }
        item->m_JumpSpeed = 0.0f;
        item->m_FallAccel = (dy / frame) / (frame * -0.5f);
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = item->m_JumpSpeed;
            item->m_JumpSpeed = speed - t * item->m_FallAccel;
            item->m_MovePosition.set_y(item->m_MovePosition.get_y() + speed * t);
            f32 x = item->m_MovePosition.get_x();
            f32 z = item->m_MovePosition.get_z();
            MovePos(item->m_MoveSpeed, item->m_MoveAngle, &x, &z);
            item->m_MovePosition.set_x(x);
            item->m_MovePosition.set_z(z);
            item->m_MoveFrame -= t;
            if (item->m_MoveFrame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    item->m_Position = item->m_MovePosition;
    if (item->m_MoveFrame <= 0.0f) {
        item->m_Position = item->m_MoveTargetPosition;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::running()->wait();
}

// Moves an item to a point in a straight line and waits until it is there. `count` is the time in
// frames; with 0 it follows from the item's moving speed.
// 0x71007fd160
static void MovePosition(const ItemHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Item* item = handle.get();
    as::Context* context = as::Context::current();
    if (item == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        item->m_MoveFrame = count;
        item->m_MoveMode = 1;
        math::Vec3 pos = item->m_Position;
        item->m_MovePosition = pos;
        item->m_MoveTargetPosition = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        item->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        item->m_MoveDistance = distance;
        if (dx > 0.0f) {
            item->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            item->m_MoveDirection = -1;
        }
        if (item->m_MoveFrame != 0.0f) {
            item->m_MoveSpeed = distance / item->m_MoveFrame;
        } else {
            f32 speed = item->m_MoveSpeed;
            f32 frame = distance / speed;
            frame = frame != 0.0f ? frame : 1.0f;
            item->m_MoveFrame = frame;
            item->m_MoveSpeed = speed + (distance - speed * frame) / frame;
        }
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 x = item->m_MovePosition.get_x();
            f32 z = item->m_MovePosition.get_z();
            MovePos(t * item->m_MoveSpeed, item->m_MoveAngle, &x, &z);
            item->m_MovePosition.set_x(x);
            item->m_MovePosition.set_z(z);
            item->m_MoveFrame -= t;
            if (item->m_MoveFrame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    item->m_Position = item->m_MovePosition;
    if (item->m_MoveFrame <= 0.0f) {
        item->m_Position = item->m_MoveTargetPosition;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::running()->wait();
}

// The phase of the dive's arch (radians, 0 to pi) for `rest` units still to go; a zero distance
// counts as 1.
static inline f32 DivePhase(Item* item, f32 rest) {
    if (item->m_MoveDistance == 0.0f) {
        item->m_MoveDistance = 1.0f;
    }
    return nn::util::DegreeToRadian((1.0f - rest / item->m_MoveDistance) * 180.0f);
}

// A move along IntplSub's curve `type` (from DIVE_TYPE_FLOOR on, stopping at the
// floor), bowed by a half sine of height `mode`: upward, or across the line when `linetype` is set.
// 0x71007fd5f0
static void DivePosition(const ItemHandle& handle, f32 ex, f32 ey, f32 ez, f32 count, s32 mode, s32 type,
                         s32 linetype) {
    Item* item = handle.get();
    if (item != nullptr) {
        s32 intpl = type >= DIVE_TYPE_FLOOR ? type - DIVE_TYPE_FLOOR : type;
        if (as::Context::running()->isFirstCall()) {
            math::Vec3 pos = item->m_Position;
            item->m_MoveFrame = count;
            item->m_MoveMode = 1;
            f32 px = pos.get_x();
            f32 py = pos.get_y();
            f32 pz = pos.get_z();
            item->m_MoveStartPosition = pos;
            item->m_MovePosition = pos;
            item->m_MoveTargetPosition = math::Vec3(ex, ey, ez);
            f32 dx = px - ex;
            f32 dy = py - ey;
            f32 dz = pz - ez;
            f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            item->m_MoveDistance = distance;
            f32 frame = item->m_MoveFrame;
            if (frame == 0.0f) {
                frame = distance / item->m_MoveSpeed;
                item->m_MoveFrame = frame;
            } else {
                item->m_MoveSpeed = distance / frame;
            }
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            f32 toX = ex - pos.get_x();
            item->m_MoveElapsed = 0.0f;
            item->m_MoveAngle = 0.0f;
            if (toX > 0.0f) {
                item->m_MoveDirection = 1;
            } else if (toX < 0.0f) {
                item->m_MoveDirection = -1;
            }
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            f32 height = static_cast<f32>(mode);
            f32 depth = static_cast<f32>(-mode);
            do {
                const math::Vec3& start = item->m_MoveStartPosition;
                item->m_MovePosition.set_x(IntplSub(intpl, start.get_x(), item->m_MoveTargetPosition.get_x(), static_cast<s32>(item->m_MoveElapsed),
                                                      static_cast<s32>(item->m_MoveFrame)));
                item->m_MovePosition.set_y(IntplSub(intpl, start.get_y(), item->m_MoveTargetPosition.get_y(), static_cast<s32>(item->m_MoveElapsed),
                                                      static_cast<s32>(item->m_MoveFrame)));
                item->m_MovePosition.set_z(IntplSub(intpl, start.get_z(), item->m_MoveTargetPosition.get_z(), static_cast<s32>(item->m_MoveElapsed),
                                                      static_cast<s32>(item->m_MoveFrame)));
                math::Vec3 cur = item->m_MovePosition;
                if (type >= DIVE_TYPE_FLOOR) {
                    f32 floor = GetFloorY(cur.get_z());
                    if (cur.get_y() < floor) {
                        item->m_MoveElapsed = item->m_MoveFrame;
                        item->m_MoveTargetPosition = math::Vec3(cur.get_x(), floor, cur.get_z());
                    }
                }
                f32 t = std::fmin(step, 1.0f);
                item->m_MoveElapsed += t;
                if (item->m_MoveElapsed > item->m_MoveFrame) {
                    item->m_Position = item->m_MoveTargetPosition;
                    as::Context::current()->done();
                    return;
                }
                const math::Vec3& target = item->m_MoveTargetPosition;
                f32 rx = target.get_x() - cur.get_x();
                f32 ry = target.get_y() - cur.get_y();
                f32 rz = target.get_z() - cur.get_z();
                f32 rest = std::sqrt(rz * rz + (rx * rx + ry * ry));
                // FAKE: the height is kept as the two terms of its sum, in the order main adds them in each
                // arm; the declaration order is main's register choice
                float32x4_t pos;
                f32 x, y1, y0;
                if (linetype != 0) {
                    // Across the line from the start to the end, seen on the XY plane.
                    math::Vec3 line = target - start;
                    bool front;
                    if (line.get_x() > 0.0f) {
                        front = true;
                    } else if (line.get_x() < 0.0f) {
                        front = false;
                    } else {
                        front = !(target.get_y() - start.get_y() < 0.0f);
                    }
                    if (rest == 0.0f) {
                        rest = 1.0f;
                    }
                    f32 wave = nn::util::SinEst(DivePhase(item, rest));
                    f32 ay = std::fabs(line.get_y()) < 0.0001 ? 0.0001f : line.get_y();
                    f32 ax = std::fabs(line.get_x()) < 0.0001 ? 0.0001f : line.get_x();
                    f32 angle = wld::Atan2(ax, ay) * 360.0f / 6.2831855f;
                    if (!front) {
                        angle += 180.0f;
                    }
                    // FAKE: nodebug, main's FP register choice
                    __attribute__((nodebug)) f32 sin = nn::util::SinEst(nn::util::DegreeToRadian(angle));
                    f32 cos = nn::util::CosEst(nn::util::DegreeToRadian(angle + 180.0f));
                    f32 offsetX = 0.0f;
                    f32 offsetY = 0.0f;
                    if (mode != 0) {
                        offsetY = wave * sin * height;
                        offsetX = wave * cos * height;
                    }
                    pos = item->m_MovePosition._v;
                    x = pos[0];
                    y0 = pos[1];
                    y1 = offsetY;
                    x += offsetX;
                } else {
                    if (rest == 0.0f) {
                        rest = 1.0f;
                    }
                    f32 wave = nn::util::SinEst(DivePhase(item, rest));
                    if (mode == 0) {
                        wave = 0.0f;
                    }
                    f32 offsetY = mode < 0 ? depth * -wave : wave;
                    f32 scaled = offsetY * height;
                    pos = item->m_MovePosition._v;
                    y0 = mode >= 1 ? scaled : offsetY;
                    x = pos[0];
                    y1 = pos[1];
                }
                item->m_Position = math::Vec3(x, y0 + y1, pos[2]);
                step -= t;
            } while (step > 0.0f);
        }
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::item");
static as::RegisterGlobalFunction s_Entry("btl::item", asFUNCTION(Entry), "ItemHandle Entry(const string& name, const string& id)");
static as::RegisterGlobalFunction s_EntryFall("btl::item", asFUNCTION(EntryFall), "ItemHandle EntryFall(const string& name, const string& id)");
static as::RegisterGlobalFunction s_EntryFallGet("btl::item", asFUNCTION(EntryFallGet), "ItemHandle EntryFallGet(const string& name, const string& id)");
static as::RegisterGlobalFunction s_WaitEntry("btl::item", asFUNCTION(WaitEntry), "void WaitEntry(const ItemHandle& handle)");
static as::RegisterGlobalFunction s_Delete("btl::item", asFUNCTION(Delete), "void Delete(const ItemHandle& handle)");
static as::RegisterGlobalFunction s_SetFirstBoundPos("btl::item", asFUNCTION(SetFirstBoundPos), "void SetFirstBoundPos(const ItemHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetPosition("btl::item", asFUNCTIONPR(SetPosition, (const ItemHandle&, f32, f32, f32), void), "void SetPosition(const ItemHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetPosition2("btl::item", asFUNCTIONPR(SetPosition, (const ItemHandle&, const math::Vec3&), void), "void SetPosition(const ItemHandle& handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetPosition("btl::item", asFUNCTIONPR(GetPosition, (const ItemHandle&, f32&, f32&, f32&), void), "void GetPosition(const ItemHandle& handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetPosition2("btl::item", asFUNCTIONPR(GetPosition, (const ItemHandle&), math::Vec3), "math::Vec3 GetPosition(const ItemHandle& handle)");
static as::RegisterGlobalFunction s_SetScale("btl::item", asFUNCTIONPR(SetScale, (const ItemHandle&, f32, f32, f32), void), "void SetScale(const ItemHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetScale2("btl::item", asFUNCTIONPR(SetScale, (const ItemHandle&, const math::Vec3&), void), "void SetScale(const ItemHandle& handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetScale("btl::item", asFUNCTION(GetScale), "void GetScale(const ItemHandle& handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_Show("btl::item", asFUNCTION(Show), "void Show(const ItemHandle& handle)");
static as::RegisterGlobalFunction s_Hide("btl::item", asFUNCTION(Hide), "void Hide(const ItemHandle& handle)");
static as::RegisterGlobalFunction s_IsBound("btl::item", asFUNCTION(IsBound), "bool IsBound(const ItemHandle& handle)");
static as::RegisterGlobalFunction s_IsAlive("btl::item", asFUNCTION(IsAlive), "bool IsAlive(const ItemHandle& handle)");
static as::RegisterGlobalFunction s_SetAnimeSpeed("btl::item", asFUNCTION(SetAnimeSpeed), "void SetAnimeSpeed(const ItemHandle& handle, float speed)");
static as::RegisterGlobalFunction s_SetAnimeFrame("btl::item", asFUNCTION(SetAnimeFrame), "void SetAnimeFrame(const ItemHandle& handle, float frame)");
static as::RegisterGlobalFunction s_PlaySE("btl::item", asFUNCTION(PlaySE), "snd::VoiceHandle PlaySE(const ItemHandle& handle, const string& flag)");
static as::RegisterGlobalFunction s_SetMoveSpeed("btl::item", asFUNCTION(SetMoveSpeed), "void SetMoveSpeed(const ItemHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_SetJumpSpeed("btl::item", asFUNCTION(SetJumpSpeed), "void SetJumpSpeed(const ItemHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_SetFallAccel("btl::item", asFUNCTION(SetFallAccel), "void SetFallAccel(const ItemHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_JumpPosition("btl::item", asFUNCTION(JumpPosition), "void JumpPosition(const ItemHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_JumpContinue("btl::item", asFUNCTION(JumpContinue), "void JumpContinue(const ItemHandle& handle)");
static as::RegisterGlobalFunction s_FallPosition("btl::item", asFUNCTION(FallPosition), "void FallPosition(const ItemHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_MovePosition("btl::item", asFUNCTION(MovePosition), "void MovePosition(const ItemHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_DivePosition("btl::item", asFUNCTION(DivePosition), "void DivePosition(const ItemHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count, as_s32 mode, as_s32 type, as_s32 linetype)");
