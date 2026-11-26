// gfx::ParamArchive's exchange functions, gfx::SceneObj and the scenes derived from it.

#include "gfx/scene_obj.h"

#include <stdio.h>

#include <algorithm>

#include "gfx/element.h"
#include "gfx/light_list.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj_offscreen.h"
#include "gfx/script_targets.h"
#include "gfx/shape.h"
#include "gfx/task.h"
#include "gfx/texture.h"
#include "gfx/update_obj.h"
#include "gfx/util/state.h"

namespace gfx {

// Reads `*value` from the text of `entry`, or writes it there.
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

// The model shaders the opaque passes draw (a bit test in main; the same set as ReflectionObj's
// reflected shaders).
bool IsOpaqueShader(s32 type) {
    switch (type) {
    case 0:
    case 2:
    case 4:
    case 15:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 27:
    case 32:
    case 36:
    case 37:
    case 41:
    case 42:
        return true;
    default:
        return false;
    }
}

// By blend rank, then the opaque elements nearest first and the others farthest first.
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

// The GPU address of the buffer `buffer` wrote last.
nn::gfx::GpuAddress GetGpuAddress(const UniformBuffer& buffer) {
    nn::gfx::GpuAddress address;
    buffer.getGpuAddress(&address);
    return address;
}

// Hands `camera`'s view to `manager`: its view and projection matrices (mode 0), or its eye
// (mode 1).
void SetElementView(element::Manager* manager, const Camera* camera, bool usesMatrices) {
    if (usesMatrices) {
        manager->m_ViewMode = 0;
        if (camera != nullptr) {
            nn::util::MatrixRowMajor4x4fType viewProj;
            viewProj._m = nn::util::neon::MatrixMultiply4x3(camera->m_ViewMtx._m, camera->m_ProjMtx._m);
            nn::util::MatrixStore(&manager->m_ViewProjMtx, viewProj);
        }
    } else {
        manager->m_ViewMode = 1;
        manager->m_Eye = camera->m_View->m_Eye;
    }
}

// A model's calcWorld is skipped while it is hidden when the manager's flag 11 is set.
bool IsWorldCalculated(const ModelObj* model, bool skipsHidden) {
    return !skipsHidden || (model->m_HideFlags & 7) == 0;
}

}  // namespace

SceneObj::SceneObj(Manager& manager, u32 flags) : RenderObj(manager), m_Renderer(m_Manager->m_Renderer) {
    _setup(flags);
}

SceneObj::~SceneObj() {}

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
    arg.m_Flag = (flags & 1) != 0;
    m_ElementManager.reset(new element::Manager(arg));
    m_SubElementManager.reset(new element::Manager(arg));
    m_LodStarts.push_back(100.0f);
    m_LodStarts.push_back(160.0f);
    m_LodStarts.push_back(200.0f);
    for (s32 i = 0; i < DIVISOR_COUNT; i++) {
        m_Divisors[0][i] = 1;
    }
    for (s32 i = 0; i < DIVISOR_COUNT; i++) {
        m_Divisors[1][i] = 2;
    }
    for (s32 i = 0; i < DIVISOR_COUNT; i++) {
        m_Divisors[2][i] = 4;
    }
}

bool SceneObj::destroy() {
    while (!m_UpdateObjs.empty()) {
        UpdateObj* obj = m_UpdateObjs.back();
        m_UpdateObjs.erase(std::remove(m_UpdateObjs.begin(), m_UpdateObjs.end(), obj), m_UpdateObjs.end());
        delete obj;
    }
    while (!m_Models.empty()) {
        removeModel(m_Models.back());
    }
    m_Manager->delayDelete(this);
    return false;
}

void SceneObj::removeModel(ModelObj* model) {
    m_Models.erase(std::remove(m_Models.begin(), m_Models.end(), model), m_Models.end());
    m_Manager->delayDelete(model);
}

