#pragma once

// The model of a world object (RTTI wld::base::Model), as characters reach it through the handle
// at Chr + 0x7d0 (RTTI gfx::Handle<wld::base::Model>), and the sound signal target that follows
// it (RTTI wld::base::SoundSignalTarget). Member names are invented (NAME_PROVENANCE.md).

#include <functional>
#include <string>
#include <vector>

#include "gfx/handle.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "gfx/update_obj.h"
#include "math/vector.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "snd/handle_ptr.h"
#include "snd/sound_signal_target.h"
#include "types.h"
#include "util/handle.h"
#include "wld/base/srt.h"

namespace gfx {
class SceneObj;
}  // namespace gfx

namespace wld {
namespace cam {
class Manager;
}  // namespace cam
namespace res {
class ResModel;
}  // namespace res

namespace base {

class SoundSignalTarget;

class Model;

/**
 * One of a model's render objects (the elements of Model::m_Objs). They come from wld::Manager::m_NodeAlloc, whose
 * type gives the class its name (RTTI util::FastAllocLite<wld::base::Node, 0>).
 */
class Node {
public:
    /**
     * Builds a gfx::models::DefaultObj (a PeraChara for `type` 1) called `name` from `res` in the
     * model's scene and adds it to the scene. `option` is not read (see Model::addObj).
     */
    Node(Model* model, const char* name, res::ResModel* res, s32 type, const s32& option);

    gfx::models::DefaultObj* obj;
    // The graphics type node of the object built (DefaultObj's or PeraChara's).
    const gfx::RuntimeTypeInfo* m_TypeInfo;
};
static_assert(sizeof(Node) == 0x10, "Node layout");
/** The name the users of Model::m_Objs know it by. */
typedef Node ModelUnit;

/**
 * A model of the world: one or more render objects, of which one is shown, their transform, and the sound and effect
 * signals that follow the animations.
 */
class Model : public gfx::HandlePtr, public gfx::UpdateObj, public Srt {
public:
    /**
     * A model without render objects in `scene`. Outside a battle it keeps the scene's camera manager for
     * getCameraAngle. Creates the sound and effect signals.
     */
    explicit Model(gfx::SceneObj* scene);
    ~Model() override;
    /** Releases the signals and the render objects, leaves the scene and deletes the model. */
    void destroy() override;
    /** The model's frame: updateShow, then the transform, which places every render object. */
    void calc() override;
    /** Shows the current render object (as m_Visible says) and hides the others, stopping their light animations. */
    void updateShow();
    /**
     * Adds a render object called `name` built from `res` (`type` 1: a PeraChara). `option` is only passed on to
     * Node's constructor, which does not read it.
     */
    void addObj(const char* name, res::ResModel* res, s32 type, const s32& option = 2);
    /** Plays the animation `name` in slot `index`, with its sounds and effects. */
    void changeAnime(const char* name, s32 index, u64 flags);
    /** Removes the animations of every slot. */
    void destroyAllAnime();
    /** The heading of the camera that sees the model, in degrees: the camera manager's, else the scene camera's. */
    f32 getCameraAngle();
    /** The same heading, worked out by math::AngleABf (defined in wld/cam/manager.h). */
    inline f32 getCamAngle() const;

    /** The node of Model in the graphics library's type tree, under gfx::HandlePtr's. */
    static const gfx::RuntimeTypeInfo* getRuntimeTypeInfoStatic() {
        static const gfx::RuntimeTypeInfo s_TypeInfo(gfx::HandlePtr::getRuntimeTypeInfoStatic());
        return &s_TypeInfo;
    }
    const gfx::RuntimeTypeInfo* getRuntimeTypeInfo() const override;

    /** The render object shown now, or null. */
    gfx::models::DefaultObj* getCurrentObj() const { return m_Objs.empty() ? nullptr : m_Objs[m_CurrentObj]->obj; }

    /** Replaces the texture `base` of the render object shown now by `sub`. */
    void replaceTexture(const char* base, const char* sub) { getObj()->replaceTexture(base, sub); }
    /** The render object shown now, without testing for none. */
    gfx::models::DefaultObj* getObj() const {
        ModelUnit* const* objs = m_Objs.data();
        return objs[m_CurrentObj]->obj;
    }

    /** Whether there is a render object in the current slot. */
    bool hasCurrentObj() const {
        if (m_Objs.empty()) {
            return false;
        }
        ModelUnit* unit = m_Objs[m_CurrentObj];
        return unit != nullptr && unit->obj != nullptr;
    }

