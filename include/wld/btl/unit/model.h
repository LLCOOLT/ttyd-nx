#pragma once

// The model of a battle unit's part (RTTI wld::btl::unit::Model, a wld::chr::Chr), and the handle
// a part keeps to it (RTTI wld::btl::unit::ModelHandle). Their members are not mapped yet.

#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/manager.h"
#include "wld/fld/data.h"
#include "wld/handle.h"

namespace wld {
namespace btl {
namespace unit {

class Model;

// The placement of a unit's model (only what the status effects read is mapped).
struct ModelPlacement {
    u8 pad_0[0xd0];
    math::Vec3 m_Position;  // 0xd0
};
static_assert(offsetof(ModelPlacement, m_Position) == 0xd0, "ModelPlacement layout");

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
static_assert(sizeof(ModelStateManager) == 0x48, "ModelStateManager layout");
static_assert(offsetof(ModelStateManager, m_Model) == 0x40, "ModelStateManager layout");

class ModelManager;

class Model : public chr::Chr {
public:
    // Made in a slot of the manager's pool (inlined into ModelManager::entry).
    explicit Model(ModelManager* manager);
    ~Model() override = default;  // 0x71007a06a0

    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Model, chr::Chr>(); }

    // The base updates and the state machine, then the bones' world positions (slot 3;
    // 0x71007a08d8).
    void updateVisibility() override;
    // Plays the footstep the model's sound signal asked for, then the base updateBefore (slot 4;
    // 0x71007a0a6c).
    void updateBefore() override;
    void* getDefaultParam() override;  // 0x71007a218c: the type node (GetStaticType)

    // Names the model `name` and loads the battle model `modelId` (0x71007a0c1c).
    void init(const char* name, const char* modelId);
    // Textures of the material `material` (btl::unit::Set*TextureForBattle; 0x71007a1bbc onward).
    void setBakeFadeSrcTexture(const char* material, const char* texture);  // 0x71007a1bbc
    void setBakeFadeDstTexture(const char* material, const char* texture);  // 0x71007a1dac
    void setDetailTexture(const char* material, const char* texture);       // 0x71007a1f9c

    // Sets the model up once its models are loaded (the Init state's update).
    void setup();  // 0x71007a0f78
    // The model's shadow off and on (btl::unit::DisableShadow; 0x71007a165c, 0x71007a179c);
    // enableShadow does nothing while m_ShadowDisabled.
    void disableShadow();
    void enableShadow();
    // As the map objects' (0x71007a18f0).
    void setModelFadeModeToOriginalOpacity();

