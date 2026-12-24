#include "eft/manager.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "eft/sound_signal.h"
#include "eft/vfx_heap.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "nn/g3d/g3d_ResFile.h"
#include "gfx/camera.h"
#include "sys/system.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/manager.h"
#include "gfx/models/effect_model_obj.h"
#include "nn/g3d/g3d_AnimObj.h"
#include "nn/vfx/vfx_Emitter.h"
#include "pouch/pouch.h"

namespace eft {

namespace {

/** Takes the effect out of its category and puts it back on the free list. */
inline void ReleaseEffect(Manager* manager, Effect* effect) {
    manager->m_Categories[effect->m_Category]->m_Effects.erase(*effect);
    effect->m_Id = 0;
    effect->m_Data = nullptr;
    effect->m_EmitterCount = 0;
    effect->m_PauseFlags = Effect::PAUSE_FLAGS_DEFAULT;
    if (effect->m_SoundSignalTarget != nullptr) {
        delete effect->m_SoundSignalTarget;
        effect->m_SoundSignalTarget = nullptr;
    }
    effect->m_GroupId = "";
    effect->m_NextFree = manager->m_FreeEffects;
    manager->m_FreeEffects = effect;
}

}  // namespace

/** Requests the resource files the effect `label` needs, unless they are all loaded already. */
void RequestResources(const char* label) {
    Manager* manager = g_Manager;
    const EffectData* data = manager->m_DataTable->find(label);
    if (data == nullptr) {
        return;
    }
    for (size_t i = 0; i < 64; i++) {
        if (data->needsResource(i)) {
            Resource* resource = manager->m_Resources->find(i);
            if (resource != nullptr && !resource->m_IsReleasable) {
                return;
            }
        }
    }
    for (size_t i = 0; i < 64; i++) {
        if (data->needsResource(i)) {
            Resource* resource = manager->m_Resources->find(i);
            if (resource == nullptr || resource->m_IsReleasable) {
                manager->m_Resources->request(i);
                return;
            }
        }
    }
}

/** Starts the effect `label` at the origin; an empty handle when every effect is in use. */
Handle Manager::entry(const char* label) {
    RequestResources(label);
    const EffectData* data = m_DataTable->get(label);
    void* drawObj;
    switch (data->m_DrawType) {
    case EffectData::DRAW_TYPE_SCENE_3D:
        drawObj = m_Categories.back()->m_DrawObjs[EffectData::DRAW_TYPE_SCENE_3D];
        break;
    case EffectData::DRAW_TYPE_SCENE_2D:
        drawObj = m_Categories.back()->m_DrawObjs[EffectData::DRAW_TYPE_SCENE_2D];
        break;
    default:
        drawObj = m_Categories.back()->m_DrawObjs[EffectData::DRAW_TYPE_SCENE_2D_EARLY];
        break;
    }
    Effect* effect = m_FreeEffects;
    s32 id = 0;
    if (effect != nullptr) {
        m_FreeEffects = effect->m_NextFree;
        u32 category = m_Categories.size() - 1;
        m_LastId = m_LastId == -1 ? 1 : m_LastId + 1;
        effect->m_Id = m_LastId;
        effect->m_Category = category;
        effect->m_Data = data;
        effect->initialize(drawObj);
        bool skip = m_IsSkip;
        effect->m_IsSkip = skip;
        for (s32 i = 0; i < Effect::EMITTER_MAX; i++) {
            if (effect->m_Emitters[i] != nullptr) {
                effect->m_Emitters[i]->m_IsSkip = skip;
            }
        }
        m_Categories[category]->m_Effects.push_front(*effect);
        id = effect->m_Id;
    }
    Handle handle;
    handle.m_Effect = effect;
    handle.m_Id = id;
    return handle;
}

/**
 * Starts the effect `label` at `pos`, turned by `rot` (degrees) and scaled by `scale`; without a sound signal
 * with `noSound`. The effect's data picks the scene it is drawn in.
 */
Handle Manager::entry(const char* label, const nn::util::Vector3fType& pos,
                      const nn::util::Vector3fType& rot, f32 scale, bool noSound) {
    RequestResources(label);
    const EffectData* data = m_DataTable->get(label);
    void* drawObj;
    switch (data->m_DrawType) {
    case EffectData::DRAW_TYPE_SCENE_3D:
        drawObj = m_Categories.back()->m_DrawObjs[EffectData::DRAW_TYPE_SCENE_3D];
        break;
    case EffectData::DRAW_TYPE_SCENE_2D:
        drawObj = m_Categories.back()->m_DrawObjs[EffectData::DRAW_TYPE_SCENE_2D];
        break;
    default:
        drawObj = m_Categories.back()->m_DrawObjs[EffectData::DRAW_TYPE_SCENE_2D_EARLY];
        break;
    }
    Effect* effect = m_FreeEffects;
    s32 id = 0;
    if (effect != nullptr) {
        m_FreeEffects = effect->m_NextFree;
        u32 category = m_Categories.size() - 1;
        m_LastId = m_LastId == -1 ? 1 : m_LastId + 1;
        effect->m_Id = m_LastId;
        effect->m_Category = category;
        effect->m_Data = data;
        effect->initialize(drawObj, pos, rot, scale, noSound);
        bool skip = m_IsSkip;
        effect->m_IsSkip = skip;
        for (s32 i = 0; i < Effect::EMITTER_MAX; i++) {
            if (effect->m_Emitters[i] != nullptr) {
                effect->m_Emitters[i]->m_IsSkip = skip;
            }
        }
        m_Categories[category]->m_Effects.push_front(*effect);
        id = effect->m_Id;
    }
    Handle handle;
    handle.m_Effect = effect;
    handle.m_Id = id;
    return handle;
}

/**
 * entry() with the variant of `label` for the current map (label_<map>) or course (label_<course>) when the
 * data has one (the script's EntryByMap).
 */
Handle Manager::entryByMap(const char* label, const nn::util::Vector3fType& pos,
                           const nn::util::Vector3fType& rot, f32 scale, bool noSound) {
    std::string name = label;
    name += "_";
    name += pouch::g_PouchData->mapName.c_str();
    if (m_DataTable->find(name.c_str()) == nullptr) {
        name = label;
        name += "_";
        name += pouch::g_PouchData->courseName.c_str();
        if (m_DataTable->find(name.c_str()) == nullptr) {
            name = label;
        }
    }
    return entry(name.c_str(), pos, rot, scale, noSound);
}

/** Starts the effect `label` on the bone `bone` of `model`, offset by `offset` and scaled by `scale`. */
Handle Manager::entry(const char* label, const gfx::Handle<gfx::models::DefaultObj>& model, const char* bone,
                      const nn::util::Vector3fType& offset, f32 scale) {
    RequestResources(label);
    const EffectData* data = m_DataTable->get(label);
    Effect* effect = m_FreeEffects;
    s32 id = 0;
    if (effect != nullptr) {
        u8 bindFlags = data->m_BindFlags;
        gfx::Handle<gfx::models::DefaultObj> target = model;
        m_FreeEffects = effect->m_NextFree;
        u32 category = m_Categories.size() - 1;
        m_LastId = m_LastId == -1 ? 1 : m_LastId + 1;
        effect->m_Id = m_LastId;
        effect->m_Category = category;
        effect->m_Data = data;
        effect->initialize(bindFlags, target, bone, offset, scale);
        bool skip = m_IsSkip;
        effect->m_IsSkip = skip;
        for (s32 i = 0; i < Effect::EMITTER_MAX; i++) {
            if (effect->m_Emitters[i] != nullptr) {
                effect->m_Emitters[i]->m_IsSkip = skip;
            }
        }
        m_Categories[category]->m_Effects.push_front(*effect);
        id = effect->m_Id;
    }
    Handle handle;
    handle.m_Effect = effect;
    handle.m_Id = id;
    return handle;
}

/**
 * Starts the effect `label` on the bone `bone` of the character `chr`, offset by `offset` and scaled by
 * `scale`.
 */
Handle Manager::entry(const char* label, const wld::chr::ChrHandle& chr, const char* bone,
                      const nn::util::Vector3fType& offset, f32 scale) {
    RequestResources(label);
    const EffectData* data = m_DataTable->get(label);
    Effect* effect = m_FreeEffects;
    s32 id = 0;
    if (effect != nullptr) {
        // FAKE: the byte that holds EffectData::m_BindFlags is read here and shifted at the call.
        u8 rawBindFlags = reinterpret_cast<const u8*>(data)[0x68];
        wld::chr::ChrHandle target = chr;
        m_FreeEffects = effect->m_NextFree;
        u32 category = m_Categories.size() - 1;
        m_LastId = m_LastId == -1 ? 1 : m_LastId + 1;
        effect->m_Id = m_LastId;
        effect->m_Category = category;
        effect->m_Data = data;
        effect->initialize(rawBindFlags >> 5, target, bone, offset, scale);
        bool skip = m_IsSkip;
        effect->m_IsSkip = skip;
        for (s32 i = 0; i < Effect::EMITTER_MAX; i++) {
            if (effect->m_Emitters[i] != nullptr) {
                effect->m_Emitters[i]->m_IsSkip = skip;
            }
        }
        m_Categories[category]->m_Effects.push_front(*effect);
        id = effect->m_Id;
    }
    Handle handle;
    handle.m_Effect = effect;
    handle.m_Id = id;
    return handle;
}

/** Suspends the last category and adds a new one whose effects are drawn in the given scenes. */
void Manager::pushCategory(void* drawObj0, void* drawObj1, void* drawObj2) {
    if (!m_Categories.empty()) {
        m_Categories.back()->suspend();
    }
    m_Categories.push_back(std::unique_ptr<Category>(new Category(drawObj0, drawObj1, drawObj2)));
}

/** Resets the last two categories and removes the last one. */
void Manager::popCategory() {
    size_t count = m_Categories.size();
    if (count > 1) {
        m_Categories[count - 2]->reset();
    }
    m_Categories[count - 1]->reset();
    m_Categories.pop_back();
    m_Categories.shrink_to_fit();
}

/** Detaches the effect's emitters and lets them fade out, then frees the effect. */
void Manager::fadeEffect(Effect* effect) {
    if (effect == nullptr) {
        return;
    }
    for (u32 i = 0; i < effect->m_EmitterCount; i++) {
        Emitter* emitter = effect->m_Emitters[i];
        if (emitter != nullptr) {
            emitter->m_Effect = nullptr;
            emitter->m_Index = -1;
            emitter->setVisible(true);
            emitter->kill();
            effect->m_Emitters[i] = nullptr;
        }
    }
    ReleaseEffect(this, effect);
}

/** Deletes `effect` with its emitters. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void Manager::killEffect(Effect* effect) {
    if (effect == nullptr) {
        return;
    }
    for (u32 i = 0; i < effect->m_EmitterCount; i++) {
        Emitter* emitter = effect->m_Emitters[i];
        if (emitter != nullptr) {
            emitter->m_Effect = nullptr;
            emitter->m_Index = -1;
            emitter->setVisible(true);
            if (emitter->m_Bind != nullptr) {
                emitter->m_Bind->unbind();
            }
            g_Manager->m_Categories[emitter->m_Category]->m_Emitters.erase(*emitter);
            delete emitter;
            effect->m_Emitters[i] = nullptr;
        }
    }
    ReleaseEffect(this, effect);
}

/** Shows the effects of the group `groupId`. */
void Manager::showGroup(const std::string& groupId) {
    std::for_each(m_Categories.begin(), m_Categories.end(), [groupId](const std::unique_ptr<Category>& category) {
        for (Effect& effect : category->m_Effects) {
            if (effect.m_GroupId == groupId) {
                effect.m_IsGroupVisible = true;
            }
        }
    });
}

/** Hides the effects of the group `groupId`. */
void Manager::hideGroup(const std::string& groupId) {
    std::for_each(m_Categories.begin(), m_Categories.end(), [groupId](const std::unique_ptr<Category>& category) {
        for (Effect& effect : category->m_Effects) {
            if (effect.m_GroupId == groupId) {
                effect.m_IsGroupVisible = false;
            }
        }
    });
}

/** Shows the effects of every group but `groupId`. */
void Manager::showOtherGroup(const std::string& groupId) {
    std::for_each(m_Categories.begin(), m_Categories.end(), [groupId](const std::unique_ptr<Category>& category) {
        for (Effect& effect : category->m_Effects) {
            if (effect.m_GroupId != groupId) {
                effect.m_IsGroupVisible = true;
            }
        }
    });
}

/** Hides the effects of every group but `groupId`. */
void Manager::hideOtherGroup(const std::string& groupId) {
    std::for_each(m_Categories.begin(), m_Categories.end(), [groupId](const std::unique_ptr<Category>& category) {
        for (Effect& effect : category->m_Effects) {
            if (effect.m_GroupId != groupId) {
                effect.m_IsGroupVisible = false;
            }
        }
    });
}

namespace {

/** The model animations of a model emitter, or null for an effect emitter. */
inline gfx::ModelAnimSet* GetAnimSet(Emitter* emitter) {
    ModelEmitter* model = dynamic_cast<ModelEmitter*>(emitter);
    if (model == nullptr) {
        return nullptr;
    }
    return model->m_Model->m_AnimSet;
}

}  // namespace

/**
 * Whether the animation on channel `index` of every model of the effect has ended; true without an effect.
 */
bool IsAnimeEnd(const Handle& handle, s32 index) {
    if (!handle.isValid()) {
        return true;
    }
    Effect* effect = handle.m_Effect;
    s32 count = effect->m_EmitterCount;
    for (s32 i = 0; i < count; i++) {
        Emitter* emitter = effect->getEmitter(i);
        if (emitter == nullptr) {
            continue;
        }
        gfx::ModelAnimSet* anims = GetAnimSet(emitter);
        if (anims == nullptr) {
            continue;
        }
        gfx::ModelAnim* anim = anims->m_Anims[index].get();
        if (anim == nullptr) {
            return true;
        }
        // A looping animation never ends.
        if (anim->m_FrameCtrl != nullptr && anim->m_FrameCtrl->m_PlayPolicy != nn::g3d::PlayPolicy_Onetime) {
            return false;
        }
        return anim->isEnd();
    }
    Emitter* emitter = effect->getEmitter(index);
    if (emitter != nullptr) {
        EffectEmitter* effectEmitter = dynamic_cast<EffectEmitter*>(emitter);
        if (effectEmitter != nullptr && effectEmitter->m_Handle.IsValid()) {
            nn::vfx::EmitterSet* set = effectEmitter->m_Handle.GetEmitterSet();
            return !set->IsAlive();
        }
    }
    return true;
}

/** Shows frame `frame` of animation `index` on the effect's models. */
void SetAnimeFrame(const Handle& handle, f32 frame, s32 index) {
    if (!handle.isValid()) {
        return;
    }
    s32 count = handle.m_Effect->m_EmitterCount;
    for (s32 i = 0; i < count; i++) {
        Emitter* emitter = handle.m_Effect->getEmitter(i);
        if (emitter == nullptr) {
            continue;
        }
        gfx::ModelAnimSet* anims = GetAnimSet(emitter);
        if (anims == nullptr) {
            continue;
        }
        gfx::ModelAnim* anim = anims->m_Anims[index].get();
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            anim->setFrame(frame);
        }
    }
}

