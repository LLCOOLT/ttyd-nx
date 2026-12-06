// The battle's unit models (wld::btl::unit::ModelManager).

#include <stdio.h>
#include <string.h>

#include <new>
#include <string>

#include "snd/manager.h"
#include "wld/btl/unit/model.h"

namespace wld {
namespace btl {
namespace unit {

__attribute__((visibility("hidden"))) ModelManager* g_ModelManager = nullptr;

// Inlined into ModelManager::entry.
inline Model::Model(ModelManager* manager)
    : Chr(reinterpret_cast<chr::Owner*>(manager), nullptr), m_Group(manager->m_Group), m_Manager(manager),
      m_StateManager(this) {
    m_NextState = MODEL_STATE_MAIN;
    m_BoneWorldPos = nullptr;
    m_BoneNum = 0;
    m_StarEffectSerial = 0;
    m_StarEffectIndex = 0;
    m_StarEffectTable = 0;
    m_StarEffect = nullptr;
    m_ModelData = nullptr;
    m_Placement = nullptr;
    m_FootstepEnabled = false;
    m_ShadowDisabled = false;
    m_ShadowOn = false;
    // TODO: the words at 0xfa8-0xfb0, 0xfd0-0xfd8 and 0x1010-0x1018 are cleared too (not
    // mapped).
    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }
}

// 0x71007a244c
ModelManager::~ModelManager() {
    m_ModelAlloc.Finalize();
}

// 0x71007a266c
void ModelManager::update() {
    if (m_Stopped) {
        return;
    }
    for (chr::Chr& chr : m_ChrList) {
        chr.updateVisibility();
    }
    drawDebugName();
    drawDebugState();
}

// 0x71007a26f0
void ModelManager::updateBefore() {
    if (m_Stopped) {
        return;
    }
    if (m_ChrList.empty()) {
        return;
    }
    for (chr::Chr& chr : m_ChrList) {
        chr.updateBefore();
    }
    for (auto it = m_ChrList.begin(); it != m_ChrList.end();) {
        auto current = it;
        ++it;
        chr::Chr& chr = *current;
        if (chr.m_ExistState == chr::EXIST_STATE_REMOVED || (chr.m_StatusFlags & chr::STATUS_REMOVABLE) != 0) {
            chr.attach();
        }
    }
}

// 0x71007a2790
void ModelManager::remove(chr::Chr* chr) {
    m_ChrList.erase(m_ChrList.iterator_to(*chr));
    Model* model = chr::DynamicCast<Model>(chr);
    model->~Model();
    m_ModelAlloc.Free(model);
}

// 0x71007a2908
ModelHandle ModelManager::entry(const char* name, const char* file) {
    Model* model = new (m_ModelAlloc.Alloc()) Model(this);
    m_ChrList.push_back(*model);
    std::string label;
    if (name != nullptr) {
        label.assign(name);
    } else {
        char buf[16];
        sprintf(buf, "unitmodel%d", m_EntryCount++);
        label = std::string(buf);
    }
    model->init(label.c_str(), file);
    return ModelHandle(model);
}

// 0x71007a2c00
Model* ModelManager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        Model* model = chr::DynamicCast<Model>(&chr);
        if (model->m_ExistState != chr::EXIST_STATE_REMOVED && model->m_StateReady &&
            strcmp(model->m_Name, name) == 0) {
            return model;
        }
    }
    return nullptr;
}

}  // namespace unit
}  // namespace btl
}  // namespace wld

// The manager's pool set-up, out of line here; BattleWork::init calls it (0x71007a2fc0).
template void util::FastAllocBase<wld::btl::unit::Model, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
// FAKE: explicit instantiation, the counterpart of the extern template in the field object unit.
template class util::FastAllocLite<wld::btl::unit::Model, 0>;
