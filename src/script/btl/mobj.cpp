// The script namespace `btl::mobj`: the battle's map objects (entry, placement, animations, bake
// fades and scripted moves).

#include <cmath>
#include <cstring>
#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/angle.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/blend_mm.h"
#include "wld/btl/handle.h"
#include "wld/btl/mobj/manager.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/stage.h"
#include "wld/fld/data.h"
#include "wld/res/res.h"
#include "wld/system.h"

using wld::btl::mobj::Mobj;
using wld::btl::mobj::MobjHandle;

// The frame of the animation on channel 0 of `mobj`'s model (0 without one).
static inline f32 GetMobjAnimeFrame(Mobj* mobj) {
    gfx::ModelAnim* anim = mobj->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

// The model object of `mobj`, or null while it has none.
static inline gfx::models::DefaultObj* GetMobjObj(Mobj* mobj) {
    return mobj->m_ModelLoads.m_Model->getCurrentObj();
}

// Applies step `step` of a bake fade to `mobj` at the fade's `rate` (0 to 1).
// (Not static, like GetBlendMMRate: with internal linkage the step's fields are read before the call.)
template <bool fromRes>
inline void ApplyBlendMMStep(Mobj* mobj, const BlendMMStep& step, f32 rate) {
    if (fromRes) {
        mobj->setBakeFadeSrcTextureFromRes(step.material, step.src);
        mobj->setBakeFadeDstTextureFromRes(step.material, step.dst);
    } else {
        mobj->setBakeFadeSrcTexture(step.material, step.src);
        mobj->setBakeFadeDstTexture(step.material, step.dst);
    }
    mobj->setBakeFade(step.material, rate);
}

// The rate of `step` at `frame`.
inline f32 GetBlendMMRate(const BlendMMStep& step, f32 frame) {
    return IntplValue(0.0f, 1.0f, 0, static_cast<s32>(frame - step.start), static_cast<s32>(step.end - step.start),
                      false);
}

// The bake fade `id_name` of "wld::btl::data::s_blendMMData" on `handle`, step by step as its
// animation plays; the native waits until the last step is done. The work variables: the step's
// state, the entry, the step, whether it waits for no animation, the frame and the frames waited.
// The texture-from-resource variant (MineResBlendMM) is the same with the *FromRes setters.
template <bool fromRes>
static inline void RunBlendMM(const MobjHandle& handle, const as::string& id_name) {
    as::Context* context = as::Context::current();
    s32& state = context->m_NativeWork.refInt();
    void*& dataPtr = context->m_NativeWork2.refPointer();
    s32& index = context->m_NativeWorks[0].refInt();
    bool& noAnime = context->m_NativeWorks[1].refBool();
    f32& frame = context->m_NativeWorks[2].refFloat();
    f32& waited = context->m_NativeWorks[3].refFloat();

    Mobj* mobj = handle.get();
    as::Context* current = as::Context::current();
    if (mobj == nullptr) {
        goto none;
    }
    if (current->isFirstCall()) {
        state = BLEND_MM_STATE_WAIT_ANIME;
        const char* id = id_name.c_str();
        // Finds the entry (the first one when none is called `id_name`).
        const BlendMMData* data = static_cast<const BlendMMData*>(
            g_BlendMMDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_blendMMData"));
        const BlendMMData* found = data;
        if (found->id != nullptr && std::strcmp(found->id, id) != 0) {
            const BlendMMData* entry = found;
            while (entry[1].id != nullptr) {
                bool match = std::strcmp(entry[1].id, id) == 0;
                entry++;
                if (match) {
                    found = entry;
                    break;
                }
            }
        }
        dataPtr = const_cast<BlendMMData*>(found);
        index = 0;
        frame = 0.0f;
        noAnime = false;
        waited = 0.0f;
        // FAKE: __builtin_expect_with_probability: 0.38 against the default 0.375 keeps this done() apart.
        if (__builtin_expect_with_probability(found->count == 0, 1, 0.38)) {
            as::Context::current()->done();
            return;
        }
        if (found->steps[0].anime == nullptr) {
            noAnime = true;
        }
    }
    while (true) {
        const BlendMMData* data = static_cast<const BlendMMData*>(dataPtr);
        const BlendMMStep& step = data->steps[index];
        if (noAnime) {
            // No animation: the steps run on the native's own clock.
            f32 rate;
            switch (state) {
            case BLEND_MM_STATE_WAIT_ANIME:
                if (step.start == 0.0f && step.end == 0.0f) {
                    rate = 1.0f;
                    goto apply;
                }
                state = BLEND_MM_STATE_FADE;
                [[fallthrough]];
            case BLEND_MM_STATE_FADE:
                if (frame >= step.start) {
                    rate = GetBlendMMRate(step, frame);
                apply:
                    ApplyBlendMMStep<fromRes>(mobj, step, rate);
                }
                state = BLEND_MM_STATE_NEXT;
                [[fallthrough]];
            case BLEND_MM_STATE_NEXT:
                if (frame >= step.end) {
                    index++;
                    if (index >= data->count) {
                        as::Context::current()->done();
                        return;
                    }
                    state = BLEND_MM_STATE_WAIT_ANIME;
                    continue;
                }
                state = BLEND_MM_STATE_FADE;
                break;
            }
            frame += pouch::g_PouchData->fieldTimeStep;
            goto wait;
        }
        if (state == BLEND_MM_STATE_WAIT_ANIME) {
            // Waits (ten frames at most) for the model to play the step's animation.
            if (std::strcmp(mobj->m_ModelLoads.m_AnimeNames[0].c_str(), step.anime) != 0) {
                waited += pouch::g_PouchData->fieldTimeStep;
                if (waited > 10.0f) {
                    as::Context::current()->done();
                    return;
                }
                goto wait;
            }
            if (step.start != 0.0f || step.end != 0.0f) {
                state = BLEND_MM_STATE_FADE;
            } else {
                ApplyBlendMMStep<fromRes>(mobj, step, 1.0f);
                as::Context::current()->done();
                return;
            }
        } else if (state != BLEND_MM_STATE_FADE) {
            goto wait;
        }
        frame = GetMobjAnimeFrame(mobj);
        if (frame >= step.start) {
            ApplyBlendMMStep<fromRes>(mobj, step, GetBlendMMRate(step, frame));
        }
        if (!(frame >= step.end)) {
            goto wait;
        }
        index++;
        if (index >= data->count) {
            as::Context::current()->done();
            return;
        }
    }
wait:
    as::Context::running()->wait();
    return;
none:
    current->done();
}

// Plays the lighting change `id_name` along with the object's animation, and waits until it is
// done.
// 0x7100820210
static void BlendMM(const MobjHandle& handle, const as::string& id_name) {
    RunBlendMM<false>(handle, id_name);
}

// The same as BlendMM, with the pictures taken from the object's own files.
// 0x7100820b90
static void MineResBlendMM(const MobjHandle& handle, const as::string& id_name) {
    RunBlendMM<true>(handle, id_name);
}

// Makes a map object on the battle stage. `name` is what scripts find it by, `id` is its kind.
// 0x7100821510
static MobjHandle Entry(const as::string& name, const as::string& id) {
    wld::btl::mobj::Manager* manager = static_cast<wld::btl::mobj::Manager*>(wld::btl::g_BattleWork->m_MobjManager);
    MobjHandle handle = manager->entry(name.c_str(), id.c_str());
    as::Context::current()->done();
    return handle;
}

// Waits until a map object has loaded.
// 0x7100821610
static void WaitEntry(const MobjHandle& handle) {
    Mobj* mobj = handle.get();
    if (mobj != nullptr && !mobj->m_StateReady) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

// Removes a map object from the battle stage.
// 0x7100821760
static void Delete(const MobjHandle& handle) {
    if (Mobj* mobj = handle.get()) {
        // Slot 2: hands the object back to its manager.
        mobj->attach();
    }
    as::Context::current()->done();
}

// Whether a map object still exists.
// 0x7100821860
static bool IsAlive(const MobjHandle& handle) {
    Mobj* mobj = handle.get();
    as::Context::current()->done();
    return mobj != nullptr;
}

// The model id of a map object, empty when it has none.
// 0x7100821960
static as::string GetModelID(const MobjHandle& handle) {
    Mobj* mobj = handle.get();
    as::Context::current()->done();
    const char* id = "";
    if (mobj == nullptr) {
        // FAKE: keeps the null object's "" in its own block (main has one per null test); no code.
        FAKE_VALUE(id);
    } else if (mobj->m_ModelData != nullptr) {
        id = mobj->m_ModelData->id;
    }
    return as::string(id);
}

// Sets the position of a map object.
// 0x7100821a90
static void SetPosition(const MobjHandle& handle, f32 x, f32 y, f32 z) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_Position = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// The position of a map object. Nothing is written when the object is gone.
// 0x7100821b90
static void GetPosition(const MobjHandle& handle, f32& x, f32& y, f32& z) {
    if (Mobj* mobj = handle.get()) {
        x = mobj->m_Position.get_x();
        y = mobj->m_Position.get_y();
        z = mobj->m_Position.get_z();
    }
    as::Context::current()->done();
}

// Sets the size of a map object.
// 0x7100821ca0
static void SetScale(const MobjHandle& handle, f32 x, f32 y, f32 z) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_Scale = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// The size of a map object. Nothing is written when the object is gone.
// 0x7100821da0
static void GetScale(const MobjHandle& handle, f32& x, f32& y, f32& z) {
    if (Mobj* mobj = handle.get()) {
        x = mobj->m_Scale.get_x();
        y = mobj->m_Scale.get_y();
        z = mobj->m_Scale.get_z();
    }
    as::Context::current()->done();
}

// Sets the rotation of a map object.
// 0x7100821eb0
static void SetRotate(const MobjHandle& handle, f32 x, f32 y, f32 z) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_Rot = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// The rotation of a map object. Nothing is written when the object is gone.
// 0x7100821fb0
static void GetRotate(const MobjHandle& handle, f32& x, f32& y, f32& z) {
    if (Mobj* mobj = handle.get()) {
        x = mobj->m_Rot.get_x();
        y = mobj->m_Rot.get_y();
        z = mobj->m_Rot.get_z();
    }
    as::Context::current()->done();
}

// Shows a map object.
// 0x71008220c0
static void Show(const MobjHandle& handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->show();
    }
    as::Context::current()->done();
}

// Hides a map object.
// 0x71008221c0
static void Hide(const MobjHandle& handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->hide();
    }
    as::Context::current()->done();
}

// Chooses whether a map object casts a shadow from the sun.
// 0x71008222c0
static void SetCastSunShadowEnable(const MobjHandle& handle, bool v) {
    if (Mobj* mobj = handle.get()) {
        if (wld::base::Model* model = mobj->m_ModelLoads.m_Model.get()) {
            model->getObj()->m_CastShadow = v;
        }
    }
    as::Context::current()->done();
}

// Whether a map object's model has the animation `anime`.
// 0x7100822400
static bool HasAnime(const MobjHandle& handle, const as::string& anime) {
    bool has = false;
    if (Mobj* mobj = handle.get()) {
        const char* name = anime.c_str();
        has = mobj->m_ModelLoads.hasAnime(name, mobj->m_ModelLoads.m_ModelStyle, true);
    }
    as::Context::current()->done();
    return has;
}

// Plays an animation of a map object, unless it is playing already.
// 0x7100822510
static void ChangeAnime(const MobjHandle& handle, const as::string& anime) {
    if (Mobj* mobj = handle.get()) {
        mobj->changeAnime(anime.c_str(), 0, 0.0f, false, false);
    }
    as::Context::current()->done();
}

// Plays an animation of a map object on channel `ch`, unless it is playing already.
// 0x7100822620
static void ChangeAnime(const MobjHandle& handle, const as::string& anime, s32 ch) {
    if (Mobj* mobj = handle.get()) {
        mobj->changeAnime(anime.c_str(), ch, 0.0f, false, false);
    }
    as::Context::current()->done();
}

// Plays an animation of a map object from the start, even if it is playing already.
// 0x7100822740
static void ChangeAnimeForce(const MobjHandle& handle, const as::string& anime) {
    if (Mobj* mobj = handle.get()) {
        mobj->changeAnime(anime.c_str(), 0, 0.0f, true, false);
    }
    as::Context::current()->done();
}

// Waits until a map object's animation has ended.
// 0x7100822850
static void WaitAnime(const MobjHandle& handle) {
    if (Mobj* mobj = handle.get()) {
        gfx::ModelAnim* anim = mobj->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && !anim->isEnd()) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

// Sets the speed of a map object's animation on channel `ch`.
// 0x71008229f0
static void SetSpeedAnime(const MobjHandle& handle, f32 speed, s32 ch) {
    if (Mobj* mobj = handle.get()) {
        gfx::ModelAnim* anim = mobj->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[ch].get();
        if (anim != nullptr) {
            anim->m_Speed = speed;
        }
    }
    as::Context::current()->done();
}

// Sets the frame of a map object's animation on channel `ch`.
// 0x7100822b20
static void SetFrameAnime(const MobjHandle& handle, f32 frame, s32 ch) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_ModelLoads.m_Model->setAnimeFrame(frame, ch);
    }
    as::Context::current()->done();
}

