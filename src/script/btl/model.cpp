// The script namespace `btl::model`: natives that enter models into the battle
// (wld::btl::unit::Model, through BattleWork::m_UnitModelManager) and show, place, animate and
// move them.

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "gfx/util/model.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "wld/angle.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/stage.h"
#include "wld/btl/unit/model.h"
#include "wld/chr/handle.h"
#include "wld/system.h"

using namespace wld::btl;
using wld::btl::unit::Model;
using wld::btl::unit::ModelHandle;
using gfx::models::DefaultObj;

namespace wld {
namespace chr {
// Makes `chr` follow `target`'s locator (src/wld/chr/chr.cpp, declared here as in
// src/script/chr_8.cpp because wld/chr/chr.h is wide); inlined here only after the link.
void FollowChr(Chr* chr, const ChrHandle& target, const char* locator, bool keepRelative, bool ignoreHit);
}  // namespace chr
}  // namespace wld

// The type of DivePosition from which the model stops at the floor (the rest is IntplSub's mode).
static const s32 DIVE_TYPE_FLOOR = 100;

// The special mask bit of the glow filter (ApplyGlowFilter).
static const u32 SPECIAL_MASK_GLOW = 0x4000;

// The height of the floor under the depth `z`: the audience's area behind the stage, else zero.
static inline f32 GetFloorY(f32 z) {
    StageData* stage = g_BattleWork->m_StageData;
    return z <= stage->m_Depth ? 0.0f : stage->m_AudienceAreaHeight;
}

// The animation in slot `ch` of the model's current render object.
static inline gfx::ModelAnim* GetAnime(Model* model, s32 ch) {
    return model->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[ch].get();
}

// Makes an additional model for a unit, without a shadow. `name` is what scripts find it by.
// 0x710084ad00
static ModelHandle Entry(const as::string& name, const as::string& model_id) {
    unit::ModelManager* manager = g_BattleWork->m_UnitModelManager;
    ModelHandle handle = manager->entry(name.c_str(), model_id.c_str());
    if (Model* model = handle.get()) {
        model->m_ShadowDisabled = true;
    }
    as::Context::current()->done();
    return handle;
}

// Removes a model.
// 0x710084ae40
static void Delete(ModelHandle handle) {
    if (Model* model = handle.get()) {
        model->attach();
    }
    as::Context::current()->done();
}

// Whether a model has loaded.
// 0x710084af40
static bool IsReady(ModelHandle handle) {
    Model* model = handle.get();
    bool ready = model != nullptr && model->m_StateReady;
    as::Context::current()->done();
    return ready;
}

