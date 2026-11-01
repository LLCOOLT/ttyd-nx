#pragma once

// A character: anything that stands and moves in the world (players, partners, NPCs, map
// objects, items; RTTI wld::chr::Chr). Its bases are wld::Object at 0, the node of its manager's
// list at 0x10 and its parameters (wld::chr::Param) at 0x20. The constructor is at 0x710040f238.
// Only the members the script natives use are mapped; offsets in comments are from the character.

#include <memory>
#include <string>
#include <string_view>

#include "eft/handle.h"
#include "math/vector.h"
#include "nn/util/util_IntrusiveList.h"
#include "sys/system.h"
#include "types.h"
#include "wld/chr/model.h"
#include "wld/chr/pera_calculator.h"
#include "wld/chr/talk_anim.h"
#include "wld/chr/wind.h"
#include "wld/handle.h"

namespace as {
class Variable;
}

namespace wld {
namespace chr {

// Which way a character faces (the object at 0x8a0; the class name is not known).
class Direction {
public:
    bool isLeft() const;  // 0x710050cfe4
};

// What a character is and how it moves (RTTI wld::chr::Param; battle effects have one too). Where
// it ends is not known: the members up to 0x200 are placed here.
class Param {
public:
    math::Vec3 m_FirstPos;  // 0x20: where the character was placed
    math::Vec3 m_Position;  // 0x30
    math::Vec3 m_DispOffsetPos;  // 0x40: where the model is drawn, from the position
    u8 pad_50[0x60 - 0x50];
    math::Vec3 m_SetPos;      // 0x60: the position as last set from outside
    math::Vec3 m_SetPosPrev;  // 0x70
    u8 pad_80[0x90 - 0x80];
    math::Vec3 m_MoveVec;  // 0x90: the last frame's movement
    math::Vec3 m_HitOffsetPos;  // 0xa0
    u8 pad_b0[0xc0 - 0xb0];
    math::Vec3 m_Scale;  // 0xc0
    u8 pad_d0[0xe0 - 0xd0];
    math::Vec3 m_Rot;        // 0xe0
    math::Vec3 m_2ndRot;     // 0xf0
    math::Vec3 m_RotCenter;  // 0x100
    u8 pad_110[0x120 - 0x110];
    f32 m_AccessRangePlus;  // 0x120
    f32 m_HitHeight;  // 0x124
    f32 m_HitWidth;   // 0x128
    f32 m_HitDepth;   // 0x12c
    u8 pad_130[0x138 - 0x130];
    f32 m_Dir;         // 0x138
    f32 m_FirstDir;    // 0x13c
    f32 m_MoveSpeed;   // 0x140
    f32 m_RunSpeed;    // 0x144
    f32 m_AccelSpeed;  // 0x148
    u8 pad_14c[0x150 - 0x14c];
    math::Vec3 m_Velocity;  // 0x150
    s32 m_RotOrder;  // 0x160 (chr::ROTATE_*)
    f32 m_RenderHeight;  // 0x164
    f32 m_RenderWidth;   // 0x168
    f32 m_RenderDepth;   // 0x16c
    bool m_ImageFlip;      // 0x170
    bool m_SetDirDisabled; // 0x171
    u8 pad_172[0x1a0 - 0x172];
    // Where the player can access (talk to, open, ...) the character: a box around it.
    math::Vec3 m_AccessSize;       // 0x1a0
    math::Vec3 m_AccessOffsetPos;  // 0x1b0
    f32 m_AccessAngle;             // 0x1c0
    u8 pad_1c4[0x1d0 - 0x1c4];
    math::Vec3 m_AccessBaseSize;   // 0x1d0: the size as last set by the script
    u8 pad_1e0[0x1f0 - 0x1e0];
    math::Vec3 m_TalkableIconOffset;  // 0x1f0
};

// The collision object that follows a character (the object at 0x348; the class is not mapped).
struct HitObj {
    math::Vec3 pos;
    u8 pad_10[0x20 - 0x10];
    bool isResolved;
    u8 pad_21[0xc0 - 0x21];
    math::Vec3 prevPos;
};

// The collision shape of a character (the object at 0xaf0; the class is not mapped).
struct HitShape {
    // One named shape of the set (the class is not mapped).
    struct Part {
        u8 pad_0[0x20];
        bool enabled;  // 0x20
        u8 pad_21[0xa4 - 0x21];
        // What the part reacts to: all bits clear or set (npc::SetSwingHammerHit), bit 0 the
        // player's push (npc::SetHitShapeNoPushForPlayer).
        u32 reaction;  // 0xa4
    };