// Plays an animation of the light on a map object.
// 0x7100822c30
static void ChangeLightAnime(const MobjHandle& handle, const as::string& anime) {
    if (Mobj* mobj = handle.get()) {
        const char* name = anime.c_str();
        mobj->m_ModelLoads.m_LightAnimeNames[0].assign(name);
        mobj->m_ModelLoads.m_Model->changeLightAnime(name, 0);
    }
    as::Context::current()->done();
}

// A light animation that plays and has not looped yet. (Taking the animation by reference
// lets main read both flags before it tests either.)
static inline bool IsLightAnimRunning(const gfx::LightAnim& anim) {
    return anim.m_IsPlaying && !anim.m_IsLooped;
}

// Waits until the animation of the light on a map object has ended.
// 0x7100822d70
static void WaitLightAnime(const MobjHandle& handle) {
    if (Mobj* mobj = handle.get()) {
        gfx::LightAnimSet* light = mobj->m_ModelLoads.m_Model->getObj()->m_LightAnim;
        if (light != nullptr && IsLightAnimRunning(light->m_Anims[0])) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

// Draws the parts of a map object that lie in the layer pass as translucent ones instead.
// 0x7100822f00
static void ChangeDrawTranslucent(const MobjHandle& handle) {
    if (Mobj* mobj = handle.get()) {
        if (gfx::models::DefaultObj* obj = GetMobjObj(mobj)) {
            s32 count = obj->m_G3dModel.GetMaterialCount();
            for (s32 i = 0; i < count; i++) {
                gfx::models::ModelMaterial* material = obj->m_Materials[i];
                if (material->m_DisplayType == gfx::models::DefaultObj::DISPLAY_TYPE_LAYER ||
                    (obj->m_DisplayType == gfx::models::DefaultObj::DISPLAY_TYPE_LAYER &&
                     obj->m_RenderPass == gfx::models::DefaultObj::RENDER_PASS_LAYER)) {
                    material->m_DrawType = gfx::models::ModelMaterial::DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT;
                }
            }
        }
    }
    as::Context::current()->done();
}

// Makes a map object fade from the opacity its materials have, instead of from fully solid.
// 0x7100823080
static void SetModelFadeModeToOriginalOpacity(const MobjHandle& handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->setModelFadeModeToOriginalOpacity();
    }
    as::Context::current()->done();
}

// The frame a map object's animation is at.
// 0x7100823180
static f32 GetFrameAnime(const MobjHandle& handle) {
    f32 frame = 0.0f;
    if (Mobj* mobj = handle.get()) {
        frame = GetMobjAnimeFrame(mobj);
    }
    as::Context::current()->done();
    return frame;
}

// The last frame of a map object's animation.
// 0x71008232c0
static f32 GetEndFrameAnime(const MobjHandle& handle) {
    f32 end = 0.0f;
    if (Mobj* mobj = handle.get()) {
        gfx::ModelAnim* anim = mobj->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            end = anim->m_FrameCtrl->m_EndFrame;
        }
    }
    as::Context::current()->done();
    return end;
}

