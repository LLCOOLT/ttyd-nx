#pragma once

// The model of a world object (RTTI wld::base::Model), as characters reach it through the handle
// at Chr + 0x7d0 (RTTI gfx::Handle<wld::base::Model>), and the sound signal target that follows
// it (RTTI wld::base::SoundSignalTarget). Model only spells out the members its users read so
// far. Member names are invented (NAME_PROVENANCE.md).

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

// One of a model's render objects (the elements of Model::m_Objs, 16 bytes). They come from
// wld::Manager::m_NodeAlloc (RTTI util::FastAllocLite<wld::base::Node, 0>), so the class is
// wld::base::Node.
class Node {
public:
    // Builds a gfx::models::DefaultObj (a PeraChara for `type` 1) called `name` from `res` in the
    // model's scene and adds it to the scene (0x71003c91dc).
    // `option` is not read (see Model::addObj).
    Node(Model* model, const char* name, res::ResModel* res, s32 type, const s32& option);

    gfx::models::DefaultObj* obj;
    // The graphics type node of the object built (DefaultObj's or PeraChara's).
    const gfx::RuntimeTypeInfo* m_TypeInfo;
};
static_assert(sizeof(Node) == 0x10, "Node layout");
// The name the users of Model::m_Objs know it by.
typedef Node ModelUnit;

// A model of the world (RTTI wld::base::Model: gfx::HandlePtr at 0, gfx::UpdateObj at 0x10 and
// wld::base::Srt, a gfx::Srt, at 0x40).
class Model : public gfx::HandlePtr, public gfx::UpdateObj, public Srt {
public:
    // Registers the model's handle and builds its transform; with a field camera (no battle and
    // no game over in progress) it keeps the camera manager for getCameraAngle. Creates the
    // sound and effect signals (0x71003c7354).
    explicit Model(gfx::SceneObj* scene);
    ~Model() override;  // 0x71003c767c (deleting 0x71003c7a90)
    // The UpdateObj slots: releases the signals and the render objects and leaves the scene
    // (0x71003c7f00); copies the transform into every render object (0x71003c82b8).
    void destroy() override;
    void calc() override;
    // Shows the current render object (as m_Visible says) and hides the others, stopping their
    // light animations (0x71003c8404).
    void updateShow();
    // Adds a render object called `name` built from `res` (0x71003c871c).
    // `option` is only passed on to Node's constructor, which does not read it; every caller
    // passes a temporary (2 from the direct callers, 1 through chr::ModelSet::build).
    void addObj(const char* name, res::ResModel* res, s32 type, const s32& option = 2);
    // Plays animation `name` in slot `index`, the signals first (0x71003c8890).
    void changeAnime(const char* name, s32 index, u64 flags);
    // Removes the animations of every slot (0x71003c8a34).
    void destroyAllAnime();
    // The Y angle the model faces the camera at: the camera manager's, or the angle of the
    // scene camera's line of sight on the ground (0x71003c8cdc).
    f32 getCameraAngle();
    // Inline counterpart using math::AngleABf instead of GetAngleXZ (defined in wld/cam/manager.h).
    inline f32 getCamAngle() const;

    // The node of Model in the graphics library's type tree, under gfx::HandlePtr's.
    static const gfx::RuntimeTypeInfo* getRuntimeTypeInfoStatic() {
        static const gfx::RuntimeTypeInfo s_TypeInfo(gfx::HandlePtr::getRuntimeTypeInfoStatic());
        return &s_TypeInfo;
    }
    const gfx::RuntimeTypeInfo* getRuntimeTypeInfo() const override;  // 0x71003c8e18

    // The render object shown now, or null.
    gfx::models::DefaultObj* getCurrentObj() const { return m_Objs.empty() ? nullptr : m_Objs[m_CurrentObj]->obj; }

    // Replaces the texture `base` of the render object shown now by `sub` (0x710026d6b8).
    void replaceTexture(const char* base, const char* sub) { getObj()->replaceTexture(base, sub); }
    // The render object shown now, without testing for none.
    gfx::models::DefaultObj* getObj() const {
        ModelUnit* const* objs = m_Objs.data();
        return objs[m_CurrentObj]->obj;
    }

    // Whether a render object is shown now (a unit with an object in the current slot).
    bool hasCurrentObj() const {
        if (m_Objs.empty()) {
            return false;
        }
        ModelUnit* unit = m_Objs[m_CurrentObj];
        return unit != nullptr && unit->obj != nullptr;
    }

