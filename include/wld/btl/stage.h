#pragma once

// The battle stage (no RTTI): its dimensions (BattleWork::m_StageData) and the stage work
// with the objects on it, the nozzles and the fog (BattleWork::m_StageWork). Members are named
// after the btl::stage natives that read and write them.

#include <cstddef>
#include <string>

#include "as/handle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/handle.h"
#include "wld/res/res.h"
#include "math/vector.h"
#include "types.h"

namespace wld {
namespace res {
class ResScript;
}
namespace btl {

// The stage's script module (defined in data.cpp).
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its
// own file.
extern __attribute__((visibility("hidden"))) res::ResHandle g_StageScript;
// The audience's script module (defined in data.cpp).
extern __attribute__((visibility("hidden"))) res::ResHandle g_AudienceScript;
namespace data {
// The auto script module (defined in data.cpp).
extern __attribute__((visibility("hidden"))) res::ResHandle g_AutoScript;
/** Stops the events of the auto script. Name invented. */
void StopAutoScript();
}  // namespace data

namespace unit {
/**
 * Starts the function `func` of the script module `script` as the event "none" of the object called `name`
 * with index `id`; the context running it.
 */
as::ContextHandle RunEvent(res::ResScript* script, const char* name, u32 id, const char* func, s32 arg);
}  // namespace unit

const s32 STAGE_OBJECT_MAX = 32;
const s32 STAGE_EVENT_MAX = 11;
const s32 STAGE_NOZZLE_MAX = 3;


// StageObject::m_Flags.
const u32 STAGE_OBJECT_FLAG_HIDE = 1;
// Moves the map object on the stage's next frame even if nothing changed.
const u32 STAGE_OBJECT_FLAG_UPDATE = 2;

// StageWork::m_Flags.
// The belongings whose map objects _mobj_destroy took down (by BTLBGSETBELONG_*: a whole
// belonging also takes both its sides).
const u32 STAGE_FLAG_DESTROYED_A1P = 0x2;
const u32 STAGE_FLAG_DESTROYED_A1E = 0x4;
const u32 STAGE_FLAG_DESTROYED_A1 = 0x8;
const u32 STAGE_FLAG_DESTROYED_A2P = 0x10;
const u32 STAGE_FLAG_DESTROYED_A2E = 0x20;
const u32 STAGE_FLAG_DESTROYED_A2 = 0x40;
const u32 STAGE_FLAG_DESTROYED_A2RP = 0x80;
const u32 STAGE_FLAG_DESTROYED_A2RE = 0x100;
const u32 STAGE_FLAG_DESTROYED_A2R = 0x200;
const u32 STAGE_FLAG_DESTROYED_BP = 0x400;
const u32 STAGE_FLAG_DESTROYED_BE = 0x800;
const u32 STAGE_FLAG_DESTROYED_B = 0x1000;
const u32 STAGE_FLAG_WALL_CLOSED = 0x2000;
const u32 STAGE_FLAG_IRON_FRAME_OFF = 0x4000;
// StageWork::aftereffect does not run the falling frame while it is set (set by the scripts). Name invented.
const u32 STAGE_FLAG_FRAME_FALLEN = 0x8000;

// Two more objects of the stage after stage::BTLOBJ_TYPE_*, for which the game registers no name. Names
// invented.
const s32 STAGE_OBJECT_TYPE_BACK_CURTAIN = 7;
const s32 STAGE_OBJECT_TYPE_COVER = 12;
// What StageWork gets when its weights pick no nozzle type or no fog. Names invented.
const s32 STAGE_NOZZLE_TYPE_NONE = 9;
const s32 STAGE_FOG_TYPE_NONE = 3;

/** The measures of the stage. */
struct StageData {
    // Unknown: only cleared (init).
    u32 m_Flags;
    u8 pad_4[0x10 - 0x4];
    union {
        math::Vec3 m_Size;
        struct {
            f32 m_Width;
            f32 m_Height;
            f32 m_Depth;
        };
    };
    union {
        math::Vec3 m_AudienceArea;
        struct {
            f32 m_AudienceAreaWidth;
            f32 m_AudienceAreaHeight;
            f32 m_AudienceAreaDepth;
        };
    };
    // The id of the render parameters in use and of the ones before them.
    char m_SubRenderParams[0x40];
    char m_PrevSubRenderParams[0x40];