// The speed of a map object's animation: 1 when none plays, 0 when the object is gone.
// 0x7100823400
static f32 GetSpeedAnime(const MobjHandle& handle) {
    f32 speed = 0.0f;
    if (Mobj* mobj = handle.get()) {
        gfx::ModelAnim* anim = mobj->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        speed = anim != nullptr ? anim->m_Speed : 1.0f;
    }
    as::Context::current()->done();
    return speed;
}

// Prepares a point of a map object's model for use, by its name.
// 0x7100823540
static void CreateLocator(const MobjHandle& handle, const as::string& node) {
    if (Mobj* mobj = handle.get()) {
        const char* name = node.c_str();
        if (gfx::models::DefaultObj* obj = GetMobjObj(mobj)) {
            obj->m_Locators->find(name);
        }
    }
    as::Context::current()->done();
}

// Where the point `node` of a map object is, or zero when the object is gone.
// 0x7100823680
static math::Vec3 GetLocatorWorldPos(const MobjHandle& handle, const as::string& node) {
    math::Vec3 pos;
    if (Mobj* mobj = handle.get()) {
        pos = math::Vec3(mobj->getLocatorWorldPos(node.c_str()));
    } else {
        pos = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    as::Context::current()->done();
    return pos;
}

// Plays a sound at a map object.
// 0x71008237b0
static snd::VoiceHandle PlaySE(const MobjHandle& handle, const as::string& se) {
    Mobj* mobj = handle.get();
    snd::VoiceHandle voice;
    if (mobj != nullptr) {
        voice = snd::se::Play("", se.c_str(), snd::Handle(mobj->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    as::Context::current()->done();
    return voice;
}

// Fades the baked lighting of a material of a map object to its second picture, by `rate` from 0 to
// 1.
// 0x7100823930
static void SetBakeFade(const MobjHandle& handle, const as::string& name, f32 rate) {
    if (Mobj* mobj = handle.get()) {
        const char* material = name.c_str();
        if (gfx::models::DefaultObj* obj = GetMobjObj(mobj)) {
            obj->setBakeFade(material, rate);
        }
    }
    as::Context::current()->done();
}

// Sets how fast a map object moves along the ground.
// 0x7100823a80
static void SetMoveSpeed(const MobjHandle& handle, f32 spd) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_MoveSpeed = spd;
    }
    as::Context::current()->done();
}

// Sets the upward speed of a map object.
// 0x7100823b70
static void SetJumpSpeed(const MobjHandle& handle, f32 spd) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_JumpSpeed = spd;
    }
    as::Context::current()->done();
}

