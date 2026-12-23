#pragma once

// A battle map object (RTTI wld::btl::mobj::Mobj, a wld::mobj::MobjBase) and its state machine
// (RTTI wld::btl::mobj::MobjStateManager). Only what the state machine uses is mapped.

#include "types.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "wld/base/state.h"
#include "wld/fld/data.h"
#include "wld/mobj/mobj_base.h"

namespace wld {
namespace btl {

class BattleWork;

namespace mobj {

class Mobj;

/** The ids the MobjStateManager constructor stores each state at. */
enum MobjStateId {
    MOBJ_STATE_IDLE = 0,
    MOBJ_STATE_INIT = 1,
    MOBJ_STATE_MAIN = 2,
    MOBJ_STATE_NUM = 3,
};

/** A battle map object's state machine (RTTI wld::btl::mobj::MobjStateManager, 0x48 bytes). */
class MobjStateManager : public base::StateManager<Mobj, MobjStateId> {
public:
    explicit MobjStateManager(Mobj* mobj);
    ~MobjStateManager() override;

    Mobj* m_Mobj;  // 0x40: the owner again
};
static_assert(sizeof(MobjStateManager) == 0x48, "MobjStateManager layout");
static_assert(offsetof(MobjStateManager, m_Mobj) == 0x40, "MobjStateManager layout");

class Manager;

/** A map object of the battle's stage. */
class Mobj : public wld::mobj::MobjBase {
public:
    /** Made in a slot of the manager's pool. */
    explicit Mobj(Manager* manager);
    virtual ~Mobj();

    static const chr::ChrType* GetStaticType() {
        return chr::StaticChrType<Mobj, wld::mobj::MobjBase>();
    }

    /** The base updates while m_UpdateEnabled, then the state machine (slots 3 and 4). */
    void updateVisibility() override;
    void updateBefore() override;
    void* getDefaultParam() override;  // the type node (GetStaticType)

    /** Names the object `name` and loads the model of the map object model `modelId`. */
    void init(const char* name, const char* modelId);
    /** Sets the map object up once its models are loaded (the Init state's update). */
    void setup();
    /**
     * The world position of the locator `node` of the model's skeleton (zero without one;
     * btl::mobj::GetLocatorWorldPos).
     */
    math::Vec3 getLocatorWorldPos(const char* node);
    /**
     * Puts the model's fade back to the materials' own opacity (named after btl::stage
     * SetObjectModelFadeModeToOriginalOpacity).
     */
    void setModelFadeModeToOriginalOpacity();
    /** The bake fade of the material `material` (btl::mobj::BlendMM). */
    void setBakeFade(const char* material, f32 rate);
    /** The bake fade's source and destination textures of `material` (BlendMM). */
    void setBakeFadeSrcTexture(const char* material, const char* texture);
    void setBakeFadeDstTexture(const char* material, const char* texture);
    /**
     * The same from the textures of the model's own resource file ("<file>.bntx"): every sampler of `material`
     * whose name ends in "_MM" gets `texture` (btl::mobj::MineResBlendMM).
     */
    void setBakeFadeSrcTextureFromRes(const char* material, const char* texture);
    void setBakeFadeDstTextureFromRes(const char* material, const char* texture);
    /**
     * While the object plays its "展開" (open) animation: turns the open sounds already playing down by
     * SND_MOBJ_OPEN_VOLUME_RATE and keeps `sound` with them (the sound signal target's notifyVoice).
     */
    void addOpenSound(snd::Handle& sound);

    BattleWork* m_BattleWork;  // 0xf20: the manager's
    Manager* m_Manager;  // 0xf28
    MobjStateManager m_StateManager;  // 0xf30
    s32 m_NextState;  // 0xf78: the state the Init state changes to once the setup is done
    u8 pad_f7c[0xf80 - 0xf7c];
    // The record of the model (wld::fld::data::s_modelMobj).
    const fld::data::ModelSet* m_ModelData;  // 0xf80
    u8 pad_f88[0xf90 - 0xf88];
    // The turn and the offset of the object on what it rides (degrees; updateBefore).
    math::Vec3 m_RideRotate;  // 0xf90
    math::Vec3 m_RideOffset;  // 0xfa0
    // The scripted move (the btl::mobj Jump, Fall, Move and DivePosition natives): where it
    // started, where the object is, where it goes, the frames left, the speeds, the direction
    // (degrees), the distance, the frames run, which way along x it goes and whether it is on.
    math::Vec3 m_MoveStart;   // 0xfb0
    math::Vec3 m_MovePos;     // 0xfc0
    math::Vec3 m_MoveTarget;  // 0xfd0
    f32 m_MoveCount;  // 0xfe0
    f32 m_MoveSpeed;  // 0xfe4 (SetMoveSpeed)
    f32 m_FallAccel;  // 0xfe8 (SetFallAccel)
    f32 m_JumpSpeed;  // 0xfec (SetJumpSpeed): the vertical speed
    f32 m_MoveDir;    // 0xff0
    f32 m_MoveDistance;  // 0xff4
    f32 m_MoveFrame;  // 0xff8
    s32 m_MoveSide;   // 0xffc: 1 toward +x, -1 toward -x
    u8 pad_1000[0x1010 - 0x1000];
    // As BTLUNIT::m_JumpStep (the same place in the move block, 0x960 bytes later).
    math::Vec3 m_JumpStep;  // 0x1010
    u8 pad_1020[0x1030 - 0x1020];
    s32 m_Moving;  // 0x1030
    u8 pad_1034[0x1040 - 0x1034];
};
static_assert(sizeof(Mobj) == 0x1040, "Mobj layout");
static_assert(offsetof(Mobj, m_BattleWork) == 0xf20, "Mobj layout");
static_assert(offsetof(Mobj, m_RideOffset) == 0xfa0, "Mobj layout");
static_assert(offsetof(Mobj, m_MoveCount) == 0xfe0, "Mobj layout");
static_assert(offsetof(Mobj, m_Moving) == 0x1030, "Mobj layout");

}  // namespace mobj
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/mobj/mobj.cpp.
// Kept (possibly original): instantiated in another file, as in main.
extern template class wld::base::StateManager<wld::btl::mobj::Mobj, wld::btl::mobj::MobjStateId>;