/** Stops the effect from following a bone; with `replace` its emitters stay where the bone last put them. */
void ClearBind(const Handle& handle, bool replace) {
    if (!handle.isValid()) {
        return;
    }
    for (s32 i = 0; i < handle.m_Effect->m_EmitterCount; i++) {
        Emitter* emitter = handle.m_Effect->getEmitter(i);
        if (emitter == nullptr) {
            continue;
        }
        if (replace) {
            // Keep the emitter where the bind last put it.
            nn::util::Vector3fType pos;
            nn::util::MatrixGetAxisW(&pos, emitter->m_WorldMatrix);
            emitter->m_Translate->set(pos);
        }
        if (emitter->m_Bind != nullptr) {
            emitter->m_Bind->unbind();
        }
    }
}

/** Gives the effect a sound signal or takes it away. */
void SetSoundSignal(const Handle& handle, bool enable) {
    if (!handle.isValid()) {
        return;
    }
    Effect* effect = handle.m_Effect;
    if (!enable) {
        if (effect->m_SoundSignalTarget != nullptr) {
            delete effect->m_SoundSignalTarget;
            effect->m_SoundSignalTarget = nullptr;
        }
    } else if (effect->m_SoundSignalTarget == nullptr) {
        effect->m_SoundSignalTarget = new SoundSignalTarget(effect);
        effect->m_SoundSignalTarget->m_IsActive = true;
    }
}

