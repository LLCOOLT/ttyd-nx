#pragma once

// The emitters an eft::Effect is made of. eft::Emitter is the common base, a transform (eft::Srt) kept in the
// manager's list of emitters. eft::EffectEmitter plays a vfx emitter set; NormalEmitter is its only concrete
// form. eft::ModelEmitter shows a model instead. Class names come from the RTTI; method and member names are
// invented.

#include <string>
#include <vector>

#include "eft/data.h"
#include "mem/manager.h"
#include "gfx/light_base.h"
#include "gfx/models/effect_model_obj.h"
#include "gfx/scene_obj.h"
#include "eft/srt.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_MathTypes.h"
#include "nn/vfx/vfx_Emitter.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "types.h"
#include "wld/fld/manager.h"

namespace fs {
class File;
}

namespace gfx {
namespace cam {
class Viewproj;
}
}  // namespace gfx

namespace eft {

class Effect;

/**
 * A light an emitter has made in its scene's light group (0x60 bytes): a point light and a spot light handle,
 * an id and a name.
 */
struct EmitterLight {
    gfx::PointLight m_PointLight;  // 0x00
    gfx::SpotLight m_SpotLight;    // 0x20
    u64 m_Id;                      // 0x40: the emitter's m_LightCount when it was made (from 1)
    std::string m_Name;            // 0x48

    /**
     * `EmitterLight()` is all zeroes but the handles; a light made without the parentheses leaves the id for
     * its maker to set.
     */
    EmitterLight() = default;
    // FAKE: the copy is written out with the handles' copies in it.
    EmitterLight(const EmitterLight& other)
        : m_PointLight(other.m_PointLight, gfx::PointLight::InlineCopy()),
          m_SpotLight(other.m_SpotLight, gfx::SpotLight::InlineCopy()), m_Id(other.m_Id),
          m_Name(other.m_Name) {}
    EmitterLight(EmitterLight&& other)
        : m_PointLight(other.m_PointLight, gfx::PointLight::InlineCopy()),
          m_SpotLight(other.m_SpotLight, gfx::SpotLight::InlineCopy()), m_Id(other.m_Id),
          m_Name(std::move(other.m_Name)) {}
    EmitterLight& operator=(const EmitterLight&) = default;
    EmitterLight& operator=(EmitterLight&&) = default;
};
static_assert(sizeof(EmitterLight) == 0x60, "EmitterLight layout");
static_assert(offsetof(EmitterLight, m_Name) == 0x48, "EmitterLight layout");

/**
 * The custom action parameters of an emitter that makes a light, read by the light callbacks of emitter.cpp.
 * Which callback the emitter has decides between a point and a spot light.
 */
struct EmitterLightParam {
    /** The bits of m_Flags. */
    enum Flag {
        FLAG_SCALE_RADII = 1 << 0,        // the radii (and a spot's cone angles) follow the emitter's scale
        FLAG_PARTICLE_COLOR = 1 << 1,     // a particle's light takes the particle's colour
        FLAG_FOLLOW_BRIGHTNESS = 1 << 2,  // the brightness follows the emitter's fade values
        FLAG_CAST_SHADOW = 1 << 3,        // a point light casts shadows
    };

    // m_Type of the parameters of a light.
    static const s32 TYPE_LIGHT = 100;

    s32 m_Type;                  // 0x00
    u32 m_Flags;                 // 0x04
    f32 m_Intensity;             // 0x08
    nn::util::Float3 m_Color;    // 0x0c
    f32 m_InnerRadius;           // 0x18
    f32 m_OuterRadius;           // 0x1c
    f32 m_InnerCone;             // 0x20: of a spot light, in degrees
    f32 m_OuterCone;             // 0x24
    // The euler angles (degrees) SetSpotLightTarget turns the emitter's matrix by.
    nn::util::Float3 m_TargetRotation;  // 0x28
};
static_assert(sizeof(EmitterLightParam) == 0x34, "EmitterLightParam layout");
static_assert(offsetof(EmitterLightParam, m_TargetRotation) == 0x28, "EmitterLightParam layout");

/**
 * An emitter's own clock under a sys::time timer, worked out the way sys::time::Timer is: the system flags
 * that stop it, the frame its rate was last worked out on, its scale and its rate.
 */
struct EmitterTimer {
    explicit EmitterTimer(sys::time::Timer* parent)
        : m_StopFlags(0), m_PendingStopFlags(0), m_Frame(0), m_Scale(1.0f), m_Rate(1.0f),
          m_Parent(parent) {}

    /** Once a frame: works out this frame's rate; the rate, or 0 when it was worked out already. */
    f32 update() {
        f32 rate = 0.0f;
        if (m_Frame != sys::g_Counter) {
            m_Frame = sys::g_Counter;
            u32 stopFlags = m_StopFlags;
            u32 active = sys::GetActiveSystemFlags();
            rate = 0.0f;
            if ((active & stopFlags) == 0) {
                rate = m_Parent != nullptr ? m_Parent->m_Rate : 1.0f;
            }
            rate *= m_Scale;
            m_StopFlags |= m_PendingStopFlags & ~active;
            m_PendingStopFlags &= active;
            m_Rate = rate;
        }
        return rate;
    }