    // The shape called `name` (0x71008cb710).
    Part* findPart(std::string_view name);

    u8 pad_0[0x108];
    bool enabled;  // chr::EnableHit, DisableHit
};

// The access balloon and state of a character (the object at 0xb08; the class is not mapped).
struct Access {
    u8 pad_0[0x14];
    s32 balloonDir;  // 0x14 (chr::BalloonDir_*)
    u8 pad_18[0x1c - 0x18];
    s32 state;       // 0x1c: 0 when enabled, -1 when disabled
};

// The ground contact of a character (the object at 0x350; the class is not mapped).
struct GroundInfo {
    bool isResolved;
};

// The per-player action counts read by GetPlayerDirCount, GetPlayerHammerCount and
// GetPlayerJumpCount (0xab4 onward).
enum PlayerActionCount {
    PLAYER_ACTION_DIR = 0,
    PLAYER_ACTION_HAMMER = 1,
    PLAYER_ACTION_JUMP = 2,
    PLAYER_ACTION_COUNT_MAX = 9,
};

// Bits of Chr::m_StatusFlags (script constants chr::STATUS_*).
const s32 STATUS_GROUND = 0x1;
const s32 STATUS_JUMP = 0x2;
const s32 STATUS_FALL = 0x4;
// The bits of the ground, jump and fall state (chr::SetFlgJump keeps one of them).
const s32 STATUS_AIR_MASK = STATUS_GROUND | STATUS_JUMP | STATUS_FALL;
const s32 STATUS_NO_HIP_ATTACK = 0x400;
const s32 STATUS_NO_CTRL = 0x40000;

// Pera types (script constants chr::PeraType_*).
enum PeraType {
    PeraType_Nothing = 0,
    PeraType_Normal = 1,
    PeraType_HaveBackModel = 2,
    PeraType_NoFlip = 3,
    PeraType_FixFront = 4,
    PeraType_3D = 5,
    PeraType_PaperMode = 9,
    PeraType_Hammer = 10,
    PeraType_DotMode = 11,
    PeraType_NoFlip_ForPeraDirCheck = 12,
};

// Bits of Chr::m_StyleFlags.
const u32 STYLE_SPEEDUP = 0x40;        // chr::EnableSpeedup
const u32 STYLE_SLOWDOWN = 0x80;       // chr::EnableSlowdown
const u32 STYLE_BACKGROUND = 0x100;    // chr::EnableBackGroundMode
const u32 STYLE_YOSHI_RIDE = 0x1000;   // player::BeginYoshiRide
const u32 STYLE_BARREL_LIFT = 0x2000;  // player::BeginBarrelLift
const u32 STYLE_DOT = 0x4000;          // chr::EnableDotMode

// Bits of Chr::m_HitCheckFlags (script constants chr::CHECK_FLG_*).
const u32 CHECK_FLG_PLAYER_ACCESS = 0x4;       // npc::EnableTalk, DisableTalk
const u32 CHECK_FLG_COLLISION_FLY = 0x100000;  // npc::SetEnableCollision_Fly

// Chr::m_SurfaceMaterial values.
const s32 SURFACE_WATER = 10;
const s32 SURFACE_WATER_SORP = 0x66;

// The number of private work variables (GetPrivWork) before the script work (GetWork).
const s32 PRIV_WORK_COUNT = 8;

// A node of the characters' own type tree: each class's node points at its base class's. The
// nodes are function-local statics of each class's GetStaticType(); virtual slot 7 returns the
// node of the object's class. The class name is not known.
class ChrType {
public:
    explicit ChrType(const ChrType* parent) : m_Parent(parent) {}

