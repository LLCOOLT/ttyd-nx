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

// Takes the effect out of its category and puts it back on the free list.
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

Handle Manager::entry(const char* label) {
    RequestResources(label);
    const EffectData* data = m_DataTable->get(label);
    void* drawObj;
    switch (data->m_DrawType) {
    case EffectData::DRAW_TYPE_0:
        drawObj = m_Categories.back()->m_DrawObjs[0];
        break;
    case EffectData::DRAW_TYPE_1:
        drawObj = m_Categories.back()->m_DrawObjs[1];
        break;
    default:
        drawObj = m_Categories.back()->m_DrawObjs[2];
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

Handle Manager::entry(const char* label, const nn::util::Vector3fType& pos,
                      const nn::util::Vector3fType& rot, f32 scale, bool flag) {
    RequestResources(label);
    const EffectData* data = m_DataTable->get(label);
    void* drawObj;
    switch (data->m_DrawType) {
    case EffectData::DRAW_TYPE_0:
        drawObj = m_Categories.back()->m_DrawObjs[0];
        break;
    case EffectData::DRAW_TYPE_1:
        drawObj = m_Categories.back()->m_DrawObjs[1];
        break;
    default:
        drawObj = m_Categories.back()->m_DrawObjs[2];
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
        effect->initialize(drawObj, pos, rot, scale, flag);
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

Handle Manager::entryByMap(const char* label, const nn::util::Vector3fType& pos,
                           const nn::util::Vector3fType& rot, f32 scale, bool flag) {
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
    return entry(name.c_str(), pos, rot, scale, flag);
}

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

// 0x710022cec0
Handle Manager::entry(const char* label, const wld::chr::ChrHandle& chr, const char* bone,
                      const nn::util::Vector3fType& offset, f32 scale) {
    RequestResources(label);
    const EffectData* data = m_DataTable->get(label);
    Effect* effect = m_FreeEffects;
    s32 id = 0;
    if (effect != nullptr) {
        u8 bindFlags = data->m_BindFlags;
        wld::chr::ChrHandle target = chr;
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

void Manager::pushCategory(void* drawObj0, void* drawObj1, void* drawObj2) {
    if (!m_Categories.empty()) {
        m_Categories.back()->suspend();
    }
    m_Categories.push_back(std::unique_ptr<Category>(new Category(drawObj0, drawObj1, drawObj2)));
}

void Manager::popCategory() {
    size_t count = m_Categories.size();
    if (count > 1) {
        m_Categories[count - 2]->reset();
    }
    m_Categories[count - 1]->reset();
    m_Categories.pop_back();
    m_Categories.shrink_to_fit();
}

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

void Manager::killEffect(Effect* effect) {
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


void Manager::showGroup(const std::string& groupId) {
    std::for_each(m_Categories.begin(), m_Categories.end(), [groupId](const std::unique_ptr<Category>& category) {
        for (Effect& effect : category->m_Effects) {
            if (effect.m_GroupId == groupId) {
                effect.m_IsGroupVisible = true;
            }
        }
    });
}

void Manager::hideGroup(const std::string& groupId) {
    std::for_each(m_Categories.begin(), m_Categories.end(), [groupId](const std::unique_ptr<Category>& category) {
        for (Effect& effect : category->m_Effects) {
            if (effect.m_GroupId == groupId) {
                effect.m_IsGroupVisible = false;
            }
        }
    });
}

void Manager::showOtherGroup(const std::string& groupId) {
    std::for_each(m_Categories.begin(), m_Categories.end(), [groupId](const std::unique_ptr<Category>& category) {
        for (Effect& effect : category->m_Effects) {
            if (effect.m_GroupId != groupId) {
                effect.m_IsGroupVisible = true;
            }
        }
    });
}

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

// The model animations of a model emitter, or null for an effect emitter.
inline gfx::ModelAnimSet* GetAnimSet(Emitter* emitter) {
    ModelEmitter* model = dynamic_cast<ModelEmitter*>(emitter);
    if (model == nullptr) {
        return nullptr;
    }
    return model->m_Model->m_AnimSet;
}

}  // namespace

// 0x710022ab80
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
        gfx::ModelAnim* anim = anims->m_Anims[index];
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
            return set->m_EmitterCount < 1 || !set->m_IsReady;
        }
    }
    return true;
}

// 0x710022acf0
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
        gfx::ModelAnim* anim = anims->m_Anims[index];
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            anim->setFrame(frame);
        }
    }
}

