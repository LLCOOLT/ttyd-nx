// The script namespace `btl::effect`: natives that start the battle's effects and place, show,
// follow and move them through a btl::EffectHandle.

#include <cmath>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "eft/manager.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "wld/angle.h"
#include "wld/btl/battle.h"
#include "wld/btl/effect.h"
#include "wld/btl/handle.h"
#include "wld/btl/stage.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/system.h"
#include "wld/btl/item/item.h"
#include "wld/btl/mobj/mobj.h"

using namespace wld::btl;

namespace {

// The floor under a move of the effect: the audience area's height behind the stage, else 0.
inline f32 GetFloorY(f32 z) {
    StageData* stage = g_BattleWork->m_StageData;
    return z <= stage->m_Depth ? 0.0f : stage->m_AudienceAreaHeight;
}

}  // namespace

// Starts the effect `id` under the name `name` at the origin.
// 0x7100834d70
static effect::EffectHandle Entry(const as::string& name, const as::string& id) {
    effect::EffectHandle handle = effect::Entry(g_BattleWork->m_EffectManager, name.c_str(), id.c_str(),
                                                math::Vec3(0.0f, 0.0f, 0.0f), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
    as::Context::current()->done();
    return handle;
}

// Starts effect `id` at a point. `name` is what scripts find it by.
// 0x7100834e80
static effect::EffectHandle Entry(const as::string& name, const as::string& id, f32 x, f32 y, f32 z) {
    effect::EffectHandle handle = effect::Entry(g_BattleWork->m_EffectManager, name.c_str(), id.c_str(),
                                                math::Vec3(x, y, z), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
    as::Context::current()->done();
    return handle;
}

// Starts effect `id` at a point. `name` is what scripts find it by.
// 0x7100834fb0
static effect::EffectHandle Entry(const as::string& name, const as::string& id, const math::Vec3& pos) {
    effect::EffectHandle handle = effect::Entry(g_BattleWork->m_EffectManager, name.c_str(), id.c_str(), pos, 1.0f,
                                                math::Vec3(0.0f, 0.0f, 0.0f));
    as::Context::current()->done();
    return handle;
}

// Starts effect `id` at a point, with a size. `name` is what scripts find it by.
// 0x71008350c0
static effect::EffectHandle Entry(const as::string& name, const as::string& id, f32 x, f32 y, f32 z, f32 scale) {
    effect::EffectHandle handle = effect::Entry(g_BattleWork->m_EffectManager, name.c_str(), id.c_str(),
                                                math::Vec3(x, y, z), scale, math::Vec3(0.0f, 0.0f, 0.0f));
    as::Context::current()->done();
    return handle;
}

// Starts effect `id` at a point, with a size. `name` is what scripts find it by.
// 0x7100835200
static effect::EffectHandle Entry(const as::string& name, const as::string& id, const math::Vec3& pos, f32 scale) {
    effect::EffectHandle handle = effect::Entry(g_BattleWork->m_EffectManager, name.c_str(), id.c_str(), pos, scale,
                                                math::Vec3(0.0f, 0.0f, 0.0f));
    as::Context::current()->done();
    return handle;
}

// Starts the effect on the locator `locator` of the part `parts` of the unit `unit`.
// 0x7100835320
static effect::EffectHandle Entry(const as::string& name, const as::string& id, s32 unit, s32 parts,
                                  const as::string& locator) {
    unit::BTLUNIT* target = GetUnit(unit);
    unit::UNITPARTS* part = target != nullptr ? target->getParts(parts) : nullptr;
    effect::EffectHandle handle =
        effect::Entry(g_BattleWork->m_EffectManager, name.c_str(), id.c_str(), part, locator.c_str());
    as::Context::current()->done();
    return handle;
}

// Removes an effect.
// 0x71008354e0
static void Delete(const effect::EffectHandle& handle) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->destroy();
    }
    as::Context::current()->done();
}

// Fades the eft effect out.
// 0x71008355e0
static void Stop(const effect::EffectHandle& handle) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr && effect->m_Handle.isValid()) {
        eft::g_Manager->fadeEffect(effect->m_Handle.m_Effect);
        effect->m_Handle.m_Effect = nullptr;
    }
    as::Context::current()->done();
}

