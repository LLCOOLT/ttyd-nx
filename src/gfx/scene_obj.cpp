// gfx::SceneObj, a set of models drawn together with one camera, and the scenes derived from it: the opaque
// and blended forward passes, the scenes drawn after the post effects and the reflections, the orthographic
// scene and the off-screen scene with its capture files. The file also holds gfx::ParamArchive's exchange
// functions, which read and write the scenes' parameters, and the start and end of gfx::Renderer.

#include "fake.h"
#include "gfx/scene_obj.h"

#include <stdio.h>

#include <algorithm>
#include <cmath>
#include <string_view>

#include "gfx/depth_write_translucent_component.h"
#include "gfx/element.h"
#include "gfx/env2d_obj.h"
#include "gfx/render_params.h"
#include "gfx/extra_materials.h"
#include "gfx/manager.h"
#include "gfx/light_base.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/off_screen_shadow_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj_offscreen.h"
#include "gfx/script_targets.h"
#include "gfx/shape.h"
#include "gfx/task.h"
#include "gfx/texture.h"
#include "gfx/update_obj.h"
#include "gfx/util/state.h"
#include "nn/fs/fs_Directory.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "scene/startup_data.h"

namespace gfx {

/**
 * Reads a number from the text of `entry` ("0x..." is taken as the bits of the float) or writes it there, as
 * bits and readably; without a text the value is `defaultValue`.
 */
void ParamArchive::exchangeText(fs::ArchiveProperties::Value* entry, f32* value, f32 defaultValue) {
    if (m_IsReading) {
        const char* text = entry->m_Text.get();
        if (text == nullptr) {
            *value = defaultValue;
        } else if (text[0] == '0' && text[1] == 'x') {
            sscanf(text, "%x", value);
        } else {
            sscanf(text, "%f", value);
        }
    } else {
        entry->set("0x%x (%f)", *reinterpret_cast<u32*>(value), *value);
    }
}

/** Reads a vector from the text of `entry` or writes it there; without a text the value is `defaultValue`. */
void ParamArchive::exchangeText(fs::ArchiveProperties::Value* entry, nn::util::Vector3fType* value,
                                nn::util::Vector3fType defaultValue) {
    if (m_IsReading) {
        const char* text = entry->m_Text.get();
        if (text == nullptr) {
            *value = defaultValue;
        } else {
            f32 x, y, z;
            sscanf(text, "%f,%f,%f", &x, &y, &z);
            float32x4_t read = vdupq_n_f32(0.0f);
            read = vsetq_lane_f32(x, read, 0);
            read = vsetq_lane_f32(y, read, 1);
            read = vsetq_lane_f32(z, read, 2);
            value->_v = read;
        }
    } else {
        entry->set("%f,%f,%f", vgetq_lane_f32(value->_v, 0), vgetq_lane_f32(value->_v, 1),
                   vgetq_lane_f32(value->_v, 2));
    }
}

/** Reads a switch from the text of `entry` or writes it there; without a text the value is `defaultValue`. */
void ParamArchive::exchangeText(fs::ArchiveProperties::Value* entry, bool* value, bool defaultValue) {
    if (m_IsReading) {
        const char* text = entry->m_Text.get();
        if (text == nullptr) {
            *value = defaultValue;
        } else {
            s32 read;
            sscanf(text, "%d", &read);
            *value = read != 0;
        }
    } else {
        entry->set("%d", *value);
    }
}

/** Reads a whole number from the text of `entry` or writes it there; without a text it is `defaultValue`. */
void ParamArchive::exchangeText(fs::ArchiveProperties::Value* entry, s32* value, s32 defaultValue) {
    if (m_IsReading) {
        const char* text = entry->m_Text.get();
        if (text == nullptr) {
            *value = defaultValue;
        } else {
            sscanf(text, "%d", value);
        }
    } else {
        entry->set("%d", *value);
    }
}

/** Reads a colour from the text of `entry` or writes it there; without a text the value is `defaultValue`. */
void ParamArchive::exchangeText(fs::ArchiveProperties::Value* entry, nn::util::Vector4fType* value,
                                nn::util::Vector4fType defaultValue) {
    if (m_IsReading) {
        const char* text = entry->m_Text.get();
        if (text == nullptr) {
            *value = defaultValue;
        } else {
            f32 x, y, z, w;
            sscanf(text, "%f,%f,%f,%f", &x, &y, &z, &w);
            float32x4_t read = vdupq_n_f32(0.0f);
            read = vsetq_lane_f32(x, read, 0);
            read = vsetq_lane_f32(y, read, 1);
            read = vsetq_lane_f32(z, read, 2);
            read = vsetq_lane_f32(w, read, 3);
            value->_v = read;
        }
    } else {
        entry->set("%f,%f,%f,%f", vgetq_lane_f32(value->_v, 0), vgetq_lane_f32(value->_v, 1),
                   vgetq_lane_f32(value->_v, 2), vgetq_lane_f32(value->_v, 3));
    }
}

/** Reads the number `name` of the present property, or writes it; `defaultValue` when it is not there. */
void ParamArchive::exchange(const char* name, f32* value, f32 defaultValue) {
    fs::ArchiveProperties::Property* property = m_Property;
    if (property != nullptr) {
        if (m_IsReading) {
            fs::ArchiveProperties::Value* entry = property->get(name, true, true);
            if (entry != nullptr) {
                exchangeText(entry, value, defaultValue);
            } else {
                *value = defaultValue;
            }
        } else {
            exchangeText(property->get(name, true, false), value, defaultValue);
        }
        return;
    }
    ParamTable* table = m_Table;
    if (table == nullptr) {
        return;
    }
    if (m_IsReading) {
        ParamTable::Entry* tableEntry = table->find(table->getHash(name));
        *value = tableEntry != nullptr ? tableEntry->m_Value : defaultValue;
    } else {
        f32 written = *value;
        u32 hash = table->getHash(name);
        ParamTable::Entry* tableEntry = table->find(hash);
        if (tableEntry != nullptr) {
            tableEntry->m_Value = written;
        } else if (table->m_Count < ParamTable::ENTRY_COUNT) {
            table->m_Entries[table->m_Count].m_Hash = hash;
            table->m_Entries[table->m_Count].m_Value = written;
            table->m_Count++;
        }
    }
}

/** Reads the vector `name` of the present property, or writes it; `defaultValue` when it is not there. */
void ParamArchive::exchange(const char* name, nn::util::Vector3fType* value, nn::util::Vector3fType defaultValue) {
    fs::ArchiveProperties::Property* property = m_Property;
    if (property != nullptr) {
        if (m_IsReading) {
            fs::ArchiveProperties::Value* entry = property->get(name, true, true);
            if (entry != nullptr) {
                exchangeText(entry, value, defaultValue);
            } else {
                *value = defaultValue;
            }
        } else {
            exchangeText(property->get(name, true, false), value, defaultValue);
        }
        return;
    }
    ParamTable* table = m_Table;
    if (table == nullptr) {
        return;
    }
    if (m_IsReading) {
        ParamTable::Vector3Entry* tableEntry = table->findVector3(table->getHash(name));
        if (tableEntry != nullptr) {
            nn::util::VectorLoad(value, tableEntry->m_Value);
        } else {
            *value = defaultValue;
        }
    } else {
        nn::util::Float3 written;
        nn::util::VectorStore(&written, *value);
        u32 hash = table->getHash(name);
        ParamTable::Vector3Entry* tableEntry = table->findVector3(hash);
        if (tableEntry != nullptr) {
            tableEntry->m_Value = written;
        } else if (table->m_Vector3Count < ParamTable::VECTOR3_ENTRY_COUNT) {
            table->m_Vector3Entries[table->m_Vector3Count].m_Hash = hash;
            table->m_Vector3Entries[table->m_Vector3Count].m_Value = written;
            table->m_Vector3Count++;
        }
    }
}

/** Reads the switch `name` of the present property, or writes it; `defaultValue` when it is not there. */
void ParamArchive::exchange(const char* name, bool* value, bool defaultValue) {
    fs::ArchiveProperties::Property* property = m_Property;
    if (property != nullptr) {
        if (m_IsReading) {
            fs::ArchiveProperties::Value* entry = property->get(name, true, true);
            if (entry != nullptr) {
                exchangeText(entry, value, defaultValue);
            } else {
                *value = defaultValue;
            }
        } else {
            exchangeText(property->get(name, true, false), value, defaultValue);
        }
        return;
    }
    ParamTable* table = m_Table;
    if (table == nullptr) {
        return;
    }
    if (m_IsReading) {
        ParamTable::Entry* tableEntry = table->find(table->getHash(name));
        *value = tableEntry != nullptr ? tableEntry->m_Value != 0.0f : defaultValue;
    } else {
        f32 written = *value;
        u32 hash = table->getHash(name);
        ParamTable::Entry* tableEntry = table->find(hash);
        if (tableEntry != nullptr) {
            tableEntry->m_Value = written;
        } else if (table->m_Count < ParamTable::ENTRY_COUNT) {
            table->m_Entries[table->m_Count].m_Hash = hash;
            table->m_Entries[table->m_Count].m_Value = written;
            table->m_Count++;
        }
    }
}

/** Reads the whole number `name` of the present property, or writes it; `defaultValue` when it is not there. */
void ParamArchive::exchange(const char* name, s32* value, s32 defaultValue) {
    fs::ArchiveProperties::Property* property = m_Property;
    if (property != nullptr) {
        if (m_IsReading) {
            fs::ArchiveProperties::Value* entry = property->get(name, true, true);
            if (entry != nullptr) {
                exchangeText(entry, value, defaultValue);
            } else {
                *value = defaultValue;
            }
        } else {
            exchangeText(property->get(name, true, false), value, defaultValue);
        }
        return;
    }
    ParamTable* table = m_Table;
    if (table == nullptr) {
        return;
    }
    if (m_IsReading) {
        ParamTable::Entry* tableEntry = table->find(table->getHash(name));
        *value = tableEntry != nullptr ? static_cast<s32>(tableEntry->m_Value) : defaultValue;
    } else {
        f32 written = static_cast<f32>(*value);
        u32 hash = table->getHash(name);
        ParamTable::Entry* tableEntry = table->find(hash);
        if (tableEntry != nullptr) {
            tableEntry->m_Value = written;
        } else if (table->m_Count < ParamTable::ENTRY_COUNT) {
            table->m_Entries[table->m_Count].m_Hash = hash;
            table->m_Entries[table->m_Count].m_Value = written;
            table->m_Count++;
        }
    }
}

/** Reads the colour `name` of the present property, or writes it; `defaultValue` when it is not there. */
void ParamArchive::exchange(const char* name, nn::util::Vector4fType* value, nn::util::Vector4fType defaultValue) {
    fs::ArchiveProperties::Property* property = m_Property;
    if (property != nullptr) {
        if (m_IsReading) {
            fs::ArchiveProperties::Value* entry = property->get(name, true, true);
            if (entry != nullptr) {
                exchangeText(entry, value, defaultValue);
            } else {
                *value = defaultValue;
            }
        } else {
            exchangeText(property->get(name, true, false), value, defaultValue);
        }
        return;
    }
    ParamTable* table = m_Table;
    if (table == nullptr) {
        return;
    }
    if (m_IsReading) {
        ParamTable::Vector4Entry* tableEntry = table->findVector4(table->getHash(name));
        if (tableEntry != nullptr) {
            nn::util::VectorLoad(value, tableEntry->m_Value);
        } else {
            *value = defaultValue;
        }
    } else {
        nn::util::Vector4fType written = *value;
        u32 hash = table->getHash(name);
        ParamTable::Vector4Entry* tableEntry = table->findVector4(hash);
        if (tableEntry != nullptr) {
            nn::util::VectorStore(&tableEntry->m_Value, written);
        } else if (table->m_Vector4Count < ParamTable::VECTOR4_ENTRY_COUNT) {
            table->m_Vector4Entries[table->m_Vector4Count].m_Hash = hash;
            nn::util::VectorStore(&table->m_Vector4Entries[table->m_Vector4Count].m_Value, written);
            table->m_Vector4Count++;
        }
    }
}

namespace {

/**
 * The flags of the elements of depth-writing translucent shapes: the depth-only one, then the shape's own.
 */
const u32 DEPTH_WRITE_FLAGS = Shape::SPECIAL_MASK_DEPTH_WRITE_PASS | Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT;

/**
 * Whether the scenes draw elements of this render category themselves; the others are left to the render
 * objects that pick them.
 */
bool IsDrawnWithScene(s32 category) {
    switch (category) {
    case RENDER_CATEGORY_DEFAULT:
    case RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER:
    case RENDER_CATEGORY_PERA_PARTICLE_NEAR_EQUAL:
    case RENDER_CATEGORY_MONITOR:
    case RENDER_CATEGORY_ANISO_COATING:
    case RENDER_CATEGORY_SPARKLY_COATING:
    case RENDER_CATEGORY_HIGHLIGHT_COATING:
    case RENDER_CATEGORY_UNUSED_20:
    case RENDER_CATEGORY_UNUSED_21:
    case RENDER_CATEGORY_UNUSED_27:
    case RENDER_CATEGORY_INSIDE_SHADOW:
    case RENDER_CATEGORY_UNUSED_36:
    case RENDER_CATEGORY_AFTER_UI:
    case RENDER_CATEGORY_AURORA_COATING:
    case RENDER_CATEGORY_UNUSED_42:
        return true;
    default:
        return false;
    }
}

/** By blend rank, then the opaque elements nearest first and the others farthest first. */
bool CompareByRank(const element::Element* a, const element::Element* b) {
    u32 rankA = a->getBlendRank();
    u32 rankB = b->getBlendRank();
    if (rankA < rankB) {
        return true;
    }
    if (rankA > rankB) {
        return false;
    }
    if (rankA == 0) {
        return a->m_Depth < b->m_Depth;
    }
    return a->m_Depth > b->m_Depth;
}

/** The GPU address of the buffer `buffer` wrote last. */
nn::gfx::GpuAddress GetGpuAddress(const UniformBuffer& buffer) {
    nn::gfx::GpuAddress address;
    buffer.getGpuAddress(&address);
    return address;
}

/** Has `manager` measure depths by `camera`'s view and projection matrices, or by the distance from its eye. */
void SetElementView(element::Manager* manager, const Camera* camera, bool usesMatrices) {
    if (usesMatrices) {
        manager->m_ViewMode = element::Manager::VIEW_MODE_MATRIX;
        if (camera != nullptr) {
            nn::util::MatrixRowMajor4x4fType viewProj;
            viewProj._m = nn::util::neon::MatrixMultiply4x3(camera->m_ViewMtx._m, camera->m_ProjMtx._m);
            nn::util::MatrixStore(&manager->m_ViewProjMtx, viewProj);
        }
    } else {
        const auto* view = camera->m_View;
        manager->m_ViewMode = element::Manager::VIEW_MODE_EYE;
        manager->m_Eye = view->m_Eye;
    }
}

/** Whether `model` gets its calcWorld: hidden ones don't when `skipsHidden` (UPDATE_SKIPS_HIDDEN) is set. */
bool IsWorldCalculated(const ModelObj* model, bool skipsHidden) {
    return !skipsHidden || (model->m_HideFlags & RenderObj::HIDE_MASK) == 0;
}

}  // namespace

SceneObj::SceneObj(Manager& manager, u32 flags) : RenderObj(manager), m_Renderer(m_Manager->m_Renderer) {
    _setup(flags);
}

SceneObj::~SceneObj() {}

/**
 * Makes the empty scene: reserves the model lists, creates the element list and both element managers and
 * sets the default level-of-detail distances and texture filter levels. With bit 0 of `flags` the element
 * managers draw on threads of their own.
 */
void SceneObj::_setup(u32 flags) {
    m_UpdateMode = UPDATE_MODE_EXCLUSIVE_TASK;
    m_Models.reserve(0x400);
    m_UpdateObjs.reserve(0x400);
    m_Elements.reset(new element::List);
    element::Manager::InitArg arg;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 10000;
    arg.m_Name = nullptr;
    arg.m_IsParallel = (flags & 1) != 0;
    m_ElementManager.reset(new element::Manager(arg));
    m_SubElementManager.reset(new element::Manager(arg));
    m_LodStarts.push_back(100.0f);
    m_LodStarts.push_back(160.0f);
    m_LodStarts.push_back(200.0f);
    for (s32 i = 0; i < ANISO_KINDS; i++) {
        m_AnisoLevels[0][i] = 1;
    }
    for (s32 i = 0; i < ANISO_KINDS; i++) {
        m_AnisoLevels[1][i] = 2;
    }
    for (s32 i = 0; i < ANISO_KINDS; i++) {
        m_AnisoLevels[2][i] = 4;
    }
}

/** Deletes the scene's objects and models, then has the manager delete the scene. */
bool SceneObj::destroy() {
    while (!m_UpdateObjs.empty()) {
        UpdateObj* obj = m_UpdateObjs.back();
        // FAKE: a local functor called in place: written directly in the loop, the erase is compiled in
        // another order.
        struct EraseObj {
            SceneObj* self;
            UpdateObj*& obj;
            void operator()() const {
                SceneObj* scene = self;
                scene->m_UpdateObjs.erase(std::remove(scene->m_UpdateObjs.begin(), scene->m_UpdateObjs.end(), obj),
                                          scene->m_UpdateObjs.end());
            }
        };
        EraseObj{this, obj}();
        delete obj;
    }
    while (!m_Models.empty()) {
        removeModel(m_Models.back());
    }
    m_Manager->delayDelete(this);
    return false;
}

/** Takes `model` out of the scene and queues it for deletion. */
void SceneObj::removeModel(ModelObj* model) {
    // FAKE: a functor rather than a lambda: the compiler numbers the lambdas of a file, and the ones below
    // have to keep the original's numbers.
    struct IsModel {
        ModelObj* model;
        bool operator()(ModelObj* m) const { return m == model; }
    };
    m_Models.erase(std::remove_if(m_Models.begin(), m_Models.end(), IsModel{model}), m_Models.end());
    m_Manager->delayDelete(model);
}

namespace {

/**
 * Runs `function` for the scene's update objects on the worker pool: WorkerPool::run, with WorkerPool::start
 * written out.
 */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline void RunUpdate(const std::vector<UpdateObj*>&, const WorkerFunction& function) {
    std::atomic<int> counter(0);
    std::atomic<int>* shared = &counter;
    WorkerPool* pool = g_WorkerPool;
    size_t count = pool->m_Workers.size();
    if (count != 0) {
        for (size_t i = 0; i < count; i++) {
            Worker* worker = pool->m_Workers[i].get();
            worker->m_Idle.wait();
            worker->m_Function = &function;
            worker->m_Counter = &counter;
            worker->m_Idle.clear();
            worker->m_Start.signal();
        }
    } else {
        // FAKE: FAKE_VALUE has no effect on the value; it keeps the case of a pool without workers apart from
        // the others.
        FAKE_VALUE(shared);
    }
    function(shared);
    g_WorkerPool->waitIdle();
}

/** Runs `function` for the scene's models on the worker pool. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline void RunUpdate(const std::vector<ModelObj*>&, const WorkerFunction& function) {
    WorkerPool::run(function);
}

/** Runs `function` on the worker pool with a counter that the caller owns. */
__attribute__((always_inline)) inline void RunWithCounter(const WorkerFunction& function, std::atomic<int>& counter) {
    std::atomic_init(&counter, 0);
    g_WorkerPool->start(&function, &counter);
    function(&counter);
    g_WorkerPool->waitIdle();
}

}  // namespace

/**
 * Updates the update objects, then the models and their world matrices, and gives the element managers the
 * camera's view. The work runs on the worker pool when the manager's update flags ask for it and `serial` is
 * clear.
 */
void SceneObj::_update(bool serial) {
    bool usesShared;
    element::Manager* sub;
    // FAKE: the scope ends between the two managers' views to give the counter a place on the stack of its
    // own.
    {
        std::atomic<int> worldCounter;
        u64 flags = m_Manager->m_UpdateFlags;
        // FAKE: the branch weight only decides the order of the code.
        bool parallelWorldBit = false;
        bool parallelBit = false;
        if (__builtin_expect(!serial, 0)) {
            parallelBit = (flags & UPDATE_PARALLEL_CALC) != 0;
            parallelWorldBit = (flags & UPDATE_PARALLEL_CALC_WORLD) != 0;
        }
        bool parallel = false;
        bool parallelWorld = false;
        // The branch hint, which the original may have too, only decides the order of the code.
        if (__builtin_expect((flags & UPDATE_AS_TASKS) == 0, 0)) {
            parallel = parallelBit;
            parallelWorld = parallelWorldBit;
        }
        // FAKE: no effect on the value; it keeps the tests of `parallelWorld` from being merged.
        FAKE_VALUE(parallelWorld);
        auto update = [](auto& objs, bool inParallel) {
            if (objs.empty()) {
                return;
            }
            if (!inParallel) {
                for (auto* obj : objs) {
                    obj->calc();
                }
                return;
            }
            RunUpdate(objs, [&objs](std::atomic<int>* counter) {
                s32 next = (*counter)++;
                s32 index = 0;
                for (auto* obj : objs) {
                    if (index == next) {
                        obj->calc();
                        next = (*counter)++;
                    }
                    index++;
                }
            });
        };
        update(m_UpdateObjs, parallel);
        update(m_Models, parallel);
        // FAKE: the branch weight only decides the order of the code.
        if (__builtin_expect_with_probability(parallelWorld, 1, 0.55)) {
            if (!m_Models.empty()) {
                RunWithCounter([this](std::atomic<int>* counter) {
                    s32 next = (*counter)++;
                    s32 index = 0;
                    for (auto it = m_Models.begin(), end = m_Models.end(); it != end; ++it) {
                        if (index == next) {
                            if (!(m_Manager->m_UpdateFlags & UPDATE_SKIPS_HIDDEN) ||
                                ((*it)->m_HideFlags & RenderObj::HIDE_MASK) == 0) {
                                (*it)->calcWorld();
                            }
                            next = (*counter)++;
                        }
                        index++;
                    }
                },
                               worldCounter);
            }
        } else {
            for (auto it = m_Models.begin(), end = m_Models.end(); it != end; ++it) {
                if (!(m_Manager->m_UpdateFlags & UPDATE_SKIPS_HIDDEN) ||
                    ((*it)->m_HideFlags & RenderObj::HIDE_MASK) == 0) {
                    (*it)->calcWorld();
                }
            }
        }
        usesShared = m_UsesSharedTarget;
        SetElementView(m_ElementManager.get(), m_Camera, usesShared);
        sub = m_SubElementManager.get();
    }
    if (sub != nullptr) {
        SetElementView(sub, m_Camera, usesShared);
    }
}

/** Updates the scene's objects and models at once, or leaves that to the update tasks. */
void SceneObj::calc() {
    if (!m_UsesUpdateTasks) {
        if (!m_UpdateObjs.empty() || !m_Models.empty()) {
            _update(false);
            return;
        }
        bool shared = m_UsesSharedTarget;
        SetElementView(m_ElementManager.get(), m_Camera, shared);
        if (m_SubElementManager != nullptr) {
            SetElementView(m_SubElementManager.get(), m_Camera, shared);
        }
        return;
    }
    // The update ran as tasks (makeUpdateTask): only the view is left to set.
    bool shared = m_UsesSharedTarget;
    SetElementView(m_ElementManager.get(), m_Camera, shared);
    if (m_SubElementManager != nullptr) {
        SetElementView(m_SubElementManager.get(), m_Camera, shared);
    }
    m_UsesUpdateTasks = false;
}

/** Queues the update of the scene's objects and models as a task of the graphics workers. */
void SceneObj::makeUpdateTask() {
    m_UsesUpdateTasks = false;
    m_TaskCount = 0;
    if (m_UpdateMode == UPDATE_MODE_NONE) {
        return;
    }
    if (!m_UpdateObjs.empty()) {
        m_TaskCount = 1;
        m_Tasks[0].setParallel([this](std::atomic<int>& counter) {
            for (s32 i = counter++; static_cast<size_t>(i) < m_UpdateObjs.size(); i = counter++) {
                m_UpdateObjs[i]->calc();
            }
        });
    }
    if (!m_Models.empty()) {
        m_Tasks[m_TaskCount++].setParallel([this](std::atomic<int>& counter) {
            for (s32 i = counter++; static_cast<size_t>(i) < m_Models.size(); i = counter++) {
                m_Models[i]->calc();
            }
        });
        bool skipsHidden = (m_Manager->m_UpdateFlags & UPDATE_SKIPS_HIDDEN) != 0;
        m_Tasks[m_TaskCount++].setParallel([this, skipsHidden](std::atomic<int>& counter) {
            for (s32 i = counter++; static_cast<size_t>(i) < m_Models.size(); i = counter++) {
                ModelObj* model = m_Models[i];
                if (IsWorldCalculated(model, skipsHidden)) {
                    model->calcWorld();
                }
            }
        });
    }
    m_UsesUpdateTasks = true;
    startTasks();
}

/** Waits until the update tasks are done. */
void SceneObj::waitUpdateTask() {
    if (!m_UsesUpdateTasks) {
        return;
    }
    for (s32 i = 0; i < m_TaskCount; i++) {
        if (!m_Tasks[i].tryWait()) {
            for (s32 j = 0; j < m_TaskCount; j++) {
                m_Tasks[j].wait();
            }
            return;
        }
    }
}

/** Draws the whole scene in the caller's thread, into `buffer`. */
void SceneObj::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

/**
 * Hands the camera's view to the renderer and collects the draw elements of the scene's models, or of the
 * model scene's when this scene collects them itself.
 */
void SceneObj::prepareDraw() {
    if (m_ModelScene == nullptr) {
        setRendererView();
        CollectModels(m_Models, m_ElementManager.get(), m_Pass, true);
    } else if (m_CollectsModelScene) {
        setRendererView();
        SceneObj* scene = m_ModelScene;
        scene->waitUpdateTask();
        CollectModels(scene->m_Models, m_ElementManager.get(), m_Pass, true);
    }
}

/** Does nothing; the derived scenes override it. */
void SceneObj::drawPost(CommandBuffer& buffer) {}

/**
 * Picks the elements of the scene's collect types from `manager` into m_Elements and returns their count: in
 * the unsorted pass all of them, farthest first, else those of the categories the scenes draw, by blend rank,
 * priority and depth (the opaque nearest first, the others farthest first).
 */
s32 SceneObj::_pickupCore(const element::Manager* manager) {
    element::List* list = m_Elements.get();
    if (m_Pass == COLLECT_TYPE_UNSORTED) {
        return manager->pickup(list, element::MakeFilter([this](const element::Element* e) {
                                   return (m_CollectMask & e->m_CollectType) != 0;
                               }));
    }
    return manager->pickup(list, element::MakeFilter([this](const element::Element* e) {
                               return (e->m_CollectType & m_CollectMask) != 0 && IsDrawnWithScene(e->m_RenderCategory);
                           }),
                           element::MakeCompare([](const element::Element* a, const element::Element* b) {
                               u32 rankA = a->getBlendRank();
                               u32 rankB = b->getBlendRank();
                               if (rankA < rankB) {
                                   return true;
                               }
                               if (rankA > rankB) {
                                   return false;
                               }
                               if (a->m_Priority < b->m_Priority) {
                                   return true;
                               }
                               if (a->m_Priority > b->m_Priority) {
                                   return false;
                               }
                               if (rankA == 0) {
                                   return a->m_Depth < b->m_Depth;
                               }
                               return a->m_Depth > b->m_Depth;
                           }));
}

/** Adds `model` to the models the scene updates and draws. */
void SceneObj::addModel(ModelObj* model) {
    m_Models.push_back(model);
}

/** Adds an object that the scene updates before its models and deletes with itself. */
void SceneObj::addUpdateObj(UpdateObj* obj) {
    m_UpdateObjs.push_back(obj);
}

/** The width the scene is drawn at: the custom one, or the manager's screen width. */
f32 SceneObj::getWidth() const {
    if (m_HasCustomSize) {
        return m_CustomWidth;
    }
    return m_Manager->getScreenWidth();
}

/** The height the scene is drawn at: the custom one, or the manager's screen height. */
f32 SceneObj::getHeight() const {
    if (m_HasCustomSize) {
        return m_CustomHeight;
    }
    return m_Manager->getScreenHeight();
}

/**
 * Exchanges the distances of the levels of detail and the texture filter levels with `archive`, under the
 * scene's name. Nothing for a scene that draws into the shared buffers or another scene's models, unless it
 * has parameters of its own.
 */
void SceneObj::exchangeParams(ParamArchive& archive) {
    if ((m_UsesSharedTarget || m_ModelScene != nullptr) && !m_HasOwnParams) {
        return;
    }
    // FAKE: two local lambdas that the function calls at once: they keep the numbers of the file's later
    // lambdas.
    auto resetLods = [this]() {
        m_LodStarts[0] = 100.0f;
        m_LodStarts[1] = 160.0f;
        m_LodStarts[2] = 200.0f;
    };
    auto exchangeLods = [this, &archive]() {
        archive.exchange("start_lod1", &m_LodStarts[0], m_LodStarts[0]);
        archive.exchange("start_lod2", &m_LodStarts[1], m_LodStarts[1]);
        archive.exchange("start_lod3", &m_LodStarts[2], m_LodStarts[2]);
    };
    if (archive.m_IsReading) {
        resetLods();
    }
    archive.pushPrefix(m_Name);
    exchangeLods();
    archive.exchange("useAnisoSetting", &m_UsesAnisoSetting, m_UsesAnisoSetting);
    if (m_UsesAnisoSetting) {
        // The texture kinds the filtering level is set for, at each of the three settings.
        static const char* const KIND_NAMES[ANISO_EXCHANGED_KINDS] = {"albedo", "detail", "normal",
                                                                      "multi", "multi2", "pattern"};
        for (s32 kind = 0; kind < ANISO_EXCHANGED_KINDS; kind++) {
            std::string kindName = KIND_NAMES[kind];
            archive.exchange((std::string("anisotropic_low_") + kindName).c_str(), &m_AnisoLevels[0][kind],
                             m_AnisoLevels[0][kind]);
            archive.exchange((std::string("anisotropic_middle_") + kindName).c_str(), &m_AnisoLevels[1][kind],
                             m_AnisoLevels[1][kind]);
            archive.exchange((std::string("anisotropic_high_") + kindName).c_str(), &m_AnisoLevels[2][kind],
                             m_AnisoLevels[2][kind]);
        }
    }
    archive.popPrefix();
}

/** Picks the opaque elements the scenes draw, nearest first. */
s32 SceneObjForwardOpaque::_pickupCore(const element::Manager* manager) {
    return manager->pickup(m_Elements.get(), element::MakeFilter([this](const element::Element* e) {
                               return (e->m_CollectType & m_CollectMask) != 0 &&
                                      IsDrawnWithScene(e->m_RenderCategory) &&
                                      e->m_BlendType == element::BLEND_TYPE_OPAQUE;
                           }),
                           element::MakeCompare([](const element::Element* a, const element::Element* b) {
                               return a->m_Depth < b->m_Depth;
                           }));
}

SceneObjForwardDefault::SceneObjForwardDefault(Manager& manager) : SceneObj(manager) {
    util::InitializeDepthStencilState(&m_DepthStencil, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetStencilTestEnabled(false);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        front.SetStencilRef(0);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        back.SetStencilRef(0);
    });
}

