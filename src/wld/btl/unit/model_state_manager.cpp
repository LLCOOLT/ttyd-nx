// The state machine of a unit's model (wld::btl::unit::ModelStateManager), and the members of
// wld::btl::unit::UNITPARTS that reach the part's model.

#include <memory>

#include "gfx/lct/locator.h"
#include "wld/base/model.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/state.h"

namespace wld {
namespace btl {
namespace unit {

ModelStateManager::ModelStateManager(Model* model)
    : StateManager(model, MODEL_STATE_NUM), m_Model(model) {
    m_States[MODEL_STATE_IDLE] = std::make_unique<state::Idle>("Idle", MODEL_STATE_IDLE);
    m_States[MODEL_STATE_INIT] = std::make_unique<state::Init>("Init", MODEL_STATE_INIT);
    m_States[MODEL_STATE_MAIN] = std::make_unique<state::Main>("Main", MODEL_STATE_MAIN);
    change(MODEL_STATE_IDLE);
}

ModelStateManager::~ModelStateManager() {}

// FAKE: wld::Handle::get() with the handle's serial read into a local, as in the natives of
// src/script/btl/unit_2.cpp that reach a part's model (docs/FAKES.md).
template <class T>
static T* GetObject(const util::Handle<T>& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    u64 serial = handle.m_Serial;
    return slot.serial == serial ? static_cast<T*>(slot.object) : nullptr;
}

// The locator called `name` on the current render object of the part's model, created if there
// is none yet; null without a model, a render object or such a bone.
static gfx::lct::Locator* FindLocator(UNITPARTS* p, const char* name) {
    if (Model* model = p->m_Model.get()) {
        if (wld::base::Model* base = GetObject(model->m_Model)) {
            if (gfx::models::DefaultObj* obj = base->getCurrentObj()) {
                return obj->m_Locators->find(name);
            }
        }
    }
    return nullptr;
}

const char* UNITPARTS::getAnimeName() {
    if (Model* model = GetObject(m_Model)) {
        return model->m_AnimeNames[0].c_str();
    }
    return "";
}

math::Vec3 UNITPARTS::getLocatorPos(const char* name) {
    math::Vec3 pos;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        pos = math::Vec3(locator->m_Translate->m_Vec);
    }
    return pos;
}

math::Vec3 UNITPARTS::getLocatorScale(const char* name) {
    math::Vec3 scale;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        scale = math::Vec3(locator->m_Scale->m_Vec);
    }
    return scale;
}

math::Vec3 UNITPARTS::getLocatorRotate(const char* name) {
    math::Vec3 rotate;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        rotate = math::Vec3(locator->m_Rotate->m_Vec);
    }
    return rotate;
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
