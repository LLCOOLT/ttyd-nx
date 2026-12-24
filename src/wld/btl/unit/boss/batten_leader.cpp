// The battle unit data file boss/batten_leader (Sir Grodus): fixed data for the battle data module, and the flights
// of his satellites, the Grodus Xs. Each of up to four flies along a spline of five points to him or away from him
// in 60 frames.

#include "math/interp.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

/** The unit kind's entry (data/main_units.cpp registers it). */
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) data::ENTRYUNIT entry_batten_satellite = {
    "バツバリアン", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
    math::Vec3(1000.0f, 0.0f, 1000.0f)};

namespace boss {

// The unit works of the leader that hold the unit ids of his satellites (-1 for none) and their flights.
const s32 BATTEN_LEADER_WORK_SATELLITE = 10;
const s32 BATTEN_LEADER_WORK_MOVE = 14;
// The part work of a satellite that holds the path it flew out on.
const s32 BATTEN_SATELLITE_PARTS_WORK_PATH = 1;

const s32 SATELLITE_MAX = 4;
const s32 SATELLITE_PATH_POINTS = 5;
const f32 SATELLITE_MOVE_FRAMES = 60.0f;

/** Pose tables of the parts: a pose label and its frames, ended by 0. Unknown: nothing reads them. */
UnitWork pose_table_batten_leader_00[] = {"L_1B", -2, "L_1A", 80, "L_1B", 80, 0};
UnitWork pose_table_batten_leader_01[] = {"L_4E", 0, 0};
UnitWork pose_table_batten_leader_02[] = {"L_1B", -3, "L_1A", 200, 0};
UnitWork pose_table_batten_leader_03[] = {"L_4A", 400, "L_4A", 400, "L_4B", 400, "L_4A", 400, 0};
UnitWork pose_table_batten_leader_04[] = {"L_3A", 400, "L_3B", 400, "L_3A", 400, "L_3A", 400, 0};
UnitWork pose_table_batten_leader_05[] = {"L_2B", 400, "L_2A", 400, "L_2A", 400, "L_2A", 400, 0};
UnitWork pose_table_batten_leader_06[] = {"L_4A", 200, "L_4A", 200, "L_4B", 200, "L_4A", 200, 0};
UnitWork pose_table_batten_leader_07[] = {"L_3A", 200, "L_3B", 200, "L_3A", 200, "L_3A", 200, 0};
UnitWork pose_table_batten_leader_08[] = {"L_2B", 200, "L_2A", 200, "L_2A", 200, "L_2A", 200, 0};
UnitWork pose_table_batten_leader_09[] = {"L_4A", -4, "L_4B", -4, 0};
UnitWork pose_table_batten_leader_10[] = {"L_3A", -4, "L_3B", -4, 0};
UnitWork pose_table_batten_leader_11[] = {"L_2B", -4, "L_2A", -4, 0};
UnitWork pose_table_batten_leader_12[] = {"L_4E", 0, 0};
UnitWork pose_table_batten_leader_13[] = {"L_3E", 0, 0};
UnitWork pose_table_batten_leader_14[] = {"L_2E", 0, 0};
UnitWork pose_table_batten_leader_15[] = {"L_4A", -1, 0};
UnitWork pose_table_batten_leader_16[] = {"L_3A", -1, 0};
UnitWork pose_table_batten_leader_17[] = {"L_2A", -1, 0};
UnitWork pose_table_batten_leader_18[] = {"L_4B", -1, 0};
UnitWork pose_table_batten_leader_19[] = {"L_3B", -1, 0};
UnitWork pose_table_batten_leader_20[] = {"L_2B", -1, 0};
UnitWork pose_table_batten_leader_21[] = {"L_3C", 0, "L_3B", 1000, "L_3D", 0, "L_3A", 1000, 0};
UnitWork pose_table_batten_leader_22[] = {"L_3A", -1, 0};

/** A satellite's flight (0x90 bytes), kept in the leader's unit work BATTEN_LEADER_WORK_MOVE + n while it flies. */
struct SatelliteMove {
    s32 num;              // 0x00: the points of the path (5)
    math::Vec3* points;   // 0x08
    f32 times[8];         // 0x10: SplineMakeTable's times
    math::Vec3 table[SATELLITE_PATH_POINTS];  // 0x30: SplineMakeTable's derivatives
    f32 time;             // 0x80
    u8 pad_84[0x90 - 0x84];
};

/** The paths back to the leader, each the way back of the path out with the same index. */
static math::Vec3 s_SatelliteInPath0[SATELLITE_PATH_POINTS] = {math::Vec3(38.0f, 45.0f, 25.0f),
                                                               math::Vec3(30.4f, -0.6000023f, -5.0f),
                                                               math::Vec3(19.0f, -15.799999f, -5.0f),
                                                               math::Vec3(7.6f, -0.6000023f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath1[SATELLITE_PATH_POINTS] = {math::Vec3(38.0f, 45.0f, 25.0f),
                                                               math::Vec3(30.4f, -0.6000023f, -5.0f),
                                                               math::Vec3(19.0f, -15.799999f, -5.0f),
                                                               math::Vec3(7.6f, -0.6000023f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath2[SATELLITE_PATH_POINTS] = {math::Vec3(-38.0f, 45.0f, 25.0f),
                                                               math::Vec3(-30.4f, 90.600006f, -5.0f),
                                                               math::Vec3(-19.0f, 90.600006f, -5.0f),
                                                               math::Vec3(-7.6f, 90.600006f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath3[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 83.0f, 25.0f),
                                                               math::Vec3(0.0f, 113.4f, -5.0f),
                                                               math::Vec3(0.0f, 121.0f, -5.0f),
                                                               math::Vec3(0.0f, 83.0f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath4[SATELLITE_PATH_POINTS] = {math::Vec3(38.0f, 7.0f, 25.0f),
                                                               math::Vec3(60.8f, -15.799999f, -5.0f),
                                                               math::Vec3(45.600002f, -8.200001f, -5.0f),
                                                               math::Vec3(30.4f, 7.0f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath5[SATELLITE_PATH_POINTS] = {math::Vec3(-38.0f, 7.0f, 25.0f),
                                                               math::Vec3(-60.8f, -15.799999f, -5.0f),
                                                               math::Vec3(-45.600002f, -8.200001f, -5.0f),
                                                               math::Vec3(-30.4f, 7.0f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath6[SATELLITE_PATH_POINTS] = {math::Vec3(38.0f, 83.0f, 25.0f),
                                                               math::Vec3(45.600002f, 98.2f, -5.0f),
                                                               math::Vec3(60.8f, 113.4f, -5.0f),
                                                               math::Vec3(30.4f, 83.0f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath7[SATELLITE_PATH_POINTS] = {math::Vec3(-38.0f, 83.0f, 25.0f),
                                                               math::Vec3(-45.600002f, 98.2f, -5.0f),
                                                               math::Vec3(-60.8f, 113.4f, -5.0f),
                                                               math::Vec3(-30.4f, 83.0f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath8[SATELLITE_PATH_POINTS] = {math::Vec3(38.0f, 7.0f, 25.0f),
                                                               math::Vec3(45.600002f, -8.200001f, -5.0f),
                                                               math::Vec3(60.8f, -23.400002f, -5.0f),
                                                               math::Vec3(30.4f, 7.0f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};
static math::Vec3 s_SatelliteInPath9[SATELLITE_PATH_POINTS] = {math::Vec3(-38.0f, 7.0f, 25.0f),
                                                               math::Vec3(-45.600002f, -8.200001f, -5.0f),
                                                               math::Vec3(-60.8f, -23.400002f, -5.0f),
                                                               math::Vec3(-30.4f, 7.0f, -5.0f),
                                                               math::Vec3(0.0f, 45.0f, -5.0f)};

/** The paths away from the leader: one for one satellite, two for two, three for three and four for four. */
static math::Vec3 s_SatelliteOutPath0[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(-53.2f, -8.200001f, -5.0f),
                                                                math::Vec3(-60.8f, 45.0f, -5.0f),
                                                                math::Vec3(45.600002f, 105.8f, -5.0f),
                                                                math::Vec3(38.0f, 45.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath1[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(7.6f, 90.600006f, -5.0f),
                                                                math::Vec3(19.0f, 105.8f, -5.0f),
                                                                math::Vec3(30.4f, 90.600006f, -5.0f),
                                                                math::Vec3(38.0f, 45.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath2[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(-7.6f, -0.6000023f, -5.0f),
                                                                math::Vec3(-19.0f, -15.799999f, -5.0f),
                                                                math::Vec3(-30.4f, -0.6000023f, -5.0f),
                                                                math::Vec3(-38.0f, 45.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath3[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(0.0f, 83.0f, -5.0f),
                                                                math::Vec3(0.0f, 121.0f, -5.0f),
                                                                math::Vec3(0.0f, 113.4f, -5.0f),
                                                                math::Vec3(0.0f, 83.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath4[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(38.0f, 14.6f, -5.0f),
                                                                math::Vec3(68.4f, -0.6000023f, -5.0f),
                                                                math::Vec3(45.600002f, 7.0f, -5.0f),
                                                                math::Vec3(38.0f, 7.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath5[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(-38.0f, 14.6f, -5.0f),
                                                                math::Vec3(-68.4f, -0.6000023f, -5.0f),
                                                                math::Vec3(-45.600002f, 7.0f, -5.0f),
                                                                math::Vec3(-38.0f, 7.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath6[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(38.0f, 75.4f, -5.0f),
                                                                math::Vec3(68.4f, 90.600006f, -5.0f),
                                                                math::Vec3(45.600002f, 83.0f, -5.0f),
                                                                math::Vec3(38.0f, 83.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath7[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(-38.0f, 75.4f, -5.0f),
                                                                math::Vec3(-68.4f, 90.600006f, -5.0f),
                                                                math::Vec3(-45.600002f, 83.0f, -5.0f),
                                                                math::Vec3(-38.0f, 83.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath8[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(38.0f, 14.6f, -5.0f),
                                                                math::Vec3(68.4f, -0.6000023f, -5.0f),
                                                                math::Vec3(45.600002f, 7.0f, -5.0f),
                                                                math::Vec3(38.0f, 7.0f, 25.0f)};
static math::Vec3 s_SatelliteOutPath9[SATELLITE_PATH_POINTS] = {math::Vec3(0.0f, 45.0f, -5.0f),
                                                                math::Vec3(-38.0f, 14.6f, -5.0f),
                                                                math::Vec3(-68.4f, -0.6000023f, -5.0f),
                                                                math::Vec3(-45.600002f, 7.0f, -5.0f),
                                                                math::Vec3(-38.0f, 7.0f, 25.0f)};

/** Whether a value of the unit's data is -1, which means "none", whatever its type. */
static inline bool IsNoUnitWork(const UnitWork& work) {
    switch (work.m_Type) {
    case UNITWORK_POINTER:
        return work.m_Value.i == -1;
    case UNITWORK_STRING:
        return work.m_Value.i == -1;
    case UNITWORK_INT:
        return static_cast<s32>(work.m_Value.i) == -1;
    case UNITWORK_FLOAT:
        return static_cast<s32>(work.m_Value.f) == -1;
    default:
        return false;
    }
}

/** Starts satellite `no` of `leader` on `path`; false when the leader has no satellite `no`. */
bool StartSatelliteMove(BTLUNIT* leader, s32 no, math::Vec3* path) {
    SatelliteMove* move = static_cast<SatelliteMove*>(g_BattleAllocator.Allocate(sizeof(SatelliteMove), 0x20));
    if (IsNoUnitWork(leader->m_UnitWork[no + BATTEN_LEADER_WORK_SATELLITE])) {
        return false;
    }
    // BUG: BATTEN_LEADER_WORK_MOVE + n runs past UNIT_WORK_MAX for the third and fourth satellites.
    UnitWork& slot = leader->m_UnitWork[no + BATTEN_LEADER_WORK_MOVE];
    slot.m_Type = UNITWORK_POINTER;
    slot.m_Value.pointer = move;
    move->points = path;
    move->num = SATELLITE_PATH_POINTS;
    move->time = 0.0f;
    SplineMakeTable(SATELLITE_PATH_POINTS, path, move->times, move->table);
    BTLUNIT* satellite =
        g_BattleWork->m_Units[static_cast<u32>(leader->m_UnitWork[no + BATTEN_LEADER_WORK_SATELLITE].getInt())];
    UNITPARTS* parts = satellite->getParts(1);
    parts->m_PartsWork[BATTEN_SATELLITE_PARTS_WORK_PATH].m_Type = UNITWORK_POINTER;
    parts->m_PartsWork[BATTEN_SATELLITE_PARTS_WORK_PATH].m_Value.pointer = path;
    return true;
}

/**
 * Moves satellite `no` of `leader` a frame along its path; false when it is not flying (and frees the flight
 * once its 60 frames are over).
 */
bool UpdateSatelliteMove(BTLUNIT* leader, s32 no) {
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (IsNoUnitWork(leader->m_UnitWork[no + BATTEN_LEADER_WORK_SATELLITE])) {
        return false;
    }
    UnitWork& slot = leader->m_UnitWork[no + BATTEN_LEADER_WORK_MOVE];
    SatelliteMove* move = reinterpret_cast<SatelliteMove*>(slot.getPointer());
    if (move == nullptr) {
        return false;
    }
    if (move->time >= SATELLITE_MOVE_FRAMES) {
        g_BattleAllocator.Free(move);
        slot.m_Type = UNITWORK_INT;
        slot.m_Value.i = 0;
        return false;
    }
    f32 t = IntplValue(0.0f, 1.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(move->time), 60, false);
    SplineGetValue(&pos, t, move->num, move->points, move->times, move->table);
    u32 id = leader->m_UnitWork[no + BATTEN_LEADER_WORK_SATELLITE].getInt();
    if (id < UNIT_MAX) {
        BTLUNIT* satellite = g_BattleWork->m_Units[id];
        if (satellite != nullptr) {
            // The path is drawn facing right; it turns with the leader.
            math::Vec3 leaderPos = leader->m_Position;
            f32 x = leaderPos.get_x() + static_cast<f32>(leader->m_FaceDirection) * pos.get_x();
            math::Vec3 at = leaderPos + pos;
            f32 y = at.get_y() + 5.0f;
            satellite->m_Position = math::Vec3(x, y, at.get_z());
            satellite->m_HomePosition = math::Vec3(
                leaderPos.get_x() + static_cast<f32>(leader->m_FaceDirection) * pos.get_x(),
                y, at.get_z());
            move->time += pouch::g_PouchData->fieldTimeStep;
            return true;
        }
    }
    return false;
}

/** The way back for the path `outside` that a satellite flew out on, or null. */
static math::Vec3* GetBattenInsidePath(const void* outside) {
    if (outside == s_SatelliteOutPath0)
        return s_SatelliteInPath0;
    if (outside == s_SatelliteOutPath1)
        return s_SatelliteInPath1;
    if (outside == s_SatelliteOutPath2)
        return s_SatelliteInPath2;
    if (outside == s_SatelliteOutPath3)
        return s_SatelliteInPath3;
    if (outside == s_SatelliteOutPath4)
        return s_SatelliteInPath4;
    if (outside == s_SatelliteOutPath5)
        return s_SatelliteInPath5;
    if (outside == s_SatelliteOutPath6)
        return s_SatelliteInPath6;
    if (outside == s_SatelliteOutPath7)
        return s_SatelliteInPath7;
    if (outside == s_SatelliteOutPath8)
        return s_SatelliteInPath8;
    if (outside == s_SatelliteOutPath9)
        return s_SatelliteInPath9;
    return nullptr;
}

/** The next satellite from slot `i` on starts along `path`; the slot after it. */
static inline s32 SendBattenSatellite(BTLUNIT* leader, s32 i, math::Vec3* path) {
    while (!StartSatelliteMove(leader, i, path)) {
        i++;
    }
    return i + 1;
}

/**
 * Flies the satellites of the unit `unitId` means back to it, each on the way back of the path it flew out on;
 * 2 once none flies any more.
 */
s32 BattenSatelliteToInside(bool isFirstCall, s32 unitId, s32 num) {
    (void)num;
    BTLUNIT* leader = GetUnit(unitId);
    if (isFirstCall) {
// Kept (possibly original): the loop stays rolled.
#pragma clang loop unroll(disable)
        for (s32 i = 0; i < SATELLITE_MAX; i++) {
            if (IsNoUnitWork(leader->m_UnitWork[i + BATTEN_LEADER_WORK_SATELLITE])) {
                continue;
            }
            const void* path = reinterpret_cast<const void*>(
                g_BattleWork->m_Units[static_cast<u32>(leader->m_UnitWork[i + BATTEN_LEADER_WORK_SATELLITE].getInt())]
                    ->getParts(1)
                    ->m_PartsWork[BATTEN_SATELLITE_PARTS_WORK_PATH]
                    .getPointer());
            math::Vec3* inside = GetBattenInsidePath(path);
            if (inside != nullptr) {
                StartSatelliteMove(leader, i, inside);
            }
        }
    }
    u8 moving = 0;
// Kept (possibly original): the loop stays rolled.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < SATELLITE_MAX; i++) {
        if (UpdateSatelliteMove(leader, i)) {
            moving = 1;
        }
    }
    return moving != 0 ? 0 : 2;
}

/**
 * Flies `num` (1 to 4) satellites of the unit `unitId` means out from it, each on the next of its paths for
 * that number; 2 once none flies any more, or at once for another number.
 */
s32 BattenSatelliteToOutside(bool isFirstCall, s32 unitId, s32 num) {
    BTLUNIT* leader = GetUnit(unitId);
    if (isFirstCall) {
        s32 i = 0;
        switch (num) {
        case 1:
            SendBattenSatellite(leader, i, s_SatelliteOutPath0);
            break;
        case 2:
            i = SendBattenSatellite(leader, i, s_SatelliteOutPath1);
            SendBattenSatellite(leader, i, s_SatelliteOutPath2);
            break;
        case 3:
            i = SendBattenSatellite(leader, i, s_SatelliteOutPath3);
            i = SendBattenSatellite(leader, i, s_SatelliteOutPath4);
            SendBattenSatellite(leader, i, s_SatelliteOutPath5);
            break;
        case 4:
            i = SendBattenSatellite(leader, i, s_SatelliteOutPath6);
            i = SendBattenSatellite(leader, i, s_SatelliteOutPath7);
            i = SendBattenSatellite(leader, i, s_SatelliteOutPath8);
            SendBattenSatellite(leader, i, s_SatelliteOutPath9);
            break;
        default:
            return 2;
        }
    }
    u8 moving = 0;
// Kept (possibly original): the loop stays rolled.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < SATELLITE_MAX; i++) {
        if (UpdateSatelliteMove(leader, i)) {
            moving = 1;
        }
    }
    return moving != 0 ? 0 : 2;
}

/** The unit's events by index. */
data::BATTLEDATA batten_leader_data_table[] = {
    {BATTLEDATAINDEX_DMG_SWALLOW_FAILED, "damage_event_swallow"},
    {BATTLEDATAINDEX_DMG_SWALLOW_SPEW, "damage_event_swallow"},
    {BATTLEDATAINDEX_DMG_SWALLOW_SHOT, "damage_event_swallow"},
    {BATTLEDATAINDEX_DMG_DEFAULT_EVENT, "damage_sub_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

}  // namespace boss

data::UNITFIXDATA unit_batten_leader("ENEMY_BATTEN_LEADER_BASIC_PARAM", UNITATTR_NULL,
                                     "ENEMY_BATTEN_LEADER_REGIST_STATUS", 7, "bossBattenLeader_parts",
                                     "bossBattenLeader_init_event", boss::batten_leader_data_table);

}  // namespace unit
}  // namespace btl
}  // namespace wld
