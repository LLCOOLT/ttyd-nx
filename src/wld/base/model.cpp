// The model of a world object: wld::base::Model.

#include "wld/base/model.h"

#include <algorithm>
#include <string.h>

#include "eft/manager.h"
#include "eft/sound_signal.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/lct/locator.h"
#include "gfx/models/pera_chara.h"
#include "gfx/scene_obj.h"
#include "gfx/update_obj.h"
#include "fs/gfx_file.h"
#include "pouch/pouch.h"
#include "snd/effect_signal.h"
#include "snd/fnd/crc32.h"
#include "snd/manager.h"
#include "snd/sound_signal.h"
#include "wld/base/srt.h"
#include "wld/cam/manager.h"
#include "wld/fld/manager.h"
#include "wld/manager.h"
#include "wld/res/res_model.h"

namespace gfx {

UpdateObj::~UpdateObj() {}

/** Copies at most 31 characters of `name` ("<noname>" for null) into m_Name. */
void UpdateObj::setName(const char* name) {
    const char* src = name != nullptr ? name : "<noname>";
    char* dst = m_Name;
    while (dst < m_Name + sizeof(m_Name) - 1 && *src != '\0') {
        *dst++ = *src++;
    }
    *dst = '\0';
    while (*src != '\0') {
        src++;
    }
}

}  // namespace gfx