SceneObjForwardDefault::~SceneObjForwardDefault() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_DepthStencil.Finalize(device);
}

/**
 * Picks the blended elements of the early pass, or those outside it, by blend rank and sort order, then
 * farthest first. Within a model the elements of depth-writing translucent shapes come first, their
 * depth-only element before the shape's own.
 */
s32 SceneObjForwardDefault::_pickupCore(const element::Manager* manager) {
    u32 earlyPass = m_PicksEarlyPass ? Shape::SPECIAL_MASK_EARLY_PASS : 0;
    return manager->pickup(
        m_Elements.get(), element::MakeFilter([this, earlyPass](const element::Element* e) {
            return (e->m_CollectType & m_CollectMask) != 0 && IsDrawnWithScene(e->m_RenderCategory) &&
                   e->m_BlendType != element::BLEND_TYPE_OPAQUE &&
                   (e->m_Flags & Shape::SPECIAL_MASK_EARLY_PASS) == earlyPass;
        }),
        element::MakeCompare([](const element::Element* a, const element::Element* b) {
            u32 rankA = a->getBlendRank();
            u32 rankB = b->getBlendRank();
            if (rankA < rankB) {
                return true;
            }
            if (rankA > rankB) {
                return false;
            }
            if (a->m_SortOrder > b->m_SortOrder) {
                return true;
            }
            if (a->m_SortOrder < b->m_SortOrder) {
                return false;
            }
            if ((a->m_Flags & DEPTH_WRITE_FLAGS) != 0 || (b->m_Flags & DEPTH_WRITE_FLAGS) != 0) {
                Shape* shapeA = a->m_Owner.get<Shape>();
                Shape* shapeB = b->m_Owner.get<Shape>();
                if (shapeA != nullptr && shapeB != nullptr && shapeA->m_Model == shapeB->m_Model) {
                    u32 orderA = ((a->m_Flags & Shape::SPECIAL_MASK_DEPTH_WRITE_PASS) ? 100 : 0) |
                                 ((a->m_Flags & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) ? 10 : 0);
                    u32 orderB = ((b->m_Flags & Shape::SPECIAL_MASK_DEPTH_WRITE_PASS) ? 100 : 0) |
                                 ((b->m_Flags & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) ? 10 : 0);
                    if (orderA > orderB) {
                        return true;
                    }
                    if (orderA < orderB) {
                        return false;
                    }
                }
            }
            return a->m_Depth > b->m_Depth;
        }));
}