// Sets how fast a map object speeds up while falling.
// 0x7100823c60
static void SetFallAccel(const MobjHandle& handle, f32 spd) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_FallAccel = spd;
    }
    as::Context::current()->done();
}

// Makes a map object jump to a point and waits until it lands. `count` is the time in frames; with
// 0 it follows from the object's moving speed.
// 0x7100823d50
static void JumpPosition(const MobjHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Mobj* mobj = handle.get();
    as::Context* context = as::Context::current();
    if (mobj != nullptr) {
        if (context->isFirstCall()) {
            mobj->m_Moving = 1;
            if (count != 0.0f) {
                mobj->m_MoveCount = count;
            }
            math::Vec3 pos = mobj->m_Position;
            mobj->m_MoveStart = pos;
            mobj->m_MovePos = pos;
            mobj->m_MoveTarget = math::Vec3(ex, ey, ez);
            f32 dx = ex - pos.get_x();
            f32 dz = ez - pos.get_z();
            mobj->m_MoveDir = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
            f32 distance = std::sqrt(dx * dx + dz * dz);
            if (dx >= 0.0f) {
                mobj->m_MoveSide = 1;
            } else if (dx < 0.0f) {
                mobj->m_MoveSide = -1;
            }
            f32 frame = mobj->m_MoveCount;
            f32 speed;
            f32 moved;
            if (!(frame != 0.0f)) {
                speed = mobj->m_MoveSpeed;
                frame = distance / speed;
                mobj->m_MoveCount = frame;
                moved = speed * frame;
            } else {
                speed = distance / frame;
                moved = frame * speed;
                mobj->m_MoveSpeed = speed;
            }
            f32 rest = distance - moved;
            mobj->m_MoveDistance = rest;
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            mobj->m_JumpSpeed = (ey - pos.get_y()) / frame + frame * mobj->m_FallAccel * 0.5f;
            mobj->m_MoveSpeed = speed + rest / frame;
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            do {
                f32 t = std::fmin(step, 1.0f);
                f32 speed = mobj->m_JumpSpeed;
                mobj->m_MovePos.set_y(mobj->m_MovePos.get_y() + speed * t);
                mobj->m_JumpSpeed = speed - t * mobj->m_FallAccel;
                if (mobj->m_JumpSpeed < 0.0f &&
                    mobj->m_MovePos.get_y() < mobj->m_MoveTarget.get_y()) {
                    mobj->m_MovePos.set_y(mobj->m_MoveTarget.get_y());
                }
                f32 x = mobj->m_MovePos.get_x();
                f32 z = mobj->m_MovePos.get_z();
                wld::btl::MovePos(t * mobj->m_MoveSpeed, mobj->m_MoveDir, &x, &z);
                mobj->m_MovePos.set_x(x);
                mobj->m_MovePos.set_z(z);
                mobj->m_MoveCount -= t;
                if (mobj->m_MoveCount <= 0.0f) {
                    break;
                }
                step -= t;
            } while (step > 0.0f);
        }
        mobj->m_Position = mobj->m_MovePos;
        if (mobj->m_MoveCount <= 0.0f) {
            mobj->m_Position = mobj->m_MoveTarget;
            as::Context::current()->end(as::NATIVE_SUSPEND);
            return;
        }
        as::Context::running()->wait();
        return;
    }
    context->done();
}