    /**
     * Gives the stage its default size (290 by 200 by 90, the audience's area 290 by -50 by 200) and sets the
     * stage work up (BattleWork::start).
     */
    void init();
    /** Changes the render parameters to `id` over `msec`. */
    void changeSubRenderParams(const char* id, f32 msec);
};

/** The height of the floor under `pos`: the stage's, or the audience's area beyond the stage's depth. */
f32 GetFloorHeightAt(const math::Vec3& pos);
/** The height `offset` above `pos`, held up by the floor under `pos` unless that is above `limit`. */
f32 GetHeightOnFloor(const math::Vec3& pos, f32 offset, f32 limit);

/**
 * A bake fade a stage object's animation drives (StageObjectFixData::m_BakeFades, 0x30 bytes):
 * while the object's map object plays m_Anime, the baked lighting of up to four materials fades
 * in linearly from m_StartFrame (0) to m_EndFrame (1), and is 0 before m_StartFrame.
 */
struct StageObjectBakeFade {
    const char* m_Anime;          // null or empty: unused
    f32 m_StartFrame;
    f32 m_EndFrame;
    const char* m_Materials[4];   // null or empty: unused
};
static_assert(sizeof(StageObjectBakeFade) == 0x30, "StageObjectBakeFade layout");
const s32 STAGE_OBJECT_BAKE_FADE_MAX = 7;

/**
 * The fixed data of a stage object (0x1f0 bytes): an entry of a stage data's object list
 * (data::BattleStageData::m_Objects, bti_01 to bti_04 and the battle sets' own) or of the stage's
 * built-in tables. A battle set's list also carries two parameter entries StageWork::init reads
 * instead of placing them: the curtain's (BTLBGSETBELONG_CURTAIN: m_OpenDelay and, for BTLOBJ_TYPE_CURTAIN,
 * m_PatternNames) and the lighting's (BTLBGSETBELONG_LIGHTING: m_OpenDelay).
 */
struct StageObjectFixData {
    const char* m_Name;
    // What the object is: stage::BTLOBJ_TYPE_* or STAGE_OBJECT_TYPE_*.
    s32 m_Kind;
    // BTLBGSETBELONG_*. StageWork::init writes a side's belonging (P, E or PE) over A1, A2, A2R
    // and B after the object's x position.
    s32 m_Belong;
    // The model (a battle set's map objects; map::Manager::entryStageMobjs makes them).
    const char* m_ModelId;  // 0x10
    u8 pad_18[0x20 - 0x18];
    // Where the object stands and how it is turned.
    math::Vec3 m_Position;  // 0x20
    math::Vec3 m_Rotation;  // 0x30
    u32 m_OpenDelay;
    u32 m_DestroyDelay;
    u32 m_StayDelay;
    bool m_SlideUp;
    bool m_A1OpenCurtain;
    bool m_FlipSide;
    bool m_NoSlide;
    // The curtain's pattern animation by stage set (a battle set's entry of BTLOBJ_TYPE_CURTAIN).
    const char* m_PatternNames[4];  // 0x50
    StageObjectBakeFade m_BakeFades[STAGE_OBJECT_BAKE_FADE_MAX];  // 0x70
    // A background object's animation by stage set, played on channel m_SetAnimeChannel when that
    // is not 0.
    s32 m_SetAnimeChannel;          // 0x1c0
    const char* m_SetAnimeS;        // 0x1c8
    const char* m_SetAnimeM;
    const char* m_SetAnimeL;
    const char* m_SetAnimeMax;
    u8 pad_1e8[0x1f0 - 0x1e8];
};
static_assert(sizeof(StageObjectFixData) == 0x1f0, "StageObjectFixData layout");
static_assert(offsetof(StageObjectFixData, m_Position) == 0x20, "StageObjectFixData::m_Position");
static_assert(offsetof(StageObjectFixData, m_OpenDelay) == 0x40, "StageObjectFixData::m_OpenDelay");
static_assert(offsetof(StageObjectFixData, m_SetAnimeChannel) == 0x1c0, "StageObjectFixData::m_SetAnimeChannel");
static_assert(offsetof(StageObjectFixData, m_FlipSide) == 0x4e, "StageObjectFixData::m_FlipSide");

/** An object of the stage (a wall, a nozzle, the curtain, ...) and the script that moves it. */
struct StageObject {
    /**
     * Clears the object: zero vectors, unit scales, no fix data or map object. The object itself has only its
     * members' constructors (zero vectors, an empty handle): `new StageWork()` runs them for every object
     * before the objects are cleared.
     */
    void clear();