// 0x710022ae00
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

// 0x710022af70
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

// 0x710022b070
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

namespace {

// The vfx system's descriptor callbacks: the texture and sampler slots come from gfx::Manager.
// 0x710022b380
bool RegisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                         void* userData) {
    *slot = gfx::g_Manager->registerTexture(&view);
    return true;
}

// 0x710022b3c0
void UnregisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                           void* userData) {
    gfx::g_Manager->unregisterTexture(&view);
}

// 0x710022b3d0
bool RegisterSampler(nn::gfx::DescriptorSlot* slot, const nn::gfx::Sampler& sampler, void* userData) {
    *slot = gfx::g_Manager->registerSampler(&sampler);
    return true;
}

// Points `owner` at `object` and deletes what it held (an inlined std::unique_ptr::reset).
template <typename T>
inline void ReplaceOwned(T*& owner, T* object) {
    T* old = owner;
    owner = object;
    delete old;
}

// 0x710022b410
// The vfx system's emitter culling callback: an emitter with a cull depth is drawn only while it
// lies farther than that ahead of the 3D camera, measured along the camera's horizontal heading.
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

// 0x710022b688
Manager::Manager()
    : m_EffectCount(EFFECT_COUNT),
      m_Heap(nullptr),
      m_System(nullptr),
      m_Resources(nullptr),
      m_DataTable(nullptr),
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
      m_Flag123(true),
      m_Flag124(false),
      m_EffectSignal(nullptr) {
    for (s32 i = 0; i < m_EffectCount - 1; i++) {
        m_Effects[i].m_NextFree = &m_Effects[i + 1];
    }
    m_Effects[m_EffectCount - 1].m_NextFree = nullptr;
}

// 0x710022b844
void Manager::initialize(sys::time::Manager* time) {
    m_Time = time;
    ReplaceOwned(m_Heap, static_cast<nn::vfx::Heap*>(new VfxHeap()));
    m_Config.SetGfxDevice(&gfx::g_Manager->m_Device);
    m_Config.SetEffectHeap(m_Heap);
    m_Config.SetEffectDynamicHeap(m_Heap);
    m_Config.SetEmitterCount(0x400);
    m_Config.SetEmitterSetCount(0x200);
    m_Config.SetResourceCount(0x40);
    m_Config.SetStripeCount(0x40);
    m_Config.SetSuperStripeCount(0x40);
    m_Config.SetGpuBufferSize(0x400000);
    m_Config.SetEnableComputeShaderBatchProcess(true);
    ReplaceOwned(m_System, new nn::vfx::System(m_Config));

    m_System->RegisterTextureViewToDescriptorPool(RegisterTextureView, nullptr);
    m_System->RegisterSamplerToDescriptorPool(RegisterSampler, nullptr);
    m_System->SetEmitterCalcLodCallback(CheckEmitterCulling);
    SetUpVfxCallbacks(m_System);

    DataTable* dataTable = new DataTable();
    dataTable->m_File = fs::g_Manager->open<fs::ElfFile>("contents:/data/data_effect.elf", &fs::g_Memory);
    ReplaceOwned(m_DataTable, dataTable);

    ReplaceOwned(m_Resources, new ResourceManager(this));

    m_DrawUserParam0 = -1;
    m_DrawUserParam1 = -1;
    EffectSignal* signal = new EffectSignal();
    signal->m_Manager = this;
    ReplaceOwned(m_EffectSignal, signal);
}