/**
 * Draws the scene, then the elements of _postDraw when they are enabled. When a model of the model scene has
 * a DepthWriteTranslucentComponent (key 0x37), the depth is first copied to "full_d24s8" and the scene draws
 * with the copy, so that the shapes' own depth stays out of the real buffer.
 */
void SceneObjForwardDefault::draw(CommandBuffer& buffer) {
    bool drewWithDepthCopy = false;
    if (m_DrawsScene) {
        if (m_ModelScene != nullptr) {
            auto* firstScene = m_ModelScene;
            auto modelIt = (firstScene->waitUpdateTask(), firstScene->m_Models.begin());
            auto* endScene = m_ModelScene;
            auto modelEnd = (endScene->waitUpdateTask(), endScene->m_Models.end());
            for (; modelIt != modelEnd; ++modelIt) {
                ModelObj* model = *modelIt;
                auto compIt = model->m_Components.find(static_cast<u16>(DepthWriteTranslucentComponent::KIND));
                if (compIt == model->m_Components.end() || compIt->second == nullptr) {
                    continue;
                }
                DepthBuffer* copy = m_Manager->findDepthBuffer("full_d24s8");
                nn::gfx::TextureSubresource dstSubresource;
                dstSubresource.SetDefault();
                nn::gfx::TextureCopyRegion region;
                region.SetDefault();
                region.SetWidth(copy->m_Info->GetWidth());
                region.SetHeight(copy->m_Info->GetHeight());
                DepthBuffer* source = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer();
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
                buffer.current().CopyImage(copy->m_Texture.get(), dstSubresource, 0, 0, 0, source->m_Texture.get(),
                                           region);
                DepthBuffer* previous = m_DepthBuffer;
                m_DepthBuffer = copy;
                drawMain(buffer, -1);
                drawPost(buffer);
                m_DepthBuffer = previous;
                drewWithDepthCopy = true;
                break;
            }
        }
        if (!drewWithDepthCopy) {
            // No model wants the depth copy; the lookup has no effect.
            m_Manager->findDepthBuffer("full_d24s8");
        }
    }
    if (!drewWithDepthCopy) {
        drawMain(buffer, -1);
        drawPost(buffer);
    }
    if (m_EnablesPostDraw) {
        _postDraw(buffer, -1);
    }
}

/**
 * Draws the translucent elements of RENDER_CATEGORY_OTHERS_NO_DRAW over the finished scene, in _pickupCore's
 * order. m_DepthStencil makes them write their depth.
 */
void SceneObjForwardDefault::_postDraw(CommandBuffer& buffer, int taskIndex) {
    setDepthTarget(buffer);
    m_Manager->setScreenViewport(buffer);
    // The scene whose elements are drawn: the model scene, or this one.
    SceneObj* scene = m_ModelScene;
    if (scene == nullptr || m_CollectsModelScene) {
        scene = this;
    }
    element::List list;
    scene->m_ElementManager->pickup(
        &list, element::MakeFilter([this](const element::Element* e) {
            return (e->m_CollectType & m_CollectMask) != 0 && e->m_BlendType == element::BLEND_TYPE_TRANSLUCENT &&
                   e->m_RenderCategory == RENDER_CATEGORY_OTHERS_NO_DRAW;
        }),
        element::MakeCompare([](const element::Element* a, const element::Element* b) {
            u32 rankA = a->getBlendRank();
            u32 rankB = b->getBlendRank();
            if (rankA < rankB) {
                return true;
            }
            if (rankA > rankB) {
                return false;
            }
            if (a->m_SortOrder > b->m_SortOrder) {
                return true;
            }
            if (a->m_SortOrder < b->m_SortOrder) {
                return false;
            }
            if ((a->m_Flags & DEPTH_WRITE_FLAGS) != 0 || (b->m_Flags & DEPTH_WRITE_FLAGS) != 0) {
                Shape* shapeA = a->m_Owner.get<Shape>();
                Shape* shapeB = b->m_Owner.get<Shape>();
                if (shapeA != nullptr && shapeB != nullptr && shapeA->m_Model == shapeB->m_Model) {
                    u32 orderA = ((a->m_Flags & Shape::SPECIAL_MASK_DEPTH_WRITE_PASS) ? 100 : 0) |
                                 ((a->m_Flags & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) ? 10 : 0);
                    u32 orderB = ((b->m_Flags & Shape::SPECIAL_MASK_DEPTH_WRITE_PASS) ? 100 : 0) |
                                 ((b->m_Flags & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) ? 10 : 0);
                    if (orderA > orderB) {
                        return true;
                    }
                    if (orderA < orderB) {
                        return false;
                    }
                }
            }
            return a->m_Depth > b->m_Depth;
        }));
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    m_Renderer->clearDrawCache();
    list.setDrawStep(m_DrawStep);
    if (m_ModelScene == nullptr && (m_Manager->m_UpdateFlags & UPDATE_PARALLEL_ELEMENTS) != 0) {
        // The element manager draws the list on its worker threads.
        element::Manager* owner = const_cast<element::Manager*>(list.m_Manager);
        const element::List* previous = owner->m_List;
        owner->m_List = &list;
        owner->drawPickedParallel(buffer, 0, MODEL_SHADER_AUTO);
        owner->m_List = previous;
    } else {
        list.draw(buffer, std::max(taskIndex, 0), element::KEEP_DEPTH_STENCIL, MODEL_SHADER_AUTO);
    }
}