// Waits until a model has loaded.
// 0x710084b040
static void WaitIsReady(ModelHandle handle) {
    Model* model = handle.get();
    if (model == nullptr || !model->m_StateReady) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

// Shows a model.
// 0x710084b190
static void Show(ModelHandle handle) {
    if (Model* model = handle.get()) {
        model->show();
    }
    as::Context::current()->done();
}

// Hides a model.
// 0x710084b290
static void Hide(ModelHandle handle) {
    if (Model* model = handle.get()) {
        model->hide();
    }
    as::Context::current()->done();
}

// Sets the position of a model.
// 0x710084b390
static void SetPosition(ModelHandle handle, const math::Vec3& pos) {
    if (Model* model = handle.get()) {
        model->m_Position.set_x(pos.get_x());
        model->m_Position.set_y(pos.get_y());
        model->m_Position.set_z(pos.get_z());
    }
    as::Context::current()->done();
}

// Sets the position of a model.
// 0x710084b4b0
static void SetPosition(ModelHandle handle, f32 x, f32 y, f32 z) {
    if (Model* model = handle.get()) {
        model->m_Position = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Sets the size of a model.
// 0x710084b5b0
static void SetScale(ModelHandle handle, const math::Vec3& scale) {
    if (Model* model = handle.get()) {
        model->m_Scale.set_x(scale.get_x());
        model->m_Scale.set_y(scale.get_y());
        model->m_Scale.set_z(scale.get_z());
    }
    as::Context::current()->done();
}

// Sets the size of a model.
// 0x710084b6d0
static void SetScale(ModelHandle handle, f32 x, f32 y, f32 z) {
    if (Model* model = handle.get()) {
        model->m_Scale = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Sets the rotation of a model.
// 0x710084b7d0
static void SetRotate(ModelHandle handle, const math::Vec3& rot) {
    if (Model* model = handle.get()) {
        model->m_Rot.set_x(rot.get_x());
        model->m_Rot.set_y(rot.get_y());
        model->m_Rot.set_z(rot.get_z());
    }
    as::Context::current()->done();
}

// Sets the rotation of a model.
// 0x710084b8f0
static void SetRotate(ModelHandle handle, f32 x, f32 y, f32 z) {
    if (Model* model = handle.get()) {
        model->m_Rot = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Plays an animation of a model, unless it is playing already.
// 0x710084b9f0
static void ChangeAnime(ModelHandle handle, const as::string& anime) {
    if (Model* model = handle.get()) {
        model->changeAnime(anime.c_str(), 0, 0.0f, false, false);
    }
    as::Context::current()->done();
}

// Plays an animation of a model on channel `ch`, unless it is playing already.
// 0x710084bb00
static void ChangeAnime(ModelHandle handle, const as::string& anime, s32 ch) {
    if (Model* model = handle.get()) {
        model->changeAnime(anime.c_str(), ch, 0.0f, false, false);
    }
    as::Context::current()->done();
}

// Plays an animation of a model from the start, even if it is playing already.
// 0x710084bc20
static void ChangeAnimeForce(ModelHandle handle, const as::string& anime) {
    if (Model* model = handle.get()) {
        model->changeAnime(anime.c_str(), 0, 0.0f, true, false);
    }
    as::Context::current()->done();
}

// Plays an animation of a model on channel `ch` from the start, even if it is playing already.
// 0x710084bd30
static void ChangeAnimeForce(ModelHandle handle, const as::string& anime, s32 ch) {
    if (Model* model = handle.get()) {
        model->changeAnime(anime.c_str(), ch, 0.0f, true, false);
    }
    as::Context::current()->done();
}

// True while `anim` has a frame control and has not ended (a reference: both fields are read
// before the test, one `ccmp`).
static inline bool IsAnimeRunning(const gfx::ModelAnim& anim) { return anim.m_FrameCtrl != nullptr && !anim.m_IsEnded; }

// Waits while the animation in slot 0 plays and has not ended (the body written in each native:
// a shared inline helper drops the done path's null tests).
// 0x710084be50
static void WaitAnimeLooped(ModelHandle handle) {
    if (Model* model = handle.get()) {
        gfx::ModelAnim* anim = GetAnime(model, 0);
        if (anim != nullptr && IsAnimeRunning(*anim)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

// Waits until a model's animation on channel `ch` has played through.
// 0x710084bff0
static void WaitAnimeLooped(ModelHandle handle, s32 ch) {
    if (Model* model = handle.get()) {
        gfx::ModelAnim* anim = GetAnime(model, ch);
        if (anim != nullptr && IsAnimeRunning(*anim)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

// Sets the frame of a model's animation.
// 0x710084c190
static void SetFrameAnime(ModelHandle handle, f32 frame) {
    if (Model* model = handle.get()) {
        model->m_ModelLoads.m_Model->setAnimeFrame(frame, 0);
    }
    as::Context::current()->done();
}

// Sets the speed of a model's animation.
// 0x710084c2b0
static void SetSpeedAnime(ModelHandle handle, f32 speed) {
    if (Model* model = handle.get()) {
        gfx::ModelAnim* anim = GetAnime(model, 0);
        if (anim != nullptr) {
            anim->m_Speed = speed;
        }
    }
    as::Context::current()->done();
}

// Turns off the paper turning of a model, so that it is not flipped with the camera or its
// direction.
// 0x710084c3e0
static void SetPeraTypeNothing(ModelHandle handle) {
    if (Model* model = handle.get()) {
        model->m_Direction.setPeraType(wld::chr::PERA_TYPE_NOTHING);
    }
    as::Context::current()->done();
}

// Keeps picture filters from changing a model.
// 0x710084c4e0
static void MaskFromGfxFilter(ModelHandle handle) {
    if (Model* model = handle.get()) {
        model->m_ModelLoads.m_Model->getObj()->m_MaskFromGfxFilter = true;
    }
    as::Context::current()->done();
}

// The layer materials (or all of them, for a model drawn in the layer pass) are drawn
// translucent with depth writes.
// 0x710084c610
static void ChangeDrawTranslucent(ModelHandle handle) {
    if (Model* model = handle.get()) {
        if (DefaultObj* obj = model->m_ModelLoads.m_Model->getCurrentObj()) {
            s32 count = obj->m_G3dModel.GetMaterialCount();
            for (s32 i = 0; i < count; i++) {
                gfx::models::ModelMaterial* material = obj->m_Materials[i];
                if (material->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER ||
                    (obj->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER &&
                     obj->m_RenderPass == DefaultObj::RENDER_PASS_LAYER)) {
                    material->m_DrawType =
                        gfx::models::ModelMaterial::DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT;
                }
            }
        }
    }
    as::Context::current()->done();
}

// Makes a model fade from the opacity its materials have, instead of from fully solid.
// 0x710084c790
static void SetModelFadeModeToOriginalOpacity(ModelHandle handle) {
    if (Model* model = handle.get()) {
        model->setModelFadeModeToOriginalOpacity();
    }
    as::Context::current()->done();
}

// The model is drawn in the layer pass, without a base to change the layer of.
// 0x710084c890
static void SetModelMajinaiMode(ModelHandle handle) {
    if (Model* model = handle.get()) {
        DefaultObj* obj = model->m_ModelLoads.m_Model->getObj();
        obj->m_DisplayType = DefaultObj::DISPLAY_TYPE_LAYER;
        obj->m_RenderPass = DefaultObj::RENDER_PASS_AFTER_PP_LATE;
        obj->m_ChangeLayerBase = nullptr;
    }
    as::Context::current()->done();
}

// Gives a part of a model a glow, or takes it away.
// 0x710084c9c0
static void ApplyGlowFilter(ModelHandle handle, const as::string& node_name, bool apply) {
    if (Model* model = handle.get()) {
        DefaultObj* obj = model->m_ModelLoads.m_Model->getCurrentObj();
        gfx::util::SetSpecialMaskBit(obj, std::string(node_name.c_str()), SPECIAL_MASK_GLOW, apply,
                                     std::function<bool(gfx::Shape*)>());
    }
    as::Context::current()->done();
}

// Makes the model follow the target model's locator `node` (moving only, when pos_only).
// The parameter block is FollowChr's, inlined after the link: its alloca comes before the
// temporary ChrHandle's and its clearing after the c_str call.
// 0x710084cc10
static void SetFollow(ModelHandle handle, ModelHandle target, const as::string& node, bool pos_only) {
    if (Model* model = handle.get()) {
        wld::chr::FollowChr(model, wld::chr::ChrHandle(target.get()), node.c_str(), true, pos_only);
    }
    as::Context::current()->done();
}

// Sets how fast a model moves along the ground.
// 0x710084cde0
static void SetMoveSpeed(const ModelHandle& handle, f32 spd) {
    if (Model* model = handle.get()) {
        model->m_MoveSpeed = spd;
    }
    as::Context::current()->done();
}

// Sets the upward speed of a model.
// 0x710084ced0
static void SetJumpSpeed(const ModelHandle& handle, f32 spd) {
    if (Model* model = handle.get()) {
        model->m_JumpSpeed = spd;
    }
    as::Context::current()->done();
}

// Sets how fast a model speeds up while falling.
// 0x710084cfc0
static void SetFallAccel(const ModelHandle& handle, f32 spd) {
    if (Model* model = handle.get()) {
        model->m_FallAccel = spd;
    }
    as::Context::current()->done();
}

// The move natives below follow btl::item's; the models keep the same move members 0x20 bytes
// earlier than the items do.
// 0x710084d0b0
static void JumpPosition(const ModelHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Model* model = handle.get();
    as::Context* context = as::Context::current();
    if (model != nullptr) {
        if (context->isFirstCall()) {
            model->m_MoveMode = 1;
            if (count != 0.0f) {
                model->m_MoveFrame = count;
            }
            math::Vec3 pos = model->m_Position;
            model->m_MoveStartPosition = pos;
            model->m_MovePosition = pos;
            model->m_MoveTargetPosition = math::Vec3(ex, ey, ez);
            f32 dx = ex - pos.get_x();
            f32 dz = ez - pos.get_z();
            model->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
            f32 distance = std::sqrt(dx * dx + dz * dz);
            if (dx >= 0.0f) {
                model->m_MoveDirection = 1;
            } else if (dx < 0.0f) {
                model->m_MoveDirection = -1;
            }
            f32 frame = model->m_MoveFrame;
            f32 speed;
            f32 moved;
            if (!(frame != 0.0f)) {
                speed = model->m_MoveSpeed;
                frame = distance / speed;
                model->m_MoveFrame = frame;
                moved = speed * frame;
            } else {
                speed = distance / frame;
                moved = frame * speed;
                model->m_MoveSpeed = speed;
            }
            f32 rest = distance - moved;
            model->m_MoveDistance = rest;
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            model->m_JumpSpeed = (ey - pos.get_y()) / frame + frame * model->m_FallAccel * 0.5f;
            model->m_MoveSpeed = speed + rest / frame;
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            do {
                f32 t = std::fmin(step, 1.0f);
                f32 speed = model->m_JumpSpeed;
                model->m_MovePosition.set_y(model->m_MovePosition.get_y() + speed * t);
                model->m_JumpSpeed = speed - t * model->m_FallAccel;
                if (model->m_JumpSpeed < 0.0f &&
                    model->m_MovePosition.get_y() < model->m_MoveTargetPosition.get_y()) {
                    model->m_MovePosition.set_y(model->m_MoveTargetPosition.get_y());
                }
                f32 x = model->m_MovePosition.get_x();
                f32 z = model->m_MovePosition.get_z();
                MovePos(t * model->m_MoveSpeed, model->m_MoveAngle, &x, &z);
                model->m_MovePosition.set_x(x);
                model->m_MovePosition.set_z(z);
                model->m_MoveFrame -= t;
                if (model->m_MoveFrame <= 0.0f) {
                    break;
                }
                step -= t;
            } while (step > 0.0f);
        }
        model->m_Position = model->m_MovePosition;
        if (model->m_MoveFrame <= 0.0f) {
            model->m_Position = model->m_MoveTargetPosition;
            as::Context::current()->end(as::NATIVE_SUSPEND);
            return;
        }
        as::Context::running()->wait();
        return;
    }
    context->done();
}

// The jump on with the speeds it has, until it lands on the floor.
// 0x710084d630
static void JumpContinue(const ModelHandle& handle) {
    Model* model = handle.get();
    as::Context* context = as::Context::current();
    if (model == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        model->m_MoveMode = 1;
        model->m_MovePosition = model->m_Position;
    }
    // The inner loop is rotated (its test at the bottom); the outer test is the guard.
    f32 step = pouch::g_PouchData->fieldTimeStep;
    while (step > 0.0f) {
        while (true) {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = model->m_JumpSpeed;
            model->m_MovePosition.set_y(model->m_MovePosition.get_y() + speed * t);
            model->m_JumpSpeed = speed - t * model->m_FallAccel;
            f32 x = model->m_MovePosition.get_x();
            f32 z = model->m_MovePosition.get_z();
            MovePos(t * model->m_MoveSpeed, model->m_MoveAngle, &x, &z);
            model->m_MovePosition.set_x(x);
            model->m_MovePosition.set_z(z);
            f32 floor = GetFloorY(z);
            if (model->m_MovePosition.get_y() < floor) {
                model->m_MovePosition.set_y(floor);
                model->m_Position = model->m_MovePosition;
                as::Context::current()->end(as::NATIVE_SUSPEND);
                return;
            }
            step -= t;
            if (!(step > 0.0f)) {
                break;
            }
        }
    }
    model->m_Position = model->m_MovePosition;
    as::Context::running()->wait();
}

// Lets a model fall to a point, without a jump first, and waits until it is there. `count` is the
// time in frames; with 0 it follows from the model's moving speed.
// 0x710084d960
static void FallPosition(const ModelHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Model* model = handle.get();
    as::Context* context = as::Context::current();
    if (model == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        model->m_MoveMode = 1;
        model->m_MoveFrame = count;
        math::Vec3 pos = model->m_Position;
        model->m_MovePosition = pos;
        model->m_MoveTargetPosition = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        model->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        model->m_MoveDistance = distance;
        f32 dy = ey - pos.get_y();
        if (dx >= 0.0f) {
            model->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            model->m_MoveDirection = -1;
        }
        f32 frame = model->m_MoveFrame;
        // The speed arm comes last (main's block order): `!(frame != 0)`, not `frame == 0`.
        if (!(frame != 0.0f)) {
            if (model->m_MoveSpeed == 0.0f) {
                model->m_MoveSpeed = 1.0f;
            }
            frame = distance / model->m_MoveSpeed;
            model->m_MoveFrame = frame;
            if (frame == 0.0f) {
                frame = 1.0f;
                model->m_MoveFrame = 1.0f;
            }
        } else {
            model->m_MoveSpeed = distance / frame;
        }
        model->m_JumpSpeed = 0.0f;
        model->m_FallAccel = (dy / frame) / (frame * -0.5f);
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = model->m_JumpSpeed;
            model->m_MovePosition.set_y(model->m_MovePosition.get_y() + speed * t);
            model->m_JumpSpeed = speed - t * model->m_FallAccel;
            f32 x = model->m_MovePosition.get_x();
            f32 z = model->m_MovePosition.get_z();
            MovePos(model->m_MoveSpeed, model->m_MoveAngle, &x, &z);
            model->m_MovePosition.set_x(x);
            model->m_MovePosition.set_z(z);
            model->m_MoveFrame -= t;
            if (model->m_MoveFrame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    model->m_Position = model->m_MovePosition;
    if (model->m_MoveFrame <= 0.0f) {
        model->m_Position = model->m_MoveTargetPosition;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::running()->wait();
}

// Moves a model to a point in a straight line and waits until it is there. `count` is the time in
// frames; with 0 it follows from the model's moving speed.
// 0x710084de70
static void MovePosition(const ModelHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Model* model = handle.get();
    as::Context* context = as::Context::current();
    if (model == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        model->m_MoveFrame = count;
        math::Vec3 pos = model->m_Position;
        model->m_MoveMode = 1;
        model->m_MovePosition = pos;
        model->m_MoveTargetPosition = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        model->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        model->m_MoveDistance = distance;
        if (dx > 0.0f) {
            model->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            model->m_MoveDirection = -1;
        }
        if (model->m_MoveFrame != 0.0f) {
            model->m_MoveSpeed = distance / model->m_MoveFrame;
        } else {
            f32 speed = model->m_MoveSpeed;
            f32 frame = distance / speed;
            frame = frame != 0.0f ? frame : 1.0f;
            model->m_MoveFrame = frame;
            model->m_MoveSpeed = speed + (distance - speed * frame) / frame;
        }
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 x = model->m_MovePosition.get_x();
            f32 z = model->m_MovePosition.get_z();
            MovePos(t * model->m_MoveSpeed, model->m_MoveAngle, &x, &z);
            model->m_MovePosition.set_x(x);
            model->m_MovePosition.set_z(z);
            model->m_MoveFrame -= t;
            if (model->m_MoveFrame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    model->m_Position = model->m_MovePosition;
    if (model->m_MoveFrame <= 0.0f) {
        model->m_Position = model->m_MoveTargetPosition;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::running()->wait();
}

// The phase of the dive's arch (radians, 0 to pi) for `rest` units still to go; a zero distance
// counts as 1.
static inline f32 DivePhase(Model* model, f32 rest) {
    if (model->m_MoveDistance == 0.0f) {
        model->m_MoveDistance = 1.0f;
    }
    return nn::util::DegreeToRadian((1.0f - rest / model->m_MoveDistance) * 180.0f);
}

// A move along IntplSub's curve `type` (from DIVE_TYPE_FLOOR on, stopping at the
// floor), bowed by a half sine of height `mode`: upward, or across the line when `linetype` is set.
// 0x710084e300
static void DivePosition(const ModelHandle& handle, f32 ex, f32 ey, f32 ez, f32 count, s32 mode, s32 type,
                         s32 linetype) {
    Model* model = handle.get();
    if (model != nullptr) {
        s32 intpl = type >= DIVE_TYPE_FLOOR ? type - DIVE_TYPE_FLOOR : type;
        if (as::Context::running()->isFirstCall()) {
            math::Vec3 pos = model->m_Position;
            model->m_MoveFrame = count;
            model->m_MoveMode = 1;
            f32 px = pos.get_x();
            f32 py = pos.get_y();
            f32 pz = pos.get_z();
            model->m_MoveStartPosition = pos;
            model->m_MovePosition = pos;
            model->m_MoveTargetPosition = math::Vec3(ex, ey, ez);
            f32 dx = px - ex;
            f32 dy = py - ey;
            f32 dz = pz - ez;
            f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            model->m_MoveDistance = distance;
            f32 frame = model->m_MoveFrame;
            if (frame == 0.0f) {
                frame = distance / model->m_MoveSpeed;
                model->m_MoveFrame = frame;
            } else {
                model->m_MoveSpeed = distance / frame;
            }
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            f32 toX = ex - pos.get_x();
            model->m_MoveElapsed = 0.0f;
            model->m_MoveAngle = 0.0f;
            if (toX > 0.0f) {
                model->m_MoveDirection = 1;
            } else if (toX < 0.0f) {
                model->m_MoveDirection = -1;
            }
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            f32 height = static_cast<f32>(mode);
            f32 depth = static_cast<f32>(-mode);
            do {
                const math::Vec3& start = model->m_MoveStartPosition;
                model->m_MovePosition.set_x(IntplSub(intpl, start.get_x(), model->m_MoveTargetPosition.get_x(), static_cast<s32>(model->m_MoveElapsed),
                                                      static_cast<s32>(model->m_MoveFrame)));
                model->m_MovePosition.set_y(IntplSub(intpl, start.get_y(), model->m_MoveTargetPosition.get_y(), static_cast<s32>(model->m_MoveElapsed),
                                                      static_cast<s32>(model->m_MoveFrame)));
                model->m_MovePosition.set_z(IntplSub(intpl, start.get_z(), model->m_MoveTargetPosition.get_z(), static_cast<s32>(model->m_MoveElapsed),
                                                      static_cast<s32>(model->m_MoveFrame)));
                math::Vec3 cur = model->m_MovePosition;
                if (type >= DIVE_TYPE_FLOOR) {
                    f32 floor = GetFloorY(cur.get_z());
                    if (cur.get_y() < floor) {
                        model->m_MoveElapsed = model->m_MoveFrame;
                        model->m_MoveTargetPosition = math::Vec3(cur.get_x(), floor, cur.get_z());
                    }
                }
                f32 t = std::fmin(step, 1.0f);
                model->m_MoveElapsed += t;
                if (model->m_MoveElapsed > model->m_MoveFrame) {
                    model->m_Position = model->m_MoveTargetPosition;
                    as::Context::current()->done();
                    return;
                }
                const math::Vec3& target = model->m_MoveTargetPosition;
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
                    f32 wave = nn::util::SinEst(DivePhase(model, rest));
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
                    pos = model->m_MovePosition._v;
                    x = pos[0];
                    y0 = pos[1];
                    y1 = offsetY;
                    x += offsetX;
                } else {
                    if (rest == 0.0f) {
                        rest = 1.0f;
                    }
                    f32 wave = nn::util::SinEst(DivePhase(model, rest));
                    if (mode == 0) {
                        wave = 0.0f;
                    }
                    f32 offsetY = mode < 0 ? depth * -wave : wave;
                    f32 scaled = offsetY * height;
                    pos = model->m_MovePosition._v;
                    y0 = mode >= 1 ? scaled : offsetY;
                    x = pos[0];
                    y1 = pos[1];
                }
                model->m_Position = math::Vec3(x, y0 + y1, pos[2]);
                step -= t;
            } while (step > 0.0f);
        }
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::model");
static as::RegisterGlobalFunction s_Entry("btl::model", asFUNCTION(Entry), "ModelHandle Entry(const string& name, const string& model_id)");
static as::RegisterGlobalFunction s_Delete("btl::model", asFUNCTION(Delete), "void Delete(ModelHandle handle)");
static as::RegisterGlobalFunction s_IsReady("btl::model", asFUNCTION(IsReady), "bool IsReady(ModelHandle handle)");
static as::RegisterGlobalFunction s_WaitIsReady("btl::model", asFUNCTION(WaitIsReady), "void WaitIsReady(ModelHandle handle)");
static as::RegisterGlobalFunction s_Show("btl::model", asFUNCTION(Show), "void Show(ModelHandle handle)");
static as::RegisterGlobalFunction s_Hide("btl::model", asFUNCTION(Hide), "void Hide(ModelHandle handle)");
static as::RegisterGlobalFunction s_SetPosition("btl::model", asFUNCTIONPR(SetPosition, (ModelHandle, const math::Vec3&), void), "void SetPosition(ModelHandle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetPosition2("btl::model", asFUNCTIONPR(SetPosition, (ModelHandle, f32, f32, f32), void), "void SetPosition(ModelHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetScale("btl::model", asFUNCTIONPR(SetScale, (ModelHandle, const math::Vec3&), void), "void SetScale(ModelHandle handle, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_SetScale2("btl::model", asFUNCTIONPR(SetScale, (ModelHandle, f32, f32, f32), void), "void SetScale(ModelHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetRotate("btl::model", asFUNCTIONPR(SetRotate, (ModelHandle, const math::Vec3&), void), "void SetRotate(ModelHandle handle, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_SetRotate2("btl::model", asFUNCTIONPR(SetRotate, (ModelHandle, f32, f32, f32), void), "void SetRotate(ModelHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_ChangeAnime("btl::model", asFUNCTIONPR(ChangeAnime, (ModelHandle, const as::string&), void), "void ChangeAnime(ModelHandle handle, const string& anime)");
static as::RegisterGlobalFunction s_ChangeAnime2("btl::model", asFUNCTIONPR(ChangeAnime, (ModelHandle, const as::string&, s32), void), "void ChangeAnime(ModelHandle handle, const string& anime, as_s32 ch)");
static as::RegisterGlobalFunction s_ChangeAnimeForce("btl::model", asFUNCTIONPR(ChangeAnimeForce, (ModelHandle, const as::string&), void), "void ChangeAnimeForce(ModelHandle handle, const string& anime)");
static as::RegisterGlobalFunction s_ChangeAnimeForce2("btl::model", asFUNCTIONPR(ChangeAnimeForce, (ModelHandle, const as::string&, s32), void), "void ChangeAnimeForce(ModelHandle handle, const string& anime, as_s32 ch)");
static as::RegisterGlobalFunction s_WaitAnimeLooped("btl::model", asFUNCTIONPR(WaitAnimeLooped, (ModelHandle), void), "void WaitAnimeLooped(ModelHandle handle)");
static as::RegisterGlobalFunction s_WaitAnimeLooped2("btl::model", asFUNCTIONPR(WaitAnimeLooped, (ModelHandle, s32), void), "void WaitAnimeLooped(ModelHandle handle, as_s32 ch)");
static as::RegisterGlobalFunction s_SetFrameAnime("btl::model", asFUNCTION(SetFrameAnime), "void SetFrameAnime(ModelHandle handle, as_f32 frame)");
static as::RegisterGlobalFunction s_SetSpeedAnime("btl::model", asFUNCTION(SetSpeedAnime), "void SetSpeedAnime(ModelHandle handle, as_f32 speed)");
static as::RegisterGlobalFunction s_SetPeraTypeNothing("btl::model", asFUNCTION(SetPeraTypeNothing), "void SetPeraTypeNothing(ModelHandle handle)");
static as::RegisterGlobalFunction s_MaskFromGfxFilter("btl::model", asFUNCTION(MaskFromGfxFilter), "void MaskFromGfxFilter(ModelHandle handle)");
static as::RegisterGlobalFunction s_ChangeDrawTranslucent("btl::model", asFUNCTION(ChangeDrawTranslucent), "void ChangeDrawTranslucent(ModelHandle handle)");
static as::RegisterGlobalFunction s_SetModelFadeModeToOriginalOpacity("btl::model", asFUNCTION(SetModelFadeModeToOriginalOpacity), "void SetModelFadeModeToOriginalOpacity(ModelHandle handle)");
static as::RegisterGlobalFunction s_SetModelMajinaiMode("btl::model", asFUNCTION(SetModelMajinaiMode), "void SetModelMajinaiMode(ModelHandle handle)");
static as::RegisterGlobalFunction s_ApplyGlowFilter("btl::model", asFUNCTION(ApplyGlowFilter), "void ApplyGlowFilter(ModelHandle handle, const string& node_name, bool apply)");
static as::RegisterGlobalFunction s_SetFollow("btl::model", asFUNCTION(SetFollow), "void SetFollow(ModelHandle handle, ModelHandle target, const string& node, bool pos_only)");
static as::RegisterGlobalFunction s_SetMoveSpeed("btl::model", asFUNCTION(SetMoveSpeed), "void SetMoveSpeed(const ModelHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_SetJumpSpeed("btl::model", asFUNCTION(SetJumpSpeed), "void SetJumpSpeed(const ModelHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_SetFallAccel("btl::model", asFUNCTION(SetFallAccel), "void SetFallAccel(const ModelHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_JumpPosition("btl::model", asFUNCTION(JumpPosition), "void JumpPosition(const ModelHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_JumpContinue("btl::model", asFUNCTION(JumpContinue), "void JumpContinue(const ModelHandle& handle)");
static as::RegisterGlobalFunction s_FallPosition("btl::model", asFUNCTION(FallPosition), "void FallPosition(const ModelHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_MovePosition("btl::model", asFUNCTION(MovePosition), "void MovePosition(const ModelHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_DivePosition("btl::model", asFUNCTION(DivePosition), "void DivePosition(const ModelHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count, as_s32 mode, as_s32 type, as_s32 linetype)");
