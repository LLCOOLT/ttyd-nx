#pragma once

// A battle effect (RTTI wld::btl::effect::Effect): one eft effect that the battle places and
// shows, named by an effect::EffectHandle. Only what the status effects (BattleStatusEffectMain)
// read and write is mapped.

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
}

namespace wld {
namespace btl {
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


// The node of an effect's class in the type tree (Effect::getType); the root has no parent.
struct EffectType {
    explicit EffectType(const EffectType* parent) : m_Parent(parent) {}
    const EffectType* m_Parent;
};

// What owns the battle's effects (RTTI wld::btl::effect::Manager; BattleWork::m_EffectManager).
class Manager {
public:
    explicit Manager(void* owner);
    virtual ~Manager();  // 0x71007ace48 (deleting 0x71007acf9c)

    // The effect called `name`, or null (0x71007ad068; main also has it inline in
    // btl::EffectHandle's name constructor).
    Effect* find(const char* name);

    // What the effects are made for (copied to Effect::m_Owner; not mapped).
    void* m_Owner;  // 0x8
    // The effects, linked through their node at Effect + 0x10.
    nn::util::IntrusiveList<Effect, nn::util::IntrusiveListBaseNodeTraits<Effect>> m_List;  // 0x10
    // FIXME: the effects' pool (FastAllocLite's vtable at 0x20, its pool at 0x28); the two
    // counts below are its m_Used and m_Capacity, read by ui::UIDamage.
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

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

// Effect::m_MoveMode: no move, a move of the btl::effect move natives.
const s32 EFFECT_MOVE_MODE_NONE = 0;
const s32 EFFECT_MOVE_MODE_MOVE = 1;

class Effect : public nn::util::IntrusiveListBaseNode<Effect>,
               public wld::chr::Param,
               public HandlePtr {
public:
    // An effect of `manager`, not started yet (0x71007aa124; Entry places it in the pool).
    explicit Effect(Manager* manager);
    ~Effect() override;  // 0x71007aa510 (deleting 0x71007aa630)

    // Slots 2-5 (0x71007acb2c, 0x71007a9c84, 0x71007a9f7c, 0x71007abab4; names invented): the
    // type node; the check that ends the effect once what it follows is gone, its time is over
    // or its eft effect ended (m_IsEnd); the frame; and the end that unlinks the effect and frees
    // it into the manager's pool (btl::effect::Delete).
    virtual const EffectType* getType();
    // The node of Effect in the type tree (a function-local static; Manager::find casts with it).
    static const EffectType* GetStaticType() {
        static const EffectType s_Type(nullptr);
        return &s_Type;
    }
    virtual void checkEnd();
    virtual void update();
    virtual void destroy();
    // Slots 6-54 follow ui::UIModel's slots 13-59 (names taken from there where the bodies
    // agree; the locator, bone, shader, bounding and shadow ones are empty here).
    virtual bool isReady();                                         // 0x71007acb80: true
    virtual void changeAnime(const char* name, s32 ch, bool force);  // 0x71007abd98
    virtual void deleteAnime(s32 ch);                               // 0x71007abe9c
    virtual bool isAnimeLooped(s32 ch);                             // 0x71007abf88
    virtual bool isAnimeLoopTiming(s32 ch);                         // 0x71007ac05c
    virtual void setAnimeSpeed(f32 speed, s32 ch);                  // 0x71007ac120
    virtual void setAnimeFrame(f32 frame, s32 ch);                  // 0x71007ac1e0
    virtual f32 getAnimeFrame(s32 ch);                              // 0x71007ac2c0
    virtual f32 getAnimeEndFrame(s32 ch);                           // 0x71007ac38c
    virtual void setAnimeAlpha(f32 alpha, s32 ch);                  // 0x71007ac458
    virtual const char* getAnimeName(s32 ch);                       // 0x71007acb88: null
    // Sets m_Hold (0x71007abb44; the flag's use is not traced).
    virtual void setHold(bool hold);
    virtual void setDefaultRotateOrder();                           // 0x71007abb50
    virtual void* createLocator(const char* name);                  // 0x71007acb90: null
    virtual void* findLocator(const char* name);                    // 0x71007acb98: null
    virtual void showLocator(const char* name);                     // 0x71007acba0
    virtual void hideLocator(const char* name);                     // 0x71007acba4
    virtual bool isLocatorVisible(const char* name);                // 0x71007acba8: false
    virtual void showBone(const char* name);                        // 0x71007acbb0
    virtual void hideBone(const char* name);                        // 0x71007acbb4
    virtual bool isBoneVisible(const char* name);                   // 0x71007acbb8: false
    virtual math::Vec3 getLocatorWorldPos(const char* name);        // 0x71007acbc0: zero
    virtual math::Vec3 getLocatorWorldRotate(const char* name);     // 0x71007acc44: zero
    virtual void setLocatorScale(const char* name, const math::Vec3& scale);    // 0x71007accc8
    virtual void setLocatorScale(const char* name, f32 x, f32 y, f32 z);        // 0x71007acccc
    virtual math::Vec3 getLocatorScale(const char* name);                       // 0x71007accd0: zero
    virtual void setLocatorTranslate(const char* name, const math::Vec3& pos);  // 0x71007acd54
    virtual void setLocatorTranslate(const char* name, f32 x, f32 y, f32 z);    // 0x71007acd58
    virtual math::Vec3 getLocatorTranslate(const char* name);                   // 0x71007acd5c: zero
    virtual void setLocatorRotate(const char* name, const math::Vec3& rot);     // 0x71007acde0
    virtual void setLocatorRotate(const char* name, f32 x, f32 y, f32 z);       // 0x71007acde4
    // FIXME: main's body is a bare return (no value is made).
    virtual math::Vec3 getLocatorRotate(const char* name);                      // 0x71007acde8
    virtual void enableLocator(const char* name);                   // 0x71007acdec
    virtual void setShaderParam(f32 value, const char* name);       // 0x71007acdf0
    virtual void setShaderParam(const char* name, const math::Vec3& value);  // 0x71007acdf4
    virtual void setBoundingTypeDynamic();                          // 0x71007acdf8
    virtual void setBoundingTypeDefault();                          // 0x71007acdfc
    virtual void setOpaque();                                       // 0x71007ace00
    virtual void disableShadow();                                   // 0x71007ace04
    virtual void enableShadow();                                    // 0x71007ace08
    virtual void calcAnimNow();                                     // 0x71007ace0c
    virtual void setDisplayTypeLayer();                             // 0x71007abc6c
    // Draws the eft effect in the layer view (eft::SetDrawViewFlag 0x100; 0x71007abd70).
    virtual void setDrawViewLayer();
    virtual void enableUpdateOptimize();                            // 0x71007ace10
    virtual void disableUpdateOptimize();                           // 0x71007ace14
    // An empty slot between disableUpdateOptimize and enableSoundSignal (0x71007ace18).
    virtual void resetUpdateOptimize();
    // Give the eft effect a sound signal target, and delete it (0x71007ac93c, 0x71007aca1c).
    virtual void enableSoundSignal();
    virtual void disableSoundSignal();
    virtual void setSoundSignalAddName(const char* name);           // 0x71007ace1c
    // Sets m_IsBehind while the effect is past m_BehindDepth in the camera's view
    // (0x71007aca64).
    virtual void updateBehind();

    // Makes the effect follow the unit `unit` (0x71007ac534).
    void setFollowUnit(HandlePtr* unit, bool follow, bool arg2, bool arg3);
    // Makes the effect follow the locator `locator` of a unit's part, of a battle item or of a
    // map object (0x71007ac5b4, 0x71007ac74c, 0x71007ac844).
    void setFollowParts(unit::UNITPARTS* parts, const char* locator, bool posOnly, bool arg3, bool arg4);
    void setFollowItem(item::Item* item, const char* locator, bool posOnly, bool arg3);
    void setFollowMobj(mobj::Mobj* mobj, const char* locator, bool posOnly, bool arg3);
    // Fades the eft effect out and forgets it (0x71007a9f34).
    void kill();

    // The first emitter of the eft effect that shows a model, or null.
    eft::ModelEmitter* getModelEmitter() const;

    // 0x00: HandlePtr (primary base), 0x10: IntrusiveListBaseNode<Effect>, 0x20: wld::chr::Param
    // The manager's owner (Manager + 0x8) and the manager.
    void* m_Owner;       // 0x6a8
    Manager* m_Manager;  // 0x6b0
    u8 pad_6b8[0x6c0 - 0x6b8];
    // Not mapped: laid out and set up like the bound of a character (chr::Bound, Chr + 0xa10),
    // with nothing at its owner's place. A struct of its own: the constructor addresses its zeros
    // from the effect, each on its own.
    struct {
        u8 pad_6c0[0x6d0 - 0x6c0];
        u8 m_Unk6d0[0x72c - 0x6d0] = {};
        f32 m_Unk72c = 0.07f;
        f32 m_Unk730 = 0.07f;  // 0x730 (chr::Bound::fallGravity)
        u8 m_Unk734[0x750 - 0x734] = {};
        f32 m_Unk750 = 1.0f;  // 0x750 (chr::Bound::gravity)
        f32 m_Unk754 = 1.0f;  // 0x754 (chr::Bound::damping)
        f32 m_Unk758 = 1.0f;  // 0x758 (chr::Bound::bounce)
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
    bool m_Hold = false;      // 0xc00 (setHold)
    bool m_IsBehind = false;  // 0xc01 (updateBehind)
    bool m_Hidden = false;    // 0xc02: checked alongside m_IsBehind for follow visibility
    u8 pad_c03[0xc04 - 0xc03];
    f32 m_BehindDepth = 0.0f;       // 0xc04
    bool m_CheckBehind = false;    // 0xc08
    bool m_NoCheckBehind = false;  // 0xc09
    bool m_Unkc0a = false;         // 0xc0a
    u8 pad_c0b[0xc0c - 0xc0b];
    // The frames left before the effect fades out, when above 0.
    f32 m_LifeTime = 0.0f;  // 0xc0c
    u64 m_Unkc10 = 0;       // 0xc10
    u8 pad_c18[0xc20 - 0xc18];
    math::Mtx43 m_FollowMtx;        // 0xc20
    bool m_UseFollowMtx = false;    // 0xc60
    u8 pad_c61[0xc64 - 0xc61];
    u32 m_Unkc64 = 0;  // 0xc64
    u32 m_Unkc68 = 0;  // 0xc68
    u32 m_Unkc6c = 0;  // 0xc6c
    // The effect this one follows, its locator, and the flags. Each followed thing is a struct of
    // its own in main (the bools are addressed from the handle).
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
        bool m_Follow = false;                     // 0xcc0
        bool m_FollowScale = false;                // 0xcc1 (actually pos-only when true)
        bool m_FollowUnitArg2 = false;  // 0xcc2 (setFollowUnit's third argument; ignores visibility)
        bool m_FollowUnitArg3 = false;     // 0xcc3
        bool m_FollowUnitDisable = false;  // 0xcc4
    };
    // The unit's part the effect follows, the locator of its model, and the flags.
    struct {
        unit::PartsHandle m_FollowParts;         // 0xcc8
        gfx::lct::Locator* m_FollowPartsLocator = nullptr;  // 0xce8
        bool m_FollowPartsOn = false;                       // 0xcf0
        bool m_FollowPartsPosOnly = false;                  // 0xcf1
        bool m_FollowPartsArg3 = false;                     // 0xcf2
        bool m_FollowPartsArg4 = true;                      // 0xcf3
    };
    // Followed ui::UIModel (m_FollowOther0) and wld::chr::Chr (m_FollowOther1).
    struct {
        ui::UIHandle m_FollowOther0;              // 0xcf8
        gfx::lct::Locator* m_FollowOther0Locator = nullptr;  // 0xd18
        bool m_FollowOther0On = false;                       // 0xd20
        bool m_FollowOther0PosOnly = false;                  // 0xd21
        bool m_FollowOther0IgnoreVisible = false;            // 0xd22
        bool m_FollowOther0CalcAnim = true;                  // 0xd23
    };
    struct {
        map::MapHandle m_FollowOther1;            // 0xd28
        gfx::lct::Locator* m_FollowOther1Locator = nullptr;  // 0xd48
        bool m_FollowOther1On = false;                       // 0xd50
        bool m_FollowOther1PosOnly = false;                  // 0xd51
        bool m_FollowOther1IgnoreVisible = false;            // 0xd52
    };
    // The battle item the effect follows, whether it follows it and its scale, and whether only
    // its position (the item's Init state sets them).
    struct {
        item::ItemHandle m_FollowItem;          // 0xd58
        gfx::lct::Locator* m_FollowItemLocator = nullptr;  // 0xd78
        // Set to the locator's name when the item has no model yet.
        std::string m_FollowItemLocatorName = "";  // 0xd80
        bool m_FollowItemOn = false;               // 0xd98
        bool m_FollowItemScale = false;            // 0xd99
        bool m_FollowItemPosOnly = false;          // 0xd9a
    };
    // The same for a map object.
    struct {
        mobj::MobjHandle m_FollowMobj;          // 0xda0
        gfx::lct::Locator* m_FollowMobjLocator = nullptr;  // 0xdc0
        std::string m_FollowMobjLocatorName = "";          // 0xdc8
        bool m_FollowMobjOn = false;                       // 0xde0
        bool m_FollowMobjScale = false;                    // 0xde1
        bool m_FollowMobjPosOnly = false;                  // 0xde2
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
        math::Vec3 m_Unke80;  // 0xe80 (zero after construction; not traced)
    };
    u8 pad_e90[0xea0 - 0xe90];
    // EFFECT_MOVE_MODE_*
    s32 m_MoveMode;  // 0xea0
    u8 pad_ea4[0xeb0 - 0xea4];
};
static_assert(sizeof(Effect) == 0xeb0, "Effect layout");
static_assert(offsetof(Effect, m_Owner) == 0x6a8, "Effect layout");
static_assert(offsetof(Effect, m_UseFollowMtx) == 0xc60, "Effect layout");
static_assert(offsetof(Effect, m_FollowPartsLocator) == 0xce8, "Effect layout");
static_assert(offsetof(Effect, m_FollowOther1Locator) == 0xd48, "Effect layout");
static_assert(offsetof(Effect, m_FollowPos) == 0xe00, "Effect layout");
static_assert(offsetof(Effect, m_MoveMode) == 0xea0, "Effect layout");

// Starts the effect `label` under the name `name` at `pos` (display units), rotated by `rot`,
// scaled by `scale` (0x71007ad14c).
EffectHandle Entry(Manager* owner, const char* name, const char* label, const math::Vec3& pos,
                   f32 scale, const math::Vec3& rot);
// Starts the effect `label` under the name `name` on the locator `locator` of `parts`
// (0x71007ad388).
EffectHandle Entry(Manager* owner, const char* name, const char* label, unit::UNITPARTS* parts,
                   const char* locator);

}  // namespace effect
}  // namespace btl
}  // namespace wld
