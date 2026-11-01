#include "eft/manager.h"

#include <algorithm>

#include "eft/sound_signal.h"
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

}  // namespace eft