SceneObjAfterPP::SceneObjAfterPP(Manager& manager) : SceneObj(manager) {
    for (s32 i = 0; i < CONSTANT_COUNT; i++) {
        m_Constants[i] = nn::util::Vector3f::ConstantZero;
    }
    m_Uniform.initialize(m_Manager->m_BufferMemory, sizeof(m_Constants));
    auto fill = [this]() {
        for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
            std::memset(m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map(), 0, m_Uniform.m_Size);
            m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Unmap();
            m_Uniform.m_Current ^= 1;
        }
    };
    fill();
    m_IsReady = true;
}

SceneObjAfterPP::~SceneObjAfterPP() {
    m_Uniform.finalize();
}

/**
 * Draws the elements _pickupCore picks into the scene's frame buffer (or the shared one). When the scene asks
 * for it (drawsDepthFirst) their depth is drawn first, then the colours. The forward scenes and those
 * after the post effects get the light lists (EVENT_BIND_TILE_LIGHTS) and the extra material table first.
 */
bool SceneObj::drawMain(CommandBuffer& buffer, int taskIndex) {
    // The elements are drawn as one list, rather than by the element manager's tasks.
    bool drawsList = true;
    if (m_ModelScene == nullptr) {
        bool assigned = taskIndex >= 0;
        drawsList = (m_Manager->m_UpdateFlags & UPDATE_PARALLEL_ELEMENTS) == 0 || assigned;
    }
    Renderer* renderer = m_Renderer;
    if (drawsDepthFirst()) {
        // FAKE: FAKE_BARRIER has no effect; it keeps the tests of drawsDepthFirst from being merged with the
        // flag.
        FAKE_BARRIER();
        drawsList = true;
    }
    if ((m_CollectMask & (element::COLLECT_LAYER | element::COLLECT_AFTER_PP)) != 0) {
        {
            SceneDrawEvent event = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, 0, &buffer};
            renderer->sendEvent(Renderer::EVENT_BIND_TILE_LIGHTS, &event);
        }
        ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
        nn::gfx::GpuAddress address;
        materials->m_Buffer.getGpuAddress(&address);
        s32 current = buffer.m_Current;
        size_t size = materials->getSize();
        buffer.m_Buffers[current].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
    }
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    Manager* gfxManager = m_Manager;
    if (m_UsesSharedTarget && !m_DrawsAlone) {
        {
            std::shared_ptr<FrameBuffer> frameBuffer = gfxManager->m_SceneFrameBuffer;
            frameBuffer->setRenderTargets(buffer);
        }
        m_Manager->setSceneViewport(buffer);
    } else {
        if (m_UsesSharedTarget) {
            std::shared_ptr<FrameBuffer> frameBuffer = gfxManager->m_SharedFrameBuffer;
            frameBuffer->setRenderTargets(buffer);
        } else {
            setRenderTargets(buffer);
        }
        m_Manager->setScreenViewport(buffer);
    }
    s32 variant = std::max(taskIndex, 0);
    // The scene whose elements are drawn: the model scene, or this one.
    SceneObj* scene = m_ModelScene;
    if (scene == nullptr || m_CollectsModelScene) {
        scene = this;
    }
    element::Manager* manager = scene->m_ElementManager.get();
    _pickupCore(manager);
    if (drawsDepthFirst()) {
        setDepthTarget(buffer);
        m_DrawStep = SUB_RENDER_PASS_DEPTH;
        m_Renderer->clearDrawCache();
        m_SubElementManager->setDrawStep(m_DrawStep);
        m_Elements->setDrawStep(m_DrawStep);
        if (drawsList) {
            m_Elements->draw(buffer, variant, 0, MODEL_SHADER_AUTO);
        } else {
            element::Manager* sub = m_SubElementManager.get();
            sub->m_List = m_Elements.get();
            sub->drawPickedParallel(buffer, 0, MODEL_SHADER_AUTO);
            sub->m_List = nullptr;
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        m_DrawStep = SUB_RENDER_PASS_COLOR;
        setRenderTargets(buffer);
    }
    m_Renderer->clearDrawCache();
    m_Elements->setDrawStep(m_DrawStep);
    if (!drawsList && manager->m_IsParallel) {
        element::Manager* owner = const_cast<element::Manager*>(m_Elements->m_Manager);
        const element::List* list = owner->m_List;
        owner->m_List = m_Elements.get();
        owner->drawPickedParallel(buffer, 0, MODEL_SHADER_AUTO);
        owner->m_List = list;
    } else {
        m_Elements->draw(buffer, variant, m_StateMask, MODEL_SHADER_AUTO);
    }
    if (m_DrawStep == SUB_RENDER_PASS_COLOR) {
        m_DrawStep = SUB_RENDER_PASS_ALL;
    }
    return true;
}

/** Draws the whole scene in the caller's thread, into `buffer`. */
void SceneObjAfterPP::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

/** Collects the draw elements as any scene does. */
void SceneObjAfterPP::prepareDraw() {
    SceneObj::prepareDraw();
}

/**
 * Draws the scene with the silhouette lighting calc computed: calls the draw hook, and with m_UsesSharedDepth
 * draws against the cleared "full_d24s8" depth in place of the scene's own.
 */
bool SceneObjAfterPP::drawMain(CommandBuffer& buffer, int taskIndex) {
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address = m_Uniform.gpuAddress();
    buffer.m_Buffers[current].SetConstantBuffer(10, nn::gfx::ShaderStage_Pixel, address, m_Uniform.m_Size);
    if (m_DrawHook) {
        m_DrawHook(buffer);
    }
    DepthBuffer* depthBuffer = nullptr;
    if (m_UsesSharedDepth) {
        depthBuffer = m_DepthBuffer;
        m_DepthBuffer = m_Manager->findDepthBuffer("full_d24s8");
        nn::gfx::DepthStencilView* target = &m_DepthBuffer->m_Targets[0];
        buffer.current().ClearDepthStencil(target, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }
    SceneObj::drawMain(buffer, taskIndex);
    if (m_UsesSharedDepth) {
        m_DepthBuffer = depthBuffer;
    }
    return true;
}

/** Draws nothing more. */
void SceneObjAfterPP::drawPost(CommandBuffer& buffer) {}

/**
 * Builds the two stencil states of the mask (bit 1): m_MaskWrite sets it where an element passes the depth
 * test, m_MaskClear draws only where it is clear. The draw hook sets m_MaskClear before the scene's own
 * elements.
 */
void SceneObjAfterPP2D::_setup() {
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(2);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(2);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(2);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskClear,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(2);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthTestEnabled(false);
            info.SetStencilReadMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(2);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            back.SetStencilRef(2);
        });
    m_StateMask = element::KEEP_DEPTH_STENCIL;
    const std::function<void(CommandBuffer&)> hook = [this](CommandBuffer& buffer) {
        buffer.current().SetDepthStencilState(&m_MaskClear);
    };
    m_DrawHook = hook;
}

/** Picks the scene's elements except those of RENDER_CATEGORY_AFTER_UI, which drawMain draws first. */
s32 SceneObjAfterPP2D::_pickupCore(const element::Manager* manager) {
    return manager->pickup(m_Elements.get(), element::MakeFilter([this](const element::Element* e) {
                               s32 category = e->m_RenderCategory;
                               return (m_CollectMask & e->m_CollectType) != 0 && category != RENDER_CATEGORY_AFTER_UI;
                           }));
}

/** Computes the silhouette lighting as SceneObjAfterPP does. */
void SceneObjAfterPP2D::calc() {
    SceneObjAfterPP::calc();
}

/** Draws the whole scene in the caller's thread, into `buffer`. */
void SceneObjAfterPP2D::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

/** Collects the draw elements as any scene does. */
void SceneObjAfterPP2D::prepareDraw() {
    SceneObj::prepareDraw();
}

/**
 * Marks the elements of RENDER_CATEGORY_AFTER_UI of m_SourceScene in the stencil, as seen by that scene's
 * camera, then draws this scene where they are not.
 */
bool SceneObjAfterPP2D::drawMain(CommandBuffer& buffer, int taskIndex) {
    element::List list{};
    s32 count = m_SourceScene->m_ElementManager->pickup(
        &list, element::MakeFilter([](const element::Element* e) {
            return e->m_RenderCategory == RENDER_CATEGORY_AFTER_UI;
        }),
        element::MakeCompare(
            [](const element::Element* a, const element::Element* b) { return CompareByRank(a, b); }));
    if (count > 0) {
        setDepthTarget(buffer);
        m_Manager->setScreenViewport(buffer);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        nn::gfx::GpuAddress address;
        m_SourceScene->m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
        buffer.current().SetDepthStencilState(&m_MaskWrite);
        list.draw(buffer, taskIndex, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_AUTO);
    }
    SceneObjAfterPP::drawMain(buffer, taskIndex);
    return true;
}

/** Draws nothing more. */
void SceneObjAfterPP2D::drawPost(CommandBuffer& buffer) {}

SceneObjAfterPP2D::~SceneObjAfterPP2D() {
    m_Finalizer.finalize();
}

SceneObjOrthoClipZ::SceneObjOrthoClipZ(Manager& manager) : SceneObj(manager) {
    m_ClipElements.reset(new element::List);
}

SceneObjOrthoClipZ::~SceneObjOrthoClipZ() {}

/** Updates the scene as SceneObj does, then has the elements sorted by their z alone. */
void SceneObjOrthoClipZ::calc() {
    SceneObj::calc();
    m_ElementManager->m_ViewMode = element::Manager::VIEW_MODE_ORTHOGRAPHIC;
}

/** Collects the draw elements of the models without handing the camera's view to the renderer. */
void SceneObjOrthoClipZ::prepareDraw() {
    SceneObj* scene = m_ModelScene;
    if (scene == nullptr) {
        CollectModels(m_Models, m_ElementManager.get(), m_Pass, true);
    } else if (m_CollectsModelScene) {
        scene->waitUpdateTask();
        CollectModels(scene->m_Models, m_ElementManager.get(), m_Pass, true);
    }
}

/** Picks the elements between m_ClipDepthMin and m_ClipDepthMax, smallest depth first. */
s32 SceneObjOrthoClipZ::_pickupCore(const element::Manager* manager) {
    return manager->pickup(m_Elements.get(), element::MakeFilter([this](const element::Element* e) {
                               if (e->m_Depth >= m_ClipDepthMax || e->m_Depth < m_ClipDepthMin) {
                                   return false;
                               }
                               return (e->m_CollectType & m_CollectMask) != 0;
                           }),
                           element::MakeCompare([](const element::Element* a, const element::Element* b) {
                               return a->m_Depth < b->m_Depth;
                           }));
}

/**
 * Draws the picked elements as SceneObj::drawMain does. With m_ClipsDepth the planar shadow receivers are
 * drawn into the depth first, so that they hide what lies behind them.
 */