/** Has the vfx emitters of `effect` drawn in one view only: `flag` is the view's bit. */
void SetDrawViewFlag(Effect* effect, s32 flag) {
    for (s32 i = 0; i < Effect::EMITTER_MAX; i++) {
        Emitter* base = effect->getEmitter(i);
        if (base == nullptr) {
            continue;
        }
        EffectEmitter* emitter = dynamic_cast<EffectEmitter*>(base);
        if (emitter == nullptr) {
            continue;
        }
        nn::vfx::EmitterSet* set = emitter->m_Handle.GetEmitterSet();
        if (set == nullptr) {
            continue;
        }
        s32 count = set->m_pEmitterSetResource->m_EmitterCount;
        for (s32 j = 0; j < count; j++) {
            nn::vfx::Emitter* vfxEmitter = set->GetAliveEmitter(j);
            if (vfxEmitter == nullptr) {
                continue;
            }
            vfxEmitter->SetDrawViewFlag(static_cast<s32>(log2(static_cast<f64>(flag))));
            for (nn::vfx::Emitter* child = vfxEmitter->m_pChildHead; child != nullptr; child = child->m_pNextEmitter) {
                child->SetDrawViewFlag(static_cast<s32>(log2(static_cast<f64>(flag))));
            }
        }
    }
}