// Lets a map object fly on with the speed it has after a jump, and waits until it reaches the
// ground.
// 0x71008242d0
static void JumpContinue(const MobjHandle& handle) {
    Mobj* mobj = handle.get();
    as::Context* context = as::Context::current();
    if (mobj == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        mobj->m_Moving = 1;
        mobj->m_MovePos = mobj->m_Position;
    }
    // Falls on along the jump until it is below the floor (the audience's floor past the
    // stage's depth). The inner loop is rotated (its test at the bottom); the outer test is the
    // guard.
    f32 step = pouch::g_PouchData->fieldTimeStep;
    while (step > 0.0f) {
        while (true) {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = mobj->m_JumpSpeed;
            mobj->m_JumpSpeed = speed - t * mobj->m_FallAccel;
            mobj->m_MovePos.set_y(mobj->m_MovePos.get_y() + speed * t);
            f32 x = mobj->m_MovePos.get_x();
            f32 z = mobj->m_MovePos.get_z();
            wld::btl::MovePos(t * mobj->m_MoveSpeed, mobj->m_MoveDir, &x, &z);
            mobj->m_MovePos.set_x(x);
            mobj->m_MovePos.set_z(z);
            wld::btl::StageData* stage = wld::btl::g_BattleWork->m_StageData;
            f32 floor = stage->m_Depth >= z ? 0.0f : stage->m_AudienceAreaHeight;
            if (mobj->m_MovePos.get_y() < floor) {
                mobj->m_MovePos.set_y(floor);
                mobj->m_Position = mobj->m_MovePos;
                as::Context::current()->end(as::NATIVE_SUSPEND);
                return;
            }
            step -= t;
            if (!(step > 0.0f)) {
                break;
            }
        }
    }
    mobj->m_Position = mobj->m_MovePos;
    as::Context::running()->wait();
}