// 0x710022bdd8
void Manager::main() {
    if (m_DataTable->m_Data == nullptr) {
        m_DataTable->load();
    }
    m_Resources->update();

    // Kill the empty effects of the active categories.
    for (std::unique_ptr<Category>& category : m_Categories) {
        if (category->m_IsSuspended) {
            continue;
        }
        for (EffectList::iterator it = category->m_Effects.begin(); it != category->m_Effects.end();) {
            Effect& effect = *it++;
            if (!effect.m_KeepEmpty && effect.m_IsEmpty) {
                g_Manager->killEffect(&effect);
            }
        }
    }
    // Pause or resume each emitter by its pause flags, and delete those that are done.
    for (std::unique_ptr<Category>& category : m_Categories) {
        if (category->m_IsSuspended) {
            continue;
        }
        for (EmitterList::iterator it = category->m_Emitters.begin(); it != category->m_Emitters.end();) {
            Emitter& emitter = *it++;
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
            if (category->m_IsSuspended) {
                continue;
            }
            for (EmitterList::iterator it = category->m_Emitters.begin(); it != category->m_Emitters.end();) {
                Emitter& emitter = *it++;
                emitter.finalize();
            }
        }
    }

    // The emitters run on the battle's timer during a battle, on the field's otherwise.
    f32 frameRate;
    if (wld::fld::g_Manager->isBattle()) {
        frameRate = m_Time->m_Timers[1].m_Rate;
    } else {
        frameRate = m_Time->m_Timers[2].m_Rate;
    }
    s32 groupId = m_Categories.empty() ? 0 : static_cast<s32>(m_Categories.size()) - 1;
    m_System->BeginFrame();
    m_System->Calculate(groupId, frameRate, true);
    m_System->EndFrame();
    m_HasStreamOut = m_System->m_HasStreamOutEmitter;
}

// 0x710022c0a4
bool Manager::draw(nn::gfx::CommandBuffer* cmd, u32 drawPathFlag, bool flag, gfx::RenderObj* drawObj) {
    if (m_IsHidden) {
        return false;
    }
    s32 groupId = m_Categories.empty() ? 0 : static_cast<s32>(m_Categories.size()) - 1;
    if (!m_System->IsHasRenderingEmitter(groupId, drawPathFlag)) {
        return false;
    }
    if (m_System->IsHasCustomShaderEmitter(groupId, drawPathFlag)) {
        m_System->m_CustomShaderUserParam = m_DrawUserParam0;
    }
    if (m_System->IsHasCustomActionEmitter(groupId, drawPathFlag)) {
        m_System->m_CustomActionUserParam = m_DrawUserParam1;
    }
    if (!flag) {
        m_System->Draw(0, cmd, groupId, drawPathFlag, false, true, drawObj);
        return true;
    }
    m_System->DrawPrepare(0, groupId, drawPathFlag);
    m_System->DrawEmitters(0, cmd, true, drawObj);
    return true;
}

// 0x710022c268
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Manager::setCamera(const nn::util::MatrixRowMajor4x3fType& viewMtx,
                        const nn::util::MatrixRowMajor4x4fType& projMtx, const gfx::cam::View* view, f32 near,
                        f32 far) {
    nn::vfx::ViewParam viewParam;
    viewParam.Set(viewMtx, projMtx, view->m_Eye, near, far);
    m_System->SetViewParam(0, &viewParam);
}

// The effect resources. They are laid out after the script natives' unit, but they use this
// file's descriptor callbacks.

namespace {

// The names of the effect data's categories (the resource files, by index).
inline const char* GetCategoryName(const DataTable* table, s32 index) {
    return static_cast<const char* const*>(table->m_Categories)[index];
}

// Whether the start-up textures and the effect data are there, which a resource needs to load.
inline bool CanLoadResources() {
    gfx::TextureLibrary* library = gfx::g_Manager->m_TextureLibrary;
    if (library->m_Entries.empty()) {
        return false;
    }
    if (!std::all_of(library->m_Entries.begin(), library->m_Entries.end(),
                     [](const gfx::TextureLibrary::Entry& entry) { return entry.m_IsLoaded; })) {
        return false;
    }
    return g_Manager->m_DataTable->m_Data != nullptr;
}

// Drops the files of a resource whose data did not come, once both are done.
inline bool FinishLoad(Resource* resource) {
    if ((resource->m_Files[0] != nullptr && !resource->m_Files[0]->isFlag(fs::File::FLAG_READY)) ||
        (resource->m_Files[1] != nullptr && !resource->m_Files[1]->isFlag(fs::File::FLAG_READY))) {
        return false;
    }
    if (resource->m_Files[1]->getData() == nullptr) {
        resource->m_Files[1]->m_Manager->release(resource->m_Files[1]);
        resource->m_Files[1] = nullptr;
    }
    if (resource->m_Files[0]->getData() == nullptr) {
        resource->m_Files[0]->m_Manager->release(resource->m_Files[0]);
        resource->m_Files[0] = nullptr;
    }
    resource->m_IsLoaded = true;
    return true;
}

}  // namespace

