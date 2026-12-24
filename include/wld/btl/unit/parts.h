#pragma once

// One part of a battle unit (RTTI wld::btl::unit::UNITPARTS, derived from wld::HandlePtr): the
// pieces a unit is hit on. A unit's parts form a list from BTLUNIT::m_Parts.

#include <string>

#include "math/matrix.h"
#include "math/vector.h"
#include "nn/util/util_Color.h"
#include "script/game.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/disp/constants.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/model.h"

namespace wld {
namespace btl {

class CommandWork;
namespace unit {

/** The elements a part's defence is kept for (UNITPARTS::m_Defence, m_DefenceAttr). */
enum {
    DEFENCE_NORMAL,
    DEFENCE_FIRE,
    DEFENCE_ICE,
    DEFENCE_EXP,
    DEFENCE_THUNDER,
    DEFENCE_MAX,
};

/**
 * What a hit of an element does to a part (UNITPARTS::m_DefenceAttr; GameCube TTYD's DEFENSE_ATTR_*, applied by
 * BattleCalculateDamage).
 */
enum {
    DEFENCE_ATTR_NONE,
    DEFENCE_ATTR_WEAK,               // ADD_DAMAGE_VALUE_WEAK more damage
    DEFENCE_ATTR_IMMUNE,             // no damage
    DEFENCE_ATTR_ABSORB,             // the defence is ignored and the damage heals
    DEFENCE_ATTR_IMMUNE_EXCEPT_GULP, // no damage, but for a hit with BTL_CODE_FLAG_IRON_BREAK (the Iron Clefts)
};

// The type tag of a UnitWork value.
const s32 UNITWORK_INT = -10000000;
const s32 UNITWORK_FLOAT = -230000000;
const s32 UNITWORK_STRING = -260000000;
const s32 UNITWORK_POINTER = -270000000;

// The number of values of each kind a script can keep in a unit.
const s32 UNIT_WORK_MAX = 16;

/**
 * Adds a partner's weapons to the command menu's list, counting them in `*num`
 * (BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC).
 */
using MakeWeaponTableFunc = void(CommandWork* work, s32* num);

/** A value a script keeps in a unit (BTLUNIT::m_UnitWork), with its type tag. */
struct UnitWork {
    s32 m_Type;  // UNITWORK_*
    // FAKE: the pointers come first, so that the union is stored as a pointer (getInt after FindUnitData).
    union {
        const char* str;  // the script's string, not copied
        void* pointer;
        MakeWeaponTableFunc* makeWeaponTable;
        s64 i;
        f32 f;
    } m_Value;

    UnitWork() : m_Type(UNITWORK_INT) { m_Value.i = 0; }
    // FAKE: written out, so that a UnitWork is not trivially copyable and is returned through memory.
    UnitWork(const UnitWork& other) : m_Type(other.m_Type) { m_Value.i = other.m_Value.i; }
    /**
     * The values of the units' data tables (wld/btl/unit/<kind>/<name>.cpp): an event function's
     * name, a number.
     */
    UnitWork(const char* str) {
        m_Type = UNITWORK_STRING;
        m_Value.str = str;
    }
    UnitWork(s32 i) {
        m_Type = UNITWORK_INT;
        m_Value.i = i;
    }
    UnitWork(void* pointer) {
        m_Type = UNITWORK_POINTER;
        m_Value.pointer = pointer;
    }
    UnitWork(MakeWeaponTableFunc* makeWeaponTable) {
        m_Type = UNITWORK_POINTER;
        m_Value.makeWeaponTable = makeWeaponTable;
    }

    /** The value as a pointer or a 64-bit integer (0 for a float or none). */
    s64 getPointer() const {
        switch (m_Type) {
        case UNITWORK_POINTER:
            return reinterpret_cast<s64>(m_Value.pointer);
        case UNITWORK_STRING:
            return reinterpret_cast<s64>(m_Value.str);
        case UNITWORK_INT:
            return m_Value.i;
        default:
            return 0;
        }
    }

    /** The value as the name of an event function (null for a float or none). */
    s64 getEventFunc() const {
        if (m_Type == UNITWORK_POINTER || m_Type == UNITWORK_INT || m_Type == UNITWORK_STRING) {
            return m_Value.i;
        }
        return 0;
    }

    const char* getEventFuncName() const { return reinterpret_cast<const char*>(getEventFunc()); }

