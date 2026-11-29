// gfx::GobjManager: the graphics objects of the map (its grass and other batched models), and
// the gobj data of a model archive.

#include <algorithm>
#include <map>
#include <string>

#include "fs/elf_file.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/manager.h"
#include "gfx/models/batch_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/shader.h"

namespace gfx {

namespace {

// The batched model of a group entry.
// FIXME: GobjManager::ModelEntry types it as a DefaultObj.
inline models::BatchObj* GetBatch(GobjManager::ModelEntry* entry) {
    return reinterpret_cast<models::BatchObj*>(entry->m_Model);
}

// The option names of the grass programs, by bit of the option set.
const char* const GRASS_OPTIONS[] = {
    "alpha_test",        "albedo_pattern",         "detail_pattern",     "culling_none",
    "use_occlusion_map", "use_vertex_r_as_weight", "albedo_rgb_pattern", "use_normal_map",
    "use_pattern_map",   "use_edgearea_map",
};
const s32 GRASS_OPTION_COUNT = sizeof(GRASS_OPTIONS) / sizeof(GRASS_OPTIONS[0]);

// The grass program `name` of the option set `options`: the ten switches, then the skin
// influence count in the bits above them.
std::shared_ptr<Shader> CreateGrassShader(const char* name, u32 options) {
    std::shared_ptr<Shader> shader = std::make_shared<Shader>("grass", name);
    for (s32 i = 0; i < GRASS_OPTION_COUNT; i++) {
        shader->addOption(GRASS_OPTIONS[i], (options >> i) & 1);
    }
    shader->addOption("skin_infl_count", options >> GRASS_OPTION_COUNT);
    if (shader->hasProgram()) {
        shader->selectProgram();
    }
    return shader;
}

// Starts animation `name` in the next free slot of `data`: the slot plays it and takes `state`.
inline s32 StartSlot(GobjGroup* data, const char* name, s32 state) {
    s32 slot = data->m_NextSlot;
    ModelAnimSet* anims = data->m_SlotAnims[slot];
    if (anims->hasAnime(name)) {
        anims->play(name, 0, 0);
    }
    data->m_InstanceStates[slot] = state;
    data->m_NextSlot = (data->m_NextSlot + 1) % GobjGroup::SLOT_COUNT;
    return slot;
}

}  // namespace

// 0x7100925e74
GobjFile::GobjFile(fs::ResFile::BlockTable* blocks) : m_Data(nullptr) {
    fs::ResFile* file = blocks->m_File;
    std::map<std::string, void*> modules = file->m_EmbeddedFiles;
    const char* name = file->getName();
    std::string path(name);
    std::string fileName(path, path.rfind('/') + 1);
    std::string key = std::string(fileName, 0, fileName.rfind('.') + 1);
    key.append("grs");
    std::map<std::string, void*>::iterator it = modules.find(key);
    if (it != modules.end()) {
        m_Data = static_cast<const s32*>(static_cast<fs::Elf*>(it->second)->getSymbol("wld::fld::data::data"));
    }
}

// 0x7100926410
// TODO: the instance records (0x40 bytes in version 2, 0x50 before it, with an optional colour),
// the group's GobjGroup and the entry's state vectors are drafted from the shape of main only.
models::BatchObj* GobjManager::createBatchObj(models::DefaultObj* model, const void* data, s32 group) {
    models::BatchObj* batch = nullptr;
    // TODO: batch = new models::BatchObj(*m_Manager, scene, initArg) named "GrassGroup", its
    // model `model`, m_Radius from 0x3bc, and one addInstance per record of group `group`.
    ModelEntry entry;
    entry.m_Owner = this;
    entry.m_Model = reinterpret_cast<models::DefaultObj*>(batch);
    entry.m_GroupIndex = group;
    m_Models.push_back(entry);
    return batch;
}

// 0x7100926b34
void GobjManager::removeBatchObj(models::BatchObj* obj) {
    m_Models.erase(std::remove_if(m_Models.begin(), m_Models.end(),
                                  [obj](ModelEntry& entry) { return GetBatch(&entry) == obj; }),
                   m_Models.end());
}

// 0x7100926e24
void GobjManager::releaseMap() {
    for (Group& group : m_Groups) {
        if (group.m_Data != nullptr) {
            // TODO: main calls the data's fourth virtual function here (GobjGroup is not mapped
            // as a class with a vtable).
            group.m_Data = nullptr;
        }
        if (group.m_DataFile != nullptr) {
            group.m_DataFile->m_Manager->release(group.m_DataFile);
            group.m_DataFile = nullptr;
        }
        if (group.m_ModelFile != nullptr) {
            group.m_ModelFile->m_Manager->release(group.m_ModelFile);
            group.m_ModelFile = nullptr;
        }
    }
}

// 0x7100927240
void GobjManager::ModelEntry::crushInstance(s32 instance) {
    GobjGroup* data = m_Owner->m_Groups[m_GroupIndex].m_Data;
    if (data == nullptr) {
        return;
    }
    s32 slot = data->m_HitSlot;
    if (slot == -1) {
        slot = StartSlot(data, "C1_H_Hit_C2", GobjGroup::INSTANCE_STATE_CRUSHED);
        data->m_HitSlot = slot;
    } else if (slot >= 0) {
        m_StateSlots[instance] = slot;
        return;
    }
    // The instances of a slot that took another state stop waiting on it.
    s32 count = static_cast<s32>(GetBatch(this)->m_Instances.size());
    for (s32 i = 0; i < count; i++) {
        if (m_StateSlots[i] != slot) {
            continue;
        }
        GobjGroup* group = m_Owner->m_Groups[m_GroupIndex].m_Data;
        if (group != nullptr && static_cast<u32>(slot) < GobjGroup::SLOT_COUNT &&
            group->m_InstanceStates[slot] == GobjGroup::INSTANCE_STATE_CRUSHED) {
            m_StateSlots[i] = GobjGroup::SLOT_COUNT;
            m_Timers[i] = 0;
        } else if (group != nullptr && slot >= 0 && group->m_InstanceStates[slot] == GobjGroup::INSTANCE_STATE_GROWN) {
            m_StateSlots[i] = -1;
        }
    }
    m_StateSlots[instance] = slot;
}

// 0x7100927400
void GobjManager::ModelEntry::restoreInstance(s32 instance) {
    GobjGroup* data = m_Owner->m_Groups[m_GroupIndex].m_Data;
    if (data == nullptr) {
        return;
    }
    s32 slot = data->m_ReturnSlot;
    if (slot == -1) {
        slot = StartSlot(data, "C2_H_Return_C1", GobjGroup::INSTANCE_STATE_GROWN);
        data->m_ReturnSlot = slot;
    } else if (slot >= 0) {
        m_StateSlots[instance] = slot;
        return;
    }
    s32 count = static_cast<s32>(GetBatch(this)->m_Instances.size());
    for (s32 i = 0; i < count; i++) {
        if (m_StateSlots[i] != slot) {
            continue;
        }
        GobjGroup* group = m_Owner->m_Groups[m_GroupIndex].m_Data;
        if (group != nullptr && static_cast<u32>(slot) < GobjGroup::SLOT_COUNT &&
            group->m_InstanceStates[slot] == GobjGroup::INSTANCE_STATE_CRUSHED) {
            m_StateSlots[i] = GobjGroup::SLOT_COUNT;
            m_Timers[i] = 0;
        } else if (group != nullptr && slot >= 0 && group->m_InstanceStates[slot] == GobjGroup::INSTANCE_STATE_GROWN) {
            m_StateSlots[i] = -1;
        }
    }
    m_StateSlots[instance] = slot;
}

// 0x71009275c0
void GobjManager::enterMap() {
    for (u32 options = 0; options < 0x1000; options++) {
        m_GrassShaders[options] = CreateGrassShader("base", options);
    }
    for (u32 options = 0; options < 0x1000; options++) {
        m_FitShaders[options] = CreateGrassShader("forward", options);
    }
    for (u32 options = 0; options < 8; options++) {
        std::shared_ptr<Shader> shader = std::make_shared<Shader>("grass", "shadow");
        shader->addOption("use_vertex_r_as_weight", 0);
        shader->addOption("skin_infl_count", options >> 1);
        if (shader->hasProgram()) {
            shader->selectProgram();
        }
        m_ShadowShaders[options] = shader;
    }
}

// 0x7100927a54
void GobjManager::exitMap() {
    for (std::shared_ptr<Shader>& shader : m_GrassShaders) {
        shader.reset();
    }
    for (std::shared_ptr<Shader>& shader : m_FitShaders) {
        shader.reset();
    }
    for (std::shared_ptr<Shader>& shader : m_ShadowShaders) {
        shader.reset();
    }
}

}  // namespace gfx