/** Gives a texture a descriptor slot of the graphics manager, for the vfx system. */
bool RegisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                         void* userData) {
    *slot = gfx::g_Manager->registerTextureView(const_cast<nn::gfx::TextureView*>(&view));
    return true;
}

/** Gives a texture's descriptor slot back, for the vfx system. */
void UnregisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                           void* userData) {
    gfx::g_Manager->unregisterTextureView(const_cast<nn::gfx::TextureView*>(&view));
}

namespace {

/** Gives a sampler a descriptor slot of the graphics manager, for the vfx system. */
bool RegisterSampler(nn::gfx::DescriptorSlot* slot, const nn::gfx::Sampler& sampler, void* userData) {
    *slot = gfx::g_Manager->registerSampler(&sampler);
    return true;
}

/** Makes `owner` own `object` and deletes what it held. */
template <typename T>
inline void ReplaceOwned(T*& owner, T* object) {
    T* old = owner;
    owner = object;
    delete old;
}

/**
 * The vfx system's emitter culling callback: an emitter with a cull depth is drawn only while it lies farther
 * than that ahead of the 3D camera, measured along the camera's horizontal heading.
 */
bool CheckEmitterCulling(void* arg) {
    nn::vfx::EmitterSet* emitterSet = static_cast<nn::vfx::EmitterCalcLodArg*>(arg)->pEmitter->m_pEmitterSet;
    const Emitter* emitter = static_cast<const Emitter*>(emitterSet->m_pUserData);
    if (emitter == nullptr || !emitter->m_CullsNear) {
        return true;
    }
    gfx::Camera* camera = ::g_Wld->m_GfxObj->getCamera3d();
    if (camera == nullptr) {
        return true;
    }
    const gfx::cam::View* view = camera->m_View;
    math::Vec3 heading = math::Vec3(view->m_At) - math::Vec3(view->m_Eye);
    heading.set_y(0.0f);
    heading.Normalize();
    // The rotation that turns the heading onto +z, applied to the emitter's offset from the eye.
    float32x4_t rotation =
        nn::util::neon::QuaternionMakeVectorRotation(nn::util::Vector3f::ConstantUnitZ._v, heading._v);
    rotation = nn::util::neon::QuaternionInverse(rotation);
    math::Vec3 offset = math::Vec3(emitterSet->m_Position) - math::Vec3(view->m_Eye);
    offset.set_y(0.0f);
    math::Vec3 local;
    local._v = nn::util::neon::VectorRotate(offset._v, rotation);
    return local.get_z() > emitter->m_CullDepth;
}

}  // namespace