namespace wld {
namespace base {

/**
 * A model without render objects in the scene `scene`. Outside a battle it keeps the scene's camera manager for
 * getCameraAngle. The sound and the effect signal are created with it.
 */
Model::Model(gfx::SceneObj* scene)
    : gfx::HandlePtr(0), gfx::UpdateObj(nullptr), m_Scene(scene), m_CamManager(nullptr), m_CurrentObj(0) {
    m_Visible = true;
    reserved_119[0] = 1;
    reserved_119[1] = 0;
    m_SoundSignalTarget = nullptr;
    m_SoundSignal.clear();
    memset(m_SignalAddName, 0, sizeof(m_SignalAddName));
    m_EffectSignal.clear();
    if (!fld::g_Manager->isBattle() && !pouch::g_PouchData->inBattle && scene != nullptr) {
        cam::Manager* manager = static_cast<cam::Manager*>(scene->m_Camera->m_Controller->m_State);
        if (manager != nullptr) {
            m_CamManager = manager;
        }
    }
    m_SignalAddName[0] = '\0';
    enableSoundSignal(true, true);
}

Model::~Model() {
    SoundSignalTarget* target = m_SoundSignalTarget;
    m_SoundSignalTarget = nullptr;
    delete target;
}

/** Creates the sound signal, the effect signal or both, unless they exist, and the target they follow. */
void Model::enableSoundSignal(bool sound, bool effect) {
    if (!sound && !effect) {
        return;
    }
    if (m_SoundSignalTarget == nullptr) {
        m_SoundSignalTarget = new SoundSignalTarget(this);
    }
    if (sound && !m_SoundSignal.isValid()) {
        m_SoundSignal = snd::g_Manager->CreateSoundSignal(m_Name, 8, 1);
        snd::SoundSignal::SetAddName(m_SoundSignal.Get<snd::SoundSignal>(), m_SignalAddName);
    }
    if (effect && !m_EffectSignal.isValid()) {
        m_EffectSignal = snd::g_Manager->CreateEffectSignal(eft::g_Manager->m_EffectSignal, m_Name, 8);
    }
}

/** Releases the sound signal, the effect signal or both; the target goes with the last of them. */
void Model::disableSoundSignal(bool sound, bool effect) {
    if ((!sound && !effect) || m_SoundSignalTarget == nullptr) {
        return;
    }
    if (sound && m_SoundSignal.isValid()) {
        // Keeps the added name for the next signal.
        strcpy(m_SignalAddName, m_SoundSignal.Get<snd::SoundSignal>()->m_AddName);
        snd::g_Manager->ReleaseSoundSignal(m_SoundSignal);
        m_SoundSignal.clear();
    }
    if (effect && m_EffectSignal.isValid()) {
        snd::g_Manager->ReleaseEffectSignal(m_EffectSignal);
        m_EffectSignal.clear();
    }
    if (!m_SoundSignal.isValid() && !m_EffectSignal.isValid()) {
        SoundSignalTarget* target = m_SoundSignalTarget;
        m_SoundSignalTarget = nullptr;
        delete target;
    }
}

/** Releases the signals and the render objects, takes the model out of its scene and deletes it. */
// FAKE: always_inline: in the game the function for calls through the gfx::UpdateObj base holds a copy of the body.
__attribute__((always_inline)) void Model::destroy() {
    disableSoundSignal(true, true);
    for (Node* node : m_Objs) {
        if (node == nullptr) {
            continue;
        }
        // The node's allocator is read before its object is destroyed.
        util::FastAllocLite<Node, 0>& alloc = g_Wld->m_NodeAlloc;
        if (node->obj != nullptr) {
            node->obj->destroy();
            node->obj = nullptr;
            node->m_TypeInfo = nullptr;
        }
        alloc.Free(node);
    }
    m_Objs.clear();
    std::vector<gfx::UpdateObj*>& objs = m_Scene->m_UpdateObjs;
    struct IsSelf {
        gfx::UpdateObj* self;
        bool operator()(gfx::UpdateObj* obj) const { return obj == self; }
    };
    objs.erase(std::remove_if(objs.begin(), objs.end(), IsSelf{this}), objs.end());
    // The UpdateObj's deleting destructor, as a tail call.
    delete static_cast<gfx::UpdateObj*>(this);
}

/** The model's frame: shows the current render object, updates the transform and places every render object by it. */
void Model::calc() {
    updateShow();
    update();
    for (Node* node : m_Objs) {
        if (node == nullptr) {
            continue;
        }
        gfx::models::DefaultObj* obj = node->obj;
        obj->setMatrixLate(m_WorldMatrix);
    }
}

/** Shows the current render object while m_Visible is set; hides the others and stops their light animations. */
// FAKE: noinline: the game calls it; calc would inline it otherwise.
__attribute__((noinline)) void Model::updateShow() {
    bool hidden = !m_Visible;
    s32 index = -1;
    for (auto it = m_Objs.begin(), end = m_Objs.end(); it != end; ++it) {
        index++;
        if (*it == nullptr) {
            continue;
        }
        gfx::models::DefaultObj* obj = (*it)->obj;
        if (m_CurrentObj == static_cast<u32>(index)) {
            obj->setHiddenByScript(hidden);
            continue;
        }
        obj->setHiddenByScript(true);
        gfx::LightAnimSet* lights = (*it)->obj->m_LightAnim;
        if (lights == nullptr) {
            continue;
        }
        for (s32 i = 0; i < gfx::LightAnimSet::CHANNEL_COUNT; i++) {
            if (lights->m_Anims[i].m_IsPlaying) {
                lights->m_Anims[i].stop();
            }
        }
    }
}

/** Adds a render object called `name`, built from `res` (`type` 1: a PeraChara). `option` has no effect. */
void Model::addObj(const char* name, res::ResModel* res, s32 type, const s32& option) {
    Node* node = new (g_Wld->m_NodeAlloc.Alloc()) Node(this, name, res, type, option);
    m_Objs.emplace_back(node);
}

/** Plays the animation `name` in slot `index` of the current render object, with its sounds and effects. */
void Model::changeAnime(const char* name, s32 index, u64 flags) {
    if (m_SoundSignal.isValid()) {
        snd::SoundSignal::StartAnime(m_SoundSignal.Get<snd::SoundSignal>(), m_SoundSignalTarget, name, index);
    }
    if (m_EffectSignal.isValid()) {
        snd::EffectSignal::StartAnime(m_EffectSignal.Get<snd::EffectSignal>(), m_SoundSignalTarget, name, index);
    }
    // Only the low word of the flags reaches the animation set.
    getObj()->m_AnimSet->play(name, index, static_cast<u32>(flags));
}

/** The name of the animation in slot `index` of the render object shown now, "" for none (name invented). */
// FAKE: a function of this file, which ModelCtrl::changeAnime calls, so that the "" is this file's string.
const char* GetAnimeNameOf(Model* model, s32 index) {
    gfx::ModelAnim* anim = model->getObj()->m_AnimSet->m_Anims[index].get();
    return anim != nullptr ? anim->m_Name : "";
}

/** Removes the animation in slot `index` and stops its sounds and effects. */
void Model::destroyAnime(s32 index) {
    if (m_SoundSignal.isValid()) {
        snd::SoundSignal::StopAnime(m_SoundSignal.Get<snd::SoundSignal>(), index, false, 33.0f);
    }
    if (m_EffectSignal.isValid()) {
        snd::EffectSignal::StopAnime(m_EffectSignal.Get<snd::EffectSignal>(), index, false);
    }
    gfx::ModelAnimSet* set = getObj()->m_AnimSet;
    gfx::ModelAnim* anim = set->m_Anims[index].get();
    if (anim != nullptr) {
        anim->unbind();
        set->m_Anims[index].reset();
    }
}

/** Does what destroyAnime does, for every slot. */
void Model::destroyAllAnime() {
    s32 count = static_cast<s32>(getObj()->m_AnimSet->m_Anims.size());
    for (s32 i = 0; i < count; i++) {
        if (m_SoundSignal.isValid()) {
            snd::SoundSignal::StopAnime(m_SoundSignal.Get<snd::SoundSignal>(), i, false, 33.0f);
        }
        if (m_EffectSignal.isValid()) {
            snd::EffectSignal::StopAnime(m_EffectSignal.Get<snd::EffectSignal>(), i, false);
        }
        gfx::ModelAnimSet* set = getObj()->m_AnimSet;
        gfx::ModelAnim* anim = set->m_Anims[i].get();
        if (anim != nullptr) {
            anim->unbind();
            set->m_Anims[i].reset();
        }
    }
}

/** Moves the animation in slot `index`, its sounds and its effects to `frame`. */
void Model::setAnimeFrame(f32 frame, s32 index) {
    if (m_SoundSignal.isValid()) {
        snd::SoundSignal::SetAnimeFrame(m_SoundSignal.Get<snd::SoundSignal>(), index, frame);
    }
    if (m_EffectSignal.isValid()) {
        snd::EffectSignal::SetAnimeFrame(m_EffectSignal.Get<snd::EffectSignal>(), frame, index);
    }
    gfx::ModelAnim* anim = getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
        ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
        anim->m_IsEnded = false;
        anim->m_IsLooped = false;
    }
}

/** Whether the animation in slot `index` has ended; also true when the slot is empty. */
bool Model::isAnimeEnd(s32 index) const {
    gfx::ModelAnim* anim = getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr) {
        return anim->isEnd();
    }
    return true;
}