bool SceneObjOrthoClipZ::drawMain(CommandBuffer& buffer, int taskIndex) {
    // The elements are drawn as one list, rather than by the element manager's tasks.
    bool drawsList = true;
    if (m_ModelScene == nullptr) {
        bool task = taskIndex >= 0;
        drawsList = (m_Manager->m_UpdateFlags & UPDATE_PARALLEL_ELEMENTS) == 0 || task;
    }
    if ((m_CollectMask & (element::COLLECT_LAYER | element::COLLECT_AFTER_PP)) != 0) {
        {
            SceneDrawEvent event = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {}, 0, &buffer};
            m_Renderer->sendEvent(Renderer::EVENT_BIND_TILE_LIGHTS, &event);
        }
        ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
        nn::gfx::GpuAddress address;
        materials->m_Buffer.getGpuAddress(&address);
        // buffer.current(), written out: the index is read before the size.
        s32 current = buffer.m_Current;
        size_t size = materials->getSize();
        buffer.m_Buffers[current].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
    }
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    if (!m_UsesSharedTarget) {
        setRenderTargets(buffer);
        m_Manager->setScreenViewport(buffer);
    } else {
        Manager* gm = m_Manager;
        if (m_DrawsAlone) {
            {
                std::shared_ptr<FrameBuffer> frameBuffer = gm->m_SharedFrameBuffer;
                frameBuffer->setRenderTargets(buffer);
            }
            m_Manager->setScreenViewport(buffer);
        } else {
            {
                std::shared_ptr<FrameBuffer> frameBuffer = gm->m_SceneFrameBuffer;
                frameBuffer->setRenderTargets(buffer);
            }
            m_Manager->setSceneViewport(buffer);
        }
    }
    s32 variant = std::max(taskIndex, 0);
    // The scene whose elements are drawn: the model scene, or this one.
    SceneObj* scene = m_ModelScene;
    if (scene == nullptr || m_CollectsModelScene) {
        scene = this;
    }
    element::Manager* manager = scene->m_ElementManager.get();
    _pickupCore(manager);
    if (m_ClipsDepth) {
        if (m_ModelScene == nullptr) {
            s32 count =
                manager->pickup(m_ClipElements.get(), element::MakeFilter([this](const element::Element* e) {
                                    return e->m_RenderCategory == RENDER_CATEGORY_PLANAR_SHADOW_RECEIVER &&
                                           (e->m_CollectType & m_CollectMask) != 0;
                                }),
                                element::MakeCompare([](const element::Element* a, const element::Element* b) {
                                    return a->m_Depth > b->m_Depth;
                                }));
            if (count > 0) {
                // The receivers are drawn into the depth alone; then the colours follow.
                setDepthTarget(buffer);
                m_DrawStep = SUB_RENDER_PASS_DEPTH;
                m_Renderer->clearDrawCache();
                m_ClipElements->setDrawStep(m_DrawStep);
                m_Elements->setDrawStep(m_DrawStep);
                m_ClipElements->draw(buffer, variant, 0, MODEL_SHADER_AUTO);
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
                m_DrawStep = SUB_RENDER_PASS_COLOR;
                setRenderTargets(buffer);
            }
        } else {
            // The elements are the model scene's: nothing is drawn first, only the step is set.
            s32 count =
                manager->pickup(m_ClipElements.get(), element::MakeFilter([this](const element::Element* e) {
                                    return e->m_RenderCategory == RENDER_CATEGORY_PLANAR_SHADOW_RECEIVER &&
                                           (e->m_CollectType & m_CollectMask) != 0;
                                }),
                                element::MakeCompare([](const element::Element* a, const element::Element* b) {
                                    return a->m_Depth > b->m_Depth;
                                }));
            if (count > 0) {
                m_DrawStep = SUB_RENDER_PASS_COLOR;
            }
        }
    }
    m_Renderer->clearDrawCache();
    m_Elements->setDrawStep(m_DrawStep);
    // FAKE: a local lambda that the function calls at once: it keeps the numbers of the file's later lambdas.
    auto drawPicked = [this, &buffer]() {
        element::Manager* owner = const_cast<element::Manager*>(m_Elements->m_Manager);
        const element::List* list = owner->m_List;
        owner->m_List = m_Elements.get();
        owner->drawPickedParallel(buffer, 0, MODEL_SHADER_AUTO);
        owner->m_List = list;
    };
    if (drawsList || !manager->m_IsParallel) {
        m_Elements->draw(buffer, variant, m_StateMask, MODEL_SHADER_AUTO);
    } else {
        drawPicked();
    }
    if (m_DrawStep == SUB_RENDER_PASS_COLOR) {
        m_DrawStep = SUB_RENDER_PASS_ALL;
    }
    return true;
}

/** Sets the capture parameters to their defaults and builds the stencil states. */
SceneObjOffscreen::SceneObjOffscreen(Manager& manager)
    : SceneObj(manager),
      m_CameraIndex(0),
      m_Cameras(),
      m_CaptureParamTable(new CaptureParamTable("contents:/graphics/settings/capt/")) {
    m_HasOwnParams = true;
    m_Params.m_EdgeColor._v = nn::util::neon::VectorSet(150.0f / 255.0f, 150.0f / 255.0f, 150.0f / 255.0f, 0.0f);
    m_Params.m_DirLightColor._v = nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f);
    _setup();
}

/**
 * Builds the stencil states of drawing around a mask: m_MaskWrite sets bit 1 where an element passes the
 * depth test, m_MaskMark sets bit 0 where one passes it and bit 1 is clear, and m_MaskClear draws where bit 0
 * is clear.
 */
void SceneObjOffscreen::_setup() {
    // FAKE: the states are added to the finalizer here, and two members are reached through member pointers,
    // which makes the compiler work out their addresses again.
    m_Finalizer += util::InitializeDepthStencilState(
        &m_MaskWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(2);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(2);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(2);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &(this->*&SceneObjOffscreen::m_MaskClear),
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(false);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(3);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            back.SetStencilRef(3);
        });
    m_Finalizer += util::InitializeDepthStencilState(
        &(this->*&SceneObjOffscreen::m_MaskMark),
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(3);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            back.SetStencilRef(3);
        });
}

/**
 * Replaces the alpha of both captures of "CaptureImage" (the older one first): it is cleared, then the
 * elements of RENDER_CATEGORY_OTHERS_NO_DRAW are drawn, so that a capture is opaque only where they are.
 */
void SceneObjOffscreen::overWriteAlpha(CommandBuffer& buffer) {
    CaptureImage* capture = m_Renderer->find<CaptureImage>("CaptureImage");
    s32 count = m_ElementManager->pickup(element::MakeFilter([](const element::Element* e) {
                                             return e->m_RenderCategory == RENDER_CATEGORY_OTHERS_NO_DRAW;
                                         }),
                                         0);
    if (count <= 0) {
        return;
    }
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    for (s32 i = 0; i < 2; i++) {
        ColorBuffer* target = capture->m_StackBuffers[i == 0 ? 1 - capture->m_StackIndex : capture->m_StackIndex];
        const nn::gfx::ColorTargetView* view = target->m_Targets.get();
        f32 width = static_cast<f32>(target->m_Info->GetWidth());
        f32 height = static_cast<f32>(target->m_Info->GetHeight());
        buffer.current().SetRenderTargets(1, &view, nullptr);
        m_Manager->setViewport(buffer, width, height);
        // Only the alpha channel is cleared.
        const f32 zero[4] = {};
        nvnCommandBufferClearColor(buffer.currentNvn(), 0, zero, 8);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        m_ElementManager->drawPicked(buffer, 0, MODEL_SHADER_AUTO);
    }
}

/**
 * Draws the elements of RENDER_CATEGORY_AFTER_UI of m_MaskScenes[0] (`first`) or m_MaskScenes[1] into the
 * stencil of the shared depth buffer. They are drawn with m_MaskWrite, or with the state the caller has set
 * when `second` is set.
 */
