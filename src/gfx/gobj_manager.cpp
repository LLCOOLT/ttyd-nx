// gfx::GobjManager: the graphics objects of the map (its grass and other batched models).
// gfx::GobjFile (the gobj data of a model archive) is its own unit in src/gfx/gobj_file.cpp.

#include <algorithm>
#include <map>
#include <string>

#include "fs/elf_file.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/grass/grass_model.h"
#include "gfx/manager.h"
#include "gfx/models/batch_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/shader.h"

namespace gfx {

namespace {

/** The option names of the grass programs, by bit of the option set. */
const char* const GRASS_OPTIONS[] = {
    "alpha_test",        "albedo_pattern",         "detail_pattern",     "culling_none",
    "use_occlusion_map", "use_vertex_r_as_weight", "albedo_rgb_pattern", "use_normal_map",
    "use_pattern_map",   "use_edgearea_map",
};
const s32 GRASS_OPTION_COUNT = sizeof(GRASS_OPTIONS) / sizeof(GRASS_OPTIONS[0]);

/**
 * The grass program `name` of the option set `options`: the ten switches, then the skin influence count in
 * the bits above them.
 */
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

/** Starts animation `name` in the next free slot of `data`: the slot plays it and takes `state`. */
inline s32 StartSlot(grass::GrassModel* data, const char* name, s32 state) {
    s64 slot = data->m_NextSlot;
    if (data->m_AnimSets[grass::GrassModel::ANIMATED_SET_COUNT + slot]->hasAnime(name)) {
        data->m_AnimSets[grass::GrassModel::ANIMATED_SET_COUNT + slot]->play(name, 0, 0);
    }
    data->m_InstanceStates[slot] = state;
    data->m_NextSlot = (data->m_NextSlot + 1) % grass::GrassModel::SLOT_COUNT;
    return slot;
}

}  // namespace

namespace {

/** The user data of an instance: the four record numbers as floats. */
nn::util::Vector4fType MakeUserData(const u32 (&user)[4]) {
    nn::util::Vector4fType data;
    data._v = nn::util::neon::VectorSet(static_cast<f32>(user[0]), static_cast<f32>(user[1]),
                                        static_cast<f32>(user[2]), static_cast<f32>(user[3]));
    return data;
}

}  // namespace

/**
 * Makes the batched model "GrassGroup" for group `group` of `data`: one instance for every point of every
 * shape of the group. Version 2 of the data has 0x40-byte points, every other version 0x50-byte ones with an
 * optional sway vector. The entry takes the group index of the group's last shape (0 without shapes).
 */
GobjManager::ModelEntry* GobjManager::createBatchObj(models::DefaultObj* model, const void* data, s32 group) {
    const GobjFile::Header* header = static_cast<const GobjFile::Header*>(data);
    const GobjFile::Group& groupData = header->m_Groups[group];
    ModelObj::InitArg arg;
    arg.m_Name = "GrassGroup";
    models::BatchObj* batch = new models::BatchObj(*m_Manager, ::util::PtrHolder<SceneObj>{model->m_Scene}, arg);
    batch->m_Source = model;
    batch->m_Model = nullptr;
    batch->m_Radius = m_BatchRadius;
    s32 groupIndex = 0;
    if (header->m_Version == 2) {
        for (u32 k = 0; k < groupData.m_ShapeCount; k++) {
            const GobjFile::GroupShape& shape = groupData.m_Shapes[k];
            s32 shapeIndex = shape.m_ShapeIndex;
            for (u32 i = 0; i < shape.m_PointCount; i++) {
                const GobjFile::PointV2& point = static_cast<const GobjFile::PointV2*>(shape.m_Points)[i];
                nn::util::MatrixRowMajor4x3fType matrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
                matrix._m.val[0] = nn::util::neon::VectorSet(point.m_Matrix[0][0], point.m_Matrix[0][1],
                                                             point.m_Matrix[0][2]);
                matrix._m.val[1] = nn::util::neon::VectorSet(point.m_Matrix[1][0], point.m_Matrix[1][1],
                                                             point.m_Matrix[1][2]);
                matrix._m.val[2] = nn::util::neon::VectorSet(point.m_Matrix[2][0], point.m_Matrix[2][1],
                                                             point.m_Matrix[2][2]);
                matrix._m.val[3] = nn::util::neon::VectorSet(point.m_Position[0], point.m_Position[1],
                                                             point.m_Position[2]);
                nn::util::Vector4fType user = MakeUserData(point.m_User);
                nn::util::Vector4fType sway;
                sway._v = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
                batch->addInstance(shapeIndex, matrix, user, sway);
            }
            groupIndex = shape.m_GroupIndex;
        }
    } else {
        for (u32 k = 0; k < groupData.m_ShapeCount; k++) {
            const GobjFile::GroupShape& shape = groupData.m_Shapes[k];
            s32 shapeIndex = shape.m_ShapeIndex;
            for (u32 i = 0; i < shape.m_PointCount; i++) {
                const GobjFile::Point& point = static_cast<const GobjFile::Point*>(shape.m_Points)[i];
                nn::util::MatrixRowMajor4x3fType matrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
                matrix._m.val[0] = nn::util::neon::VectorSet(point.m_Matrix[0][0], point.m_Matrix[0][1],
                                                             point.m_Matrix[0][2]);
                matrix._m.val[1] = nn::util::neon::VectorSet(point.m_Matrix[1][0], point.m_Matrix[1][1],
                                                             point.m_Matrix[1][2]);
                matrix._m.val[2] = nn::util::neon::VectorSet(point.m_Matrix[2][0], point.m_Matrix[2][1],
                                                             point.m_Matrix[2][2]);
                matrix._m.val[3] = nn::util::neon::VectorSet(point.m_Position[0], point.m_Position[1],
                                                             point.m_Position[2]);
                nn::util::Vector4fType user = MakeUserData(point.m_User);
                nn::util::Vector4fType sway;
                sway._v = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
                if (static_cast<s32>(point.m_SwayFlag) == 1) {
                    sway._v = nn::util::neon::VectorSet(point.m_Sway[0], point.m_Sway[1], point.m_Sway[2]);
                }
                batch->addInstance(shapeIndex, matrix, user, sway);
            }
            groupIndex = shape.m_GroupIndex;
        }
    }
    ModelEntry entry;
    entry.m_Owner = this;
    entry.m_Model = batch;
    entry.m_GroupIndex = groupIndex;
    m_Models.emplace_back(entry);
    // One state slot (none) and one timer per instance.
    m_Models.back().m_StateSlots.resize(static_cast<s32>(entry.getBatch()->m_Instances.size()), -1);
    m_Models.back().m_Timers.resize(static_cast<s32>(entry.getBatch()->m_Instances.size()), 0.0f);
    return &m_Models.back();
}

/** Removes `obj` from the batched models (DefaultObj::destroy hands back each model it was given). */
void GobjManager::removeBatchObj(models::BatchObj* obj) {
    m_Models.erase(std::remove_if(m_Models.begin(), m_Models.end(),
                                  [obj](ModelEntry& entry) { return entry.getBatch() == obj; }),
                   m_Models.end());
    obj->destroy();
}

/** Releases the map's gobj files (wld::fld::Manager::releaseMap). */
void GobjManager::releaseMap() {
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (Group& group : m_Groups) {
        if (group.m_Data != nullptr) {
            group.m_Data->destroy();
            group.m_Data.release();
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

GobjManager::ModelEntry::ModelEntry(const ModelEntry&) = default;

/**
 * Crushes instance `instance`: starts a crush slot of the group this frame unless one was started already.
 */
void GobjManager::ModelEntry::crushInstance(s32 instance) {
    grass::GrassModel* data = m_Owner->m_Groups[m_GroupIndex].m_Data.get();
    if (data == nullptr) {
        return;
    }
    s32 slot = data->m_HitSlot;
    s32 newSlot = slot;
    if (slot == -1) {
        newSlot = StartSlot(data, "C1_H_Hit_C2", grass::GrassModel::STATE_CRUSHED);
        data->m_HitSlot = newSlot;
    }
    // FAKE: keep `data` in x22 / `slot` in w23 and re-test `slot < 0` after `StartSlot`.
    FAKE_VALUE2(data, slot);
    if (slot < 0) {
        // The instances of a slot that took another state stop waiting on it.
        for (s32 i = 0; i < static_cast<s32>(getBatch()->m_Instances.size()); i++) {
            if (m_StateSlots[i] != newSlot) {
                continue;
            }
            grass::GrassModel* group = m_Owner->m_Groups[m_GroupIndex].m_Data.get();
            if (group != nullptr && static_cast<u32>(m_StateSlots[i]) < grass::GrassModel::SLOT_COUNT &&
                group->m_InstanceStates[m_StateSlots[i]] == grass::GrassModel::STATE_CRUSHED) {
                m_StateSlots[i] = grass::GrassModel::SLOT_COUNT;
                m_Timers[i] = 0;
                continue;
            }
            // FAKE: prevent GVN/SimplifyCFG from folding `group` and `m_InstanceStates` across the two
            // checks.
            FAKE_VALUE(group);
            if (group != nullptr && m_StateSlots[i] >= 0 &&
                group->m_InstanceStates[m_StateSlots[i]] == grass::GrassModel::STATE_RETURNING) {
                m_StateSlots[i] = -1;
            }
        }
    }
    m_StateSlots[instance] = newSlot;
}

/** Grows instance `instance` back the same way (GrassDrawObj::calc). */
void GobjManager::ModelEntry::restoreInstance(s32 instance) {
    grass::GrassModel* data = m_Owner->m_Groups[m_GroupIndex].m_Data.get();
    if (data == nullptr) {
        return;
    }
    s32 slot = data->m_ReturnSlot;
    s32 newSlot = slot;
    if (slot == -1) {
        newSlot = StartSlot(data, "C2_H_Return_C1", grass::GrassModel::STATE_RETURNING);
        data->m_ReturnSlot = newSlot;
    }
    // FAKE: keep `data` in x22 / `slot` in w23 and re-test `slot < 0` after `StartSlot`.
    FAKE_VALUE2(data, slot);
    if (slot < 0) {
        for (s32 i = 0; i < static_cast<s32>(getBatch()->m_Instances.size()); i++) {
            if (m_StateSlots[i] != newSlot) {
                continue;
            }
            grass::GrassModel* group = m_Owner->m_Groups[m_GroupIndex].m_Data.get();
            if (group != nullptr && static_cast<u32>(m_StateSlots[i]) < grass::GrassModel::SLOT_COUNT &&
                group->m_InstanceStates[m_StateSlots[i]] == grass::GrassModel::STATE_CRUSHED) {
                m_StateSlots[i] = grass::GrassModel::SLOT_COUNT;
                m_Timers[i] = 0;
                continue;
            }
            // FAKE: prevent GVN/SimplifyCFG from folding `group` and `m_InstanceStates` across the two
            // checks.
            FAKE_VALUE(group);
            if (group != nullptr && m_StateSlots[i] >= 0 &&
                group->m_InstanceStates[m_StateSlots[i]] == grass::GrassModel::STATE_RETURNING) {
                m_StateSlots[i] = -1;
            }
        }
    }
    m_StateSlots[instance] = newSlot;
}

s32 GobjManager::ModelEntry::getStateSlot(s32 instance) const {
    return m_StateSlots[instance];
}

/**
 * Whether instance `instance` of a batched map object is in `state`. False for an instance whose state is not
 * kept.
 */
bool GobjManager::ModelEntry::isInstanceState(s32 instance, s32 state) const {
    s32 slot = m_StateSlots[instance];
    if (slot < 0) {
        return false;
    }
    const grass::GrassModel* group = m_Owner->m_Groups[m_GroupIndex].m_Data.get();
    return group != nullptr && static_cast<u32>(slot) < grass::GrassModel::SLOT_COUNT &&
           group->m_InstanceStates[slot] == state;
}

/** Creates the grass programs of every option set (wld::fld::Manager::enterMap). */
void GobjManager::enterMap() {
    for (u32 options = 0; options < 0x1000; options++) {
        m_Shaders.m_Main[options] = std::make_shared<Shader>("grass", "base");
        for (s32 i = 0; i < GRASS_OPTION_COUNT; i++) {
            m_Shaders.m_Main[options]->addOption(GRASS_OPTIONS[i], (options >> i) & 1);
        }
        m_Shaders.m_Main[options]->addOption("skin_infl_count", options >> GRASS_OPTION_COUNT);
        if (m_Shaders.m_Main[options]->hasProgram()) {
            m_Shaders.m_Main[options]->selectProgram();
        }
    }
    for (u32 options = 0; options < 0x1000; options++) {
        m_Shaders.m_Fit[options] = std::make_shared<Shader>("grass", "forward");
        for (s32 i = 0; i < GRASS_OPTION_COUNT; i++) {
            m_Shaders.m_Fit[options]->addOption(GRASS_OPTIONS[i], (options >> i) & 1);
        }
        m_Shaders.m_Fit[options]->addOption("skin_infl_count", options >> GRASS_OPTION_COUNT);
        if (m_Shaders.m_Fit[options]->hasProgram()) {
            m_Shaders.m_Fit[options]->selectProgram();
        }
    }
    for (u32 options = 0; options < 8; options++) {
        m_Shaders.m_Shadow[options] = std::make_shared<Shader>("grass", "shadow");
        m_Shaders.m_Shadow[options]->addOption("use_vertex_r_as_weight", 0);
        m_Shaders.m_Shadow[options]->addOption("skin_infl_count", options >> 1);
        if (m_Shaders.m_Shadow[options]->hasProgram()) {
            m_Shaders.m_Shadow[options]->selectProgram();
        }
    }
}

/** Drops the grass programs (wld::fld::Manager::exitMap). */
void GobjManager::exitMap() {
    for (size_t i = 0; i < std::size(m_Shaders.m_Main); i++) {
        m_Shaders.m_Main[i].reset();
    }
    for (size_t i = 0; i < std::size(m_Shaders.m_Fit); i++) {
        m_Shaders.m_Fit[i].reset();
    }
    for (size_t i = 0; i < std::size(m_Shaders.m_Shadow); i++) {
        m_Shaders.m_Shadow[i].reset();
    }
}

}  // namespace gfx