    /** The value as an integer (0 for none). */
    s32 getInt() const {
        switch (m_Type) {
        case UNITWORK_STRING:
            return reinterpret_cast<s64>(m_Value.str);
        case UNITWORK_POINTER:
            return reinterpret_cast<s64>(m_Value.pointer);
        case UNITWORK_FLOAT:
            return m_Value.f;
        case UNITWORK_INT:
            return m_Value.i;
        default:
            return 0;
        }
    }
};

class BTLUNIT;

// UnitPartsDisp::m_BlurFlags: only every other frame of the blur is drawn (GameCube TTYD's PART_BLUR_SKIP_FRAME).
const u32 PARTS_BLUR_FLAG_SKIP_FRAME = 1;
// UnitPartsDisp::BlurEntry::flags: the entry is drawn. Name invented.
const u32 BLUR_ENTRY_DRAWN = 1;

/**
 * The motion blur state of a UNITPARTS (at +0x4e0): the part's destructor calls its destructor, which frees
 * the blur entries' strings.
 */
struct UnitPartsDisp {
    // PARTS_BLUR_FLAG_*
    u32 m_BlurFlags;  // 0x0 (UNITPARTS+0x4e0)
    // The two colours of the part's motion blur, red, green, blue and alpha each
    // (btl::unit::SetPartsBlur).
    u8 m_BlurColor[2][4];  // 0x4
    u8 pad_c[0x10 - 0xc];
    /** One frame of the motion blur's history (PartsBlurControl; 0xd0 bytes). */
    struct BlurEntry {
        u32 flags;          // BLUR_ENTRY_DRAWN
        math::Mtx43 mtx;    // 0x10: the part's matrix that frame
        f32 alpha;          // 0x50: cleared by PartsBlurControl
        nn::util::Color4u8 color;  // 0x54: UNITPARTS::m_DrawColor that frame
        u8 blurColor[2][4];  // 0x58: m_BlurColor that frame
        // The pose and the motion of the frame, each followed by the ones of the entry before
        // (set for the drawn ones only).
        std::string pose;    // 0x60
        std::string anime;   // 0x78: the previous pose
        std::string pose2;   // 0x90: the motion
        std::string anime2;  // 0xa8: the previous motion
        f32 frame;           // 0xc0: the animation's frame
    };
    BlurEntry m_BlurWork[PARTS_BLUR_MAX];  // 0x10
};
static_assert(sizeof(UnitPartsDisp::BlurEntry) == 0xd0, "BlurEntry layout");
static_assert(sizeof(UnitPartsDisp) == 0x420, "UnitPartsDisp layout");

/**
 * A move in progress of a unit or a part, 0x90 bytes: BTLUNIT and UNITPARTS embed the same block (their
 * constructors build it as one object); the members below name its fields in each class.
 */
struct UnitMove {
    UnitMove() {}

    math::Vec3 m_StartPosition;
    math::Vec3 m_Position;
    math::Vec3 m_TargetPosition;
    f32 m_Params[10];
    u8 pad_58[0x60 - 0x58];
    math::Vec3 m_JumpStep;
    f32 m_JumpParams[4];
    s32 m_Mode;
    u8 pad_84[0x90 - 0x84];
};
static_assert(sizeof(UnitMove) == 0x90, "UnitMove layout");

// UNITPARTS::m_AnimeFlags: the script's disp::BTL_ANMFLG_* and two more bits, and the sets the code uses. Names
// invented.
const u32 ANIME_FLAG_BLEND = 1 << 10;            // the new animation blends in over m_PoseBlend
const u32 ANIME_FLAG_NO_SOUND_SIGNAL = 1 << 11;  // the new animation sends no sound signals
// Play the pose given by name (ChangePose), and what that clears.
const u32 ANIME_FLAGS_SET_POSE = disp::BTL_ANMFLG_CHANGE_TRG | disp::BTL_ANMFLG_DIRECT;
const u32 ANIME_FLAGS_POSE_MASK = ANIME_FLAGS_SET_POSE | disp::BTL_ANMFLG_DAMAGE | disp::BTL_ANMFLG_BURNED |
                                  disp::BTL_ANMFLG_COMMAND | disp::BTL_ANMFLG_FORCE_POSE_CHANGE | ANIME_FLAG_BLEND;
// What is cleared to let the unit's condition choose the pose again.
const u32 ANIME_FLAGS_TABLE_MASK = ANIME_FLAGS_SET_POSE | disp::BTL_ANMFLG_PERA_DIRECT | disp::BTL_ANMFLG_BURNED |
                                   disp::BTL_ANMFLG_COMMAND | ANIME_FLAG_BLEND;

// UNITPARTS::m_DispMode: how the part's model is drawn (SetPartsDispMode; btl::unit::AnimeChangePoseDirect). Names
// invented.
const s32 PARTS_DISP_MODE_DIRECT = 0;  // by a paper animation of its own (disp::BTL_ANMFLG_PERA_DIRECT)
const s32 PARTS_DISP_MODE_NORMAL = 1;
const s32 PARTS_DISP_MODE_DODGE = 4;   // STATUS_DODGE
const s32 PARTS_DISP_MODE_TRANS = 7;   // see-through: STATUS_TRANS, or an alpha of the script's

// A bit of UNITPARTS::m_Attribute beside the script's PARTSATTR_*: the part a unit's positioned sounds play from when
// its body has no model (BTLUNIT::playSePos). Name invented.
const s32 PARTSATTR_SOUND_SOURCE = 1 << 3;

/** A part of a battle unit. */
class UNITPARTS : public HandlePtr {
public:
    typedef UnitPartsDisp::BlurEntry BlurEntry;