/** Plays the light animation `name` in slot `index` with its sounds; nothing for a model without lights. */
void Model::changeLightAnime(const char* name, s32 index) {
    if (getObj()->m_LightAnim == nullptr) {
        return;
    }
    if (m_SoundSignal.isValid()) {
        m_SoundSignalTarget->setupPoints();
        snd::SoundSignal::StartLightAnime(m_SoundSignal.Get<snd::SoundSignal>(), m_SoundSignalTarget, name, index);
    }
    getObj()->m_LightAnim->play(name, index);
}

/** The heading of the camera that sees the model, in degrees: the camera manager's, else the scene camera's. */
f32 Model::getCameraAngle() {
    if (m_CamManager != nullptr) {
        return -m_CamManager->current()->m_ViewAngleY;
    }
    const gfx::cam::View* view = m_Scene->m_Camera->m_View;
    float32x4_t eye = view->m_Eye._v;
    float32x4_t at = view->m_At._v;
    float32x4_t diff = vsubq_f32(at, eye);
    return math::CalcDir(diff[0], diff[2]);
}

const gfx::RuntimeTypeInfo* Model::getRuntimeTypeInfo() const {
    return getRuntimeTypeInfoStatic();
}

/** Stops the sounds of the model's sound signal over `fade` milliseconds. */
void FadeOutSoundSignal(Model* model, f32 fade) {
    if (model->hasCurrentObj()) {
        snd::Handle signal = model->m_SoundSignal;
        snd::SoundSignal::Stop(signal.Get<snd::SoundSignal>(), fade);
    }
}

}  // namespace base
}  // namespace wld