void SceneObjOffscreen::writeStencilMask(CommandBuffer& buffer, bool first, bool second) {
    SceneObj* scene = first ? m_MaskScenes[0] : m_MaskScenes[1];
    s32 count = scene->m_ElementManager->pickup(
        m_Elements.get(), element::MakeFilter([](const element::Element* e) {
            return e->m_RenderCategory == RENDER_CATEGORY_AFTER_UI;
        }),
        element::MakeCompare(
            [](const element::Element* a, const element::Element* b) { return CompareByRank(a, b); }));
    if (count <= 0) {
        return;
    }
    {
        std::shared_ptr<FrameBuffer> frameBuffer = m_Manager->m_SharedFrameBuffer;
        frameBuffer->setDepthTarget(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
    nn::gfx::GpuAddress address;
    scene->m_Camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& current = buffer.current();
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    if (!second) {
        buffer.current().SetDepthStencilState(&m_MaskWrite);
    }
    m_Elements->draw(buffer, 0, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_AUTO);
}

/**
 * Picks the elements the scenes draw, by blend rank and sort order; the opaque ones nearest first, the others
 * farthest first.
 */
s32 SceneObjOffscreen::_pickupCore(const element::Manager* manager) {
    return manager->pickup(m_Elements.get(), element::MakeFilter([this](const element::Element* e) {
                               return (e->m_CollectType & m_CollectMask) != 0 && IsDrawnWithScene(e->m_RenderCategory);
                           }),
                           element::MakeCompare([](const element::Element* a, const element::Element* b) {
                               u32 rankA = a->getBlendRank();
                               u32 rankB = b->getBlendRank();
                               if (rankA < rankB) {
                                   return true;
                               }
                               if (rankA > rankB) {
                                   return false;
                               }
                               if (a->m_SortOrder > b->m_SortOrder) {
                                   return true;
                               }
                               if (a->m_SortOrder < b->m_SortOrder) {
                                   return false;
                               }
                               if (a->m_BlendType == element::BLEND_TYPE_OPAQUE) {
                                   return a->m_Depth < b->m_Depth;
                               }
                               return a->m_Depth > b->m_Depth;
                           }));
}

/** Exchanges the "offscreen_scene" parameters with `archive` and draws with them from now on. */
void SceneObjOffscreen::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("offscreen_scene");
    Params& params = m_Params;
    archive.exchange("edgeColor", &params.m_EdgeColor, params.m_EdgeColor);
    archive.exchange("dirLightColor", &params.m_DirLightColor, params.m_DirLightColor);
    archive.exchange("useDetailParam", &params.m_UsesDetailParam, params.m_UsesDetailParam);
    archive.exchange("reflectance", &params.m_Reflectance, params.m_Reflectance);
    archive.exchange("glosiness", &params.m_Glossiness, params.m_Glossiness);
    archive.exchange("enableCustomParam", &params.m_EnablesCustomParam, params.m_EnablesCustomParam);
    archive.exchange("customParamNear", &params.m_CustomParamNear, params.m_CustomParamNear);
    archive.exchange("customParamFar", &params.m_CustomParamFar, params.m_CustomParamFar);
    archive.popPrefix();
    m_AppliedParams = m_Params;
}

namespace {

/** The mode of the entry `name` in `entries`, or 3 when there is none. */
s32 FindCaptureMode(std::map<std::string, CaptureEntry>& entries, const std::string& name) {
    auto it = entries.find(name);
    return it != entries.end() ? it->second.m_Mode : 3;
}

}  // namespace

SceneObjOffscreen::~SceneObjOffscreen() {
    m_Finalizer.finalize();
}

namespace {

/** One channel of an sRGB colour in linear space. */
f32 SrgbToLinear(f32 value) {
    if (!(value <= 0.04045f)) {
        return powf((value + 0.055f) / 1.055f, 2.4f);
    }
    return value / 12.92f;
}

/**
 * Makes `projection` a perspective one: cam::Projection::setPerspective, with the angle and the aspect stored
 * first.
 */
inline void SetPerspective(cam::Projection* projection, f32 fovyDeg, f32 aspect, f32 near, f32 far) {
    projection->m_FovyDeg = fovyDeg;
    projection->m_Aspect = aspect;
    projection->m_Near = near;
    projection->m_Far = far;
    projection->m_FovyRad = nn::util::DegreeToRadian(fovyDeg);
    projection->setTypeToPerspective(false);
}

}  // namespace

/**
 * Takes the capture parameters of the drop shadow object, finds the ones the models want (or the scene's
 * own), places the camera and hands the colours to the models' OffscreenComponents. The scene then updates
 * like any other.
 */
void SceneObjOffscreen::calc() {
    m_Camera = m_Cameras[m_CameraIndex];
    // FAKE: the shadow object is looked up as a RenderObj and cast both times, and its members are read here.
    // As in the original nothing tests whether it was found.
    {
        CaptureParams& out = m_AppliedCaptureParams;
        const Params& scene = m_AppliedParams;
        OffScreenShadowObj* shadow = dynamic_cast<OffScreenShadowObj*>(m_Renderer->find<RenderObj>("dropShadowObj"));
        out.m_EdgeColor = scene.m_EdgeColor;
        out.m_Reflectance = scene.m_Reflectance;
        out.m_UsesDetailParam = scene.m_UsesDetailParam;
        out.m_Glossiness = scene.m_Glossiness;
        out.m_DirLightColor = scene.m_DirLightColor;
        out.m_CustomParamNear = scene.m_CustomParamNear;
        out.m_CustomParamFar = scene.m_CustomParamFar;
        out.m_EnablesCustomParam = scene.m_EnablesCustomParam;
        out.m_Opacity = scene.m_Opacity;
        out.m_EnablesShadow = shadow->m_AppliedParams.m_EnablesShadow;
        out.m_EnablesFrameBufferShadow = shadow->m_AppliedParams.m_EnablesFrameBufferShadow;
        out.m_Altitude = shadow->m_AppliedParams.m_Altitude;
        out.m_Azimuth = shadow->m_AppliedParams.m_Azimuth;
        out.m_ResolutionLevel = shadow->m_AppliedParams.m_ResolutionLevel;
        out.m_BlurBias = shadow->m_AppliedParams.m_BlurBias;
        out.m_BlurIntensity = shadow->m_AppliedParams.m_BlurIntensity;
        out.m_BlurSamplingCount = static_cast<f32>(shadow->m_AppliedParams.m_BlurSamplingCount);
        out.m_DropShadowAmount = shadow->m_AppliedParams.m_DropShadowAmount;
        out.m_DropShadowDarkness = shadow->m_AppliedParams.m_DropShadowDarkness;
        out.m_MaxShadowDarknessCorrection = shadow->m_AppliedParams.m_MaxShadowDarknessCorrection;
        out.m_FadeEndDistance = shadow->m_AppliedParams.m_FadeEndDistance;
        out.m_FadeStartDistance = shadow->m_AppliedParams.m_FadeStartDistance;
        out.m_LightingBlendRate = shadow->m_AppliedParams.m_LightingBlendRate;
        out.m_Near = shadow->m_AppliedParams.m_Near;
        out.m_Far = shadow->m_AppliedParams.m_Far;
        out.m_DistanceOffset = shadow->m_AppliedParams.m_CameraOffset;
        out.m_DistanceFade = shadow->m_AppliedParams.m_UsesDistanceFade;
        out.m_UsesSceneShadowOffset = shadow->m_AppliedParams.m_UsesSceneShadowOffset;
        out.m_ShadowColor = shadow->m_AppliedParams.m_ShadowColor;
        out.m_UsesDistanceBlurFade = shadow->m_AppliedParams.m_UsesDistanceBlurFade;
        out.m_BlurFadeStartDistance = shadow->m_AppliedParams.m_BlurFadeStartDistance;
        out.m_BlurFadeEndDistance = shadow->m_AppliedParams.m_BlurFadeEndDistance;
        out.m_MaxBlurIntensity = shadow->m_AppliedParams.m_MaxBlurIntensity;
        out.m_MaxBlurBias = shadow->m_AppliedParams.m_MaxBlurBias;
        out.m_UsesRangeCheck = shadow->m_AppliedParams.m_UsesRangeCheck;
        out.m_UsesHalfBlur = shadow->m_AppliedParams.m_UsesHalfBlur;
    }
    {
        CaptureParams& out = m_CaptureParams;
        const Params& scene = m_Params;
        OffScreenShadowObj* shadow = dynamic_cast<OffScreenShadowObj*>(m_Renderer->find<RenderObj>("dropShadowObj"));
        out.m_EdgeColor = scene.m_EdgeColor;
        out.m_Reflectance = scene.m_Reflectance;
        out.m_UsesDetailParam = scene.m_UsesDetailParam;
        out.m_Glossiness = scene.m_Glossiness;
        out.m_DirLightColor = scene.m_DirLightColor;
        out.m_CustomParamNear = scene.m_CustomParamNear;
        out.m_CustomParamFar = scene.m_CustomParamFar;
        out.m_EnablesCustomParam = scene.m_EnablesCustomParam;
        out.m_Opacity = scene.m_Opacity;
        out.m_EnablesShadow = shadow->m_Params.m_EnablesShadow;
        out.m_EnablesFrameBufferShadow = shadow->m_Params.m_EnablesFrameBufferShadow;
        out.m_Altitude = shadow->m_Params.m_Altitude;
        out.m_Azimuth = shadow->m_Params.m_Azimuth;
        out.m_ResolutionLevel = shadow->m_Params.m_ResolutionLevel;
        out.m_BlurBias = shadow->m_Params.m_BlurBias;
        out.m_BlurIntensity = shadow->m_Params.m_BlurIntensity;
        out.m_BlurSamplingCount = static_cast<f32>(shadow->m_Params.m_BlurSamplingCount);
        out.m_DropShadowAmount = shadow->m_Params.m_DropShadowAmount;
        out.m_DropShadowDarkness = shadow->m_Params.m_DropShadowDarkness;
        out.m_MaxShadowDarknessCorrection = shadow->m_Params.m_MaxShadowDarknessCorrection;
        out.m_FadeEndDistance = shadow->m_Params.m_FadeEndDistance;
        out.m_FadeStartDistance = shadow->m_Params.m_FadeStartDistance;
        out.m_LightingBlendRate = shadow->m_Params.m_LightingBlendRate;
        out.m_Near = shadow->m_Params.m_Near;
        out.m_Far = shadow->m_Params.m_Far;
        out.m_DistanceOffset = shadow->m_Params.m_CameraOffset;
        out.m_DistanceFade = shadow->m_Params.m_UsesDistanceFade;
        out.m_UsesSceneShadowOffset = shadow->m_Params.m_UsesSceneShadowOffset;
        out.m_ShadowColor = shadow->m_Params.m_ShadowColor;
        out.m_UsesDistanceBlurFade = shadow->m_Params.m_UsesDistanceBlurFade;
        out.m_BlurFadeStartDistance = shadow->m_Params.m_BlurFadeStartDistance;
        out.m_BlurFadeEndDistance = shadow->m_Params.m_BlurFadeEndDistance;
        out.m_MaxBlurIntensity = shadow->m_Params.m_MaxBlurIntensity;
        out.m_MaxBlurBias = shadow->m_Params.m_MaxBlurBias;
        out.m_UsesRangeCheck = shadow->m_Params.m_UsesRangeCheck;
        out.m_UsesHalfBlur = shadow->m_Params.m_UsesHalfBlur;
    }
    CaptureParams modelParams;
    // What the models are drawn with: the parameters of a model that has its own, else the scene's.
    Params params;
    if (findModelCaptureParams(&modelParams)) {
        m_HasModelParams = true;
        params.m_EdgeColor = modelParams.m_EdgeColor;
        params.m_DirLightColor = modelParams.m_DirLightColor;
        params.m_UsesDetailParam = modelParams.m_UsesDetailParam;
        params.m_Reflectance = modelParams.m_Reflectance;
        params.m_Glossiness = modelParams.m_Glossiness;
        params.m_Opacity = modelParams.m_Opacity;
    } else {
        m_HasModelParams = false;
        params = m_Params;
    }
    if (m_OverwritesParams) {
        params.m_EnablesCustomParam = m_UsesCameraParam;
    }
    // The camera's projection: the near and far planes asked for, or the distance at which the
    // 1080-pixel-high screen is seen at a 20 degree angle.
    cam::Projection* projection = m_Cameras[m_CameraIndex]->m_Projection;
    f32 fovyDeg = projection->m_FovyDeg;
    f32 aspect = projection->m_Aspect;
    if (params.m_EnablesCustomParam) {
        SetPerspective(m_Camera->m_Projection, fovyDeg, aspect,
                       m_OverwritesParams ? m_CameraNear : params.m_CustomParamNear,
                       m_OverwritesParams ? m_CameraFar : params.m_CustomParamFar);
    } else {
        f32 distance = 540.0f / nn::util::TanEst(nn::util::DegreeToRadian(20.0f));
        f32 nearPlane = distance * 0.05f;
        f32 farPlane = distance + 100.0f;
        SetPerspective(m_Camera->m_Projection, fovyDeg, aspect, nearPlane, farPlane);
    }

    m_HasOffscreenModel = false;
    f32 r = SrgbToLinear(vgetq_lane_f32(params.m_EdgeColor._v, 0));
    f32 g = SrgbToLinear(vgetq_lane_f32(params.m_EdgeColor._v, 1));
    f32 b = SrgbToLinear(vgetq_lane_f32(params.m_EdgeColor._v, 2));
    float32x4_t linear = nn::util::neon::VectorSet(r, g, b);
    for (ModelObj* model : m_Models) {
        OffscreenComponent* component = FindComponent<OffscreenComponent>(model);
        if (component == nullptr) {
            continue;
        }
        m_HasOffscreenModel = true;
        vst1_f32(component->m_EdgeColor, vget_low_f32(linear));
        component->m_EdgeColor[2] = vgetq_lane_f32(linear, 2);
        vst1_f32(component->m_DirLightColor, vget_low_f32(params.m_DirLightColor._v));
        component->m_DirLightColor[2] = vgetq_lane_f32(params.m_DirLightColor._v, 2);
        component->m_EdgeParams[0] = params.m_Reflectance;
        component->m_EdgeParams[1] = params.m_Glossiness;
        if (params.m_UsesDetailParam) {
            component->m_EdgeParams[2] = 1.0f;
        } else {
            component->m_EdgeParams[2] = 0.0f;
        }
        component->m_EdgeParams[3] = params.m_Opacity;
        component->m_ClipScale[2] = m_ClipScaleZ;
    }
    SceneObj::calc();
    if (m_BlendsCaptureImage) {
        if (CaptureImage* capture = m_Renderer->find<CaptureImage>("CaptureImage")) {
            f32 alpha = m_CaptureImageAlpha;
            f32* constants = capture->m_BlendConstants.map<f32>();
            constants[1] = alpha;
            capture->m_BlendConstants.unmap();
        }
    }
}

/** Copies the capture parameters of the first model listed in the capture files into `out`. */
bool SceneObjOffscreen::findModelCaptureParams(CaptureParams* out) {
    if (m_IgnoresModelParams) {
        return false;
    }
    for (ModelObj* model : m_Models) {
        OffscreenComponent* component = FindComponent<OffscreenComponent>(model);
        if (component == nullptr) {
            continue;
        }
        auto resName = [&]() {
            return static_cast<const nn::g3d::ResModel*>(component->m_TargetModel->getResFile())->GetName();
        };
        u32 sceneMode = FindCaptureMode(m_CaptureParamTable->m_Entries[0], resName());
        s32 commonMode = FindCaptureMode(m_CaptureParamTable->m_Entries[1], resName());
        s32 slot;
        if (commonMode == 0) {
            slot = 1;
        } else if (sceneMode <= 1) {
            slot = 0;
        } else {
            continue;
        }
        CaptureParamTable* table = m_CaptureParamTable.get();
        const std::string name = resName();
        *out = table->m_Entries[slot][name].m_Params;
        return true;
    }
    return false;
}

/**
 * Asks `capture` for a picture of the screen, copied as `copyType` says: CaptureImage::requestCapture, with
 * the type set after the request.
 */
static inline void RequestCaptureAfterDraw(CaptureImage* capture, s32 copyType) {
    if (!capture->m_IsCaptureRequested) {
        if (capture->m_IsCaptured) {
            capture->m_IsCaptured = false;
        }
        capture->m_CreateMaskType = 0;
        capture->m_ExtMaskType = 0;
        capture->m_IsCaptureRequested = true;
        capture->m_CaptureIndex = capture->m_StackIndex;
    }
    capture->m_CopyType = copyType;
}

/**
 * Draws the scene with the camera in use. When its picture is blended with the capture image, the capture is
 * taken first if asked for, then drawn over the scene; during a tutorial event it leaves out the masked
 * elements.
 */
void SceneObjOffscreen::draw(CommandBuffer& buffer) {
    m_Camera = m_Cameras[m_CameraIndex];
    drawMain(buffer, -1);
    drawPost(buffer);
    if (!m_BlendsCaptureImage) {
        return;
    }
    CaptureImage* capture = m_Renderer->find<CaptureImage>("CaptureImage");
    if (m_CapturesAfterDraw) {
        RequestCaptureAfterDraw(capture, CaptureImage::COPY_TYPE_FULL);
        capture->draw(buffer);
        m_CapturesAfterDraw = false;
    }
    bool masked = m_IsTutorialEvent;
    if (masked) {
        buffer.current().SetDepthStencilState(&m_MaskMark);
        writeStencilMask(buffer, false, true);
        buffer.current().SetDepthStencilState(&m_MaskClear);
    }
    if (capture != nullptr) {
        capture->drawBlend(buffer, masked);
    }
}

/** Collects the draw elements of the models, also of those outside the view. */
void SceneObjOffscreen::prepareDraw() {
    m_Manager->m_UpdateFlags &= ~UPDATE_CULLS_MODELS;
    SceneObj::prepareDraw();
    m_Manager->m_UpdateFlags |= UPDATE_CULLS_MODELS;
}

/** Binds the two captures of "CaptureImage" to texture slots 8 and 7. */
void SceneObjOffscreen::drawCaptureImage(CommandBuffer& buffer) {
    CaptureImage* capture = m_Renderer->find<CaptureImage>("CaptureImage");
    if (capture == nullptr) {
        return;
    }
    // The current capture, then the previous one.
    s32 stack = capture->m_StackIndex;
    s32 index = buffer.m_Current;
    nn::gfx::DescriptorSlot slot = capture->m_StackBuffers[stack]->getSlot();
    buffer.m_Buffers[index].SetTextureAndSampler(8, nn::gfx::ShaderStage_Pixel, slot, capture->m_Sampler.m_Slot);
    stack = 1 - capture->m_StackIndex;
    index = buffer.m_Current;
    slot = capture->m_StackBuffers[stack]->getSlot();
    buffer.m_Buffers[index].SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, slot, capture->m_Sampler.m_Slot);
}

