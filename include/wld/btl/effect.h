#pragma once

// The effects of a battle (RTTI wld::btl::effect::Effect, named by an effect::EffectHandle) and the manager
// that owns them. Each is one eft effect that the battle places, moves and shows.

#include <string>

#include "collision/fast_alloc.h"
#include "eft/handle.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"
#include "util/handle.h"
#include "wld/btl/handle.h"
#include "wld/btl/map/map.h"
#include "wld/btl/unit/parts_handle.h"
#include "wld/btl/unit/unit_handle.h"
#include "wld/chr/chr.h"
#include "wld/handle.h"

namespace eft {
class ModelEmitter;
}

namespace gfx {
namespace lct {
class Locator;
}
}  // namespace gfx

namespace wld {
namespace btl {

class BattleWork;

namespace unit {
class UNITPARTS;
}
namespace item {
class Item;
}
namespace mobj {
class Mobj;
}

namespace effect {

class Effect;

/** The node of an effect's class in the type tree (Effect::getType); the root has no parent. */
struct EffectType {
    explicit EffectType(const EffectType* parent) : m_Parent(parent) {}
    const EffectType* m_Parent;
};

/** What owns the battle's effects (RTTI wld::btl::effect::Manager; BattleWork::m_EffectManager). */
class Manager {
public:
    explicit Manager(BattleWork* work);
    virtual ~Manager();

    /** The effect called `name`, or null. */
    Effect* find(const char* name);

