#pragma once

// The enemy units' battle events behind the btl::unit::enemy and btl::unit::boss natives (the
// Yux, the Bristle, the Fuzzy Horde and the fake Mario). The names are invented after the natives
// that call them (NAME_PROVENANCE.md). A step takes whether the native is called for the first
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
// The part work slot (UNITPARTS::m_PartsWork of part 1) of a satellite that names the path it
// flew out along.
const s32 BARRIERN_SATELLITE_PARTS_WORK_PATH = 2;
// The frames of a satellite's move.
const s32 BARRIERN_SATELLITE_MOVE_FRAMES = 60;

// One satellite's move along a five-point spline (0x90 bytes, from g_BattleAllocator).
struct SatelliteSpline {
    s32 m_PointNum;           // 0x00: always 5
    math::Vec3* m_Points;     // 0x08: the path (barriern_path*)
    f32 m_Times[5];           // 0x10: SplineMakeTable's times of the points
    math::Vec3 m_Table[5];    // 0x30: and its second derivatives
    f32 m_Frame;              // 0x80: 0..60
};
static_assert(sizeof(SatelliteSpline) == 0x90, "SatelliteSpline layout");
static_assert(offsetof(SatelliteSpline, m_Frame) == 0x80, "SatelliteSpline layout");

// Starts satellite `n`'s move along `path` (false when the slot is empty; 0x7100708990), and
// moves it one frame (false once it has arrived, or for none; 0x7100708b80).
bool BarriernSatelliteToInit(BTLUNIT* unit, s32 n, math::Vec3* path);
bool BarriernSatelliteToMain(BTLUNIT* unit, s32 n);
// The bodies of barriernSatelliteToInside (0x7100708630) and barriernSatelliteToOutside
// (0x7100708e20): 0 while a satellite moves, 2 once all have arrived.
s32 BarriernSatelliteToInside(bool isFirstCall, s32 unitId);
s32 BarriernSatelliteToOutside(bool isFirstCall, s32 unitId, s32 num);
// The body of outSplineTableSet: tags the first `num` satellites with their paths out
// (0x71007090b0).
void BarriernOutSplineTableSet(s32 unitId, s32 num);

// The body of the Bristle's _drop_item: the item the unit holds into `reg` (0x710070a800).
void BorodoDropItem(s32 unitId, as::string& reg);

// One Fuzzy of the horde (0x70 bytes; the GameCube release's Chorogun).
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
// Chorogun::m_State values the natives set or wait for (the GameCube release's numbers).
const s32 CHOROGUN_STATE_APPEAR = 1;        // drop into the formation (chorogun_appear)
const s32 CHOROGUN_STATE_SETTLED = 21;      // in the formation
const s32 CHOROGUN_STATE_APPROACH = 30;     // move to the target (chorogun_approach_target)
const s32 CHOROGUN_STATE_APPROACHED = 40;   // at the target
const s32 CHOROGUN_STATE_BOUND = 46;        // bounced off the target (chorogun_bound_target)
const s32 CHOROGUN_STATE_COUNTERED = 48;    // countered (chorogun_counterd)
const s32 CHOROGUN_STATE_COUNTER_FLY = 49;  // flying off after a counter
const s32 CHOROGUN_STATE_RETURN = 50;       // back to the formation (chorogun_after_attack)
const s32 CHOROGUN_STATE_RETURN_FLY = 51;   // back to the formation after a counter
const s32 CHOROGUN_STATE_ESCAPE = 60;       // run off the stage (chorogun_escape_all)

// The horde's crowd entries (0x7100edf6b8), drawn by chorogun_entry's SetupWithCount.
extern const fld::nannpc::Entry chorogun_ext_entries[];

// The Fuzzies (0x71025ba500) and the target of their attack (chorogun_set_target_id).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Chorogun* chorogun;
extern __attribute__((visibility("hidden"))) s32 chorogun_targetId;

// The large crowd's init and main hooks of the horde (chorogun_entry's SetupWithCount;
// 0x710070af60, 0x710070b330).
void ChorogunExtInit();
void ChorogunExtMain();
// The body of chorogun_dive_target: sends a random Fuzzy at the target over `frame` frames; the
// Fuzzy's index (0x710070bef0).
s32 ChorogunDiveTarget(bool isFirstCall, s32 frame);
// The body of chorogun_escape: up to 50 Fuzzies nearest the horde's home leave it
// (0x710070c110).
void ChorogunEscape();

// The partner's values the fake Mario keeps for each gullible partner (0x9c bytes; the GameCube
// release's FakerParam).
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
// The bodies of _load_param and _save_param: the partner `partyId` takes its values from the
// fake Mario `id`'s table, or gives them to it (0x710070cb70, 0x710070cd30).
void FakerMarioLoadParam(u32 id, u32 partyId);
void FakerMarioSaveParam(u32 id, u32 partyId);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
