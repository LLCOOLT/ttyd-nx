#pragma once

// The enemy units' battle events behind the btl::unit::enemy and btl::unit::boss script functions (the
// Yux, the Bandit, the Fuzzy Horde and the fake Mario). The names are invented after the script functions
// that call them (docs/NAME_PROVENANCE.md). A step takes whether the script function is called for the first
// time and returns non-zero when it is finished.

#include "as/string.h"
#include "math/vector.h"
#include "types.h"
#include "wld/btl/unit/status.h"

namespace wld {
namespace fld {
namespace nannpc {
struct Entry;
}
}  // namespace fld
}  // namespace wld

namespace wld {
namespace btl {
namespace unit {

class BTLUNIT;

namespace enemy {

// The Yux's work slots (BTLUNIT::m_UnitWork) its satellites fly by.
const s32 BARRIERN_WORK_SATELLITE = 4;          // the satellites' unit ids (4..7), -1 for none
const s32 BARRIERN_WORK_SATELLITE_SPLINE = 10;  // the move in progress of each (10..13)
const s32 BARRIERN_SATELLITE_MAX = 4;
const s32 BARRIERN_SATELLITE_PATH_POINTS = 5;
// The part work slot (UNITPARTS::m_PartsWork of part 1) of a satellite that names the path it
// flew out along.
const s32 BARRIERN_SATELLITE_PARTS_WORK_PATH = 2;
// The frames of a satellite's move.
const s32 BARRIERN_SATELLITE_MOVE_FRAMES = 60;

/** One satellite's move along a five-point spline (0x90 bytes, from g_BattleAllocator). */
struct SatelliteSpline {
    s32 m_PointNum;           // 0x00: always BARRIERN_SATELLITE_PATH_POINTS
    math::Vec3* m_Points;     // 0x08: the path (barriern_path*)
    f32 m_Times[BARRIERN_SATELLITE_PATH_POINTS];           // 0x10: SplineMakeTable's times of the points
    math::Vec3 m_Table[BARRIERN_SATELLITE_PATH_POINTS];    // 0x30: and its second derivatives
    f32 m_Frame;              // 0x80: 0..60
};
static_assert(sizeof(SatelliteSpline) == 0x90, "SatelliteSpline layout");
static_assert(offsetof(SatelliteSpline, m_Frame) == 0x80, "SatelliteSpline layout");

/**
 * Starts satellite `n`'s move along `path` (false when the slot is empty), and moves it one frame (false once
 * it has arrived, or for none).
 */
bool BarriernSatelliteToInit(BTLUNIT* unit, s32 n, math::Vec3* path);
bool BarriernSatelliteToMain(BTLUNIT* unit, s32 n);
/**
 * The bodies of barriernSatelliteToInside and barriernSatelliteToOutside: 0 while a satellite moves, 2 once
 * all have arrived.
 */
s32 BarriernSatelliteToInside(bool isFirstCall, s32 unitId);
s32 BarriernSatelliteToOutside(bool isFirstCall, s32 unitId, s32 num);
/** The body of outSplineTableSet: tags the first `num` satellites with their paths out. */
void BarriernOutSplineTableSet(s32 unitId, s32 num);

/** The body of the Bandit's _drop_item: the item the unit holds into `reg`. */
void BorodoDropItem(s32 unitId, as::string& reg);

/** One Fuzzy of the horde (0x70 bytes; the GameCube release's Chorogun). */
struct Chorogun {
    u32 m_Flags;  // 0x00: CHOROGUN_FLAG_*
    s32 m_State;  // 0x04: CHOROGUN_STATE_*
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_Vel;  // 0x10
    f32 m_Speed;       // 0x20
    u8 pad_24[0x30 - 0x24];
    // Its place in the formation.
    math::Vec3 m_Pos;  // 0x30
    f32 m_Timer;       // 0x40
    u8 pad_44[0x50 - 0x44];
    math::Vec3 m_Target;  // 0x50
    // Set once the Fuzzy came within 10 of its target (the march stops at the next landing).
    bool m_Reached;  // 0x60
    u8 pad_61[0x70 - 0x61];
};
static_assert(sizeof(Chorogun) == 0x70, "Chorogun layout");
static_assert(offsetof(Chorogun, m_Reached) == 0x60, "Chorogun layout");
const u32 CHOROGUN_FLAG_ALIVE = 1;
const s32 CHOROGUN_NUM = 1000;
// Chorogun::m_State (the GameCube game's numbers). In all of them but NONE and HIDDEN the Fuzzy hops.
const s32 CHOROGUN_STATE_NONE = 0;
const s32 CHOROGUN_STATE_APPEAR = 1;        // set by chorogun_appear: waits its time, then falls from the sky
const s32 CHOROGUN_STATE_APPEAR_FALL = 2;
const s32 CHOROGUN_STATE_APPEAR_HOP = 10;   // towards its place in the formation
const s32 CHOROGUN_STATE_SETTLE = 20;
const s32 CHOROGUN_STATE_SETTLED = 21;      // about its place in the formation
const s32 CHOROGUN_STATE_APPROACH = 30;     // set by chorogun_approach_target: chooses a place at the target
const s32 CHOROGUN_STATE_APPROACH_HOP = 31;
const s32 CHOROGUN_STATE_APPROACHED = 40;   // hops at the target
const s32 CHOROGUN_STATE_DIVE = 45;         // dives at the target (ChorogunDiveTarget)
const s32 CHOROGUN_STATE_BOUND = 46;        // set by chorogun_bound_target: bounces off the target
const s32 CHOROGUN_STATE_BOUND_FLY = 47;
const s32 CHOROGUN_STATE_COUNTERED = 48;    // set by chorogun_counterd
const s32 CHOROGUN_STATE_COUNTER_FLY = 49;  // flies off after a counter
const s32 CHOROGUN_STATE_RETURN = 50;       // set by chorogun_after_attack: back to the formation
const s32 CHOROGUN_STATE_RETURN_FLY = 51;   // back to the formation, for one that a counter still throws
const s32 CHOROGUN_STATE_ESCAPE = 60;       // set by chorogun_escape_all and ChorogunEscape
const s32 CHOROGUN_STATE_ESCAPE_HOP = 61;   // off the stage
const s32 CHOROGUN_STATE_HIDDEN = 99;

/** The horde's crowd entries, drawn by chorogun_entry's SetupWithCount. */
extern const fld::nannpc::Entry chorogun_ext_entries[];

// The Fuzzies and the target of their attack (chorogun_set_target_id).
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Chorogun* chorogun;
extern __attribute__((visibility("hidden"))) s32 chorogun_targetId;

/** The large crowd's init and main hooks of the horde (chorogun_entry's SetupWithCount). */
void ChorogunExtInit();
void ChorogunExtMain();
/** The body of chorogun_dive_target: sends a random Fuzzy at the target over `frame` frames; the Fuzzy's index. */
s32 ChorogunDiveTarget(bool isFirstCall, s32 frame);
/** The body of chorogun_escape: up to 50 Fuzzies nearest the horde's home leave it. */
void ChorogunEscape();

/**
 * The partner's values the fake Mario keeps for each gullible partner (0x9c bytes; the GameCube
 * release's FakerParam).
 */
struct FakerParam {
    f32 m_Size;
    UnitStatus m_Status;
    u32 m_StatusFlags;
    u16 m_SkillDisableTurn;
    u16 m_ItemDisableTurn;
    s16 m_Hp;
    s16 m_MaxHp;
    s16 m_Fp;
    s16 m_MaxFp;
};
static_assert(sizeof(FakerParam) == 0x9c, "FakerParam layout");
/**
 * The bodies of _load_param and _save_param: the partner `partyId` takes its values from the fake Mario `id`'s
 * table, or gives them to it.
 */
void FakerMarioLoadParam(u32 id, u32 partyId);
void FakerMarioSaveParam(u32 id, u32 partyId);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