    void* m_Group;            // 0xf20: the manager's (ModelManager::m_Group)
    ModelManager* m_Manager;  // 0xf28
    ModelStateManager m_StateManager;  // 0xf30
    s32 m_NextState;  // 0xf78: the state the Init state changes to once the setup is done
    u8 pad_f7c[0xf80 - 0xf7c];
    // The record of the model (wld::fld::data::s_modelBattle; FindModelBattle).
    const fld::data::ModelData* m_ModelData;  // 0xf80
    // What the model is drawn at once it is set up (null before): the status effects follow
    // its position (display units, see ui::g_DispScale). It is the locator "Lct_Float" of the
    // model, when it has one.
    ModelPlacement* m_Placement;  // 0xf88
    // The model's footsteps are played (updateBefore).
    bool m_FootstepEnabled;  // 0xf90
    bool m_ShadowDisabled;  // 0xf91: set for the blur copies of a part's model (DispEntAnime)
    bool m_ShadowOn;        // 0xf92
    u8 pad_f93[0xf98 - 0xf93];
    // The world positions of the skeleton's bones, by bone index (through one more pointer),
    // and their number. The Smorg's swarm sits on them and hides a part's model by moving them
    // all to y -1000.
    math::Vec3** m_BoneWorldPos;  // 0xf98
    s32 m_BoneNum;                // 0xfa0
    u8 pad_fa4[0xfb0 - 0xfa4];
    // A move in progress (btl::model::JumpPosition, JumpContinue, FallPosition, MovePosition and
    // DivePosition): where it started and the position it has reached.
    math::Vec3 m_MoveStartPosition;  // 0xfb0
    math::Vec3 m_MovePosition;       // 0xfc0
    math::Vec3 m_MoveTargetPosition;  // 0xfd0
    f32 m_MoveFrame;      // 0xfe0
    f32 m_MoveSpeed;      // 0xfe4 (btl::model::SetMoveSpeed)
    f32 m_FallAccel;      // 0xfe8 (btl::model::SetFallAccel)
    f32 m_JumpSpeed;      // 0xfec (btl::model::SetJumpSpeed)
    // The move's direction on the XZ plane (degrees) and its length.
    f32 m_MoveAngle;      // 0xff0
    f32 m_MoveDistance;   // 0xff4
    // The frames DivePosition has run.
    f32 m_MoveElapsed;    // 0xff8
    s32 m_MoveDirection;  // 0xffc: 1 toward +X, -1 toward -X
    u8 pad_1000[0x1010 - 0x1000];
    // As BTLUNIT::m_JumpStep (the same place in the move block, 0x960 bytes later).
    math::Vec3 m_JumpStep;  // 0x1010
    u8 pad_1020[0x1030 - 0x1020];
    // 1 once a move native has started.
    s32 m_MoveMode;  // 0x1030
};
static_assert(sizeof(Model) == 0x1040, "Model layout");
static_assert(offsetof(Model, m_Group) == 0xf20, "Model layout");
static_assert(offsetof(Model, m_ShadowOn) == 0xf92, "Model layout");
static_assert(offsetof(Model, m_MoveFrame) == 0xfe0, "Model layout");
static_assert(offsetof(Model, m_MoveMode) == 0x1030, "Model layout");

// The battle's unit models (BattleWork::m_UnitModelManager).
class ModelManager : public chr::Manager {
public:
    // `group` is the battle work (BattleWork::init).
    explicit ModelManager(void* group);
    ~ModelManager() override;  // 0x71007a244c

    // As the item manager's (slots 2 to 4; 0x71007a266c, 0x71007a26f0, 0x71007a2790).
    void update() override;
    void updateBefore() override;
    void remove(chr::Chr* chr) override;

    // The set-up model called `name` that is not being removed, or null (0x71007a2c00).
    Model* find(const char* name);
    // Creates the model `name` ("unitmodel<n>" for null) of the battle model `file`
    // (0x71007a2908).
    class ModelHandle entry(const char* name, const char* file);

    // What the models are made with (copied to Model::m_Group; the class is not mapped).
    void* m_Group;  // 0x28
    // The models' slots (sizeof(Model) bytes each; BattleWork::init sizes it).
    util::FastAllocLite<Model, 0> m_ModelAlloc;  // 0x30 (0x28 bytes)
    // Counts the unnamed models, for their "unitmodel%d" names.
    s32 m_EntryCount;  // 0x58
};
static_assert(sizeof(ModelManager) == 0x60, "ModelManager layout");
static_assert(offsetof(ModelManager, m_Group) == 0x28, "ModelManager layout");
static_assert(offsetof(ModelManager, m_EntryCount) == 0x58, "ModelManager layout");

extern __attribute__((visibility("hidden"))) ModelManager* g_ModelManager;

// The record of the battle model `id` in "wld::fld::data::s_modelBattle" (0x71007a3660).
const fld::data::ModelData* FindModelBattle(const char* id);

class ModelHandle : public Handle<Model> {
public:
    ModelHandle() {}
    explicit ModelHandle(Model* model) : Handle<Model>(model) {}
    // FAKE: out of line (src/wld/fld/mobj/mobj.cpp) so that the vtable is reached through the GOT.
    virtual ~ModelHandle();
    // The script's ModelHandle::opAssign (0x710065a2dc, member-wise).
    // Kept (possibly original): hidden visibility: the registration takes its address directly.
    __attribute__((visibility("hidden"))) ModelHandle& operator=(const ModelHandle& other);
};

}  // namespace unit
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/unit/model.cpp (the manager's destructor reaches the base's vtable
// through the GOT).
// Kept (possibly original): instantiated in another file, as in main.
extern template class wld::base::StateManager<wld::btl::unit::Model, wld::btl::unit::ModelStateId>;