    // The battle the effects belong to.
    BattleWork* m_BattleWork;  // 0x8
    // The effects, linked through their node at Effect + 0x10.
    nn::util::IntrusiveList<Effect, nn::util::IntrusiveListBaseNodeTraits<Effect>> m_List;  // 0x10
    // The effects' pool. The two counts are its m_Used and m_Capacity, read by ui::UIDamage.
    union {
        util::FastAllocLite<Effect, 0> m_Alloc;  // 0x20
        struct {
            u8 pad_20[0x38 - 0x20];
            // The effects alive and the most the pool holds (ui::UIDamage starts no more within
            // 100 of the limit).
            u16 m_EffectCount;  // 0x38
            u16 m_EffectMax;    // 0x3a
        };
    };
};
static_assert(sizeof(Manager) == 0x48, "Manager layout");
static_assert(offsetof(Manager, m_EffectMax) == 0x3a, "Manager layout");
// The name the rest of the battle code knows the manager by.
typedef Manager EffectManager;

// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its
// own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

// Effect::m_MoveMode: no move, a move of the btl::effect move natives.
const s32 EFFECT_MOVE_MODE_NONE = 0;
const s32 EFFECT_MOVE_MODE_MOVE = 1;

/** An effect of the battle: the eft effect it plays and what it follows. */
class Effect : public nn::util::IntrusiveListBaseNode<Effect>,
               public wld::chr::Param,
               public HandlePtr {
public:
    /** An effect of `manager`, not started yet (Entry places it in the pool). */
    explicit Effect(Manager* manager);
    ~Effect() override;

    /**
     * Slots 2-5 (names invented): the type node; the check that ends the effect once what it follows is gone,
     * its time is over or its eft effect ended (m_IsEnd); the frame; and the end that unlinks the effect and
     * frees it into the manager's pool (btl::effect::Delete).
     */
    virtual const EffectType* getType();
    /** The node of Effect in the type tree (a function-local static; Manager::find casts with it). */
    static const EffectType* GetStaticType() {
        static const EffectType s_Type(nullptr);
        return &s_Type;
    }
    virtual void checkEnd();
    virtual void update();
    virtual void destroy();
    /**
     * Slots 6-54 follow ui::UIModel's slots 13-59 (names taken from there where the bodies
     * agree; the locator, bone, shader, bounding and shadow ones are empty here).
     */
    virtual bool isReady();                                         // true
    virtual void changeAnime(const char* name, s32 ch, bool force);
    virtual void deleteAnime(s32 ch);
    virtual bool isAnimeLooped(s32 ch);
    virtual bool isAnimeLoopTiming(s32 ch);
    virtual void setAnimeSpeed(f32 speed, s32 ch);
    virtual void setAnimeFrame(f32 frame, s32 ch);
    virtual f32 getAnimeFrame(s32 ch);
    virtual f32 getAnimeEndFrame(s32 ch);
    virtual void setAnimeAlpha(f32 alpha, s32 ch);
    virtual const char* getAnimeName(s32 ch);                       // null
    /** Sets m_FaceCamera. */
    virtual void setFaceCamera(bool hold);
    virtual void setDefaultRotateOrder();
    virtual void* createLocator(const char* name);                  // null
    virtual void* findLocator(const char* name);                    // null
    virtual void showLocator(const char* name);
    virtual void hideLocator(const char* name);
    virtual bool isLocatorVisible(const char* name);                // false
    virtual void showBone(const char* name);
    virtual void hideBone(const char* name);
    virtual bool isBoneVisible(const char* name);                   // false
    virtual math::Vec3 getLocatorWorldPos(const char* name);        // zero
    virtual math::Vec3 getLocatorLocalPos(const char* name);     // zero
    virtual void setLocatorScale(const char* name, const math::Vec3& scale);
    virtual void setLocatorScale(const char* name, f32 x, f32 y, f32 z);
    virtual math::Vec3 getLocatorScale(const char* name);                       // zero
    virtual void setLocatorTranslate(const char* name, const math::Vec3& pos);
    virtual void setLocatorTranslate(const char* name, f32 x, f32 y, f32 z);
    virtual math::Vec3 getLocatorTranslate(const char* name);                   // zero
    virtual void setLocatorRotate(const char* name, const math::Vec3& rot);
    virtual void setLocatorRotate(const char* name, f32 x, f32 y, f32 z);
    virtual math::Vec3 getLocatorRotate(const char* name);
    virtual void enableLocator(const char* name);
    virtual void setShaderParam(f32 value, const char* name);
    virtual void setShaderParam(const char* name, const math::Vec3& value);
    virtual void setBoundingTypeDynamic();
    virtual void setBoundingTypeDefault();
    virtual void setOpaque();
    virtual void disableShadow();
    virtual void enableShadow();
    virtual void calcAnimNow();
    virtual void setDisplayTypeLayer();
    /** Draws the eft effect in the layer view (eft::SetDrawViewFlag 0x100). */
    virtual void setDrawViewLayer();
    virtual void enableUpdateOptimize();
    virtual void disableUpdateOptimize();
    /** An empty slot between disableUpdateOptimize and enableSoundSignal. */
    virtual void resetUpdateOptimize();
    /** Give the eft effect a sound signal target, and delete it. */
    virtual void enableSoundSignal();
    virtual void disableSoundSignal();
    virtual void setSoundSignalAddName(const char* name);
    /** Sets m_IsBehind while the effect is past m_BehindDepth in the camera's view. */
    virtual void updateBehind();

    /** Makes the effect follow the unit `unit`. */
    void setFollowUnit(HandlePtr* unit, bool posOnly, bool ignoreVisible, bool unused);
    /**
     * Makes the effect follow the locator `locator` of a unit's part, of a battle item or of a map object.
     */
    void setFollowParts(unit::UNITPARTS* parts, const char* locator, bool posOnly, bool ignoreVisible, bool calcAnim);
    void setFollowItem(item::Item* item, const char* locator, bool posOnly, bool ignoreVisible);
    void setFollowMobj(mobj::Mobj* mobj, const char* locator, bool posOnly, bool ignoreVisible);
    /** Fades the eft effect out and forgets it. */
    void kill();

    /** The first emitter of the eft effect that shows a model, or null. */
    eft::ModelEmitter* getModelEmitter() const;

    // 0x00: HandlePtr (primary base), 0x10: IntrusiveListBaseNode<Effect>, 0x20: wld::chr::Param
    // The manager's owner (Manager + 0x8) and the manager.
    BattleWork* m_BattleWork;       // 0x6a8
    Manager* m_Manager;  // 0x6b0
    u8 pad_6b8[0x6c0 - 0x6b8];
    // Not mapped: laid out and set up like the bound of a character (chr::Bound, Chr + 0xa10),
    // with nothing at its owner's place. A struct of its own: the constructor addresses its zeros
    // from the effect, each on its own.
    struct {
        u8 pad_6c0[0x6d0 - 0x6c0];
        u8 reserved_6d0[0x72c - 0x6d0] = {};
        f32 reserved_72c = 0.07f;
        f32 reserved_730 = 0.07f;  // 0x730 (chr::Bound::fallGravity)
        u8 reserved_734[0x750 - 0x734] = {};
        f32 reserved_750 = 1.0f;  // 0x750 (chr::Bound::gravity)
        f32 reserved_754 = 1.0f;  // 0x754 (chr::Bound::damping)
        f32 reserved_758 = 1.0f;  // 0x758 (chr::Bound::bounce)
        u8 pad_75c[0x760 - 0x75c];
    };
    // The name the effect is found by (Manager::find; "noname" until Entry names it) and the
    // label of the eft effect (the constructor clears both).
    char m_Name[0x40] = {};   // 0x760
    char m_Label[0x40] = {};  // 0x7a0
    // Set once the effect is over (checkEnd); the manager destroys it.
    bool m_IsEnd = false;         // 0x7e0
    bool m_Visible = true;        // 0x7e1
    bool m_FollowHidden = false;  // 0x7e2: hidden because what it follows is hidden
    u8 pad_7e3[0x7e8 - 0x7e3];
    // The eft effect itself.
    eft::Handle m_Handle;  // 0x7e8 (0x18 bytes)
    // The animation played on each channel of the model the effect shows (changeAnime).
    char m_AnimeNames[16][0x40] = {};  // 0x800
    bool m_FaceCamera = false;      // 0xc00 (setFaceCamera)
    bool m_IsBehind = false;  // 0xc01 (updateBehind)
    bool m_Hidden = false;    // 0xc02: checked alongside m_IsBehind for follow visibility
    u8 pad_c03[0xc04 - 0xc03];
    f32 m_BehindDepth = 0.0f;       // 0xc04
    bool m_CheckBehind = false;    // 0xc08
    bool m_NoCheckBehind = false;  // 0xc09
    bool reserved_c0a = false;         // 0xc0a
    u8 pad_c0b[0xc0c - 0xc0b];
    // The frames left before the effect fades out, when above 0.
    f32 m_LifeTime = 0.0f;  // 0xc0c
    u64 reserved_c10 = 0;       // 0xc10
    u8 pad_c18[0xc20 - 0xc18];
    math::Mtx43 m_FollowMtx;        // 0xc20
    bool m_UseFollowMtx = false;    // 0xc60
    u8 pad_c61[0xc64 - 0xc61];
    u32 reserved_c64 = 0;  // 0xc64
    u32 reserved_c68 = 0;  // 0xc68
    u32 reserved_c6c = 0;  // 0xc6c
    // The effect this one follows, its locator, and the flags: whether it follows, only its position, and
    // also while it is hidden. The things below are followed the same way.
    struct {
        EffectHandle m_FollowEffect;              // 0xc70
        gfx::lct::Locator* m_FollowEffectLocator = nullptr;  // 0xc90
        bool m_FollowEffectOn = false;                       // 0xc98
        bool m_FollowEffectPosOnly = false;                  // 0xc99
        bool m_FollowEffectIgnoreVisible = false;            // 0xc9a
    };
    // The unit the effect follows, and whether it follows it.
    struct {
        unit::UnitHandle m_FollowUnit;  // 0xca0
        bool m_FollowUnitOn = false;                     // 0xcc0
        bool m_FollowUnitPosOnly = false;                // 0xcc1
        bool m_FollowUnitIgnoreVisible = false;  // 0xcc2
        bool reserved_cc3 = false;     // 0xcc3
        bool m_FollowUnitDisable = false;  // 0xcc4
    };
    // The unit's part the effect follows, the locator of its model, and the flags.
    struct {
        unit::PartsHandle m_FollowParts;         // 0xcc8
        gfx::lct::Locator* m_FollowPartsLocator = nullptr;  // 0xce8
        bool m_FollowPartsOn = false;                       // 0xcf0
        bool m_FollowPartsPosOnly = false;                  // 0xcf1
        bool m_FollowPartsIgnoreVisible = false;                     // 0xcf2
        bool m_FollowPartsCalcAnim = true;                      // 0xcf3
    };
    // The part of the UI and the map the effect follows.
    struct {
        ui::UIHandle m_FollowUI;              // 0xcf8
        gfx::lct::Locator* m_FollowUILocator = nullptr;  // 0xd18
        bool m_FollowUIOn = false;                       // 0xd20
        bool m_FollowUIPosOnly = false;                  // 0xd21
        bool m_FollowUIIgnoreVisible = false;            // 0xd22
        bool m_FollowUICalcAnim = true;                  // 0xd23
    };
    struct {
        map::MapHandle m_FollowMap;            // 0xd28
        gfx::lct::Locator* m_FollowMapLocator = nullptr;  // 0xd48
        bool m_FollowMapOn = false;                       // 0xd50
        bool m_FollowMapPosOnly = false;                  // 0xd51
        bool m_FollowMapIgnoreVisible = false;            // 0xd52
    };
    // The battle item the effect follows (the item's Init state sets it).
    struct {
        item::ItemHandle m_FollowItem;          // 0xd58
        gfx::lct::Locator* m_FollowItemLocator = nullptr;  // 0xd78
        // Set to the locator's name when the item has no model yet.
        std::string m_FollowItemLocatorName = "";  // 0xd80
        bool m_FollowItemOn = false;               // 0xd98
        bool m_FollowItemPosOnly = false;            // 0xd99
        bool m_FollowItemIgnoreVisible = false;          // 0xd9a
    };
    // The battle map object the effect follows.
    struct {
        mobj::MobjHandle m_FollowMobj;          // 0xda0
        gfx::lct::Locator* m_FollowMobjLocator = nullptr;  // 0xdc0
        std::string m_FollowMobjLocatorName = "";          // 0xdc8
        bool m_FollowMobjOn = false;                       // 0xde0
        bool m_FollowMobjPosOnly = false;                    // 0xde1
        bool m_FollowMobjIgnoreVisible = false;                  // 0xde2
    };
    u8 pad_de8[0xdf0 - 0xde8];
    math::Vec3 m_FollowRotate;  // 0xdf0
    // Added to the followed place, and the scale given with it (SetFollowPos, SetFollowScale).
    math::Vec3 m_FollowPos;                                  // 0xe00
    math::Vec3 m_FollowScaleRate = math::Vec3(1.0f, 1.0f, 1.0f);  // 0xe10
    // The move of the btl::effect move natives (JumpPosition ... DivePosition): where it
    // started, where the effect is on it and where it ends; the frames left, the speeds, the
    // fall acceleration, the direction (degrees) and the distance on the ground, and -1 or 1 for
    // a move to the left or the right.
    struct {
        math::Vec3 m_MoveStart;     // 0xe20
        math::Vec3 m_MovePosition;  // 0xe30
        math::Vec3 m_MoveTarget;    // 0xe40
        f32 m_MoveFrame;      // 0xe50
        f32 m_MoveSpeed;      // 0xe54
        f32 m_FallAccel;      // 0xe58
        f32 m_JumpSpeed;      // 0xe5c
        f32 m_MoveAngle;      // 0xe60
        f32 m_MoveDistance;   // 0xe64
        // The frames played of a dive (DivePosition).
        f32 m_MoveCount;      // 0xe68
        s32 m_MoveDirection;  // 0xe6c
        u8 pad_e70[0xe80 - 0xe70];
        math::Vec3 reserved_e80;
    };
    u8 pad_e90[0xea0 - 0xe90];
    // EFFECT_MOVE_MODE_*
    s32 m_MoveMode;  // 0xea0
    u8 pad_ea4[0xeb0 - 0xea4];
};
static_assert(sizeof(Effect) == 0xeb0, "Effect layout");
static_assert(offsetof(Effect, m_BattleWork) == 0x6a8, "Effect layout");
static_assert(offsetof(Effect, m_UseFollowMtx) == 0xc60, "Effect layout");
static_assert(offsetof(Effect, m_FollowPartsLocator) == 0xce8, "Effect layout");
static_assert(offsetof(Effect, m_FollowMapLocator) == 0xd48, "Effect layout");
static_assert(offsetof(Effect, m_FollowPos) == 0xe00, "Effect layout");
static_assert(offsetof(Effect, m_MoveMode) == 0xea0, "Effect layout");

/**
 * Starts the effect `label` under the name `name` at `pos` (display units), rotated by `rot`, scaled by
 * `scale`.
 */
EffectHandle Entry(Manager* owner, const char* name, const char* label, const math::Vec3& pos,
                   f32 scale, const math::Vec3& rot);
/** Starts the effect `label` under the name `name` on the locator `locator` of `parts`. */
EffectHandle Entry(Manager* owner, const char* name, const char* label, unit::UNITPARTS* parts,
                   const char* locator);

}  // namespace effect
}  // namespace btl
}  // namespace wld