/** The manager's pool of effects is allocated from the memory manager. */
void* Effect::operator new[](size_t size) {
    return mem::g_Manager->Alloc(size, 0x10, 0);
}

/** Builds the pool of effects, all of them free. */
Manager::Manager()
    : m_EffectCount(EFFECT_COUNT),
      m_Heap(nullptr),
      m_System(nullptr),
      m_Resources(nullptr),
      m_DataTable(nullptr),
      pad_080(),
      m_Time(nullptr),
      m_IdentityMatrix(nn::util::MatrixRowMajor4x4f::ConstantIdentity),
      m_DrawUserParam0(-1),
      m_DrawUserParam1(-1),
      m_HasStreamOut(false),
      m_IsSkip(false),
      m_LastId(0),
      m_Effects(new Effect[EFFECT_COUNT]),
      m_FreeEffects(m_Effects),
      m_FinalizesEmitters(false),
      m_IsHidden(false),
      m_SkipsHiddenCalc(true),
      reserved_123(true),
      reserved_124(false),
      m_EffectSignal(nullptr) {
    for (s32 i = 0; i < m_EffectCount - 1; i++) {
        m_FreeEffects[i].m_NextFree = &m_FreeEffects[i + 1];
    }
    m_FreeEffects[m_EffectCount - 1].m_NextFree = nullptr;
}

