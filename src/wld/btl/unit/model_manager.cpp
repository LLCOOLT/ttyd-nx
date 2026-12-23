// The battle's unit models (wld::btl::unit::ModelManager).

#include <stdio.h>
#include <string.h>

#include <new>
#include <string>

#include "wld/chr/kind_cast.h"
#include "snd/manager.h"
#include "wld/btl/unit/model.h"

namespace wld {
namespace btl {
namespace unit {

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) ModelManager* g_ModelManager = nullptr;

// Inlined into ModelManager::entry.
inline Model::Model(ModelManager* manager)
    : Chr(reinterpret_cast<chr::Owner*>(manager), nullptr), m_Group(manager->m_Group), m_Manager(manager),
      m_StateManager(this) {
    m_BoneWorldPos = nullptr;
    m_BoneNum = 0;
    m_MoveStartPosition = math::Vec3();
    m_MovePosition = math::Vec3();
    m_MoveTargetPosition = math::Vec3();
    // The non-zero store ends the scan that makes one memset of the zeros above; the model data's zeros
    // below are another (main emits the two blocks in this order).
    m_NextState = MODEL_STATE_MAIN;
    m_ModelData = nullptr;
    m_Placement = nullptr;
    m_FootstepEnabled = false;
    m_ShadowDisabled = false;
    m_ShadowOn = false;
    m_JumpStep = math::Vec3();
    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }
}

ModelManager::ModelManager(void* group) : m_Group(group), m_EntryCount(0) {
    m_ModelAlloc.Initialize(0x200, 0x20);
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
    Model* model = chr::KindCast<Model>(chr);
    model->~Model();
    m_ModelAlloc.Free(model);
}

// 0x71007a2908
ModelHandle ModelManager::entry(const char* name, const char* file) {
    Model* model = new (m_ModelAlloc.Alloc()) Model(this);
    m_ChrList.push_back(*model);
    char buf[16];
    std::string label;
    if (name != nullptr) {
        label.assign(name);
    } else {
        sprintf(buf, "unitmodel%d", m_EntryCount++);
        label = std::string(buf);
    }
    model->init(label.c_str(), file);
    return ModelHandle(model);
}

// The chr as a battle model, or null when it is none (KindCast with the failed walk tested first).
static inline Model* CastToModel(chr::Chr* chr) {
    if (chr != nullptr) {
        const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getDefaultParam());
        const chr::ChrType* target = Model::GetStaticType();
        if (type == target) {
            return static_cast<Model*>(chr);
        }
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            return nullptr;
        }
        return static_cast<Model*>(chr);
    }
    return nullptr;
}

// Whether the chr is in the scene and ready (not removed).
static inline bool IsLive(const chr::Chr& obj) {
    return obj.m_ExistState != chr::EXIST_STATE_REMOVED && obj.m_StateReady;
}

// 0x71007a2c00
Model* ModelManager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        Model* model = CastToModel(&chr);
        if (IsLive(*model) &&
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
// Kept (possibly original): explicit instantiation, the counterpart of the extern template in the field object unit.
template class util::FastAllocLite<wld::btl::unit::Model, 0>;