    u32 m_StopFlags;         // 0x00
    u32 m_PendingStopFlags;  // 0x04
    s32 m_Frame;             // 0x08
    f32 m_Scale;             // 0x0c: 0 while the emitter is paused
    f32 m_Rate;              // 0x10
    sys::time::Timer* m_Parent;  // 0x18
};
static_assert(sizeof(EmitterTimer) == 0x20, "EmitterTimer layout");
static_assert(offsetof(EmitterTimer, m_Parent) == 0x18, "EmitterTimer layout");

/**
 * The base of the emitters: a transform in a scene with a clock of its own. calc steps it once a frame and
 * returns false when it is done.
 */
class Emitter : public Srt, public nn::util::IntrusiveListBaseNode<Emitter> {
public:
    /** An emitter called `name` in `scene`, with the delay and culling of `data`. */
    // FAKE: always_inline, so that it is inlined into both derived constructors.
    __attribute__((always_inline))
    Emitter(u32 category, gfx::SceneObj* scene, const char* name, const EffectData* data)
        : m_Effect(nullptr), m_Scene(scene), m_Category(category), m_IsSuspended(false),
          m_IsShown(true), m_IsSkip(false), m_Index(-1), m_Name(name),
          m_Color{vdupq_n_f32(1.0f)}, m_ScreenViewproj(nullptr),
          m_Timer(wld::fld::g_Manager->isBattle()
                      ? &sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE]
                      : &sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD]),
          m_Delay(data->m_Delay), m_ForceCalcFrames(data->m_ForceCalcFrames), m_Velocity(),
          m_ScreenPosToggle(false), reserved_131(false), m_PauseFlags(0), m_LightCount(0),
          m_CullsNear(data->m_CullDepth != 0.0f), m_CullDepth(data->m_CullDepth) {
        setBillboard(scene->m_Camera);
    }
    // FAKE: the global operator new written out as one of the class; after such a call the compiler reads the
    // effect's data again.
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }
    ~Emitter() override;
    void updateBind() override;
    virtual bool calc() = 0;
    virtual void kill() = 0;
    virtual void pause() = 0;
    virtual void resume() = 0;
    virtual bool isLoop();
    virtual void setVisible(bool visible);
    virtual bool isVisible();
    virtual void setStopCalc(bool stop);
    virtual void setEmissionRatioScale(f32 scale);
    virtual void setEmissionIntervalScale(f32 scale);
    virtual void setParticleLifeScale(f32 scale);
    virtual void setColor0(const float32x4_t* color);
    virtual void setColor1(const float32x4_t* color);
    virtual void draw();
    virtual void finalize();

    // 0xa8: the node in the manager's list of emitters
    Effect* m_Effect;  // 0xb8
    gfx::SceneObj* m_Scene;  // 0xc0: the scene it is drawn in (its category's draw object)
    u32 m_Category;  // 0xc8
    bool m_IsSuspended;  // 0xcc: its category is suspended (kept when it resumes)
    // The effect and what it is bound to are shown, as of the last calc; the particles or the model show with
    // it.
    bool m_IsShown;  // 0xcd
    bool m_IsSkip;  // 0xce: the effect's
    u8 pad_cf[0xd0 - 0xcf];
    s16 m_Index;  // 0xd0: the slot in the effect's m_Emitters, -1 once detached
    u8 pad_d2[0xd8 - 0xd2];
    const char* m_Name;  // 0xd8: the emitter set's or the model's
    nn::util::Vector4fType m_Color;  // 0xe0: given to the emitter set every frame
    // Set for an emitter placed on the screen: its position is projected with this.
    gfx::cam::Viewproj* m_ScreenViewproj;  // 0xf0
    // The emitter's clock: the base timer while a battle runs, otherwise the field's.
    EmitterTimer m_Timer;  // 0xf8
    f32 m_Delay;  // 0x118: frames left before it starts
    s32 m_ForceCalcFrames;  // 0x11c: calculated ahead on its first frame, then 0
    nn::util::Float4 m_Velocity;  // 0x120: added to the position every frame
    bool m_ScreenPosToggle;  // 0x130: flipped once the particles are placed on the screen
    bool reserved_131;     // 0x131
    u8 pad_132[0x134 - 0x132];
    u32 m_PauseFlags;  // 0x134: the effect's (the system flags that pause it)
    u32 m_LightCount;  // 0x138: lights made so far (the next light's id)
    u8 pad_13c[0x140 - 0x13c];
    std::vector<EmitterLight> m_Lights;  // 0x140

    /** Destroys the light with id `id` and drops it from m_Lights. */
    void destroyLight(u64 id);
    /** A copy of the spot light called `name`, or an empty entry. */
    EmitterLight findSpotLight(const std::string& name) const;
    bool m_CullsNear;  // 0x158
    f32 m_CullDepth;  // 0x15c: EffectData::m_CullDepth
};
static_assert(sizeof(Emitter) == 0x160, "Emitter layout");
static_assert(offsetof(Emitter, m_Effect) == 0xb8, "Emitter layout");
static_assert(offsetof(Emitter, m_ScreenViewproj) == 0xf0, "Emitter layout");
static_assert(offsetof(Emitter, m_ScreenPosToggle) == 0x130, "Emitter layout");
static_assert(offsetof(Emitter, m_CullDepth) == 0x15c, "Emitter layout");