// Ends the eft effect at once.
// 0x7100835700
static void Kill(const effect::EffectHandle& handle) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr && effect->m_Handle.isValid()) {
        eft::g_Manager->killEffect(effect->m_Handle.m_Effect);
        effect->m_Handle.m_Effect = nullptr;
    }
    as::Context::current()->done();
}

// Sets the position of an effect.
// 0x7100835820
static void SetPosition(const effect::EffectHandle& handle, f32 x, f32 y, f32 z) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_Position = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// The position of an effect. Nothing is written when the effect is gone.
// 0x7100835920
static void GetPosition(const effect::EffectHandle& handle, f32& x, f32& y, f32& z) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        x = effect->m_Position.get_x();
        y = effect->m_Position.get_y();
        z = effect->m_Position.get_z();
    }
    as::Context::current()->done();
}

// Sets how far an effect is drawn from its position.
// 0x7100835a30
static void SetOffsetPosition(const effect::EffectHandle& handle, f32 x, f32 y, f32 z) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_DispOffsetPos = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Sets the rotation of an effect.
// 0x7100835b30
static void SetRotate(const effect::EffectHandle& handle, f32 x, f32 y, f32 z) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_Rot = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Sets the size of an effect.
// 0x7100835c30
static void SetScale(const effect::EffectHandle& handle, f32 x, f32 y, f32 z) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_Scale = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// The size of an effect. Nothing is written when the effect is gone.
// 0x7100835d30
static void GetScale(const effect::EffectHandle& handle, f32& x, f32& y, f32& z) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        x = effect->m_Scale.get_x();
        y = effect->m_Scale.get_y();
        z = effect->m_Scale.get_z();
    }
    as::Context::current()->done();
}

// Shows an effect.
// 0x7100835e40
static void Show(const effect::EffectHandle& handle) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_Visible = true;
    }
    as::Context::current()->done();
}

// Hides an effect.
// 0x7100835f40
static void Hide(const effect::EffectHandle& handle) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_Visible = false;
    }
    as::Context::current()->done();
}

// Whether an effect still exists.
// 0x7100836030
static bool IsAlive(const effect::EffectHandle& handle) {
    return handle.get() != nullptr;
}

// Makes the effect follow the unit `id`; `pos_only` keeps its own scale.
// 0x7100836080
static void SetFollow(const effect::EffectHandle& handle, s32 id, bool pos_only) {
    as::Context* context = as::Context::current();
    effect::Effect* effect = handle.get();
    s32 index = BattleTransID(context, id);
    unit::BTLUNIT* unit = g_BattleWork->getUnit(index);
    if (effect != nullptr && unit != nullptr) {
        effect->setFollowUnit(unit, pos_only, false, false);
    }
    as::Context::current()->done();
}

// Makes the effect follow the locator `locator` of the part `parts` of the unit `id`.
// 0x7100836260
static void SetFollow(const effect::EffectHandle& handle, s32 id, s32 parts, const as::string& locator,
                      bool pos_only) {
    as::Context* context = as::Context::current();
    effect::Effect* effect = handle.get();
    s32 index = BattleTransID(context, id);
    unit::BTLUNIT* unit = g_BattleWork->getUnit(index);
    if (unit != nullptr) {
        unit::UNITPARTS* part = unit->getParts(parts);
        if (effect != nullptr && part != nullptr) {
            // The locator is looked up in the part's model first and the result dropped.
            const char* name = locator.c_str();
            unit::Model* model = part->m_Model.get();
            if (model != nullptr) {
                model->m_ModelLoads.m_Model.get()->getObj()->m_Locators->find(name);
            }
            effect->setFollowParts(part, locator.c_str(), pos_only, 0, 1);
        }
    }
    as::Context::current()->done();
}

// Makes an effect follow the point `locator` of an item. With `pos_only` it does not turn with the
// item.
// 0x71008364c0
static void SetFollow(const effect::EffectHandle& handle, const item::ItemHandle& item, const as::string& locator,
                      bool pos_only) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->setFollowItem(item.get(), locator.c_str(), pos_only, 0);
    }
    as::Context::current()->done();
}

// Makes an effect follow the point `locator` of a map object. With `pos_only` it does not turn with
// the object.
// 0x7100836620
static void SetFollow(const effect::EffectHandle& handle, const mobj::MobjHandle& mobj, const as::string& locator,
                      bool pos_only) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->setFollowMobj(mobj.get(), locator.c_str(), pos_only, 0);
    }
    as::Context::current()->done();
}