    // Positive while the object exists.
    s32 m_Id;
    u8 pad_4[0x10 - 0x4];
    math::Vec3 m_Position;
    math::Vec3 m_OffsetPosition;
    math::Vec3 m_Rotation;  // 0x30
    math::Vec3 m_Scale;
    // The shake added to the position. Name invented.
    math::Vec3 m_Shake;  // 0x50
    // What the map object was last moved by: it is moved again when one differs. Names invented.
    math::Vec3 m_LastPosition;        // 0x60
    math::Vec3 m_LastOffsetPosition;  // 0x70
    math::Vec3 m_LastRotation;        // 0x80
    math::Vec3 m_LastScale;           // 0x90
    math::Vec3 m_LastShake;           // 0xa0
    const StageObjectFixData* m_FixData;
    s32 m_Belong;
    // STAGE_OBJECT_FLAG_*
    u32 m_Flags;
    f32 m_TurnDelay;
    f32 m_TurnCount;
    u32 reserved_c8[4];
    // The map object of the stage object.
    mobj::MobjHandle m_Mobj;
    // Whether the map object is shown, after STAGE_OBJECT_FLAG_HIDE.
    bool m_Shown;  // 0xf8
    u8 pad_f9[0x100 - 0xf9];
};

/** Starts turning nozzle `nozzle`. */
void StageNozzleTurn(s32 nozzle);

/**
 * The attack data of the stage's set (StageWork::m_AttackData): the names of the weapons of
 * its nozzle and fog attacks, indexed by nozzle type (two per type) or fog type.
 */
struct StageAttackData {
    // The weights StageWork::nozzleWorkCheck picks the nozzle type by: NOZZLE_TYPE_NORMAL, _EXPLOSION
    // and _FIRE.
    s32 m_NozzleTypeRates[3];
    u8 pad_c[0x10 - 0xc];
    const char* m_WeaponNames[9];
};

/**
 * The falling objects of the stage's set (StageWork::m_FallData): the weapon names of the
 * falling frame and of each falling object kind (BTLFALLOBJECT_KIND_*).
 */
struct StageFallData {
    const char* m_FrameWeapon;
    // The weights _object_fall_lots_type picks the falling object kind by (BTLFALLOBJECT_KIND_*).
    s32 m_KindRates[9];  // 0x08
    // The weights _object_fall_choice_targe picks the target by, for each kind: the player's
    // side, the enemies, the audience (BTLFALLOBJ_TARGETTYPE_*).
    s32 m_TargetRates[9][3];  // 0x2c
    const char* m_ObjectWeapons[9];  // 0x98: by BTLFALLOBJECT_KIND_*
    u8 pad_e0[0x128 - 0xe0];
};
static_assert(sizeof(StageFallData) == 0x128, "StageFallData layout");
static_assert(offsetof(StageFallData, m_ObjectWeapons) == 0x98, "StageFallData layout");

/** The context of one of the stage's scripts. */
// FAKE: cleared again member by member, with the pointer's address taken first: it sets where
// BattleWork::init makes the address of the last event's pointer.
struct StageEvent : public as::ContextHandle {
    StageEvent() {
        as::Context*& context = m_Ptr;
        m_Index = as::HandlePtr::INVALID_INDEX;
        m_Serial = 0;
        context = nullptr;
    }
    using as::ContextHandle::operator=;
};

/**
 * The stage of the battle (BattleWork::m_StageWork): its objects, its fogs and nozzles and what falls on it.
 */
class StageWork {
public:
    /** Sets the stage up from its set's data: the stage objects and the stage's scripts. */
    void init();
    /** The index of the object called `name`, or -1. */
    s32 findObject(const char* name);
    /** Starts the falling object event if one is due; the context running it. */
    as::ContextHandle objectFallCheck();
    /** Clears the fog around an exploding bomb at `pos`. */
    void dispellFogFromBomb(const math::Vec3& pos);
    /** Removes the map objects of the stage objects and stops the stage's scripts. */
    void end();
    /** Runs the script that closes the stage's wall, once. */
    void closeWall();
    /**
     * Counts a turn of the fog on each side and runs the script that ends it when a count reaches 0; false
     * when a side's fog ended and none is left counting.
     */
    bool turnFog();
    /** Ends the fog of both sides at once; 0. */
    s32 endFog();
    /**
     * The stage's frame: moves the objects' map objects after their positions and runs the stage's model
     * animations.
     */
    void main();
    /**
     * Knocks over what an attack with `weapon` knocks over on the stage, by the weapon's stage effect rates
     * (GameCube TTYD's btlevtcmd_WeaponAftereffect).
     */
    void aftereffect(data::WEAPON* weapon);
    /**
     * From stage set 1 up and below the stage's NOZZLE_MAX_COUNT, picks the nozzle type if it is not chosen
     * yet and starts the nozzles' work event (_nozzle_work_event_1 for `aftereffect`, else
     * _nozzle_work_event_0) once; with low HP Mario may cancel an aftereffect that hits his side.
     * `kind` is a NOZZLE_TARGET_*. True once the event runs.
     */
    bool nozzleWorkCheck(bool aftereffect, u32 kind);