    // FAKE: out of line in btlunit.cpp with the destructor and BattleUnitEntry (which inlines it): an inline
    // constructor in the header would cost the vtable its direct access there.
    UNITPARTS();
    virtual ~UNITPARTS();

    /** The part's id, from its fixed data. */
    s32 getId() const { return m_Data->m_Id; }

    /** The sound to play when the part lands, for the ground below it ("" for none). */
    const char* getLandSound();
    /** Stops the sounds of the part's animation, fading out for `fade`. */
    void stopSoundSignal(f32 fade);
    /**
     * Plays the sound `name` from the part with the unit's sound signal name (the size suffix).
     * btl::PlaySE uses playSePos below.
     */
    snd::VoiceHandle playSe(const char* name, f32 delay, f32 volume, f32 pitch);
    /** Gives the names of the animation's sounds an ending ("_Big"), and takes it away. */
    void setSoundSignalAddName(const char* name);
    void clearSoundSignalAddName();
    /** True once the part's model is set up (btl::unit::WaitSetupReady, CheckSetupModel). */
    bool isSetupReady();
    /** The speed of the pose: `rate` times the frame rate and the motion speed, on the model's animation. */
    void setPoseSpeedRate(f32 rate);
    /** Makes the locators of the part's model. */
    void createLocator();
    /** The bake fade `fade` of the material `name` of the part's model. */
    void setBakeFade(const char* name, f32 fade);
    /** One frame of the sound signal of the part's model. */
    void soundSignalMain();
    /**
     * Plays the sound `name` at the part's position (btl::PlaySE passes 0, 1 and 0), and at its model's sound
     * position. A non-zero `pitch` changes the sound's pitch.
     */
    snd::VoiceHandle playSePos(const char* name, f32 delay, f32 volume, f32 pitch);
    snd::VoiceHandle playSeVecPos(const char* name, f32 delay, f32 volume, f32 pitch);
    /**
     * The animation of the part's model: takes the motion group `group`, plays the pose `pose` on channel `ch`,
     * ends the pose on channel `ch`.
     */
    void changeGroup(const char* group);
    void changePoseCh(s32 ch, const char* pose, bool force);
    void deletePoseCh(s32 ch);
    /** Starts the pose `pose` with the unit's automatic blend. */
    void changePoseAutoBlend(const char* pose, bool keepMotion);
    /**
     * Starts the talk pose `pose` (msg::Message::startTalk passes false and true). Unless `immediate`, the
     * first change only queues the pose in the unit's automatic blend (BTLUNIT::m_AnimeAutoBlendPoseName);
     * `loop` sets disp::BTL_ANMFLG_DAMAGE.
     */
    void changeTalkPose(const char* pose, bool loop, bool immediate);
    /**
     * Starts the pose of type `type` (see FindPose); the fire damage poses also blacken the part
     * (BTL_ANMFLG_BURNED).
     */
    void changePoseType(s32 type);
    /**
     * Starts the pose of type `type`, which the part has to have, again even when it plays already; the second
     * without the sounds of the animation (ANIME_FLAG_NO_SOUND_SIGNAL).
     */
    void changePoseTypeForce(s32 type);
    void changePoseTypeForceHold(s32 type);
    /**
     * The part's world position: its own for a PARTSATTR_Independence part, else the unit's plus the part's
     * offset, mirrored by the unit's facing.
     */
    void getPosition(f32* x, f32* y, f32* z);
    /** The position of the part's model in battle units while the model is placed; false without one. */
    bool getModelPosition(f32* x, f32* y, f32* z);
    /** Sets the components of the move's target that are not wld::btl::Same. */
    void setMoveTargetPosition(f32 x, f32 y, f32 z);
    /** Textures of the material `material` of the part's model, if it has one. */
    void setBakeFadeSrcTexture(const char* material, const char* texture);
    void setBakeFadeDstTexture(const char* material, const char* texture);
    /**
     * The translation, scale and rotation of the locator called `name` on the current render object of the
     * part's model (zero without one).
     */
    math::Vec3 getLocatorPos(const char* name);
    /** The name of the animation the part's model plays ("" without a model). */
    const char* getAnimeName();
    math::Vec3 getLocatorScale(const char* name);
    math::Vec3 getLocatorRotate(const char* name);