// Sets the offset from the thing an effect follows.
// 0x7100836780
static void SetFollowPos(const effect::EffectHandle& handle, math::Vec3& pos) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_FollowPos = pos;
    }
    as::Context::current()->done();
}

// Sets how strongly an effect takes over the size of the thing it follows.
// 0x71008368a0
static void SetFollowScale(const effect::EffectHandle& handle, math::Vec3& scale) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_FollowScaleRate = scale;
    }
    as::Context::current()->done();
}

// Sets how fast an effect moves along the ground.
// 0x71008369c0
static void SetMoveSpeed(const effect::EffectHandle& handle, f32 spd) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_MoveSpeed = spd;
    }
    as::Context::current()->done();
}

// Sets the upward speed of an effect.
// 0x7100836ab0
static void SetJumpSpeed(const effect::EffectHandle& handle, f32 spd) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_JumpSpeed = spd;
    }
    as::Context::current()->done();
}

// Sets how fast an effect speeds up while falling.
// 0x7100836ba0
static void SetFallAccel(const effect::EffectHandle& handle, f32 spd) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        effect->m_FallAccel = spd;
    }
    as::Context::current()->done();
}

// Jumps the effect to (ex, ey, ez) in `count` frames (0: at its move speed), falling at its fall
// acceleration.
// 0x7100836c90
static void JumpPosition(const effect::EffectHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    effect::Effect* effect = handle.get();
    as::Context* context = as::Context::current();
    if (effect != nullptr) {
        if (context->isFirstCall()) {
            effect->m_MoveMode = effect::EFFECT_MOVE_MODE_MOVE;
            if (count != 0.0f) {
                effect->m_MoveFrame = count;
            }
            math::Vec3 pos = effect->m_Position;
            effect->m_MoveStart = pos;
            effect->m_MovePosition = pos;
            effect->m_MoveTarget = math::Vec3(ex, ey, ez);
            f32 dx = ex - pos.get_x();
            f32 dz = ez - pos.get_z();
            effect->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
            f32 distance = std::sqrt(dx * dx + dz * dz);
            if (dx >= 0.0f) {
                effect->m_MoveDirection = 1;
            } else if (dx < 0.0f) {
                effect->m_MoveDirection = -1;
            }
            f32 frame = effect->m_MoveFrame;
            f32 speed;
            f32 moved;
            if (!(frame != 0.0f)) {
                speed = effect->m_MoveSpeed;
                frame = distance / speed;
                effect->m_MoveFrame = frame;
                moved = speed * frame;
            } else {
                speed = distance / frame;
                moved = frame * speed;
                effect->m_MoveSpeed = speed;
            }
            f32 rest = distance - moved;
            effect->m_MoveDistance = rest;
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            effect->m_JumpSpeed = (ey - pos.get_y()) / frame + frame * effect->m_FallAccel * 0.5f;
            effect->m_MoveSpeed = speed + rest / frame;
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            do {
                f32 t = std::fmin(step, 1.0f);
                f32 speed = effect->m_JumpSpeed;
                effect->m_MovePosition.set_y(effect->m_MovePosition.get_y() + speed * t);
                effect->m_JumpSpeed = speed - t * effect->m_FallAccel;
                if (effect->m_JumpSpeed < 0.0f &&
                    effect->m_MovePosition.get_y() < effect->m_MoveTarget.get_y()) {
                    effect->m_MovePosition.set_y(effect->m_MoveTarget.get_y());
                }
                f32 x = effect->m_MovePosition.get_x();
                f32 z = effect->m_MovePosition.get_z();
                MovePos(t * effect->m_MoveSpeed, effect->m_MoveAngle, &x, &z);
                effect->m_MovePosition.set_x(x);
                effect->m_MovePosition.set_z(z);
                effect->m_MoveFrame -= t;
                if (effect->m_MoveFrame <= 0.0f) {
                    break;
                }
                step -= t;
            } while (step > 0.0f);
        }
        effect->m_Position = effect->m_MovePosition;
        if (effect->m_MoveFrame <= 0.0f) {
            effect->m_Position = effect->m_MoveTarget;
            as::Context::current()->end(as::NATIVE_SUSPEND);
            return;
        }
        as::Context::running()->wait();
        return;
    }
    context->done();
}