    const ChrType* m_Parent;
};

// The node of class T, whose base class is B (NoBase for Chr): a function-local static.
template <class T, class B>
inline const ChrType* StaticChrType() {
    static ChrType s_Type(B::GetStaticType());
    return &s_Type;
}

// The base of the tree's root.
struct NoBase {
    static const ChrType* GetStaticType() { return nullptr; }
};

class Chr : public Object, public nn::util::IntrusiveListBaseNode<Chr>, public Param {
public:
    virtual ~Chr();
    virtual void attach();             // slot 2 (0x7100410f6c): forwards to the object at 0x6a8
    virtual void updateVisibility();   // slot 3 (0x7100410f80)
    virtual void updateBefore();       // slot 4 (0x7100411728)
    virtual void updateMove();         // slot 5 (0x7100411cd8)
    virtual void updateHit();          // slot 6 (0x7100412df8)
    // Slot 7 (0x710041d498): the node of the object's class in the type tree (a ChrType).
    virtual void* getDefaultParam();
    virtual void onUpdateBegin();      // slot 8 (0x71004151f8): empty
    virtual void onUpdateEnd();        // slot 9 (0x7100411a28): empty
    virtual void updateChildren();     // slot 10 (0x7100411a2c)
    // The id scripts know the character by; the base returns m_Name (slot 11, 0x71004151fc).
    virtual const char* getId();
    virtual void updateShadow();       // slot 12 (0x7100415204)
    virtual f32 getFaceAngle();        // slot 13 (0x7100416940)
    virtual bool isHidden();           // slot 14 (0x7100416bd8): !m_Visible
    virtual bool isActive();           // slot 15 (0x7100416be8)
    virtual bool isVisible();          // slot 16 (0x7100416cd0)
    virtual void show();               // slot 17 (0x7100416cd8): npc::Show
    virtual void hide();               // slot 18 (0x7100416ce4): npc::Hide
    virtual void setHouseOut();        // slot 19 (0x7100416cec)
    virtual void clearHouseOut();      // slot 20 (0x7100416cf8)
    virtual bool isHouseOut();         // slot 21 (0x7100416d00)
    virtual void setPos(f32 x, f32 y, f32 z);  // slot 22 (0x7100416d08)
    virtual f32 getPosX();             // slot 23 (0x710040d3e0)
    virtual f32 getPosY();             // slot 24
    virtual f32 getPosZ();             // slot 25
    virtual f32 getCenterX();          // slot 26 (0x710040d3f8)
    virtual f32 getCenterY();          // slot 27: y + 1
    virtual f32 getCenterZ();          // slot 28
    virtual void onPosSet();           // slot 29 (0x710040d418): empty
    virtual f32 getHitOffsetY();       // slot 30: 0
    virtual f32 getHitOffsetZ();       // slot 31: 0
    virtual bool isWalkSpeed();        // slot 32 (0x7100416ea8): move speed <= run speed
    virtual void updateDisp();         // slot 33 (0x7100417364)
    virtual void updateModelSrt();     // slot 34 (0x71004173ac)
    virtual void updateModelAnime();   // slot 35 (0x71004176fc)
    virtual void updateDispModel(s32 kind);  // slot 36 (0x7100417bcc)
    virtual void setHitActive(bool active);  // slot 37 (0x7100417f44)
    virtual void updateHitShape();     // slot 38 (0x7100417fa8)
    virtual void playInSE();           // slot 39 (0x71004180a8): tests m_InSE
    virtual void playOutSE();          // slot 40 (0x71004181a8): tests m_OutSE
    virtual void updateModelColor();   // slot 41 (0x71004182a8)
    virtual void notifyEvent(void* event);  // slot 42 (0x7100418344)
    virtual void checkHit(void* result, s32 kind);  // slot 43 (0x710041910c)
    virtual void updateHitAfter();     // slot 44 (0x7100419df8)
    virtual Chr* getRideChr();         // slot 45 (0x710041a044): null
    virtual void setHitSize(const math::Vec3& size);  // slot 46 (0x710041a04c): chr::SetHitSize
    virtual void setSeparateHammerHit(bool enable);  // slot 47 (0x710041a0ac)
    virtual math::Vec3 getHammerHitSize();            // slot 48 (0x710041a0b8)
    virtual void setHammerHitSize(const math::Vec3& size);  // slot 49 (0x710041a0f0)
    virtual math::Vec3 getHammerHitOffsetPos();       // slot 50 (0x710041a184)
    virtual void setHammerHitOffsetPos(const math::Vec3& pos);  // slot 51 (0x710041a1a4)
    virtual bool isSeparateHammerHit();               // slot 52 (0x710041a238)
    virtual void setCheckToHitMap(bool enable);       // slot 53 (0x710041a240)
    virtual void setCheckToHitMapUpper(bool enable);  // slot 54
    virtual void setCheckToHitMapLower(bool enable);  // slot 55
    virtual void setCheckToHitMapSide(bool enable);   // slot 56
    virtual bool isOnRide();           // slot 57 (0x710041a2c0)
    virtual bool isOnRideMove();       // slot 58
    virtual bool isOnRideRotate();     // slot 59
    virtual bool isOnRideScale();      // slot 60
    virtual void setCheckMapWaterSurface(bool enable);  // slot 61 (0x710041a470)
    virtual bool isCheckMapWaterSurface();              // slot 62
    virtual void setCheckMapAdhere(bool enable);        // slot 63 (0x710041a484)
    virtual bool isCheckMapAdhere();                    // slot 64
    virtual bool isPlayer();           // slot 65 (0x710041a498): false
    virtual bool isParty();            // slot 66: false
    virtual void onEncount();          // slot 67: empty
    virtual void forceHitMapFoot(bool on);  // slot 68 (0x710041a4a0): chr::ForceHitMapFoot
    virtual void setupHitObj();        // slot 69 (0x710041a4e4)
    virtual bool isNpc();              // slot 70: false
    virtual bool isMobj();             // slot 71: false
    virtual bool isItem();             // slot 72: false
    virtual bool isGmap();             // slot 73: false
    virtual bool isEffect();           // slot 74: false
    virtual void onAnimeEvent(s32 event);  // slot 75 (0x710041a7ac)
    virtual void onRemove();           // slot 76: empty
    virtual bool isDrawn();            // slot 77 (0x710041b5d4)
    virtual bool isCulled();           // slot 78 (0x710041b5e0)
    virtual math::Vec3 getPos();       // slot 79 (0x710041b5e8)
    virtual void* getKeyControl();     // slot 80 (0x710041d4ec): null
    virtual f32 getLightIntensity(void* light);  // slot 81 (0x710041c3ac)
    virtual f32 getLightRange(void* light);      // slot 82 (0x710041c3dc)
    virtual void stopAnime();          // slot 83 (0x710041c40c)
    virtual f32 getModelAlpha();       // slot 84 (0x710041c420)
    virtual f32 getModelFrame();       // slot 85 (0x710041c47c)