    UNITPARTS* m_Next;
    const data::UNITPARTSFIXDATA* m_Data;
    // The part's name, from its fixed data (btl::unit::ReplaceParts copies it with the data).
    const char* m_Name;  // 0x20
    u8 pad_28[0x30 - 0x28];
    math::Vec3 m_HomePosition;
    // The world position of a PARTSATTR_Independence part; the others sit at m_OffsetPos from
    // their unit (x mirrored by the unit's facing).
    math::Vec3 m_Position;
    math::Vec3 m_OffsetPos;
    math::Vec3 m_DispOffset;
    math::Vec3 m_BaseRotate;
    math::Vec3 m_Rotate;
    math::Vec3 m_RotateOffset;
    math::Vec3 m_Scale;
    math::Vec3 m_BaseScale;
    f32 m_ShadowScale;
    // The height the status effects add to the body's position.
    f32 m_EffectOffsetY;  // 0xc4
    u8 pad_c8[0xd0 - 0xc8];
    // A move in progress (btl::unit::JumpPartsPosition, FallPartsPosition, MovePartsPosition and
    // DivePartsPosition): where it started, the position it has reached and its target.
    union {
        UnitMove m_Move;  // 0xd0
        struct {
            math::Vec3 m_MoveStartPosition;   // 0xd0
            math::Vec3 m_MovePosition;        // 0xe0
            math::Vec3 m_MoveTargetPosition;  // 0xf0
            f32 m_JumpFrame;
            f32 m_MoveSpeed;
            f32 m_FallAccel;
            f32 m_JumpSpeed;
            // The move's direction on the XZ plane (degrees), what is left of its length, and the
            // frames DivePartsPosition has run.
            f32 m_MoveAngle;     // 0x110
            f32 m_MoveDistance;  // 0x114
            f32 m_MoveElapsed;   // 0x118
            s32 m_MoveDirection;
            s32 m_FaceDirection;
            // The direction the part's model is turned, in degrees.
            f32 m_RotDir;
            u8 pad_128[0x130 - 0x128];
            math::Vec3 reserved_130;
            u8 reserved_140[0x150 - 0x140];
            // 1 once a move script function has started (MOVEMODE_*).
            s32 m_MoveMode;  // 0x150
            u8 pad_154[0x160 - 0x154];
        };
    };
    // The sounds of the part's jumps and landings: null, or the copies in the name buffers.
    const char* m_JumpSound;
    const char* m_LandSound;
    char m_JumpSoundName[0x40];
    char m_LandSoundName[0x40];
    // Values the part's scripts keep (btl::unit::SetPartsWork and the like).
    UnitWork m_PartsWork[UNIT_WORK_MAX];
    // Sounds the part's scripts keep (btl::unit::SetPartsWorkVoiceHandle).
    snd::VoiceHandle m_PartsWorkVoiceHandle[UNIT_WORK_MAX];
    // The hit offsets from the part's fixed data (SetHitOffsetFromPartsData), and the ones the
    // scripts set.
    math::Vec3 m_HitBaseOffset;
    math::Vec3 m_HitOffset;
    math::Vec3 m_HitCursorBaseOffset;
    math::Vec3 m_HitCursorOffset;
    s32 m_HitSortOffset;
    s32 m_Width;
    s32 m_Height;  // 0x438
    f32 m_FloatTimer;  // 0x43c
    // PARTSATTR_*
    u32 m_Attribute;
    // PARTSATTRCOUNTER_*
    u32 m_CounterAttribute;
    // Indexed by DEFENCE_*; m_DefenceAttr holds DEFENCE_ATTR_*.
    s32 m_Defence[DEFENCE_MAX];
    s32 m_DefenceAttr[DEFENCE_MAX];
    // The part's poses by POSETYPE_*, ended by an entry past POSETYPE_DEFAULT.
    const data::BATTLEPOSE* m_PoseTable;
    // The pose to play (btl::unit::AnimeChangePose and the like).
    char m_PoseName[0x40];
    u32 m_AnimeFlags;  // disp::BTL_ANMFLG_*, ANIME_FLAG_*
    // Reset to 1 when a pose is changed.
    f32 m_PoseSpeedRate;
    f32 m_PoseFrameRate;
    f32 m_MotionSpeed;
    f32 m_MotionFrame;
    f32 m_PoseBlend;
    s32 reserved_4d0;
    // PARTS_DISP_MODE_*
    s32 m_DispMode;  // 0x4d4
    u8 pad_4d8[0x4dc - 0x4d8];
    nn::util::Color4u8 m_DrawColor;  // 0x4dc: the part's colour, kept in the blur history
    // The motion blur (0x4e0; its destructor runs out of line, before the handle's).
    UnitPartsDisp m_Disp;  // 0x4e0
    // The models the blur entries are drawn with (DispEntAnime; one per entry).
    ModelHandle m_BlurModels[PARTS_BLUR_MAX];  // 0x900
    // The part's model; empty while the part has none.
    ModelHandle m_Model;
    f32 m_DamageFlashTimer;  // 0x9c0
    u8 pad_9c4[0x9d0 - 0x9c4];
    // Set to -1 when the part is deleted (what it indexes is not known).
    s32 m_EntryIndex;  // 0x9d0
    u8 pad_9d4[0x9d8 - 0x9d4];
    // The unit the part belongs to.
    BTLUNIT* m_Unit;
    u8 m_BaseRed;    // 0x9e0
    u8 m_BaseGreen;  // 0x9e1
    u8 m_BaseBlue;   // 0x9e2
    u8 m_Alpha;      // 0x9e3
    u8 m_Red;        // 0x9e4
    u8 m_Green;      // 0x9e5
    u8 m_Blue;       // 0x9e6
    u8 m_DrawAlpha;  // 0x9e7
    u8 pad_9e8[0x9ec - 0x9e8];
    bool m_FirstDisp;  // 0x9ec
    bool m_SoundSignalDisabled;
    u8 pad_9ee[0x9f0 - 0x9ee];
    // Last animation frame at which Mario's danger voice played (CommandWork::commandInput).
    f32 m_DangerSeFrame;
    f32 m_BarrelBombHitLeft;
    f32 m_BarrelBombHitRight;
    // Set once isSetupReady has found the models set up.
    bool m_SetupReady;  // 0x9fc
    u8 pad_9fd[0xa00 - 0x9fd];