inline void ResourceManager::registerResource(Resource* resource) {
    s32 index = resource->m_Index;
    m_RegisteredResources[index >> 6] |= 1ull << (index & 63);
    if (resource->m_Files[0] != nullptr && resource->m_Files[0]->getData() != nullptr) {
        nn::vfx::System* system = m_Manager->m_System;
        system->EntryResource(m_Manager->m_Heap, resource->m_Files[0]->getData(), index, false, nullptr);
        system->GetResource(index)->RegisterTextureViewToDescriptorPool(RegisterTextureView, nullptr);
    }
}

// FAKE: always_inline forces inlining into clear/load/updateReload/request, matching main.
__attribute__((always_inline)) inline void ResourceManager::releaseResource(Resource* resource) {
    if (resource->m_Files[0] != nullptr && resource->m_Files[0]->getData() != nullptr) {
        nn::vfx::System* system = m_Manager->m_System;
        s32 index = resource->m_Index;
        system->GetResource(index)->UnregisterTextureViewFromDescriptorPool(UnregisterTextureView, nullptr);
        system->ClearResource(m_Manager->m_Heap, index);
    }
    s32 index = resource->m_Index;
    m_RegisteredResources[index >> 6] &= ~(1ull << (index & 63));
    m_Resources.erase(*resource);
    if (resource->m_Files[0] != nullptr) {
        resource->m_Files[0]->m_Manager->release(resource->m_Files[0]);
    }
    if (resource->m_Files[1] != nullptr) {
        resource->m_Files[1]->m_Manager->release(resource->m_Files[1]);
    }
    delete resource;
}

// FAKE: always_inline forces inlining into load/request, matching main.
__attribute__((always_inline)) inline bool ResourceManager::releaseOthers(s32 index) {
    bool found = false;
    for (ResourceList::iterator it = m_Resources.begin(); it != m_Resources.end();) {
        Resource& resource = *it++;
        if (resource.m_Index == index) {
            found = true;
            resource.m_IsReleasable = false;
            continue;
        }
        if (resource.m_IsReleasable) {
            releaseResource(&resource);
        }
    }
    return !found;
}

// 0x7100932658
// FAKE: noinline matches orig call from eft::Manager::initialize (docs/FAKES.md)
__attribute__((noinline)) void ResourceManager::clear() {
    if (!m_Pending.empty()) {
        return;
    }
    if (!m_Resources.empty()) {
        for (Resource& resource : m_Resources) {
            for (std::unique_ptr<Category>& category : m_Manager->m_Categories) {
                category->killResource(resource.m_Index);
            }
            resource.m_IsReleasable = true;
        }
    }
    for (s32 i = 0; i < RESIDENT_MAX; i++) {
        m_ResidentIndices[i] = -1;
    }
    while (!m_Resources.empty()) {
        Resource& resource = m_Resources.front();
        resource.m_IsReleasable = true;
        releaseResource(&resource);
    }
}

// 0x710093287c
void ResourceManager::update() {
    if (!m_StartupRequested && m_Manager->m_DataTable->m_Data != nullptr) {
        load("CMN");
        load("MAR");
        load("NPC");
        load("EMY");
        m_StartupRequested = true;
    }
    for (ResourceList::iterator it = m_Pending.begin(); it != m_Pending.end();) {
        Resource& resource = *it++;
        if (resource.loadAsync()) {
            registerResource(&resource);
            m_Pending.erase(resource);
            m_Resources.push_back(resource);
        }
    }
    updateReload();
}

// 0x7100932a0c
void ResourceManager::load(const char* name) {
    const DataTable* table = m_Manager->m_DataTable;
    s32 index = -1;
    for (s32 i = 0; i < static_cast<s32>(table->m_CategoryCount); i++) {
        if (strcmp(GetCategoryName(table, i), name) == 0) {
            index = i;
            break;
        }
    }
    if (index < 0) {
        return;
    }
    for (Resource& resource : m_Pending) {
        if (resource.m_Index == index) {
            return;
        }
    }
    if (!releaseOthers(index)) {
        return;
    }
    m_Pending.push_back(*new Resource(index));
}