/**
 * Loads the capture parameters `name` (slot 0) and "common" (slot 1) of the models, in place of the loaded
 * ones.
 */
void SceneObjOffscreen::loadCaptureParams(const std::string& name) {
    m_CaptureParamTable->m_Entries[0].clear();
    m_CaptureParamTable->m_Entries[1].clear();
    m_CaptureParamTable->load(0, name, "contents:/capt/capt/", m_CaptureParams);
    m_CaptureParamTable->load(1, "common", "contents:/capt/capt/", m_CaptureParams);
}

SceneObjForwardOpaque::~SceneObjForwardOpaque() {}

SceneObjAfterReflection::~SceneObjAfterReflection() {}

/** Draws the scene when the frame has after-reflections. */
void SceneObjAfterReflection::draw(CommandBuffer& buffer) {
    if (m_Renderer->m_EnablesAfterReflection) {
        drawMain(buffer, -1);
        drawPost(buffer);
    }
}

/** Collects the draw elements, and tells the renderer whether there are any. */
void SceneObjAfterReflection::prepareDraw() {
    if (!m_Renderer->m_EnablesAfterReflection) {
        return;
    }
    SceneObj::prepareDraw();
    // The scene whose elements are counted: the model scene, or this one.
    SceneObj* scene = m_ModelScene;
    if (scene == nullptr || m_CollectsModelScene) {
        scene = this;
    }
    if (SceneObj::_pickupCore(scene->m_ElementManager.get()) > 0) {
        m_Renderer->m_HasAfterReflection = true;
    }
}

/** Draws the scene when the frame has after-reflections; returns whether it did. */
bool SceneObjAfterReflection::drawMain(CommandBuffer& buffer, int taskIndex) {
    bool drawn = m_Renderer->m_EnablesAfterReflection;
    if (drawn) {
        SceneObj::drawMain(buffer, taskIndex);
    }
    return drawn;
}

/** Draws nothing more. */
void SceneObjAfterReflection::drawPost(CommandBuffer& buffer) {}

/** Keeps the elements prepareDraw has picked and returns their count. */
s32 SceneObjAfterReflection::_pickupCore(const element::Manager* manager) {
    return m_Elements->m_Elements.size();
}

/** The outer radius of a lamp, within limits when it follows its bone's scale (in src/gfx/light_base.cpp). */
// FAKE: it and the next function are in another file so that they are only inlined at the link.
f32 GetLightOuterRadius(const LightInfo& light);
f32 GetLightInnerRadius(const LightInfo& light);

namespace {

/**
 * The four directions the light reaching a model is sampled in: a basis whose weights are the cosines of the
 * model's light direction against them (the down direction last).
 */
const nn::util::Vector3fType LIGHT_BASIS[SceneObjAfterPP::CONSTANT_COUNT] = {
    {{-0.408248f, 0.5773503f, -0.707107f, 0.0f}},
    {{-0.408248f, 0.5773503f, 0.707107f, 0.0f}},
    {{0.816497f, 0.5773503f, 0.0f, 0.0f}},
    {{0.0f, -1.0f, 0.0f, 0.0f}},
};

/** Whether a lamp is lit at all. */
inline bool IsLit(const LightInfo& light) {
    return light.m_Visible && light.m_Intensity > 0.0f && light.m_AnimIntensity > 0.0f &&
           light.m_IntensitySubMul > 0.0f;
}

/** 1 / a radius, 1 for a radius of 0. */
inline f32 GetInverseRadius(f32 radius) {
    return radius > 0.0f ? 1.0f / radius : 1.0f;
}

}  // namespace

/**
 * The lighting of the player's silhouette: the point and spot lights of the scene's light groups that reach
 * the player (4 above his feet) are summed, each weighted by its falloff, into four colours, one per
 * direction of a fixed basis; those fill the constant buffer drawMain binds. The lights are scaled by the
 * baked sun's brightness ratio when the light probes have a sun.
 */
void SceneObjAfterPP::calc() {
    SceneObj::calc();
    m_Uniform.m_Current ^= 1;
    for (s32 i = 0; i < CONSTANT_COUNT; i++) {
        m_Constants[i]._v = nn::util::neon::VectorZero();
    }
    Renderer* renderer = m_Manager->m_Renderer;
    if (!renderer->m_EnablesLights || !m_IsReady) {
        // Nothing is lit before the renderer has started: the buffer is cleared.
        std::memset(m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map(), 0, m_Uniform.m_Size);
        m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Unmap();
        return;
    }
    f32 lightScale = 1.0f;
    f32 lightReference = 160.0f;
    bool hasProbes =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->getLightScale(lightScale, lightReference);
    math::Vec3 position = m_Renderer->m_PlayerPosition + math::Vec3(0.0f, 4.0f, 0.0f);
    for (const std::shared_ptr<LightGroup>& entry : renderer->m_LightGroups) {
        LightGroup* group = entry.get();
        if (!group->m_IsEnabled) {
            continue;
        }
        size_t lightCount = group->m_Lights.size();
        for (size_t i = 0; i < lightCount; i++) {
            const std::shared_ptr<LightInfo>& light = group->m_Lights[i];
            if (!IsLit(*light)) {
                continue;
            }
            float32x4_t color = light->m_Color._v;
            if ((hasProbes || light->m_ScaleWithoutProbes) && light->m_ScalesWithProbes) {
                color = vmulq_n_f32(nn::util::neon::VectorMaskW(vmulq_n_f32(color, 1.0f / lightReference)), lightScale);
            }
            math::Vec3 offset = math::Vec3(light->m_Position._v) - position;
            f32 distanceSquared = std::max(offset.LengthSquared(), 0.0001f);
            f32 distance = std::sqrt(distanceSquared);
            // The radius a point light's falloff is measured by. A spot light's comes from the width of the
            // falloff, but only the point light uses it.
            f32 range = light->m_Type == LightInfo::TYPE_POINT ? GetLightInnerRadius(*light)
                                                               : GetLightOuterRadius(*light) - GetLightInnerRadius(*light);
            f32 inverseRange = GetInverseRadius(range);
            math::Vec3 direction = offset / distance;
            f32 intensity = light->m_Intensity * light->m_AnimIntensity * light->m_IntensitySubMul;
            float32x4_t scaled = vmulq_n_f32(vmulq_n_f32(color, intensity), nn::util::FloatPi);
            // The part of the light that reaches every direction, and how much of it is left here.
            f32 ambient;
            f32 attenuation;
            switch (light->m_Type) {
            case LightInfo::TYPE_POINT: {
                f32 outer = GetLightOuterRadius(*light);
                f32 nearTerm = 1.0f / (distance * inverseRange + 1.0f);
                ambient = nearTerm * nearTerm;
                f32 falloff = 1.0f / (distanceSquared * (inverseRange * inverseRange) + 1.0f);
                f32 edge = 1.0f / ((inverseRange * inverseRange) * (outer * outer) + 1.0f);
                attenuation = std::max(falloff - edge, 0.0f) / (1.0f - edge);
                break;
            }
            case LightInfo::TYPE_SPOT: {
                f32 inner = GetLightInnerRadius(*light);
                f32 inverseInner = GetInverseRadius(inner);
                // FAKE: written before the near term only for the order of the code.
                f32 innerSquared = inner * inner;
                f32 nearTerm = 1.0f / (distance / inner + 1.0f);
                ambient = nearTerm * nearTerm;
                f32 outer = GetLightOuterRadius(*light);
                f32 falloff = 1.0f / (distanceSquared / innerSquared + 1.0f);
                f32 edge = 1.0f / ((inverseInner * inverseInner) * (outer * outer) + 1.0f);
                attenuation = std::max(falloff - edge, 0.0f) / (1.0f - edge);
                // The cone: from the outer to the inner angle, squared.
                f32 cosine = std::min(std::max((-math::Vec3(light->m_Direction._v)).Dot(direction), 0.0f), 1.0f);
                f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
                f32 cosOuter = std::cos(degToRad * light->m_OuterConeAngle * 0.5f);
                f32 cosInner = std::cos(degToRad * light->m_InnerConeAngle * 0.5f);
                f32 cone;
                if (cosine < cosOuter) {
                    cone = 0.0f;
                } else if (cosine < cosInner) {
                    f32 rate = (cosine - cosOuter) / (cosInner - cosOuter);
                    cone = rate * rate;
                } else {
                    cone = 1.0f;
                }
                attenuation *= cone;
                break;
            }
            default:
                continue;
            }
            float32x4_t reaching = vmulq_n_f32(vmulq_n_f32(scaled, attenuation), 0.318309f);
            for (s32 j = 0; j < CONSTANT_COUNT; j++) {
                f32 weight = std::max(direction.Dot(math::Vec3(LIGHT_BASIS[j]._v)), 0.0f);
                weight = ambient + (1.0f - ambient) * weight;
                m_Constants[j]._v = vaddq_f32(m_Constants[j]._v, vmulq_n_f32(reaching, weight));
            }
        }
    }
    nn::util::Vector4fType* data = static_cast<nn::util::Vector4fType*>(
        m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map());
    if (data != nullptr) {
        for (s32 i = 0; i < CONSTANT_COUNT; i++) {
            data[i]._v = nn::util::neon::VectorSet(vgetq_lane_f32(m_Constants[i]._v, 0),
                                                   vgetq_lane_f32(m_Constants[i]._v, 1),
                                                   vgetq_lane_f32(m_Constants[i]._v, 2), 0.0f);
        }
        m_Uniform.unmap();
    }
}

// FAKE: copies of ParamArchive::pushPrefix and popPrefix; they are in env_obj.cpp so that they are only
// inlined at the link.
void EnterParamPrefix(ParamArchive& archive, const char* name);
void LeaveParamPrefix(ParamArchive& archive);

/** Splits `str` at every `separator` into `out`; empty pieces are left out. */
// FAKE: a copy of util::Split that is always inlined.
static inline __attribute__((always_inline)) void SplitName(std::vector<std::string>& out, const std::string& str,
                                                            char separator) {
    std::string piece;
    for (char c : str) {
        if (c == separator) {
            if (!piece.empty()) {
                out.push_back(piece);
            }
            piece.clear();
        } else {
            piece.push_back(c);
        }
    }
    if (!piece.empty()) {
        out.push_back(piece);
    }
}

/** An archive that neither reads nor writes yet. */
// FAKE: its members are stored one by one.
static inline ParamArchive MakeArchive() {
    ParamArchive archive;
    archive.m_Property = nullptr;
    archive.m_Table = nullptr;
    archive.m_IsReading = false;
    return archive;
}

/**
 * Reads the capture parameters of the model `modelName` from the capture set `property`:
 * "<model>/system/isDefaultParams", then the "offscreen_scene" and "drop_shadow" keys, each starting from
 * `defaults`.
 */