// Keeps the effect's jump going (in its direction, at its speeds) until it falls to the floor.
// 0x7100837210
static void JumpContinue(const effect::EffectHandle& handle) {
    effect::Effect* effect = handle.get();
    as::Context* context = as::Context::current();
    if (effect == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        effect->m_MoveMode = effect::EFFECT_MOVE_MODE_MOVE;
        effect->m_MovePosition = effect->m_Position;
    }
    // The inner loop is rotated (its test at the bottom); the outer test is the guard.
    f32 step = pouch::g_PouchData->fieldTimeStep;
    while (step > 0.0f) {
        while (true) {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = effect->m_JumpSpeed;
            effect->m_JumpSpeed = speed - t * effect->m_FallAccel;
            effect->m_MovePosition.set_y(effect->m_MovePosition.get_y() + speed * t);
            f32 x = effect->m_MovePosition.get_x();
            f32 z = effect->m_MovePosition.get_z();
            MovePos(t * effect->m_MoveSpeed, effect->m_MoveAngle, &x, &z);
            effect->m_MovePosition.set_x(x);
            effect->m_MovePosition.set_z(z);
            f32 floor = GetFloorY(z);
            if (effect->m_MovePosition.get_y() < floor) {
                effect->m_MovePosition.set_y(floor);
                effect->m_Position = effect->m_MovePosition;
                as::Context::current()->end(as::NATIVE_SUSPEND);
                return;
            }
            step -= t;
            if (!(step > 0.0f)) {
                break;
            }
        }
    }
    effect->m_Position = effect->m_MovePosition;
    as::Context::running()->wait();
}