    static const ChrType* GetStaticType() { return StaticChrType<Chr, NoBase>(); }

    // The talk animation's state, created on first use.
    TalkAnim* getTalkAnim() {
        if (m_TalkAnim == nullptr) {
            m_TalkAnim.reset(new TalkAnim());
        }
        return m_TalkAnim.get();
    }

    // The wind sway, created on first use.
    Wind* getWind() {
        if (m_Wind == nullptr) {
            m_Wind.reset(new Wind("Chara"));
        }
        return m_Wind.get();
    }

    // Records that the position was changed this frame (sys::g_Counter): counts the frames in
    // which it changed, skipping 0.
    void markPositionChanged() {
        if (m_PosChangeCount == 0) {
            m_PosChangeCount = 1;
        } else if (m_PosChangeFrame != sys::g_Counter) {
            if (++m_PosChangeCount == 0) {
                m_PosChangeCount = 1;
            }
        } else {
            return;
        }
        m_PosChangeFrame = sys::g_Counter;
    }

    void setHouseId(const std::string& id) { m_HouseId = id; }
    void setHelpLabel(const std::string& label) { m_HelpLabel = label; }

    void disableBackFace();  // 0x71004162c0
    void enableBackFace();   // 0x71004165fc
    // Defined in src/wld/chr/chr.cpp; the game has no out-of-line copy.
    void setImageFlip(bool flip);