// 0x7100932c34
void ResourceManager::updateReload() {
    switch (m_ReloadState) {
    case RELOAD_START:
        m_ReloadState = RELOAD_RELEASE;
        break;
    case RELOAD_RELEASE: {
        m_ReloadCount = m_Resources.size();
        s32* indices = new s32[m_ReloadCount]();
        delete[] m_ReloadIndices;
        m_ReloadIndices = indices;
        s32 i = 0;
        for (ResourceList::iterator it = m_Resources.begin(); it != m_Resources.end();) {
            Resource& resource = *it++;
            m_ReloadIndices[i++] = resource.m_Index;
            releaseResource(&resource);
        }
        m_Resources.clear();
        m_ReloadState++;
        break;
    }
    case RELOAD_DATA: {
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return;
        }
        DataTable* table = m_Manager->m_DataTable;
        fs::g_Manager->release(table->m_File);
        table->m_File = nullptr;
        table->m_File = fs::g_Manager->openNow<fs::ElfFile>("contents:/data/data_effect.elf", &fs::g_Memory);
        table->m_Data = nullptr;
        table->load();
        for (u64 i = 0; i < m_ReloadCount; i++) {
            m_Pending.push_back(*new Resource(m_ReloadIndices[i]));
        }
        delete[] m_ReloadIndices;
        m_ReloadIndices = nullptr;
        m_ReloadCount = 0;
        m_ReloadState++;
        break;
    }
    case RELOAD_WAIT:
        if (!m_Pending.empty()) {
            return;
        }
        m_ReloadState = RELOAD_NONE;
        break;
    default:
        break;
    }
}

// 0x7100932f70
void ResourceManager::request(s32 index) {
    for (Resource& resource : m_Pending) {
        if (resource.m_Index == index) {
            return;
        }
    }
    if (!releaseOthers(index)) {
        return;
    }
    Resource* resource = new Resource(index);
    if (!resource->loadNow()) {
        return;
    }
    registerResource(resource);
    m_Resources.push_back(*resource);
    for (s32 i = 0; i < RESIDENT_MAX; i++) {
        if (m_ResidentIndices[i] < 0) {
            m_ResidentIndices[i] = index;
            return;
        }
    }
}

// 0x7100933208
void ResourceManager::loadStartup() {
    if (!m_Pending.empty() || m_ReloadState != RELOAD_NONE) {
        return;
    }
    for (std::unique_ptr<Category>& category : m_Manager->m_Categories) {
        category->clear();
    }
    m_ReloadState = RELOAD_START;
}

// 0x710093326c
fs::File* ResourceManager::findModelFile(const EffectData* data) {
    for (Resource& resource : m_Resources) {
        if (!data->needsResource(resource.m_Index)) {
            continue;
        }
        if (resource.m_IsReleasable) {
            return nullptr;
        }
        nn::g3d::ResFile* file = nn::g3d::ResFile::ResCast(resource.m_Files[1]->getData());
        const nn::g3d::ResDic* models = file->GetModelDic();
        if (models != nullptr && models->FindIndex(data->m_ModelName) != -1 &&
            file->GetModelArray() != nullptr) {
            return resource.m_Files[1];
        }
    }
    return nullptr;
}

// 0x71009333e0
bool Resource::loadAsync() {
    if (m_IsLoaded || !CanLoadResources()) {
        return false;
    }
    if (!m_IsOpened) {
        char path[0x80];
        snprintf(path, sizeof(path), "contents:/effect/particle/%s.ptcl",
                 GetCategoryName(g_Manager->m_DataTable, m_Index));
        m_Files[0] = fs::g_Manager->open<fs::GfxFile>(path, &fs::g_Memory);
        snprintf(path, sizeof(path), "contents:/effect/particle/%s.bfres",
                 GetCategoryName(g_Manager->m_DataTable, m_Index));
        m_Files[1] = fs::g_Manager->open<fs::ResFile>(path, &fs::g_Memory);
        m_IsOpened = true;
    }
    return FinishLoad(this);
}

// 0x7100933754
bool Resource::loadNow() {
    if (m_IsLoaded || !CanLoadResources()) {
        return false;
    }
    if (!m_IsOpened) {
        char path[0x80];
        snprintf(path, sizeof(path), "contents:/effect/particle/%s.ptcl",
                 GetCategoryName(g_Manager->m_DataTable, m_Index));
        m_Files[0] = fs::g_Manager->openNow<fs::GfxFile>(path, &fs::g_Memory);
        snprintf(path, sizeof(path), "contents:/effect/particle/%s.bfres",
                 GetCategoryName(g_Manager->m_DataTable, m_Index));
        m_Files[1] = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
        m_IsOpened = true;
    }
    return FinishLoad(this);
}

}  // namespace eft