// Drops the effect onto (ex, ey, ez) in `count` frames (0: at its move speed), starting with no
// vertical speed.
// 0x7100837540
static void FallPosition(const effect::EffectHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    effect::Effect* effect = handle.get();
    as::Context* context = as::Context::current();
    if (effect == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        math::Vec3 pos = effect->m_Position;
        effect->m_MoveMode = effect::EFFECT_MOVE_MODE_MOVE;
        effect->m_MoveFrame = count;
        effect->m_MovePosition = pos;
        effect->m_MoveTarget = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        effect->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        effect->m_MoveDistance = distance;
        f32 dy = ey - pos.get_y();
        if (dx >= 0.0f) {
            effect->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            effect->m_MoveDirection = -1;
        }
        f32 frame = effect->m_MoveFrame;
        // The speed arm comes last (main's block order): `!(frame != 0)`, not `frame == 0`.
        if (!(frame != 0.0f)) {
            if (effect->m_MoveSpeed == 0.0f) {
                effect->m_MoveSpeed = 1.0f;
            }
            frame = distance / effect->m_MoveSpeed;
            effect->m_MoveFrame = frame;
            if (frame == 0.0f) {
                frame = 1.0f;
                effect->m_MoveFrame = 1.0f;
            }
        } else {
            effect->m_MoveSpeed = distance / frame;
        }
        effect->m_JumpSpeed = 0.0f;
        effect->m_FallAccel = (dy / frame) / (frame * -0.5f);
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = effect->m_JumpSpeed;
            effect->m_MovePosition.set_y(effect->m_MovePosition.get_y() + speed * t);
            effect->m_JumpSpeed = speed - t * effect->m_FallAccel;
            f32 x = effect->m_MovePosition.get_x();
            f32 z = effect->m_MovePosition.get_z();
            // BUG: this moves by the whole speed, not by t of it.
            MovePos(effect->m_MoveSpeed, effect->m_MoveAngle, &x, &z);
            effect->m_MovePosition.set_x(x);
            effect->m_MovePosition.set_z(z);
            effect->m_MoveFrame -= t;
            if (effect->m_MoveFrame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    effect->m_Position = effect->m_MovePosition;
    if (effect->m_MoveFrame <= 0.0f) {
        effect->m_Position = effect->m_MoveTarget;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::running()->wait();
}

// Slides the effect along the ground to (ex, ey, ez) in `count` frames (0: at its move speed).
// 0x7100837a50
static void MovePosition(const effect::EffectHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    effect::Effect* effect = handle.get();
    as::Context* context = as::Context::current();
    if (effect == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        effect->m_MoveFrame = count;
        effect->m_MoveMode = effect::EFFECT_MOVE_MODE_MOVE;
        math::Vec3 pos = effect->m_Position;
        effect->m_MovePosition = pos;
        effect->m_MoveTarget = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        effect->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        effect->m_MoveDistance = distance;
        if (dx > 0.0f) {
            effect->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            effect->m_MoveDirection = -1;
        }
        if (effect->m_MoveFrame != 0.0f) {
            effect->m_MoveSpeed = distance / effect->m_MoveFrame;
        } else {
            f32 speed = effect->m_MoveSpeed;
            f32 frame = distance / speed;
            frame = frame != 0.0f ? frame : 1.0f;
            effect->m_MoveFrame = frame;
            effect->m_MoveSpeed = speed + (distance - speed * frame) / frame;
        }
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 x = effect->m_MovePosition.get_x();
            f32 z = effect->m_MovePosition.get_z();
            MovePos(t * effect->m_MoveSpeed, effect->m_MoveAngle, &x, &z);
            effect->m_MovePosition.set_x(x);
            effect->m_MovePosition.set_z(z);
            effect->m_MoveFrame -= t;
            if (effect->m_MoveFrame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    effect->m_Position = effect->m_MovePosition;
    if (effect->m_MoveFrame <= 0.0f) {
        effect->m_Position = effect->m_MoveTarget;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::running()->wait();
}

// The phase of the dive's arch (radians, 0 to pi) for `rest` units still to go; a zero distance
// counts as 1.
static inline f32 DivePhase(effect::Effect* effect, f32 rest) {
    if (rest == 0.0f) {
        rest = 1.0f;
    }
    if (effect->m_MoveDistance == 0.0f) {
        effect->m_MoveDistance = 1.0f;
    }
    return nn::util::DegreeToRadian((1.0f - rest / effect->m_MoveDistance) * 180.0f);
}

// The offset of the arch along `dir` (nothing at height 0).
static inline math::Vec2 DiveOffset(const math::Vec2& dir, f32 wave, f32 height, s32 mode) {
    if (mode == 0) {
        return math::Vec2(0.0f, 0.0f);
    }
    return math::Vec2(dir.y, dir.x) * wave * height;
}

// A move along IntplSub's curve `type` (from 100 on, stopping at the
// floor), bowed by a half sine of height `mode`: upward, or across the line when `linetype` is set.
// 0x7100837ee0
static void DivePosition(const effect::EffectHandle& handle, f32 ex, f32 ey, f32 ez, f32 count, s32 mode, s32 type,
                         s32 linetype) {
    effect::Effect* effect = handle.get();
    if (effect != nullptr) {
        s32 intpl = type >= 100 ? type - 100 : type;
        if (as::Context::running()->isFirstCall()) {
            math::Vec3 pos = effect->m_Position;
            f32 y = pos.get_y();
            f32 x = pos.get_x();
            effect->m_MoveMode = 1;
            effect->m_MoveStart = pos;
            effect->m_MovePosition = pos;
            f32 dx = x - ex;
            effect->m_MoveTarget = math::Vec3(ex, ey, ez);
            effect->m_MoveFrame = count;
            f32 dy = y - ey;
            f32 dz = pos.get_z() - ez;
            f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            effect->m_MoveDistance = distance;
            f32 frame = effect->m_MoveFrame;
            if (frame == 0.0f) {
                frame = distance / effect->m_MoveSpeed;
                effect->m_MoveFrame = frame;
            } else {
                effect->m_MoveSpeed = distance / frame;
            }
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            f32 toX = ex - pos.get_x();
            effect->m_MoveCount = 0.0f;
            effect->m_MoveAngle = 0.0f;
            if (toX > 0.0f) {
                effect->m_MoveDirection = 1;
            } else if (toX < 0.0f) {
                effect->m_MoveDirection = -1;
            }
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            f32 height = static_cast<f32>(mode);
            f32 depth = static_cast<f32>(-mode);
            do {
                const math::Vec3& start = effect->m_MoveStart;
                effect->m_MovePosition.set_x(IntplSub(intpl, start.get_x(), effect->m_MoveTarget.get_x(), static_cast<s32>(effect->m_MoveCount),
                                                      static_cast<s32>(effect->m_MoveFrame)));
                effect->m_MovePosition.set_y(IntplSub(intpl, start.get_y(), effect->m_MoveTarget.get_y(), static_cast<s32>(effect->m_MoveCount),
                                                      static_cast<s32>(effect->m_MoveFrame)));
                effect->m_MovePosition.set_z(IntplSub(intpl, start.get_z(), effect->m_MoveTarget.get_z(), static_cast<s32>(effect->m_MoveCount),
                                                      static_cast<s32>(effect->m_MoveFrame)));
                math::Vec3 cur = effect->m_MovePosition;
                if (type >= 100) {
                    f32 floor = GetFloorY(cur.get_z());
                    if (cur.get_y() < floor) {
                        effect->m_MoveCount = effect->m_MoveFrame;
                        effect->m_MoveTarget = math::Vec3(cur.get_x(), floor, cur.get_z());
                    }
                }
                f32 t = std::fmin(step, 1.0f);
                effect->m_MoveCount += t;
                if (effect->m_MoveCount > effect->m_MoveFrame) {
                    effect->m_Position = effect->m_MoveTarget;
                    as::Context::current()->done();
                    return;
                }
                const math::Vec3& target = effect->m_MoveTarget;
                f32 rx = target.get_x() - cur.get_x();
                f32 ry = target.get_y() - cur.get_y();
                f32 rz = target.get_z() - cur.get_z();
                f32 rest = std::sqrt(rz * rz + (rx * rx + ry * ry));
                float32x4_t pos;
                f32 x;
                // FAKE: the two terms of the new y, crossed between the arms (position + offset here,
                // offset + position there): main's operand order and registers in the shared add.
                f32 y0;
                f32 y1;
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
                    f32 wave = nn::util::SinEst(DivePhase(effect, rest));
                    f32 ay = std::fabs(line.get_y()) < 0.0001 ? 0.0001f : line.get_y();
                    f32 ax = std::fabs(line.get_x()) < 0.0001 ? 0.0001f : line.get_x();
                    f32 angle = wld::Atan2(ax, ay) * 360.0f / 6.2831855f;
                    if (!front) {
                        angle += 180.0f;
                    }
                    math::Vec2 offset =
                        DiveOffset(math::Vec2(nn::util::SinEst(nn::util::DegreeToRadian(angle)),
                                              nn::util::CosEst(nn::util::DegreeToRadian(angle + 180.0f))),
                                   wave, height, mode);
                    pos = effect->m_MovePosition._v;
                    x = pos[0];
                    y0 = pos[1];
                    y1 = offset.y;
                    x += offset.x;
                } else {
                    if (rest == 0.0f) {
                        rest = 1.0f;
                    }
                    f32 wave = nn::util::SinEst(DivePhase(effect, rest));
                    if (mode == 0) {
                        wave = 0.0f;
                    }
                    f32 offsetY = mode < 0 ? depth * -wave : wave;
                    f32 scaled = offsetY * height;
                    pos = effect->m_MovePosition._v;
                    y0 = mode >= 1 ? scaled : offsetY;
                    x = pos[0];
                    y1 = pos[1];
                }
                effect->m_Position = math::Vec3(x, y0 + y1, pos[2]);
                step -= t;
            } while (step > 0.0f);
        }
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::effect");
static as::RegisterGlobalFunction s_Entry("btl::effect", asFUNCTIONPR(Entry, (const as::string&, const as::string&), effect::EffectHandle), "EffectHandle Entry(const string& name, const string& id)");
static as::RegisterGlobalFunction s_Entry2("btl::effect", asFUNCTIONPR(Entry, (const as::string&, const as::string&, f32, f32, f32), effect::EffectHandle), "EffectHandle Entry(const string& name, const string& id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_Entry3("btl::effect", asFUNCTIONPR(Entry, (const as::string&, const as::string&, const math::Vec3&), effect::EffectHandle), "EffectHandle Entry(const string& name, const string& id, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_Entry4("btl::effect", asFUNCTIONPR(Entry, (const as::string&, const as::string&, f32, f32, f32, f32), effect::EffectHandle), "EffectHandle Entry(const string& name, const string& id, as_f32 x, as_f32 y, as_f32 z, as_f32 scale)");
static as::RegisterGlobalFunction s_Entry5("btl::effect", asFUNCTIONPR(Entry, (const as::string&, const as::string&, const math::Vec3&, f32), effect::EffectHandle), "EffectHandle Entry(const string& name, const string& id, const math::Vec3& pos, as_f32 scale)");
static as::RegisterGlobalFunction s_Entry6("btl::effect", asFUNCTIONPR(Entry, (const as::string&, const as::string&, s32, s32, const as::string&), effect::EffectHandle), "EffectHandle Entry(const string& name, const string& id, as_s32 unit, as_s32 parts, const string& locator)");
static as::RegisterGlobalFunction s_Delete("btl::effect", asFUNCTION(Delete), "void Delete(const EffectHandle& handle)");
static as::RegisterGlobalFunction s_Stop("btl::effect", asFUNCTION(Stop), "void Stop(const EffectHandle& handle)");
static as::RegisterGlobalFunction s_Kill("btl::effect", asFUNCTION(Kill), "void Kill(const EffectHandle& handle)");
static as::RegisterGlobalFunction s_SetPosition("btl::effect", asFUNCTION(SetPosition), "void SetPosition(const EffectHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPosition("btl::effect", asFUNCTION(GetPosition), "void GetPosition(const EffectHandle& handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetOffsetPosition("btl::effect", asFUNCTION(SetOffsetPosition), "void SetOffsetPosition(const EffectHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetRotate("btl::effect", asFUNCTION(SetRotate), "void SetRotate(const EffectHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetScale("btl::effect", asFUNCTION(SetScale), "void SetScale(const EffectHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetScale("btl::effect", asFUNCTION(GetScale), "void GetScale(const EffectHandle& handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_Show("btl::effect", asFUNCTION(Show), "void Show(const EffectHandle& handle)");
static as::RegisterGlobalFunction s_Hide("btl::effect", asFUNCTION(Hide), "void Hide(const EffectHandle& handle)");
static as::RegisterGlobalFunction s_IsAlive("btl::effect", asFUNCTION(IsAlive), "bool IsAlive(const EffectHandle& handle)");
static as::RegisterGlobalFunction s_SetFollow("btl::effect", asFUNCTIONPR(SetFollow, (const effect::EffectHandle&, s32, bool), void), "void SetFollow(const EffectHandle& handle, as_s32 id, bool pos_only)");
static as::RegisterGlobalFunction s_SetFollow2("btl::effect", asFUNCTIONPR(SetFollow, (const effect::EffectHandle&, s32, s32, const as::string&, bool), void), "void SetFollow(const EffectHandle& handle, as_s32 id, as_s32 parts, const string& locator, bool pos_only)");
static as::RegisterGlobalFunction s_SetFollow3("btl::effect", asFUNCTIONPR(SetFollow, (const effect::EffectHandle&, const item::ItemHandle&, const as::string&, bool), void), "void SetFollow(const EffectHandle& handle, const ItemHandle& item, const string& locator, bool pos_only)");
static as::RegisterGlobalFunction s_SetFollow4("btl::effect", asFUNCTIONPR(SetFollow, (const effect::EffectHandle&, const mobj::MobjHandle&, const as::string&, bool), void), "void SetFollow(const EffectHandle& handle, const MobjHandle& mobj, const string& locator, bool pos_only)");
static as::RegisterGlobalFunction s_SetFollowPos("btl::effect", asFUNCTION(SetFollowPos), "void SetFollowPos(const EffectHandle& handle, math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetFollowScale("btl::effect", asFUNCTION(SetFollowScale), "void SetFollowScale(const EffectHandle& handle, math::Vec3& scale)");
static as::RegisterGlobalFunction s_SetMoveSpeed("btl::effect", asFUNCTION(SetMoveSpeed), "void SetMoveSpeed(const EffectHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_SetJumpSpeed("btl::effect", asFUNCTION(SetJumpSpeed), "void SetJumpSpeed(const EffectHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_SetFallAccel("btl::effect", asFUNCTION(SetFallAccel), "void SetFallAccel(const EffectHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_JumpPosition("btl::effect", asFUNCTION(JumpPosition), "void JumpPosition(const EffectHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_JumpContinue("btl::effect", asFUNCTION(JumpContinue), "void JumpContinue(const EffectHandle& handle)");
static as::RegisterGlobalFunction s_FallPosition("btl::effect", asFUNCTION(FallPosition), "void FallPosition(const EffectHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_MovePosition("btl::effect", asFUNCTION(MovePosition), "void MovePosition(const EffectHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_DivePosition("btl::effect", asFUNCTION(DivePosition), "void DivePosition(const EffectHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count, as_s32 mode, as_s32 type, as_s32 linetype)");
// 0x7100838880 is this file's static initialiser (the records above).