    void createAccess();                                    // 0x710041b5f4
    void setAccessBalloonType(s32 type, s32 subType);       // 0x710041b6f4
    void setAccessLimit(f32 min, f32 max);                  // 0x710041b84c
    void setAccessBalloonOffsRate(f32 rate);                // 0x710041b964
    void setAccessBalloonOffsHeight(f32 height);            // 0x710041ba7c
    // 0x7100412b00: rebuilds the collision and access shapes after their sizes changed.
    void refreshHitShape();

    // 0x7100419dfc: moves what is attached to the character after its position changed.
    void updateAttached();

    u32 m_PosChangeFrame;  // 0x200
    u32 m_PosChangeCount;  // 0x204
    u8 pad_208[0x210 - 0x208];
    s32 m_HitCorrect;              // 0x210 (chr::Correct*)
    u8 pad_214[0x220 - 0x214];
    u64 m_HitMapFlag;              // 0x220
    u32 m_HitMapSideMaterial;      // 0x228
    u8 pad_22c[0x230 - 0x22c];
    math::Vec3 m_HitMapSidePos;    // 0x230
    math::Vec3 m_HitMapSideNormal; // 0x240
    u8 pad_250[0x2d8 - 0x250];
    u64 m_HitFootFlag;             // 0x2d8
    u8 pad_2e0[0x324 - 0x2e0];
    f32 m_SurfaceHeight;           // 0x324
    s32 m_SurfaceMaterial;         // 0x328 (SURFACE_*)
    u8 pad_32c[0x348 - 0x32c];
    HitObj* m_HitObj;          // 0x348
    GroundInfo* m_GroundInfo;  // 0x350
    u8 pad_358[0x364 - 0x358];
    // Sound and effect switches and labels (EnableSE, SetLandingSE, EnableEffect, ...).
    bool m_SE;                    // 0x364
    bool m_FootstepSE;            // 0x365
    bool m_FootstepSESub;         // 0x366: set and cleared with m_FootstepSE
    u8 pad_367;
    f32 m_FootstepSEVolume;       // 0x368
    f32 m_FootstepSELpf;          // 0x36c
    char m_LandingSELabel[0x40];  // 0x370
    bool m_LandingSE;             // 0x3b0
    u8 pad_3b1[0x3f1 - 0x3b1];
    bool m_JumpSE;                // 0x3f1
    char m_HammerSELabel[0x40];   // 0x3f2
    bool m_HammerSE;              // 0x432 (player::EnableHammerSE)
    u8 pad_433[0x4b3 - 0x433];
    bool m_HammerEffect;          // 0x4b3 (player::EnableHammerEffect)
    f32 m_HammerEffectScale;      // 0x4b4
    u8 pad_4b8[0x520 - 0x4b8];
    char m_LandingEffectLabel[0x40];  // 0x520
    u8 pad_560[0x564 - 0x560];
    bool m_FootstepEffect;        // 0x564
    u8 pad_565;
    bool m_LandingEffect;         // 0x566
    bool m_JumpEffect;            // 0x567
    bool m_MainLoopEffect;        // 0x568
    bool m_InSE;                  // 0x569
    bool m_OutSE;                 // 0x56a
    bool m_LoopSE;                // 0x56b
    u8 pad_56c[0x570 - 0x56c];
    std::string m_InSELabel;      // 0x570
    std::string m_OutSELabel;     // 0x588
    std::string m_LoopSELabel;    // 0x5a0
    bool m_InEffect;              // 0x5b8
    bool m_OutEffect;             // 0x5b9
    bool m_LoopEffect;            // 0x5ba
    bool m_LoopEffectSub;         // 0x5bb: set and cleared with m_LoopEffect
    u8 pad_5bc[0x5c0 - 0x5bc];
    std::string m_InEffectLabel;        // 0x5c0
    std::string m_OutEffectLabel;       // 0x5d8
    std::string m_LoopEffectLabel;      // 0x5f0
    std::string m_LoopStopEffectLabel;  // 0x608
    s32 m_GroundHitIndex;  // 0x620
    u8 pad_624[0x628 - 0x624];
    f32 m_CameraFadeNear;  // 0x628
    u8 pad_62c[0x630 - 0x62c];
    s32 m_SystemFlag;  // 0x630 (chr::SetSystemFlag)
    f32 m_DistanceHideLength;  // 0x634
    u8 pad_638[0x640 - 0x638];
    s32 m_HouseDoorRefCnt;  // 0x640
    u8 pad_644[0x648 - 0x644];
    std::string m_HouseId;          // 0x648
    std::string m_HelpLabel;        // 0x660
    bool m_DisableUseDistErase;     // 0x678
    u8 pad_679[0x680 - 0x679];
    std::string m_DistEraseParent;  // 0x680
    bool m_CorrectOverlapPlayer;    // 0x698
    bool m_CorrectOverlapParty;     // 0x699
    u8 pad_69a[0x6f8 - 0x69a];
    char m_Name[0x40];  // 0x6f8
    u8 pad_738[0x7d0 - 0x738];
    gfx::Handle<base::Model> m_Model;  // 0x7d0
    u8 pad_7f0[0x8a0 - 0x7f0];
    Direction m_Direction;  // 0x8a0
    u8 pad_8a1[0x984 - 0x8a1];
    u32 m_StatusFlags;  // 0x984 (chr::STATUS_*)
    u32 m_StyleFlags;   // 0x988 (STYLE_*)
    u32 m_AttributeFlags;  // 0x98c (chr::ATTR_*)
    u32 m_HitResultFlags;  // 0x990 (chr::CheckHits)
    u32 m_HitCheckFlags;  // 0x994 (chr::CHECK_FLG_*)
    u32 m_ReactionFlags;  // 0x998
    u8 pad_99c[0xab0 - 0x99c];
    bool m_GetPlayerAction;  // 0xab0
    u8 pad_ab1[0xab4 - 0xab1];
    s32 m_PlayerActionCounts[PLAYER_ACTION_COUNT_MAX];  // 0xab4
    u8 pad_ad8[0xaf0 - 0xad8];
    HitShape* m_HitShape;  // 0xaf0
    u8 pad_af8[0xb08 - 0xaf8];
    Access* m_Access;      // 0xb08 (chr::CreateAccess)
    s32 m_AccessDirType;   // 0xb10
    u8 pad_b14[0xc58 - 0xb14];
    as::Variable** m_Works;  // 0xc58: PRIV_WORK_COUNT private variables, then the script's
    u8 pad_c60[0xc7e - 0xc60];
    bool m_ForceShowEffect;      // 0xc7e
    bool m_DisableDistanceHide;  // 0xc7f
    bool m_DistanceHidden;       // 0xc80: hidden by its distance from the camera
    u8 pad_c81[0xc88 - 0xc81];
    std::unique_ptr<Wind> m_Wind;  // 0xc88
    PeraCalculator* m_Pera;  // 0xc90
    u8 pad_c98[0xdb8 - 0xc98];
    std::string m_EffectLctName;  // 0xdb8
    u8 pad_dd0[0xddd - 0xdd0];
    bool m_OverrideMaterialSet;   // 0xddd
    u8 pad_dde[0xef0 - 0xdde];
    std::unique_ptr<TalkAnim> m_TalkAnim;  // 0xef0 (chr::SetupTalk*)
    s32 m_HitMoveReaction;        // 0xef8 (chr::HIT_MOVE_REACTION_*)
    bool m_BomBreath;             // 0xefc
    u8 pad_efd[0xf08 - 0xefd];
    eft::Handle m_BomBreathEffect;  // 0xf08
};

// FAKE: the nodes are reached through the GOT, as when another unit defines them; the
// instantiations are in src/wld/chr/chr_handle.cpp and src/wld/fld/handles.cpp.
extern template const ChrType* StaticChrType<Chr, NoBase>();

// `chr` as a T, or null when it is null or of another class (T::GetStaticType() is its node).
template <class T>
T* DynamicCast(Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
    const ChrType* target = T::GetStaticType();
    for (; type != nullptr; type = type->m_Parent) {
        if (type == target) {
            return static_cast<T*>(chr);
        }
    }
    return nullptr;
}

}  // namespace chr
}  // namespace wld