static inline CaptureEntry ReadCaptureEntry(fs::ArchiveProperties::Property* property, const std::string& modelName,
                                            const CaptureParams& defaults) {
    bool isDefault;
    CaptureParams params = defaults;
    {
        ParamArchive archive = {property, nullptr, true};
        isDefault = true;
        EnterParamPrefix(archive, modelName.c_str());
        EnterParamPrefix(archive, "system");
        archive.exchange("isDefaultParams", &isDefault, true);
        LeaveParamPrefix(archive);

        EnterParamPrefix(archive, "offscreen_scene");
        archive.exchange("edgeColor", &params.m_EdgeColor, params.m_EdgeColor);
        archive.exchange("dirLightColor", &params.m_DirLightColor, params.m_DirLightColor);
        archive.exchange("useDetailParam", &params.m_UsesDetailParam, params.m_UsesDetailParam);
        archive.exchange("reflectance", &params.m_Reflectance, params.m_Reflectance);
        archive.exchange("glosiness", &params.m_Glossiness, params.m_Glossiness);
        archive.exchange("opacity", &params.m_Opacity, params.m_Opacity);
        archive.exchange("enableCustomParam", &params.m_EnablesCustomParam, params.m_EnablesCustomParam);
        // The custom near and far are read into the drop shadow's near and far, which the
        // "drop_shadow" keys below then override (m_CustomParamNear/Far keep the defaults).
        archive.exchange("customParamNear", &params.m_Near, params.m_Near);
        archive.exchange("customParamFar", &params.m_Far, params.m_Far);
        LeaveParamPrefix(archive);

        EnterParamPrefix(archive, "drop_shadow");
        archive.exchange("enableShadow", &params.m_EnablesShadow, params.m_EnablesShadow);
        archive.exchange("enableFrameBufferShadow", &params.m_EnablesFrameBufferShadow,
                         params.m_EnablesFrameBufferShadow);
        archive.exchange("azimuth", &params.m_Azimuth, params.m_Azimuth);
        archive.exchange("altitude", &params.m_Altitude, params.m_Altitude);
        archive.exchange("resolutionLevel", &params.m_ResolutionLevel, params.m_ResolutionLevel);
        archive.exchange("dropShadowDarkness", &params.m_DropShadowDarkness, params.m_DropShadowDarkness);
        archive.exchange("maxShadowDarknessCorrection", &params.m_MaxShadowDarknessCorrection,
                         params.m_MaxShadowDarknessCorrection);
        archive.exchange("dropShadowAmount", &params.m_DropShadowAmount, params.m_DropShadowAmount);
        archive.exchange("blurSamplingCount", &params.m_BlurSamplingCount, params.m_BlurSamplingCount);
        archive.exchange("blurIntensity", &params.m_BlurIntensity, params.m_BlurIntensity);
        archive.exchange("blurBias", &params.m_BlurBias, params.m_BlurBias);
        archive.exchange("near", &params.m_Near, params.m_Near);
        archive.exchange("far", &params.m_Far, params.m_Far);
        archive.exchange("distanceOffset", &params.m_DistanceOffset, params.m_DistanceOffset);
        archive.exchange("useDistanceFade", &params.m_DistanceFade, params.m_DistanceFade);
        archive.exchange("fadeStartDistance", &params.m_FadeStartDistance, params.m_FadeStartDistance);
        archive.exchange("fadeEndDistance", &params.m_FadeEndDistance, params.m_FadeEndDistance);
        archive.exchange("useSceneShadowOffset", &params.m_UsesSceneShadowOffset, params.m_UsesSceneShadowOffset);
        archive.exchange("shadowColor", &params.m_ShadowColor, params.m_ShadowColor);
        archive.exchange("useDistanceBlurFade", &params.m_UsesDistanceBlurFade, params.m_UsesDistanceBlurFade);
        archive.exchange("blurFadeStartDistance", &params.m_BlurFadeStartDistance, params.m_BlurFadeStartDistance);
        archive.exchange("blurFadeEndDistance", &params.m_BlurFadeEndDistance, params.m_BlurFadeEndDistance);
        archive.exchange("maxBlurIntensity", &params.m_MaxBlurIntensity, params.m_MaxBlurIntensity);
        archive.exchange("maxBlurBias", &params.m_MaxBlurBias, params.m_MaxBlurBias);
        archive.exchange("useHalfBlur", &params.m_UsesHalfBlur, true);
        archive.exchange("useRangeCheck", &params.m_UsesRangeCheck, true);
        LeaveParamPrefix(archive);
        LeaveParamPrefix(archive);
    }
    s32 mode = isDefault;
    return CaptureEntry{params, mode};
}

/**
 * Reads the capture parameters of every model archive ("<model>.bfres.zst") in the directory `dir` from the
 * capture set `name` (capt.data): "<model>/system/isDefaultParams", then the "offscreen_scene" and
 * "drop_shadow" keys, each starting from `defaults`. Each model gets an entry of slot `slot`. Nothing happens
 * when capt.data has no set `name`.
 */
void CaptureParamTable::load(s32 slot, const std::string& name, const std::string& dir, const CaptureParams& defaults) {
    const char* id = name.c_str();
    size_t idSize = name.size();
    struct {
        s32 kind;
        ParamArchive archive;
        fs::ArchiveProperties::Property* property;
        std::string name;
    } scope = {scene::StartupData::KIND_CAPT, MakeArchive(), nullptr, std::string()};
    {
        scene::StartupData::PropertyRef capt =
            scene::g_StartupData->getProperty(scope.kind, id, idSize, true);
        scope.property = capt.m_Property;
        scope.name = capt.m_Name;
        if (capt.m_Property != nullptr) {
            scope.archive.m_Property = capt.m_Property;
            scope.archive.m_Table = nullptr;
            scope.archive.m_IsReading = true;
        }
    }
    fs::ArchiveProperties::Property* property = scope.property;
    if (property == nullptr) {
        return;
    }
    nn::fs::DirectoryHandle handle;
    nn::fs::OpenDirectory(&handle, dir.c_str(), nn::fs::OpenDirectoryMode_File);
    for (;;) {
        s64 count = 0;
        nn::fs::DirectoryEntry entries[0x200];
        nn::fs::ReadDirectory(&count, entries, handle, 0x200);
        if (count == 0) {
            break;
        }
        for (s64 i = 0; count > i; i++) {
            std::string path = dir;
            path += entries[i].name;
            // The model's name: the file name up to its first '.'.
            std::string modelName = "";
            {
                std::vector<std::string> parts;
                SplitName(parts, std::string(entries[i].name), '.');
                modelName = parts[0];
            }
            if (modelName.empty() || entries[i].type != nn::fs::DirectoryEntryType_File ||
                path.compare(path.size() - 10, 10, ".bfres.zst") != 0) {
                continue;
            }
            std::map<std::string, CaptureEntry>& table = m_Entries[slot];
            table[modelName] = ReadCaptureEntry(property, modelName, defaults);
        }
    }
    nn::fs::CloseDirectory(handle);
}

/**
 * The renderer's settings start at their defaults: every light, lighting multiplier and render parameter
 * neutral (1), the silhouette fully visible, and the draw ordering and start-up switches as the boot scene
 * finds them.
 */
Renderer::Renderer(Manager& manager) : m_Manager(&manager) {
    m_AfterReflectionSsrImageShading = true;
    for (s32 i = 0; i < 3; i++) {
        m_UsesDrawCache[i] = true;
    }
    for (s32 i = 0; i < 4; i++) {
        m_AfterReflectionCategories[i] = false;
    }
    m_AfterReflectionCategories[0] = true;
    resetCharaSettings();
    resetItemSettings();
    m_ParamsFiles[0].reserve(8);
    m_ParamsFiles[1].reserve(8);
}

/**
 * Takes the render objects, parameter sets and buffers back; the containers and samplers go with the members.
 */
Renderer::~Renderer() {}

DirectionalLight::~DirectionalLight() {}

AmbientLight::~AmbientLight() {}

/** Makes new data of the light's type called `name` and points the light at it. */
template <class T>
void OwnedLight<T>::create(const char* name) {
    std::shared_ptr<LightData> data = std::make_shared<LightData>();
    data->m_Type = T::TYPE;
    data->setName(name);
    m_Owner = data;
    std::weak_ptr<LightData> weak = data;
    m_Handle.m_Data = weak;
    m_Handle.m_Light = data.get();
}

// Instantiated here, in the file that has their code in the original.
template struct OwnedLight<DirectionalLight>;
template struct OwnedLight<AmbientLight>;

/** The renderer's constants (0x400 bytes). Unknown: their layout. */
struct RendererConstants {
    u8 m_Data[0x400];
};

/**
 * Makes the lights, the constants, the render parameter sets and the objects the renderer owns, with the
 * settings a boot starts from.
 */
void Renderer::initialize() {
    // The renderer's constants, which the shaders read at slot 1.
    UniformBuffer& constants = m_Constants;
    constants.initialize(m_Manager->m_BufferMemory, sizeof(RendererConstants));
    constants.clear<RendererConstants>();

    m_ExtraMaterials = std::make_unique<ExtraMaterials>(*m_Manager, *this);

    // The directional lights: the sun, the one the baked sun is described by, the event shadow's
    // (grey, shining from 225 degrees at 45) and the effects'.
    m_GlobalLight.create("Sun Directional Light");
    m_LastSunAzimuth = m_GlobalLight.m_Handle.m_Light->m_Azimuth;
    m_LastSunAltitude = m_GlobalLight.m_Handle.m_Light->m_Altitude;
    m_BakeSunLight.create("Bake Sun Info");
    m_EventShadowLight.create("Event Shadow Light");
    if (m_EventShadowLight.m_Handle.isValid()) {
        m_EventShadowLight.m_Handle.m_Light->m_Color._v = nn::util::neon::VectorSet(0.5f, 0.5f, 0.5f, 0.0f);
    }
    if (m_EventShadowLight.m_Handle.isValid()) {
        m_EventShadowLight.m_Handle.m_Light->m_Azimuth = 225.0f;
        m_EventShadowLight.m_Handle.m_Light->m_Altitude = 45.0f;
        m_EventShadowLight.m_Handle.m_Light->m_Direction = CalcLightDirection(225.0f, 45.0f);
    }
    m_EffectLight.create("Effect Directional Light");
    // The ambient lights, and the multipliers of the image based lighting, which are lights of
    // their own.
    m_DiffuseAmbientLight.create("Diffuse Ambient Light");
    m_EffectDiffuseAmbientLight.create("Effect Diffuse Ambient Light");
    m_SpecularIblMultiplier.create("SpecularIBL IntensityMultiplier");
    m_SpecularIblMetalMultiplier.create("SpecularIBL @metal IntensityMultiplier");
    m_DiffuseIblMultiplier.create("DiffuseIBL IntensityMultiplier");

    m_ManualSunEnable = true;
    m_DynamicShadowEnable = true;
    reserved_24a[0] = false;
    reserved_24a[1] = false;
    reserved_24a[2] = false;
    m_EnablesDepthShadow = true;
    reserved_24f = false;
    m_EventShadowLightEnable = false;
    m_EnablesLights = true;
    m_EnablesPostEffects = true;
    m_LocalShadowMode = LOCAL_SHADOW_MODE_VSM;
    // The sun's specular and diffuse scales and the character lighting defaults.
    m_SunSpecularScale = 1.74f;
    m_SunDiffuseScale = 150.0f;
    m_SpecAmbientMetalAlpha = 4.5f;
    m_DiffIblAlpha = 0.8f;
    m_PeraCharaMinAmbient = 0.04f;
    m_PeraCharaMaxAmbient = 0.7f;
    m_PeraCharaProbeShadowIntensity = 1.0f;
    m_PeraCharaSoftness = 0.2f;

    // Twelve parameter sets, named "C1" to "C12", and the current and saved ones ("default").
    m_Params.resize(12);
    m_SavedParams.resize(12);
    m_CurrentParams.reset(new RenderParamsEntry);
    m_SavedCurrentParams.reset(new RenderParamsEntry);
    for (size_t i = 0; m_Params.size() > i; i++) {
        m_Params[i].m_IsLoaded = false;
        sprintf(m_Params[i].m_Category, "C%d", static_cast<int>(i + 1));
    }
    m_CurrentParams->m_IsLoaded = false;
    strcpy(m_CurrentParams->m_Category, "default");
    m_SubParamsTo = m_CurrentParams.get();
    m_SubParamsFrom = m_CurrentParams.get();

    m_EffectParams = std::make_unique<EffectParamsSet>();

    // The render object every event reaches first.
    m_EventTarget = std::make_unique<Env2dObj>(*m_Manager);

    reinterpret_cast<util::TextureSet*>(&m_DummyTarget)
        ->initialize(8, 8, nn::gfx::ImageFormat_R8_Unorm, nullptr,
                     std::function<void(nn::gfx::SamplerInfo&)>());
    // The dummy sampler and its slot have the layout of a util::Sampler, whose function registers it.
    reinterpret_cast<util::Sampler*>(&m_DummySampler)
        ->initialize(std::function<void(nn::gfx::SamplerInfo&)>());
}

/** The index of `kind` ("player", "npc", "item" or others) in Renderer::m_AfterReflectionCategories. */
// FAKE: the empty asm statements keep the tests apart where the function is inlined.
s32 GetAfterReflectionCategory(std::string_view kind) {
    if (kind == "player") {
        FAKE_BARRIER_VOLATILE();
        return Renderer::AFTER_REFLECTION_PLAYER;
    }
    if (kind == "npc") {
        FAKE_BARRIER_VOLATILE();
        return Renderer::AFTER_REFLECTION_NPC;
    }
    if (kind == "item") {
        return Renderer::AFTER_REFLECTION_ITEM;
    }
    return Renderer::AFTER_REFLECTION_OTHER;
}

}  // namespace gfx