// Lets a map object fall to a point, without a jump first, and waits until it is there. `count` is
// the time in frames; with 0 it follows from the object's moving speed.
// 0x7100824600
static void FallPosition(const MobjHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Mobj* mobj = handle.get();
    as::Context* context = as::Context::current();
    if (mobj == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        mobj->m_Moving = 1;
        mobj->m_MoveCount = count;
        math::Vec3 pos = mobj->m_Position;
        mobj->m_MovePos = pos;
        mobj->m_MoveTarget = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        mobj->m_MoveDir = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        mobj->m_MoveDistance = distance;
        f32 dy = ey - pos.get_y();
        if (dx >= 0.0f) {
            mobj->m_MoveSide = 1;
        } else if (dx < 0.0f) {
            mobj->m_MoveSide = -1;
        }
        f32 frames = mobj->m_MoveCount;
        // The speed arm comes last (main's block order): `!(frames != 0)`, not `frames == 0`.
        if (!(frames != 0.0f)) {
            if (mobj->m_MoveSpeed == 0.0f) {
                mobj->m_MoveSpeed = 1.0f;
            }
            frames = distance / mobj->m_MoveSpeed;
            mobj->m_MoveCount = frames;
            if (frames == 0.0f) {
                frames = 1.0f;
                mobj->m_MoveCount = 1.0f;
            }
        } else {
            mobj->m_MoveSpeed = distance / frames;
        }
        // Starts still and falls to the target in the frames.
        mobj->m_JumpSpeed = 0.0f;
        mobj->m_FallAccel = (dy / frames) / (frames * -0.5f);
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = mobj->m_JumpSpeed;
            mobj->m_MovePos.set_y(mobj->m_MovePos.get_y() + speed * t);
            mobj->m_JumpSpeed = speed - t * mobj->m_FallAccel;
            f32 x = mobj->m_MovePos.get_x();
            f32 z = mobj->m_MovePos.get_z();
            // The whole speed each step, whatever the step's length.
            wld::btl::MovePos(mobj->m_MoveSpeed, mobj->m_MoveDir, &x, &z);
            mobj->m_MovePos.set_x(x);
            mobj->m_MovePos.set_z(z);
            mobj->m_MoveCount -= t;
            if (mobj->m_MoveCount <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    mobj->m_Position = mobj->m_MovePos;
    if (mobj->m_MoveCount <= 0.0f) {
        mobj->m_Position = mobj->m_MoveTarget;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::running()->wait();
}

// Moves a map object to a point in a straight line and waits until it is there. `count` is the time
// in frames; with 0 it follows from the object's moving speed.
// 0x7100824b10
static void MovePosition(const MobjHandle& handle, f32 ex, f32 ey, f32 ez, f32 count) {
    Mobj* mobj = handle.get();
    as::Context* context = as::Context::current();
    if (mobj == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        mobj->m_MoveCount = count;
        mobj->m_Moving = 1;
        math::Vec3 pos = mobj->m_Position;
        mobj->m_MovePos = pos;
        mobj->m_MoveTarget = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        mobj->m_MoveDir = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        mobj->m_MoveDistance = distance;
        if (dx > 0.0f) {
            mobj->m_MoveSide = 1;
        } else if (dx < 0.0f) {
            mobj->m_MoveSide = -1;
        }
        if (mobj->m_MoveCount != 0.0f) {
            mobj->m_MoveSpeed = distance / mobj->m_MoveCount;
        } else {
            f32 speed = mobj->m_MoveSpeed;
            f32 frame = distance / speed;
            frame = frame != 0.0f ? frame : 1.0f;
            mobj->m_MoveCount = frame;
            mobj->m_MoveSpeed = speed + (distance - speed * frame) / frame;
        }
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 x = mobj->m_MovePos.get_x();
            f32 z = mobj->m_MovePos.get_z();
            wld::btl::MovePos(t * mobj->m_MoveSpeed, mobj->m_MoveDir, &x, &z);
            mobj->m_MovePos.set_x(x);
            mobj->m_MovePos.set_z(z);
            mobj->m_MoveCount -= t;
            if (mobj->m_MoveCount <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    mobj->m_Position = mobj->m_MovePos;
    if (mobj->m_MoveCount <= 0.0f) {
        mobj->m_Position = mobj->m_MoveTarget;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::running()->wait();
}

// The phase of the dive's arch (radians, 0 to pi) for `rest` units still to go; a zero distance
// counts as 1.
static inline f32 DivePhase(Mobj* mobj, f32 rest) {
    if (rest == 0.0f) {
        rest = 1.0f;
    }
    if (mobj->m_MoveDistance == 0.0f) {
        mobj->m_MoveDistance = 1.0f;
    }
    return nn::util::DegreeToRadian((1.0f - rest / mobj->m_MoveDistance) * 180.0f);
}

// A move along IntplSub's curve `type` (from 100 on, stopping at the
// floor), bowed by a half sine of height `mode`: upward, or across the line when `linetype` is set.
// 0x7100824fa0
static void DivePosition(const MobjHandle& handle, f32 ex, f32 ey, f32 ez, f32 count, s32 mode, s32 type,
                         s32 linetype) {
    Mobj* mobj = handle.get();
    if (mobj != nullptr) {
        s32 intpl = type >= 100 ? type - 100 : type;
        if (as::Context::running()->isFirstCall()) {
            math::Vec3 pos = mobj->m_Position;
            mobj->m_MoveCount = count;
            mobj->m_Moving = 1;
            f32 x = pos.get_x();
            f32 y = pos.get_y();
            f32 z = pos.get_z();
            mobj->m_MoveStart = pos;
            mobj->m_MovePos = pos;
            mobj->m_MoveTarget = math::Vec3(ex, ey, ez);
            f32 dx = x - ex;
            f32 dy = y - ey;
            f32 dz = z - ez;
            f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            mobj->m_MoveDistance = distance;
            f32 frame = mobj->m_MoveCount;
            if (frame == 0.0f) {
                frame = distance / mobj->m_MoveSpeed;
                mobj->m_MoveCount = frame;
            } else {
                mobj->m_MoveSpeed = distance / frame;
            }
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            f32 toX = ex - pos.get_x();
            mobj->m_MoveFrame = 0.0f;
            mobj->m_MoveDir = 0.0f;
            if (toX > 0.0f) {
                mobj->m_MoveSide = 1;
            } else if (toX < 0.0f) {
                mobj->m_MoveSide = -1;
            }
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            f32 height = static_cast<f32>(mode);
            f32 depth = static_cast<f32>(-mode);
            do {
                const math::Vec3& start = mobj->m_MoveStart;
                mobj->m_MovePos.set_x(wld::btl::IntplSub(intpl, start.get_x(), mobj->m_MoveTarget.get_x(), static_cast<s32>(mobj->m_MoveFrame),
                                                      static_cast<s32>(mobj->m_MoveCount)));
                mobj->m_MovePos.set_y(wld::btl::IntplSub(intpl, start.get_y(), mobj->m_MoveTarget.get_y(), static_cast<s32>(mobj->m_MoveFrame),
                                                      static_cast<s32>(mobj->m_MoveCount)));
                mobj->m_MovePos.set_z(wld::btl::IntplSub(intpl, start.get_z(), mobj->m_MoveTarget.get_z(), static_cast<s32>(mobj->m_MoveFrame),
                                                      static_cast<s32>(mobj->m_MoveCount)));
                math::Vec3 cur = mobj->m_MovePos;
                if (type >= 100) {
                    wld::btl::StageData* stage = wld::btl::g_BattleWork->m_StageData;
                    f32 floor = stage->m_Depth >= cur.get_z() ? 0.0f : stage->m_AudienceAreaHeight;
                    if (cur.get_y() < floor) {
                        mobj->m_MoveFrame = mobj->m_MoveCount;
                        mobj->m_MoveTarget = math::Vec3(cur.get_x(), floor, cur.get_z());
                    }
                }
                f32 t = std::fmin(step, 1.0f);
                mobj->m_MoveFrame += t;
                if (mobj->m_MoveFrame > mobj->m_MoveCount) {
                    mobj->m_Position = mobj->m_MoveTarget;
                    as::Context::current()->done();
                    return;
                }
                const math::Vec3& target = mobj->m_MoveTarget;
                f32 rx = target.get_x() - cur.get_x();
                f32 ry = target.get_y() - cur.get_y();
                f32 rz = target.get_z() - cur.get_z();
                f32 rest = std::sqrt(rz * rz + (rx * rx + ry * ry));
                float32x4_t pos;
                f32 x;
                // FAKE: the two terms of the new y, crossed between the arms (position + offset here,
                // offset + position there): main's operand order and registers in the shared add.
                f32 y1;
                f32 y0;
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
                    f32 wave = nn::util::SinEst(DivePhase(mobj, rest));
                    f32 ay = std::fabs(line.get_y()) < 0.0001 ? 0.0001f : line.get_y();
                    f32 ax = std::fabs(line.get_x()) < 0.0001 ? 0.0001f : line.get_x();
                    f32 angle = wld::Atan2(ax, ay) * 360.0f / 6.2831855f;
                    if (!front) {
                        angle += 180.0f;
                    }
                    f32 waveY = wave * nn::util::SinEst(nn::util::DegreeToRadian(angle));
                    f32 cos = nn::util::CosEst(nn::util::DegreeToRadian(angle + 180.0f));
                    f32 offsetX = 0.0f;
                    f32 offsetY = 0.0f;
                    if (mode != 0) {
                        offsetX = wave * cos * height;
                        offsetY = waveY * height;
                    }
                    pos = mobj->m_MovePos._v;
                    x = pos[0];
                    y0 = pos[1];
                    y1 = offsetY;
                    x += offsetX;
                } else {
                    if (rest == 0.0f) {
                        rest = 1.0f;
                    }
                    f32 wave = nn::util::SinEst(DivePhase(mobj, rest));
                    if (mode == 0) {
                        wave = 0.0f;
                    }
                    f32 offsetY = mode < 0 ? depth * -wave : wave;
                    f32 scaled = offsetY * height;
                    pos = mobj->m_MovePos._v;
                    y0 = mode >= 1 ? scaled : offsetY;
                    x = pos[0];
                    y1 = pos[1];
                }
                mobj->m_Position = math::Vec3(x, y0 + y1, pos[2]);
                step -= t;
            } while (step > 0.0f);
        }
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

// 0x7100825940: the registrations (the unit's static initialiser).
static as::RegisterNamespace s_Namespace("btl::mobj");
static as::RegisterGlobalFunction s_BlendMM("btl::mobj", asFUNCTION(BlendMM), "void BlendMM(const MobjHandle& handle, const string& id_name)");
static as::RegisterGlobalFunction s_MineResBlendMM("btl::mobj", asFUNCTION(MineResBlendMM), "void MineResBlendMM(const MobjHandle& handle, const string& id_name)");
static as::RegisterGlobalFunction s_Entry("btl::mobj", asFUNCTION(Entry), "MobjHandle Entry(const string& name, const string& id)");
static as::RegisterGlobalFunction s_WaitEntry("btl::mobj", asFUNCTION(WaitEntry), "void WaitEntry(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_Delete("btl::mobj", asFUNCTION(Delete), "void Delete(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_IsAlive("btl::mobj", asFUNCTION(IsAlive), "bool IsAlive(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_GetModelID("btl::mobj", asFUNCTION(GetModelID), "string GetModelID(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_SetPosition("btl::mobj", asFUNCTION(SetPosition), "void SetPosition(const MobjHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPosition("btl::mobj", asFUNCTION(GetPosition), "void GetPosition(const MobjHandle& handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetScale("btl::mobj", asFUNCTION(SetScale), "void SetScale(const MobjHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetScale("btl::mobj", asFUNCTION(GetScale), "void GetScale(const MobjHandle& handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetRotate("btl::mobj", asFUNCTION(SetRotate), "void SetRotate(const MobjHandle& handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetRotate("btl::mobj", asFUNCTION(GetRotate), "void GetRotate(const MobjHandle& handle, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_Show("btl::mobj", asFUNCTION(Show), "void Show(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_Hide("btl::mobj", asFUNCTION(Hide), "void Hide(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_SetCastSunShadowEnable("btl::mobj", asFUNCTION(SetCastSunShadowEnable), "void SetCastSunShadowEnable(const MobjHandle& handle, bool v)");
static as::RegisterGlobalFunction s_HasAnime("btl::mobj", asFUNCTION(HasAnime), "bool HasAnime(const MobjHandle& handle, const string& anime)");
static as::RegisterGlobalFunction s_ChangeAnime("btl::mobj", asFUNCTIONPR(ChangeAnime, (const MobjHandle&, const as::string&), void), "void ChangeAnime(const MobjHandle& handle, const string& anime)");
static as::RegisterGlobalFunction s_ChangeAnimeCh("btl::mobj", asFUNCTIONPR(ChangeAnime, (const MobjHandle&, const as::string&, s32), void), "void ChangeAnime(const MobjHandle& handle, const string& anime, as_s32 ch)");
static as::RegisterGlobalFunction s_ChangeAnimeForce("btl::mobj", asFUNCTION(ChangeAnimeForce), "void ChangeAnimeForce(const MobjHandle& handle, const string& anime)");
static as::RegisterGlobalFunction s_WaitAnime("btl::mobj", asFUNCTION(WaitAnime), "void WaitAnime(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_SetSpeedAnime("btl::mobj", asFUNCTION(SetSpeedAnime), "void SetSpeedAnime(const MobjHandle& handle, as_f32 speed, as_s32 ch)");
static as::RegisterGlobalFunction s_SetFrameAnime("btl::mobj", asFUNCTION(SetFrameAnime), "void SetFrameAnime(const MobjHandle& handle, as_f32 frame, as_s32 ch)");
static as::RegisterGlobalFunction s_ChangeLightAnime("btl::mobj", asFUNCTION(ChangeLightAnime), "void ChangeLightAnime(const MobjHandle& handle, const string& anime)");
static as::RegisterGlobalFunction s_WaitLightAnime("btl::mobj", asFUNCTION(WaitLightAnime), "void WaitLightAnime(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_ChangeDrawTranslucent("btl::mobj", asFUNCTION(ChangeDrawTranslucent), "void ChangeDrawTranslucent(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_SetModelFadeModeToOriginalOpacity("btl::mobj", asFUNCTION(SetModelFadeModeToOriginalOpacity), "void SetModelFadeModeToOriginalOpacity(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_GetFrameAnime("btl::mobj", asFUNCTION(GetFrameAnime), "as_f32 GetFrameAnime(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_GetEndFrameAnime("btl::mobj", asFUNCTION(GetEndFrameAnime), "as_f32 GetEndFrameAnime(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_GetSpeedAnime("btl::mobj", asFUNCTION(GetSpeedAnime), "as_f32 GetSpeedAnime(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_CreateLocator("btl::mobj", asFUNCTION(CreateLocator), "void CreateLocator(const MobjHandle& handle, const string& node)");
static as::RegisterGlobalFunction s_GetLocatorWorldPos("btl::mobj", asFUNCTION(GetLocatorWorldPos), "math::Vec3 GetLocatorWorldPos(const MobjHandle& handle, const string& node)");
static as::RegisterGlobalFunction s_PlaySE("btl::mobj", asFUNCTION(PlaySE), "snd::VoiceHandle PlaySE(const MobjHandle& handle, const string& se)");
static as::RegisterGlobalFunction s_SetBakeFade("btl::mobj", asFUNCTION(SetBakeFade), "void SetBakeFade(const MobjHandle& handle, const string& name, as_f32 rate)");
static as::RegisterGlobalFunction s_SetMoveSpeed("btl::mobj", asFUNCTION(SetMoveSpeed), "void SetMoveSpeed(const MobjHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_SetJumpSpeed("btl::mobj", asFUNCTION(SetJumpSpeed), "void SetJumpSpeed(const MobjHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_SetFallAccel("btl::mobj", asFUNCTION(SetFallAccel), "void SetFallAccel(const MobjHandle& handle, as_f32 spd)");
static as::RegisterGlobalFunction s_JumpPosition("btl::mobj", asFUNCTION(JumpPosition), "void JumpPosition(const MobjHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_JumpContinue("btl::mobj", asFUNCTION(JumpContinue), "void JumpContinue(const MobjHandle& handle)");
static as::RegisterGlobalFunction s_FallPosition("btl::mobj", asFUNCTION(FallPosition), "void FallPosition(const MobjHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_MovePosition("btl::mobj", asFUNCTION(MovePosition), "void MovePosition(const MobjHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_DivePosition("btl::mobj", asFUNCTION(DivePosition), "void DivePosition(const MobjHandle& handle, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count, as_s32 mode, as_s32 type, as_s32 linetype)");