    /** Creates the sound signal, the effect signal or both, unless they exist; releases them. */
    void enableSoundSignal(bool sound, bool effect);
    void disableSoundSignal(bool sound, bool effect);

    /** Plays the light animation `name` in slot `index`, with its sounds. */
    void changeLightAnime(const char* name, s32 index);
    /** Removes the animation in slot `index` and stops its sounds and effects. */
    void destroyAnime(s32 index);
    /** Moves the animation in slot `index` to `frame`. */
    void setAnimeFrame(f32 frame, s32 index);
    /** Whether the animation in slot `index` ended or there is none. */
    bool isAnimeEnd(s32 index) const;

    /** The transform. */
    Srt& getSrt() { return *this; }
    gfx::SceneObj* m_Scene;  // 0xe8
    // The field camera, kept by the constructor (getCameraAngle).
    cam::Manager* m_CamManager;  // 0xf0
    u32 m_CurrentObj;  // 0xf8
    u8 pad_fc[0x100 - 0xfc];
    std::vector<ModelUnit*> m_Objs;  // 0x100
    bool m_Visible;  // 0x118: off hides every render object (chr::IsShow)
    u8 reserved_119[2];  // set to 1 and 0 by the constructor
    u8 pad_11b[0x120 - 0x11b];
    SoundSignalTarget* m_SoundSignalTarget;  // 0x120: what the two signals follow
    snd::Handle m_SoundSignal;   // 0x128
    snd::Handle m_EffectSignal;  // 0x138
    // The name added to the sound signal's data, kept while the signal is released.
    char m_SignalAddName[0x40];  // 0x148
    u8 pad_188[0x190 - 0x188];
};
static_assert(sizeof(Model) == 0x190, "Model layout");
static_assert(offsetof(Model, m_Scene) == 0xe8, "Model layout");
static_assert(offsetof(Model, m_SignalAddName) == 0x148, "Model layout");

/**
 * What the sound and effect signals of a model follow: positions come from the model's bones, or from the named points
 * of its light animation file ("*" + name) collected in m_Points.
 */
class SoundSignalTarget : public snd::SoundSignalTarget {
public:
    /** A named point of the model, found by the CRC-32 of "*" + its name. */
    struct Point {
        std::string m_Name;
        math::Vec3 m_Pos;  // 0x20 (16-byte aligned)
        u64 m_Hash = 0;    // 0x30; size 0x40 by the alignment
    };

    ~SoundSignalTarget() override;
    bool isAlive() override;  // always true
    bool isDisp() override;
    bool isEffect() override;  // always false
    f32 getAnimeFrame(s32 index) override;
    f32 getAnimeEndFrame(s32 index) override;
    f32 getLightAnimeFrame(s32 index) override;
    f32 getLightAnimeEndFrame(s32 index) override;
    bool isAnimeLooped(s32 index) override;  // always true
    const char* getName() override;
    const char* getAnimeName() override;  // the first model's name in the render object's file, no animation's
    snd::fnd::Vec3 getPosition() override;
    snd::fnd::Vec3 getBonePosition(const char* bone) override;
    void updateBones() override;
    void update() override;  // empty
    /** The target of the signals of `model`. */
    explicit SoundSignalTarget(Model* model) : m_Model(model), m_IsActive(true), m_Owner(nullptr) {}
    /**
     * Called by snd::SoundSignal when it starts a voice, with the voice's handle and the actor's: while m_IsActive
     * the map muffles the voice (snd::RayVoice), and m_Owner keeps it among the sounds of its opening.
     */
    void notifyVoice(snd::Handle voice, snd::Handle actor) override;
    /** Collects the named points of the current render object's light animation file, once. */
    void setupPoints();

    Model* m_Model;  // 0x08
    bool m_IsActive;  // 0x10: true from creation
    std::vector<Point> m_Points;  // 0x18
    void* m_Owner;  // 0x30: the battle map object the model belongs to, or null
};
static_assert(sizeof(SoundSignalTarget) == 0x38, "SoundSignalTarget layout");
static_assert(offsetof(SoundSignalTarget, m_Model) == 0x8, "SoundSignalTarget layout");
static_assert(offsetof(SoundSignalTarget, m_Owner) == 0x30, "SoundSignalTarget layout");
static_assert(sizeof(SoundSignalTarget::Point) == 0x40, "SoundSignalTarget::Point layout");
static_assert(offsetof(SoundSignalTarget::Point, m_Hash) == 0x30, "SoundSignalTarget::Point layout");

}  // namespace base
}  // namespace wld
