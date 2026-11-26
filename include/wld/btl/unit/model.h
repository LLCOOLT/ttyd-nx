#pragma once

// The model of a battle unit's part (RTTI wld::btl::unit::Model, a wld::chr::Chr), and the handle
// a part keeps to it (RTTI wld::btl::unit::ModelHandle). Their members are not mapped yet.

#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/handle.h"

namespace wld {
namespace btl {
namespace unit {

class Model : public chr::Chr {
public:
    virtual ~Model();

    // Textures of the material `material` (btl::unit::Set*TextureForBattle; 0x71007a1bbc onward).
    void setBakeFadeSrcTexture(const char* material, const char* texture);  // 0x71007a1bbc
    void setBakeFadeDstTexture(const char* material, const char* texture);  // 0x71007a1dac
    void setDetailTexture(const char* material, const char* texture);       // 0x71007a1f9c
};

// The ids the ModelStateManager constructor stores each state at.
enum ModelStateId {
    MODEL_STATE_IDLE = 0,
    MODEL_STATE_INIT = 1,
    MODEL_STATE_MAIN = 2,
    MODEL_STATE_NUM = 3,
};

// The state machine of a unit's model (RTTI wld::btl::unit::ModelStateManager, 0x48 bytes).
class ModelStateManager : public base::StateManager<Model, ModelStateId> {
public:
    explicit ModelStateManager(Model* model);  // 0x71007a3324
    ~ModelStateManager() override;  // 0x71007a3544 (deleting)

    Model* m_Model;  // 0x40: the owner again
};

class ModelHandle : public Handle<Model> {
public:
    // The script's ModelHandle::opAssign (0x710065a2dc, member-wise).
    // FAKE: only declared, with hidden visibility, until it is written (the registration takes
    // its address with adrp/add).
    __attribute__((visibility("hidden"))) ModelHandle& operator=(const ModelHandle& other);
};

}  // namespace unit
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/unit/model.cpp (the manager's destructor reaches the base's vtable
// through the GOT).
extern template class wld::base::StateManager<wld::btl::unit::Model, wld::btl::unit::ModelStateId>;