void SceneObj::_update(bool serial) {
    u64 flags = m_Manager->m_UpdateFlags;
    bool parallel = (flags & 4) != 0;
    bool parallelWorld = (flags & 8) != 0;
    if (serial) {
        parallel = false;
        parallelWorld = false;
    }
    if ((flags & 1) != 0) {
        parallel = false;
        parallelWorld = false;
    }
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
        WorkerPool::run([&objs](std::atomic<int>* counter) {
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
    if (parallelWorld) {
        if (!m_Models.empty()) {
            WorkerPool::run([this](std::atomic<int>* counter) {
                s32 next = (*counter)++;
                s32 index = 0;
                for (auto it = m_Models.begin(), end = m_Models.end(); it != end; ++it) {
                    if (index == next) {
                        if (!(m_Manager->m_UpdateFlags & 0x800) || ((*it)->m_HideFlags & 7) == 0) {
                            (*it)->calcWorld();
                        }
                        next = (*counter)++;
                    }
                    index++;
                }
            });
        }
    } else {
        for (ModelObj* model : m_Models) {
            if (IsWorldCalculated(model, (m_Manager->m_UpdateFlags & 0x800) != 0)) {
                model->calcWorld();
            }
        }
    }
    SetElementView(m_ElementManager.get(), m_Camera, m_UsesSharedTarget);
    if (m_SubElementManager != nullptr) {
        SetElementView(m_SubElementManager.get(), m_Camera, m_UsesSharedTarget);
    }
}

// Incomplete: the queueing of the tasks is written as RenderObj::startTasks, whose test of the two
// functions does not give main's instructions; the function stays U.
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
        bool skipsHidden = (m_Manager->m_UpdateFlags & 0x800) != 0;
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

void SceneObj::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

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

void SceneObj::drawPost(CommandBuffer& buffer) {}

s32 SceneObj::_pickupCore(const element::Manager* manager) {
    element::List* list = m_Elements.get();
    if (m_Pass == 10) {
        return manager->pickup(list, element::MakeFilter([this](const element::Element* e) {
                                   return (m_CollectMask & e->m_CollectType) != 0;
                               }));
    }
    return manager->pickup(list, element::MakeFilter([this](const element::Element* e) {
                               return (e->m_CollectType & m_CollectMask) != 0 && IsOpaqueShader(e->m_ShaderType);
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

void SceneObj::addModel(ModelObj* model) {
    m_Models.push_back(model);
}

void SceneObj::addUpdateObj(UpdateObj* obj) {
    m_UpdateObjs.push_back(obj);
}

f32 SceneObj::getWidth() const {
    if (m_HasCustomSize) {
        return m_CustomWidth;
    }
    return m_Manager->getScreenWidth();
}

f32 SceneObj::getHeight() const {
    if (m_HasCustomSize) {
        return m_CustomHeight;
    }
    return m_Manager->getScreenHeight();
}

// Incomplete: only the level-of-detail parameters are written; the anisotropic filtering levels
// that follow (three per texture kind, from a table of names) are not decompiled yet (the function
// stays U).
void SceneObj::exchangeParams(ParamArchive& archive) {
    if ((m_UsesSharedTarget || m_ModelScene != nullptr) && !m_HasOwnParams) {
        return;
    }
    // FAKE: main has two lambdas without a std::function of their own between makeUpdateTask's
    // and the ForwardDefault constructor's ($_28, $_29); these local ones keep the numbers of
    // the later lambdas (FAKES.md).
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
    archive.popPrefix();
}

s32 SceneObjForwardOpaque::_pickupCore(const element::Manager* manager) {
    return manager->pickup(m_Elements.get(), element::MakeFilter([this](const element::Element* e) {
                               return (e->m_CollectType & m_CollectMask) != 0 && IsOpaqueShader(e->m_ShaderType) &&
                                      e->m_BlendType == 0;
                           }),
                           element::MakeCompare([](const element::Element* a, const element::Element* b) {
                               return a->m_Depth < b->m_Depth;
                           }));
}

// Incomplete: only the depth state is written; the rest of the constructor (SceneObj's inlined
// constructor and the set-up at 0x710032f32c) is not decompiled yet (the function stays U).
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

s32 SceneObjForwardDefault::_pickupCore(const element::Manager* manager) {
    u32 lateFlag = m_PicksLateElements ? 0x10000 : 0;
    return manager->pickup(m_Elements.get(), element::MakeFilter([this, lateFlag](const element::Element* e) {
                               return (e->m_CollectType & m_CollectMask) != 0 && IsOpaqueShader(e->m_ShaderType) &&
                                      e->m_BlendType != 0 && (e->m_Flags & 0x10000) == lateFlag;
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
                               if ((a->m_Flags & 0x600) != 0 || (b->m_Flags & 0x600) != 0) {
                                   Shape* shapeA = a->m_Owner.get<Shape>();
                                   Shape* shapeB = b->m_Owner.get<Shape>();
                                   if (shapeA != nullptr && shapeB != nullptr && shapeA->m_Model == shapeB->m_Model) {
                                       u32 orderA = ((a->m_Flags & 0x400) ? 100 : 0) | ((a->m_Flags & 0x200) ? 10 : 0);
                                       u32 orderB = ((b->m_Flags & 0x400) ? 100 : 0) | ((b->m_Flags & 0x200) ? 10 : 0);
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

// Incomplete: the drawing of the depth copy before the scene is not decompiled yet (the function
// stays U).
void SceneObjForwardDefault::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
    if (m_EnablesPostDraw) {
        _postDraw(buffer, -1);
    }
}

// Incomplete: only the pickup is written; the drawing of the picked elements is not decompiled yet.
void SceneObjForwardDefault::_postDraw(CommandBuffer& buffer, int taskIndex) {
    element::List list;
    getElementScene()->m_ElementManager->pickup(
        &list, element::MakeFilter([this](const element::Element* e) {
            return (e->m_CollectType & m_CollectMask) != 0 && e->m_BlendType == 2 && e->m_ShaderType == 13;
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
            if ((a->m_Flags & 0x600) != 0 || (b->m_Flags & 0x600) != 0) {
                Shape* shapeA = a->m_Owner.get<Shape>();
                Shape* shapeB = b->m_Owner.get<Shape>();
                if (shapeA != nullptr && shapeB != nullptr && shapeA->m_Model == shapeB->m_Model) {
                    u32 orderA = ((a->m_Flags & 0x400) ? 100 : 0) | ((a->m_Flags & 0x200) ? 10 : 0);
                    u32 orderB = ((b->m_Flags & 0x400) ? 100 : 0) | ((b->m_Flags & 0x200) ? 10 : 0);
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
}

namespace {

// Lets `setup` write both buffers of `buffer`.
void FillBuffers(UniformBuffer& buffer, const std::function<void(void*, size_t)>& setup) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(buffer.m_Buffers[buffer.m_Current].Map(), buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].Unmap();
        buffer.m_Current ^= 1;
    }
}

}  // namespace

SceneObjAfterPP::SceneObjAfterPP(Manager& manager) : SceneObj(manager) {
    for (s32 i = 0; i < CONSTANT_COUNT; i++) {
        m_Constants[i] = nn::util::Vector3f::ConstantZero;
    }
    m_Uniform.initialize(m_Manager->m_BufferMemory, sizeof(m_Constants));
    FillBuffers(m_Uniform, [](void* data, size_t size) { std::memset(data, 0, size); });
    m_IsReady = true;
}

SceneObjAfterPP::~SceneObjAfterPP() {
    m_Uniform.finalize();
}

namespace {

// What the render objects are sent (event 12) before a scene that picks collect types 2 or 4
// draws. Only the command buffer is traced.
struct SceneDrawEvent {
    u64 pad_00[5] = {};
    s32 pad_28 = 0;
    CommandBuffer* m_Buffer = nullptr;  // 0x30
    std::string m_Name;                 // 0x38
};

}  // namespace

// Stays U (1908 bytes against 1900): main tests m_UsesSharedTarget and m_ModelScene with two
// branches where the first drawsDepthFirst() is folded into a flag here, loads the command
// buffer's index after the frame buffer's colour count in the copies of
// FrameBuffer::setRenderTargets, and lays out the depth target's choice before the depth is drawn
// the other way round.
bool SceneObj::drawMain(CommandBuffer& buffer, int taskIndex) {
    // The elements are drawn as one list, rather than by the element manager's tasks.
    bool drawsList = true;
    if (m_ModelScene == nullptr) {
        drawsList = (m_Manager->m_UpdateFlags & 0x10) == 0 || taskIndex >= 0;
    }
    if (drawsDepthFirst()) {
        drawsList = true;
    }
    if ((m_CollectMask & 6) != 0) {
        {
            SceneDrawEvent event;
            event.m_Buffer = &buffer;
            m_Renderer->sendEvent(12, &event);
        }
        LightList* lights = m_Manager->m_Renderer->m_LightList;
        nn::gfx::GpuAddress address;
        lights->m_Buffer.getGpuAddress(&address);
        size_t size = lights->getSize();
        buffer.current().SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
    }
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    if (m_UsesSharedTarget && !m_DrawsAlone) {
        {
            std::shared_ptr<FrameBuffer> frameBuffer = m_Manager->m_SceneFrameBuffer;
            frameBuffer->setRenderTargets(buffer);
        }
        m_Manager->setSceneViewport(buffer);
    } else {
        if (m_UsesSharedTarget) {
            std::shared_ptr<FrameBuffer> frameBuffer = m_Manager->m_SharedFrameBuffer;
            frameBuffer->setRenderTargets(buffer);
        } else {
            setRenderTargets(buffer);
        }
        m_Manager->setScreenViewport(buffer);
    }
    s32 variant = std::max(taskIndex, 0);
    // getElementScene(), written so that the model scene is the value replaced (main branches
    // here; the helper's form gives two selects).
    SceneObj* scene = m_ModelScene;
    if (scene == nullptr || m_CollectsModelScene) {
        scene = this;
    }
    element::Manager* manager = scene->m_ElementManager.get();
    _pickupCore(manager);
    if (drawsDepthFirst()) {
        setDepthTarget(buffer);
        m_DrawStep = 1;
        m_Renderer->clearDrawCache();
        m_SubElementManager->setDrawStep(m_DrawStep);
        m_Elements->setDrawStep(m_DrawStep);
        if (drawsList) {
            m_Elements->draw(buffer, variant, 0, 0x25);
        } else {
            element::Manager* sub = m_SubElementManager.get();
            sub->m_List = m_Elements.get();
            sub->drawPickedParallel(buffer, 0, 0x25);
            sub->m_List = nullptr;
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        m_DrawStep = 2;
        setRenderTargets(buffer);
    }
    m_Renderer->clearDrawCache();
    m_Elements->setDrawStep(m_DrawStep);
    if (!drawsList && manager->m_IsParallel) {
        element::Manager* owner = const_cast<element::Manager*>(m_Elements->m_Manager);
        const element::List* list = owner->m_List;
        owner->m_List = m_Elements.get();
        owner->drawPickedParallel(buffer, 0, 0x25);
        owner->m_List = list;
    } else {
        m_Elements->draw(buffer, variant, m_StateMask, 0x25);
    }
    if (m_DrawStep == 2) {
        m_DrawStep = 0;
    }
    return true;
}

void SceneObjAfterPP::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

void SceneObjAfterPP::prepareDraw() {
    SceneObj::prepareDraw();
}

bool SceneObjAfterPP::drawMain(CommandBuffer& buffer, int taskIndex) {
    // The command buffer's index is read before the address is fetched, as in main.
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

void SceneObjAfterPP::drawPost(CommandBuffer& buffer) {}

void SceneObjAfterPP2D::_setup() {
    util::InitializeDepthStencilState(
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
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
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
        },
        &m_Finalizer);
    m_DrawHook = [this](CommandBuffer& buffer) { buffer.current().SetDepthStencilState(&m_MaskClear); };
}

s32 SceneObjAfterPP2D::_pickupCore(const element::Manager* manager) {
    return manager->pickup(m_Elements.get(), element::MakeFilter([this](const element::Element* e) {
                               return (e->m_ShaderType != 0x25) & ((m_CollectMask & e->m_CollectType) != 0);
                           }));
}

void SceneObjAfterPP2D::calc() {
    SceneObjAfterPP::calc();
}

void SceneObjAfterPP2D::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

void SceneObjAfterPP2D::prepareDraw() {
    SceneObj::prepareDraw();
}

// Stays U (648 bytes, as main): in setDepthTarget main tests the depth view for null once after
// m_DepthBuffer's and once after the frame buffer's, in a block of its own at the end of the
// function; here the two loads of m_Targets share a block. Tried: the choice written as an
// if/else in either order, as a conditional expression, with `&m_Targets[0]`, with the frame
// buffer's part out of line, and as two calls of a helper (which is then not inlined).
bool SceneObjAfterPP2D::drawMain(CommandBuffer& buffer, int taskIndex) {
    element::List list{};
    s32 count = m_SourceScene->m_ElementManager->pickup(
        &list, element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 0x25; }),
        element::MakeCompare([](const element::Element* a, const element::Element* b) { return CompareByRank(a, b); }));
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
        list.draw(buffer, taskIndex, 4, 0x25);
    }
    SceneObjAfterPP::drawMain(buffer, taskIndex);
    return true;
}

void SceneObjAfterPP2D::drawPost(CommandBuffer& buffer) {}

SceneObjOrthoClipZ::SceneObjOrthoClipZ(Manager& manager) : SceneObj(manager) {
    m_ClipElements.reset(new element::List);
}

SceneObjOrthoClipZ::~SceneObjOrthoClipZ() {}

void SceneObjOrthoClipZ::calc() {
    SceneObj::calc();
    m_ElementManager->m_ViewMode = 2;
}

void SceneObjOrthoClipZ::prepareDraw() {
    SceneObj* scene = m_ModelScene;
    if (scene == nullptr) {
        CollectModels(m_Models, m_ElementManager.get(), m_Pass, true);
    } else if (m_CollectsModelScene) {
        scene->waitUpdateTask();
        CollectModels(scene->m_Models, m_ElementManager.get(), m_Pass, true);
    }
}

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

// Incomplete: only the pickups of the clipped elements are written; the drawing around them (the
// same steps as SceneObj::drawMain) is not decompiled yet (the function stays U).
bool SceneObjOrthoClipZ::drawMain(CommandBuffer& buffer, int taskIndex) {
    element::Manager* manager = getElementScene()->m_ElementManager.get();
    _pickupCore(manager);
    if (m_ClipsDepth) {
        element::List* list = m_ClipElements.get();
        if (m_ModelScene == nullptr) {
            manager->pickup(list, element::MakeFilter([this](const element::Element* e) {
                                return e->m_ShaderType == 0x31 && (e->m_CollectType & m_CollectMask) != 0;
                            }),
                            element::MakeCompare([](const element::Element* a, const element::Element* b) {
                                return a->m_Depth > b->m_Depth;
                            }));
        } else {
            manager->pickup(list, element::MakeFilter([this](const element::Element* e) {
                                return e->m_ShaderType == 0x31 && (e->m_CollectType & m_CollectMask) != 0;
                            }),
                            element::MakeCompare([](const element::Element* a, const element::Element* b) {
                                return a->m_Depth > b->m_Depth;
                            }));
        }
    }
    // FAKE: main has a lambda without a std::function of its own between
    // SceneObjAfterPP2D::_setup's and SceneObjOffscreen::_setup's ($_35); this local one keeps the
    // numbers of the later lambdas (FAKES.md).
    auto drawClipped = [this, &buffer, taskIndex]() { return SceneObj::drawMain(buffer, taskIndex); };
    return drawClipped();
}

// Incomplete: the members' initial values are not written; only the call of _setup is (the
// function stays U).
SceneObjOffscreen::SceneObjOffscreen(Manager& manager) : SceneObj(manager) {
    _setup();
}

void SceneObjOffscreen::_setup() {
    util::InitializeDepthStencilState(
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
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_MaskClear,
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
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_MaskMark,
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
        },
        &m_Finalizer);
}

// Incomplete: only the pickup is written; the drawing of the picked elements is not decompiled yet
// (the function stays U).
void SceneObjOffscreen::overWriteAlpha(CommandBuffer& buffer) {
    m_ElementManager->pickup(element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 13; }), 0);
}

// Incomplete: only the pickup is written; the drawing of the mask is not decompiled yet (the
// function stays U).
void SceneObjOffscreen::writeStencilMask(CommandBuffer& buffer, bool first, bool second) {
    getElementScene()->m_ElementManager->pickup(
        m_Elements.get(), element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 0x25; }),
        element::MakeCompare([](const element::Element* a, const element::Element* b) { return CompareByRank(a, b); }));
}

s32 SceneObjOffscreen::_pickupCore(const element::Manager* manager) {
    return manager->pickup(m_Elements.get(), element::MakeFilter([this](const element::Element* e) {
                               return (e->m_CollectType & m_CollectMask) != 0 && IsOpaqueShader(e->m_ShaderType);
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
                               if (a->m_BlendType == 0) {
                                   return a->m_Depth < b->m_Depth;
                               }
                               return a->m_Depth > b->m_Depth;
                           }));
}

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

SceneObjForwardOpaque::~SceneObjForwardOpaque() {}

SceneObjAfterReflection::~SceneObjAfterReflection() {}

void SceneObjAfterReflection::draw(CommandBuffer& buffer) {
    if (m_Renderer->m_EnablesAfterReflection) {
        drawMain(buffer, -1);
        drawPost(buffer);
    }
}

void SceneObjAfterReflection::prepareDraw() {
    if (!m_Renderer->m_EnablesAfterReflection) {
        return;
    }
    SceneObj::prepareDraw();
    if (SceneObj::_pickupCore(getElementScene()->m_ElementManager.get()) > 0) {
        m_Renderer->m_HasAfterReflection = true;
    }
}

bool SceneObjAfterReflection::drawMain(CommandBuffer& buffer, int taskIndex) {
    bool drawn = m_Renderer->m_EnablesAfterReflection;
    if (drawn) {
        SceneObj::drawMain(buffer, taskIndex);
    }
    return drawn;
}

void SceneObjAfterReflection::drawPost(CommandBuffer& buffer) {}

s32 SceneObjAfterReflection::_pickupCore(const element::Manager* manager) {
    return m_Elements->m_Elements.size();
}

}  // namespace gfx