    void clear();
};

// FAKE: UNITPARTS::getPosition as a free function (src/wld/btl/unit/btlunit.cpp; name invented).
void LoadPartsPosition(UNITPARTS* parts, f32* x, f32* y, f32* z);
static_assert(sizeof(UNITPARTS) == 0xa00, "UNITPARTS layout");
static_assert(offsetof(UNITPARTS, m_FloatTimer) == 0x43c, "UNITPARTS::m_FloatTimer layout");
static_assert(offsetof(UNITPARTS, m_DrawColor) == 0x4dc, "UNITPARTS::m_DrawColor layout");
static_assert(offsetof(UNITPARTS, m_DamageFlashTimer) == 0x9c0, "UNITPARTS::m_DamageFlashTimer layout");
static_assert(offsetof(UNITPARTS, m_DrawAlpha) == 0x9e7, "UNITPARTS::m_DrawAlpha layout");

/** Stops the part's character following another (btl::unit::ClearFollow). */
void ClearFollowTarget(UNITPARTS* parts);
/**
 * Makes the part's character follow the character of `target`, on its locator `locator`
 * (btl::unit::SetFollow).
 */
void SetFollowTarget(UNITPARTS* parts, UNITPARTS* target, const char* locator, bool moveOnly);
/**
 * Makes the models of the unit's parts from their fixed data and their pose tables, with five shadowless
 * copies of each for the motion blur (after GameCube TTYD's btlDispEntAnime; BattleUnitEntry, ReplaceParts).
 */
void DispEntAnime(BTLUNIT* unit);
/**
 * The status whose pose the unit plays: STATUS_DEAD for a corpse, else the first it has of STATUS_DEAD, STAN, FREEZE,
 * SLEEP, POISON, CONFUSION and GURUGURU, else STATUS_NORMAL (GameCube TTYD's _GetStatusPoseType).
 */
s32 GetStatusPoseType(BTLUNIT* unit);
/** Shows the item the unit can use over it, as an item of the item manager (GameCube TTYD's btlUnitItemDisp). */
void UnitItemDisp(BTLUNIT* unit);
/**
 * Shifts the part's blur history down one and stores this frame's matrix, flags and blur colours in its first
 * entry (GameCube TTYD's _partsBlurControl).
 */
void PartsBlurControl(UNITPARTS* parts, u32 flags, const math::Mtx43& mtx, nn::util::Color4u8 color);

}  // namespace unit
}  // namespace btl
}  // namespace wld