/** A copy of the emitter's light `id`, or an empty light. */
EmitterLight FindLight(const Emitter* emitter, u64 id);

/** An emitter that plays an emitter set of the vfx library. */
class EffectEmitter : public Emitter {
public:
    /**
     * Creates the emitter set `name` of vfx resource `resourceId` (0xff for none; the set "Unknown" of
     * resource 0 stands in) in `scene`.
     */
    EffectEmitter(u32 category, gfx::SceneObj* scene, s32 resourceId, const char* name,
                  const EffectData* data);
    ~EffectEmitter() override;
    void kill() override;
    void draw() override;
    void updateBind() override;
    void finalize() override;

    nn::vfx::Handle m_Handle;  // 0x160
    // One of the set's emitters has a custom shader: the set is calculated while hidden.
    bool m_HasCustomShader;  // 0x170
};
static_assert(sizeof(EffectEmitter) == 0x180, "EffectEmitter layout");
static_assert(offsetof(EffectEmitter, m_Handle) == 0x160, "EffectEmitter layout");
static_assert(offsetof(EffectEmitter, m_HasCustomShader) == 0x170, "EffectEmitter layout");

/**
 * The work buffer of a vfx emitter drawn with custom shader 8 (nn::vfx::Emitter::m_pUserData): six values
 * that scroll as the camera moves. The shader gets it as a uniform block.
 */
struct EmitterWork {
    f32 m_Followed[6];              // 0x00: follow m_Offset smoothly
    u8 pad_18[0x20 - 0x18];
    f32 m_Offset[6];                // 0x20: how far each has scrolled, kept between 0 and 1
    u8 pad_38[0x40 - 0x38];
    nn::util::Float3 m_PrevCamPos;  // 0x40
};
static_assert(sizeof(EmitterWork) == 0x4c, "EmitterWork layout");

/** The effect emitter the game uses. */
class NormalEmitter : public EffectEmitter {
public:
    NormalEmitter(u32 category, gfx::SceneObj* scene, s32 resourceId, const char* name,
                  const EffectData* data)
        : EffectEmitter(category, scene, resourceId, name, data), m_IsVisible(true),
          m_IsStopCalc(false) {}
    bool calc() override;
    void pause() override;
    void resume() override;
    bool isLoop() override;
    void setVisible(bool visible) override;
    bool isVisible() override;
    void setStopCalc(bool stop) override;
    void setEmissionRatioScale(f32 scale) override;
    void setEmissionIntervalScale(f32 scale) override;
    void setParticleLifeScale(f32 scale) override;
    void setColor0(const float32x4_t* color) override;
    void setColor1(const float32x4_t* color) override;
    void draw() override;
    void updateBind() override;

    bool m_IsVisible;   // 0x171
    bool m_IsStopCalc;  // 0x172
    u8 pad_173[0x180 - 0x173];
};
static_assert(sizeof(NormalEmitter) == 0x180, "NormalEmitter layout");
static_assert(offsetof(NormalEmitter, m_IsVisible) == 0x171, "NormalEmitter layout");
static_assert(offsetof(NormalEmitter, m_IsStopCalc) == 0x172, "NormalEmitter layout");

/** An emitter that shows a model and plays its animations. */
class ModelEmitter : public Emitter {
public:
    /** Shows the model `name` of the resource file `file`. */
    ModelEmitter(u32 category, gfx::SceneObj* scene, const char* name, fs::File* file,
                 const EffectData* data);
    ~ModelEmitter() override;
    bool calc() override;
    void kill() override;
    void pause() override;
    void resume() override;
    bool isLoop() override;
    void draw() override;
    void updateBind() override;

    /** The part of calc that moves and places the model once its delay is over. */
    inline void updateTransform();

    bool m_IsKilled;  // 0x160: it ends at the next calc
    gfx::models::EffectModelObj* m_Model;  // 0x168
};
static_assert(sizeof(ModelEmitter) == 0x170, "ModelEmitter layout");
static_assert(offsetof(ModelEmitter, m_IsKilled) == 0x160, "ModelEmitter layout");
static_assert(offsetof(ModelEmitter, m_Model) == 0x168, "ModelEmitter layout");

}  // namespace eft