/** Creates the vfx system, the data table and the resource manager; effects run on the timers of `time`. */
void Manager::initialize(sys::time::Manager* time) {
    m_Time = time;
    ReplaceOwned(m_Heap, static_cast<nn::vfx::Heap*>(new VfxHeap()));
    m_Config.SetGfxDevice(&gfx::g_Manager->m_Device);
    m_Config.SetEffectHeap(m_Heap);
    m_Config.SetEffectDynamicHeap(m_Heap);
    m_Config.SetEmitterCount(0x400);
    m_Config.SetEmitterSetCount(0x200);
    m_Config.SetSuperStripeCount(0x40);
    m_Config.SetGpuBufferSize(0x400000);
    m_Config.SetEnableComputeShaderBatchProcess(true);
    m_Config.SetResourceCount(0x40);
    m_Config.SetStripeCount(0x40);
    ReplaceOwned(m_System, new nn::vfx::System(m_Config));

    m_System->RegisterTextureViewToDescriptorPool(RegisterTextureView, nullptr);
    m_System->RegisterSamplerToDescriptorPool(RegisterSampler, nullptr);
    m_System->SetEmitterCalcLodCallback(CheckEmitterCulling);
    SetUpDrawPathCallbacks(*m_System);
    SetUpLightCallbacks(*m_System);

    DataTable* dataTable = new DataTable;
    dataTable->m_File = fs::g_Manager->open<fs::ElfFile>("contents:/data/data_effect.elf", &fs::g_Memory);
    ReplaceOwned(m_DataTable, dataTable);

    ReplaceOwned(m_Resources, new ResourceManager(this));

    m_DrawUserParam0 = -1;
    m_DrawUserParam1 = -1;
    EffectSignal* signal = new EffectSignal();
    signal->m_Manager = this;
    ReplaceOwned(m_EffectSignal, signal);
}

/**
 * Once a frame: loads the data table when it is ready, kills the empty effects, steps the emitters and the
 * vfx system.
 */
void Manager::main() {
    if (m_DataTable->m_Data == nullptr) {
        m_DataTable->load();
    }
    m_Resources->update();

    // Kill the empty effects of the active categories.
    for (std::unique_ptr<Category>& category : m_Categories) {
        Category* cat = category.get();
        if (cat->m_IsSuspended) {
            continue;
        }
        for (EffectList::iterator it = cat->m_Effects.begin(); it != cat->m_Effects.end();) {
            Effect& effect = *it++;
            if (!effect.m_KeepEmpty && effect.m_IsEmpty) {
                g_Manager->killEffect(&effect);
            }
        }
    }
    // Pause or resume each emitter by its pause flags, and delete those that are done.
    for (std::unique_ptr<Category>& category : m_Categories) {
        Category* cat = category.get();
        if (cat->m_IsSuspended) {
            continue;
        }
        for (EmitterList::iterator it = cat->m_Emitters.begin(); it != cat->m_Emitters.end();) {
            Emitter& emitter = *it;
            ++it;
            if (emitter.m_PauseFlags != 0) {
                if ((sys::GetActiveSystemFlags() & emitter.m_PauseFlags) != 0) {
                    emitter.pause();
                } else {
                    emitter.resume();
                }
            }
            if (!emitter.calc()) {
                g_Manager->m_Categories[emitter.m_Category]->m_Emitters.erase(emitter);
                delete &emitter;
            }
        }
    }
    if (m_FinalizesEmitters) {
        for (std::unique_ptr<Category>& category : m_Categories) {
            Category* cat = category.get();
            if (cat->m_IsSuspended) {
                continue;
            }
            for (EmitterList::iterator it = cat->m_Emitters.begin(); it != cat->m_Emitters.end();) {
                Emitter& emitter = *it++;
                emitter.finalize();
            }
        }
    }

    s32 groupId = m_Categories.empty() ? 0 : static_cast<s32>(m_Categories.size()) - 1;
    // The emitters run on the battle's timer during a battle, on the field's otherwise.
    f32 frameRate;
    if (wld::fld::g_Manager->isBattle()) {
        frameRate = m_Time->m_Timers[sys::time::TIMER_BASE].m_Rate;
    } else {
        frameRate = m_Time->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    }
    m_System->BeginFrame();
    m_System->Calculate(groupId, frameRate, nn::vfx::BufferSwapMode_Swap);
    m_System->SwapBuffer();
    m_HasStreamOut = m_System->m_HasStreamOutEmitter;
}