    StageObject m_Objects[STAGE_OBJECT_MAX];
    // The state after the objects.
    struct {
        u32 reserved_2000[3];
        // The fogs the stage's attacks made so far (against FOG_MAX_COUNT).
        s32 m_FogCount;  // 0x200c
        s32 m_NozzleDoneCount;
        u8 pad_2014[0x2020 - 0x2014];
        // The rotation every object of the B belongings (BTLBGSETBELONG_B to _BPE) takes, and what it was
        // when they were last moved.
        math::Vec3 m_BRotation;      // 0x2020
        math::Vec3 m_LastBRotation;  // 0x2030
        // STAGE_FLAG_*
        u32 m_Flags;
        u8 pad_2044[0x2048 - 0x2044];
        // The scripts the stage runs (STAGE_EVENT_MAX of them).
        StageEvent m_Events[STAGE_EVENT_MAX];
        const StageAttackData* m_AttackData;
        // The weapons of the falling objects.
        const StageFallData* m_FallData;
        // The weapons of the nozzles' attacks (the fog's attack uses the first), null when unset;
        // they point into m_WeaponData.
        const data::WEAPON* m_Weapons[2];
        data::WEAPON m_WeaponData[2];
        // NOZZLE_DIR_*
        s32 m_NozzleDir[2];
        // Set to 1 when a nozzle starts turning.
        s32 m_NozzleTurn[2];
        // NOZZLE_TYPE_NORMAL, _EXPLOSION, _FIRE or STAGE_NOZZLE_TYPE_NONE; -1 until nozzleWorkCheck picks it.
        s32 m_NozzleType;
        // The target nozzleWorkCheck was last called with (NOZZLE_TARGET_*).
        u32 m_NozzleWorkKind;
        // The scripts turning the nozzles.
        as::ContextHandle m_NozzleTurnEvent[STAGE_NOZZLE_MAX] = {as::ContextHandle(nullptr), as::ContextHandle(nullptr), as::ContextHandle(nullptr)};
        // Set once an attack turned the nozzles (StageWork::aftereffect).
        bool m_NozzleTurnStarted;  // 0x26e0
        // Set once nozzleWorkCheck started the nozzles' work event.
        bool m_NozzleWorkStarted;
        u8 pad_26e2[0x26e4 - 0x26e2];
        // Added to the weights of the right nozzle's turn and work (cleared when its work is picked).
        s32 m_NozzleBonusRate;  // 0x26e4
        // NOZZLE_TYPE_MIST_*
        s32 m_FogType;
        u8 pad_26ec[0x26f0 - 0x26ec];
        // The script of the fog.
        as::ContextHandle m_FogEvent{nullptr};
        s32 m_FogTurnCountP;
        s32 m_FogTurnCountE;
        // The script closing the wall.
        as::ContextHandle m_CloseWallEvent{nullptr};
        // The script of the falling frame.
        as::ContextHandle m_FallFrameEvent{nullptr};
        // The script of the falling objects.
        as::ContextHandle m_ObjectFallEvent{nullptr};
        // Set while an enemy that can still move holds the wait natives of the falling objects
        // (_object_fall_wait), the map objects' shake (_set_mobj_shake_wait), the fog
        // (_fog_work_wait) and the nozzles (_nozzle_work_wait, _nozzle_turn_wait).
        bool m_ObjectFallWaitsEnemy;  // 0x2758
        bool m_MobjShakeWaitsEnemy;   // 0x2759
        bool m_FogWaitsEnemy;         // 0x275a
        bool m_NozzleWaitsEnemy;      // 0x275b
        u8 pad_275c[0x2760 - 0x275c];
        // The script moving the speakers' cones (StageWork::init).
        as::ContextHandle m_SpeakerEvent{nullptr};
    };
};

static_assert(offsetof(StageObjectFixData, m_BakeFades) == 0x70, "StageObjectFixData::m_BakeFades");
static_assert(offsetof(StageObject, m_Shown) == 0xf8, "StageObject::m_Shown");
static_assert(offsetof(StageWork, m_BRotation) == 0x2020, "StageWork::m_BRotation");
static_assert(offsetof(StageWork, m_Flags) == 0x2040, "StageWork::m_Flags");
static_assert(offsetof(StageWork, m_FogCount) == 0x200c, "StageWork::m_FogCount");
static_assert(offsetof(StageWork, m_NozzleBonusRate) == 0x26e4, "StageWork::m_NozzleBonusRate");
static_assert(offsetof(StageWork, m_FogType) == 0x26e8, "StageWork::m_FogType");
static_assert(offsetof(StageWork, m_SpeakerEvent) == 0x2760, "StageWork::m_SpeakerEvent");

}  // namespace btl
}  // namespace wld