    // Creates the sound signal and the effect signal that follow the model, as asked, unless they
    // exist (0x71003c7544); releases them (0x71003c805c).
    void enableSoundSignal(bool sound, bool effect);
    void disableSoundSignal(bool sound, bool effect);

    // Plays the light animation `name` in slot `index` (0x71003c8c30).
    void changeLightAnime(const char* name, s32 index);
    // Removes the animation in slot `index` (0x71003c8950).
    void destroyAnime(s32 index);
    // Moves the animation in slot `index` to `frame` (0x71003c8b58).
    void setAnimeFrame(f32 frame, s32 index);
    // Whether the animation in slot `index` ended or there is none (no copy in main: inlined into
    // chr::Chr::isAnimeEnd at link time).
    bool isAnimeEnd(s32 index) const;

    // The transform (the wld::base::Srt base at 0x40).
    Srt& getSrt() { return *this; }
    gfx::SceneObj* m_Scene;  // 0xe8
    // The field camera, kept by the constructor (getCameraAngle).
    cam::Manager* m_CamManager;  // 0xf0
    u32 m_CurrentObj;  // 0xf8
    u8 pad_fc[0x100 - 0xfc];
    std::vector<ModelUnit*> m_Objs;  // 0x100
    bool m_Visible;  // 0x118 (chr::IsShow)
    u8 pad_119[0x11b - 0x119];  // 0x119 set (1) and 0x11a cleared by the constructor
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

// Sounds that follow a model: their positions come from the model's bones, or from the named
// points of the model's resource ("*" + name) collected in m_Points (0x38 bytes).
class SoundSignalTarget : public snd::SoundSignalTarget {
public:
    // A named point of the model, found by the CRC-32 of "*" + its name.
    struct Point {
        std::string m_Name;
        math::Vec3 m_Pos;  // 0x20 (16-byte aligned)
        u64 m_Hash = 0;    // 0x30; size 0x40 by the alignment
    };

    ~SoundSignalTarget() override;          // 0x71003c9b20
    bool isAlive() override;                // 0x71003c92a8
    bool isDisp() override;                  // 0x71003c92b0
    bool isEffect() override;               // 0x71003c9cd4
    f32 getAnimeFrame(s32 index) override;  // 0x71003c92d4
    f32 getAnimeEndFrame(s32 index) override;  // 0x71003c930c
    f32 getLightAnimeFrame(s32 index) override;  // 0x71003c9344
    f32 getLightAnimeEndFrame(s32 index) override;    // 0x71003c938c
    bool isAnimeLooped(s32 index) override;     // 0x71003c93d4
    const char* getName() override;         // 0x71003c93dc
    const char* getAnimeName() override;    // 0x71003c940c
    snd::fnd::Vec3 getPosition() override;  // 0x71003c9440
    snd::fnd::Vec3 getBonePosition(const char* bone) override;  // 0x71003c9478
    void updateBones() override;            // 0x71003c95e4
    void update() override;                 // 0x71003c9628
    explicit SoundSignalTarget(Model* model) : m_Model(model), m_IsActive(true), m_Owner(nullptr) {}
    // Slot 18, called by snd::SoundSignal when it starts a voice (its handle and the actor's, by
    // value): draws the debug marker while m_IsActive and hands the voice to m_Owner (0x71003c962c).
    void notifyVoice(snd::Handle voice, snd::Handle actor) override;
    // Collects the named points of the current object's light animation, once (0x71003c96a4).
    void setupPoints();

    Model* m_Model;  // 0x08
    bool m_IsActive;  // 0x10: true from creation
    std::vector<Point> m_Points;  // 0x18
    void* m_Owner;  // 0x30
};
static_assert(sizeof(SoundSignalTarget) == 0x38, "SoundSignalTarget layout");
static_assert(offsetof(SoundSignalTarget, m_Model) == 0x8, "SoundSignalTarget layout");
static_assert(offsetof(SoundSignalTarget, m_Owner) == 0x30, "SoundSignalTarget layout");
static_assert(sizeof(SoundSignalTarget::Point) == 0x40, "SoundSignalTarget::Point layout");
static_assert(offsetof(SoundSignalTarget::Point, m_Hash) == 0x30, "SoundSignalTarget::Point layout");

}  // namespace base
}  // namespace wld