/**
 * Draws the emitters of the draw paths in `drawPathFlag` (one bit per path) into `cmd`, sorted by depth with
 * `sorted`; `drawObj` is the render object they are drawn for. False when there is nothing to draw.
 */
bool Manager::draw(nn::gfx::CommandBuffer* cmd, u64 drawPathFlag, bool sorted, gfx::RenderObj* drawObj) {
    if (m_IsHidden) {
        return false;
    }
    s32 groupId = m_Categories.empty() ? 0 : static_cast<s32>(m_Categories.size()) - 1;
    if (!m_System->IsHasRenderingEmitter(groupId, drawPathFlag)) {
        return false;
    }
    if (m_System->IsHasCustomShaderEmitter(groupId, drawPathFlag)) {
        m_System->m_pProcessingFlags[0].m_CustomShaderUserParam = m_DrawUserParam0;
    }
    if (m_System->IsHasCustomActionEmitter(groupId, drawPathFlag)) {
        m_System->m_pProcessingFlags[0].m_CustomActionUserParam = m_DrawUserParam1;
    }
    if (!sorted) {
        m_System->Draw(0, cmd, groupId, drawPathFlag, false, true, drawObj);
        return true;
    }
    m_System->AddSortBuffer(0, groupId, drawPathFlag);
    m_System->DrawSortBuffer(0, cmd, true, drawObj);
    return true;
}

/** Hands the camera to the effect library: its matrices, eye, viewing direction and depth range. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void Manager::setCamera(const nn::util::MatrixRowMajor4x3fType& viewMtx,
                                                  const nn::util::MatrixRowMajor4x4fType& projMtx, const gfx::cam::View* view, f32 near,
                                                  f32 far) {
    nn::vfx::ViewParam viewParam;

    float32x4x2_t pxz = vzipq_f32(projMtx._m.val[0], projMtx._m.val[2]);
    float32x4x2_t pyw = vzipq_f32(projMtx._m.val[1], projMtx._m.val[3]);
    float32x2x2_t pc0 = {{vget_low_f32(pxz.val[0]), vget_low_f32(pyw.val[0])}};
    vst2_f32(viewParam.m_ProjMtxCol.m[0], pc0);
    float32x2x2_t pc1 = {{vget_high_f32(pxz.val[0]), vget_high_f32(pyw.val[0])}};
    vst2_f32(viewParam.m_ProjMtxCol.m[1], pc1);
    float32x2x2_t pc2 = {{vget_low_f32(pxz.val[1]), vget_low_f32(pyw.val[1])}};
    vst2_f32(viewParam.m_ProjMtxCol.m[2], pc2);
    float32x2x2_t pc3 = {{vget_high_f32(pxz.val[1]), vget_high_f32(pyw.val[1])}};
    vst2_f32(viewParam.m_ProjMtxCol.m[3], pc3);

    float32x2_t zero2 = vdup_n_f32(0.0f);
    float32x2_t one2 = vdup_n_f32(1.0f);
    float32x4_t r0 = vcombine_f32(vget_low_f32(viewMtx._m.val[0]), vset_lane_f32(vgetq_lane_f32(viewMtx._m.val[0], 2), zero2, 0));
    float32x4_t r1 = vcombine_f32(vget_low_f32(viewMtx._m.val[1]), vset_lane_f32(vgetq_lane_f32(viewMtx._m.val[1], 2), zero2, 0));
    float32x4_t r2 = vcombine_f32(vget_low_f32(viewMtx._m.val[2]), vset_lane_f32(vgetq_lane_f32(viewMtx._m.val[2], 2), zero2, 0));
    float32x4_t r3 = vcombine_f32(vget_low_f32(viewMtx._m.val[3]), vset_lane_f32(vgetq_lane_f32(viewMtx._m.val[3], 2), one2, 0));

    float32x4x2_t xz = vzipq_f32(r0, r2);
    float32x4x2_t yw = vzipq_f32(r1, r3);
    float32x4x2_t c01 = vzipq_f32(xz.val[0], yw.val[0]);
    float32x4x2_t c23 = vzipq_f32(xz.val[1], yw.val[1]);

    float32x4x4_t viewCol = {{c01.val[0], c01.val[1], c23.val[0], c23.val[1]}};
    viewParam.m_ViewMtxCol._m = viewCol;

    float32x4x2_t pc01 = vzipq_f32(pxz.val[0], pyw.val[0]);
    float32x4x2_t pc23 = vzipq_f32(pxz.val[1], pyw.val[1]);
    float32x4x4_t projCol = {{pc01.val[0], pc01.val[1], pc23.val[0], pc23.val[1]}};
    viewParam.m_ViewProjMtxCol._m = nn::util::neon::MatrixMultiply4x4(projCol, viewCol);

    viewParam.m_NearZ = near;
    viewParam.m_FarZ = far;

    viewParam.m_ViewMtx._m.val[0] = r0;
    viewParam.m_ViewMtx._m.val[1] = r1;
    viewParam.m_ViewMtx._m.val[2] = r2;

    reinterpret_cast<f32*>(&viewParam)[0x10c / 4] = 0.0f;
    viewParam.m_LookAt.x = vgetq_lane_f32(viewMtx._m.val[0], 2);
    viewParam.m_LookAt.y = vgetq_lane_f32(viewMtx._m.val[1], 2);
    viewParam.m_LookAt.z = vgetq_lane_f32(viewMtx._m.val[2], 2);

    viewParam.reserved_130 = 1.0f;
    viewParam.reserved_134 = 1.0f;
    viewParam.reserved_138 = 0.0001f;
    viewParam.reserved_13c = 0;

    f32* vm3 = reinterpret_cast<f32*>(&viewParam.m_ViewMtx._m.val[3]);
    vm3[0] = 0.0f;
    vm3[1] = 0.0f;
    vm3[2] = 0.0f;
    vm3[3] = 1.0f;

    nn::util::VectorStore(reinterpret_cast<nn::util::Float3*>(&viewParam.m_EyePos), view->m_Eye);
    viewParam.m_EyePos.w = 0.0f;

    viewParam.m_NearFarProduct = near * far;
    viewParam.m_FarMinusNear = far - near;

    m_System->SetViewParam(0, &viewParam);
}

/** Sets the translation of every emitter. */
void Effect::setTranslate(const nn::util::Vector3fType& translate) {
    for (u32 i = 0; i < static_cast<u32>(m_EmitterCount); i++) {
        Emitter* emitter = getEmitter(i);
        if (emitter != nullptr) {
            emitter->m_Translate->set(translate);
        }
    }
}

/** Sets the scale of every emitter. */
void Effect::setScale(const nn::util::Vector3fType& scale) {
    for (u32 i = 0; i < static_cast<u32>(m_EmitterCount); i++) {
        Emitter* emitter = getEmitter(i);
        if (emitter != nullptr) {
            emitter->m_Scale->set(scale);
        }
    }
}

/** Sets the rotation of every emitter. */
void Effect::setRotate(const nn::util::Vector3fType& rotate) {
    for (u32 i = 0; i < static_cast<u32>(m_EmitterCount); i++) {
        Emitter* emitter = getEmitter(i);
        if (emitter != nullptr) {
            emitter->m_Rotate->set(rotate);
        }
    }
}

/** Nothing to give back. */
VfxHeap::~VfxHeap() {}

/** Allocates from the general heap. */
void* VfxHeap::Alloc(size_t size, size_t alignment) {
    return mem::g_Manager->Alloc(size, alignment, 0);
}

/** Frees a block of Alloc. */
void VfxHeap::Free(void* ptr) {
    operator delete(ptr);
}

}  // namespace eft
