// The battle unit data file enemy/barriern (Yux): fixed data for the battle data module, and the flights of its
// satellites, the Mini-Yuxes. The X-Yux and the Z-Yux use them too.

#include "math/interp.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/enemy/enemy.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_barriern_satellite_normal = {"プチバリアン", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                   math::Vec3(1000.0f, 0.0f, 1000.0f)};

/**
 * The paths of the satellites, five points each relative to the Yux: 1 to 10 fly back to it, 11 to 20 out from it.
 * Path 11 is for one satellite, 12 and 13 for two, 14 to 16 for three, 17 to 20 for four; each way back is 10 less.
 */
math::Vec3 barriern_path1[] = {
    math::Vec3(25.0f, 0.0f, 1.0f),
    math::Vec3(20.0f, -30.0f, -1.0f),
    math::Vec3(12.5f, -40.0f, -1.0f),
    math::Vec3(5.0f, -30.0f, -1.0f),
    math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path2[] = {
    math::Vec3(25.0f, 0.0f, 1.0f),
    math::Vec3(20.0f, -30.0f, -1.0f),
    math::Vec3(12.5f, -40.0f, -1.0f),
    math::Vec3(5.0f, -30.0f, -1.0f),
    math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path3[] = {
    math::Vec3(-25.0f, 0.0f, 1.0f),
    math::Vec3(-20.0f, 30.0f, -1.0f),
    math::Vec3(-12.5f, 30.0f, -1.0f),
    math::Vec3(-5.0f, 30.0f, -1.0f),
    math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path4[] = {
    math::Vec3(0.0f, 25.0f, 1.0f),
    math::Vec3(0.0f, 45.0f, -1.0f),
    math::Vec3(0.0f, 50.0f, -1.0f),
    math::Vec3(0.0f, 25.0f, -1.0f),
    math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path5[] = {
    math::Vec3(25.0f, -25.0f, 1.0f),
    math::Vec3(40.0f, -40.0f, -1.0f),
    math::Vec3(30.0f, -35.0f, -1.0f),
    math::Vec3(20.0f, -25.0f, -1.0f),
    math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path6[] = {
    math::Vec3(-25.0f, -25.0f, 1.0f),
    math::Vec3(-40.0f, -40.0f, -1.0f),
    math::Vec3(-30.0f, -35.0f, -1.0f),
    math::Vec3(-20.0f, -25.0f, -1.0f),
    math::Vec3(-0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path7[] = {
    math::Vec3(25.0f, 25.0f, 1.0f),
    math::Vec3(30.0f, 35.0f, -1.0f),
    math::Vec3(40.0f, 45.0f, -1.0f),
    math::Vec3(20.0f, 25.0f, -1.0f),
    math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path8[] = {
    math::Vec3(-25.0f, 25.0f, 1.0f),
    math::Vec3(-30.0f, 35.0f, -1.0f),
    math::Vec3(-40.0f, 45.0f, -1.0f),
    math::Vec3(-20.0f, 25.0f, -1.0f),
    math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path9[] = {
    math::Vec3(25.0f, -25.0f, 1.0f),
    math::Vec3(30.0f, -35.0f, -1.0f),
    math::Vec3(40.0f, -45.0f, -1.0f),
    math::Vec3(20.0f, -25.0f, -1.0f),
    math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path10[] = {
    math::Vec3(-25.0f, -25.0f, 1.0f),
    math::Vec3(-30.0f, -35.0f, -1.0f),
    math::Vec3(-40.0f, -45.0f, -1.0f),
    math::Vec3(-20.0f, -25.0f, -1.0f),
    math::Vec3(-0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path11[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(-35.0f, -35.0f, -1.0f),
    math::Vec3(-40.0f, 0.0f, -1.0f),
    math::Vec3(30.0f, 40.0f, -1.0f),
    math::Vec3(25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path12[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(5.0f, 30.0f, -1.0f),
    math::Vec3(12.5f, 40.0f, -1.0f),
    math::Vec3(20.0f, 30.0f, -1.0f),
    math::Vec3(25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path13[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(-5.0f, -30.0f, -1.0f),
    math::Vec3(-12.5f, -40.0f, -1.0f),
    math::Vec3(-20.0f, -30.0f, -1.0f),
    math::Vec3(-25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path14[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(0.0f, 25.0f, -1.0f),
    math::Vec3(0.0f, 50.0f, -1.0f),
    math::Vec3(0.0f, 45.0f, -1.0f),
    math::Vec3(0.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path15[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(25.0f, -20.0f, -1.0f),
    math::Vec3(45.0f, -30.0f, -1.0f),
    math::Vec3(30.0f, -25.0f, -1.0f),
    math::Vec3(25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path16[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(-25.0f, -20.0f, -1.0f),
    math::Vec3(-45.0f, -30.0f, -1.0f),
    math::Vec3(-30.0f, -25.0f, -1.0f),
    math::Vec3(-25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path17[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(25.0f, 20.0f, -1.0f),
    math::Vec3(45.0f, 30.0f, -1.0f),
    math::Vec3(30.0f, 25.0f, -1.0f),
    math::Vec3(25.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path18[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(-25.0f, 20.0f, -1.0f),
    math::Vec3(-45.0f, 30.0f, -1.0f),
    math::Vec3(-30.0f, 25.0f, -1.0f),
    math::Vec3(-25.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path19[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(25.0f, -20.0f, -1.0f),
    math::Vec3(45.0f, -30.0f, -1.0f),
    math::Vec3(30.0f, -25.0f, -1.0f),
    math::Vec3(25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path20[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),
    math::Vec3(-25.0f, -20.0f, -1.0f),
    math::Vec3(-45.0f, -30.0f, -1.0f),
    math::Vec3(-30.0f, -25.0f, -1.0f),
    math::Vec3(-25.0f, -25.0f, 1.0f),
};

/** The unit's events by index. */
data::BATTLEDATA barriern_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_Barriern"},
    {BATTLEDATAINDEX_DMG_SUBEVENT_DEAD_EVENT_BEFORE, "barriern_dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "barriern_dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_barriern("ENEMY_BARRIERN_BASIC_PARAM", UNITATTR_Fly, "ENEMY_BARRIERN_REGIST_STATUS", 9,
                                "btl_barriern_parts", "btl_barriern_init_event", barriern_data_table);

/** Whether a unit work holds -1, which means "none", whatever its type. */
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

/** The unit id of satellite `n` (-1 for none). */
static inline s32 GetSatelliteId(BTLUNIT* unit, s32 n) {
    return unit->m_UnitWork[BARRIERN_WORK_SATELLITE + n].getInt();
}

/** Part 1 of the satellite with unit id `id`, which keeps the path it flew out along. */
static inline UNITPARTS* GetSatelliteParts(u32 id) {
    return g_BattleWork->m_Units[id]->getParts(1);
}

/**
 * Satellite `n` starts its move along `path`: the spline built from the path's five points, and the path kept
 * in the satellite's part work (the GameCube release's barriernSatelliteTo_Init).
 */
bool BarriernSatelliteToInit(BTLUNIT* unit, s32 n, math::Vec3* path) {
    if (IsNoUnitWork(unit->m_UnitWork[BARRIERN_WORK_SATELLITE + n])) {
        return false;
    }
    SatelliteSpline* spline =
        static_cast<SatelliteSpline*>(g_BattleAllocator.Allocate(sizeof(SatelliteSpline), 0x20));
    unit->m_UnitWork[BARRIERN_WORK_SATELLITE_SPLINE + n] = UnitWork(static_cast<void*>(spline));
    spline->m_PointNum = BARRIERN_SATELLITE_PATH_POINTS;
    spline->m_Points = path;
    spline->m_Frame = 0.0f;
    SplineMakeTable(BARRIERN_SATELLITE_PATH_POINTS, path, spline->m_Times, spline->m_Table);
    UNITPARTS* parts = g_BattleWork->m_Units[static_cast<u32>(GetSatelliteId(unit, n))]->getParts(1);
    parts->m_PartsWork[BARRIERN_SATELLITE_PARTS_WORK_PATH] = UnitWork(static_cast<void*>(path));
    return true;
}

/**
 * Satellite `n` moves one step along its spline (eased over 60 frames)
 * around the Yux, mirrored by the Yux's facing; its home moves with it. False once it has arrived (the spline
 * is freed) or when there is none (barriernSatelliteTo_Main).
 */
bool BarriernSatelliteToMain(BTLUNIT* unit, s32 n) {
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (IsNoUnitWork(unit->m_UnitWork[BARRIERN_WORK_SATELLITE + n])) {
        return false;
    }
    UnitWork& work = unit->m_UnitWork[BARRIERN_WORK_SATELLITE_SPLINE + n];
    SatelliteSpline* spline = reinterpret_cast<SatelliteSpline*>(work.getPointer());
    if (spline == nullptr) {
        return false;
    }
    if (spline->m_Frame >= BARRIERN_SATELLITE_MOVE_FRAMES) {
        g_BattleAllocator.Free(spline);
        work = UnitWork(0);
        return false;
    }
    f32 t = IntplValue(0.0f, 1.0f, math::MOVE_TYPE_DECEL, spline->m_Frame, BARRIERN_SATELLITE_MOVE_FRAMES, false);
    SplineGetValue(&pos, t, spline->m_PointNum, spline->m_Points, spline->m_Times, spline->m_Table);
    u32 id = GetSatelliteId(unit, n);
    BTLUNIT* satellite = id < UNIT_MAX ? g_BattleWork->m_Units[id] : nullptr;
    if (satellite == nullptr) {
        return false;
    }
    math::Vec3 unitPos = unit->m_Position;
    satellite->m_Position = math::Vec3(
        unitPos.get_x() + pos.get_x() * static_cast<f32>(unit->m_FaceDirection),
        (unitPos + pos).get_y(), (unitPos + pos).get_z());
    satellite->m_HomePosition = math::Vec3(
        unitPos.get_x() + pos.get_x() * static_cast<f32>(unit->m_FaceDirection),
        (unitPos + pos).get_y(), (unitPos + pos).get_z());
    f32 frame = pouch::g_PouchData->fieldTimeStep + spline->m_Frame;
    if (frame > BARRIERN_SATELLITE_MOVE_FRAMES) {
        frame = BARRIERN_SATELLITE_MOVE_FRAMES;
    }
    spline->m_Frame = frame;
    return true;
}

/** The way back of each path out (barriern_path11-20 to barriern_path1-10). */
static math::Vec3* GetInsidePath(const void* outside) {
    if (outside == barriern_path11)
        return barriern_path1;
    if (outside == barriern_path12)
        return barriern_path2;
    if (outside == barriern_path13)
        return barriern_path3;
    if (outside == barriern_path14)
        return barriern_path4;
    if (outside == barriern_path15)
        return barriern_path5;
    if (outside == barriern_path16)
        return barriern_path6;
    if (outside == barriern_path17)
        return barriern_path7;
    if (outside == barriern_path18)
        return barriern_path8;
    if (outside == barriern_path19)
        return barriern_path9;
    if (outside == barriern_path20)
        return barriern_path10;
    return nullptr;
}

/** The moves of the four satellites one frame on: 0 while one moves, 2 once all have arrived. */
static inline s32 MoveSatellites(BTLUNIT* unit) {
    bool moving0 = BarriernSatelliteToMain(unit, 0);
    bool moving1 = BarriernSatelliteToMain(unit, 1);
    bool moving2 = BarriernSatelliteToMain(unit, 2);
    bool moving3 = BarriernSatelliteToMain(unit, 3);
    return (moving3 || moving2 || moving1 || moving0) ? 0 : 2;
}

/**
 * The satellites fly back to the Yux, each along the way back of the path it flew out along (the script function
 * barriernSatelliteToInside).
 */
s32 BarriernSatelliteToInside(bool isFirstCall, s32 unitId) {
    BTLUNIT* unit = GetUnit(unitId);
    if (isFirstCall) {
// Kept (possibly original): the loop stays rolled.
#pragma clang loop unroll(disable)
        for (s32 i = 0; i < BARRIERN_SATELLITE_MAX; i++) {
            if (IsNoUnitWork(unit->m_UnitWork[BARRIERN_WORK_SATELLITE + i])) {
                continue;
            }
            const void* path = reinterpret_cast<const void*>(
                g_BattleWork->m_Units[static_cast<u32>(GetSatelliteId(unit, i))]
                    ->getParts(1)
                    ->m_PartsWork[BARRIERN_SATELLITE_PARTS_WORK_PATH]
                    .getPointer());
            math::Vec3* inside = GetInsidePath(path);
            if (inside != nullptr) {
                BarriernSatelliteToInit(unit, i, inside);
            }
        }
    }
    return MoveSatellites(unit);
}

/** The next satellite from slot `i` on starts along `path`; the slot after it. */
static inline s32 SendSatellite(BTLUNIT* unit, s32 i, math::Vec3* path) {
    while (!BarriernSatelliteToInit(unit, i, path)) {
        i++;
    }
    return i + 1;
}

/**
 * The first `num` satellites (1 to 4) fly out from the Yux along their paths out (the script function
 * barriernSatelliteToOutside).
 */
s32 BarriernSatelliteToOutside(bool isFirstCall, s32 unitId, s32 num) {
    BTLUNIT* unit = GetUnit(unitId);
    if (isFirstCall) {
        s32 i = 0;
        switch (num) {
        case 1:
            SendSatellite(unit, i, barriern_path11);
            break;
        case 2:
            i = SendSatellite(unit, i, barriern_path12);
            SendSatellite(unit, i, barriern_path13);
            break;
        case 3:
            i = SendSatellite(unit, i, barriern_path14);
            i = SendSatellite(unit, i, barriern_path15);
            SendSatellite(unit, i, barriern_path16);
            break;
        case 4:
            i = SendSatellite(unit, i, barriern_path17);
            i = SendSatellite(unit, i, barriern_path18);
            i = SendSatellite(unit, i, barriern_path19);
            SendSatellite(unit, i, barriern_path20);
            break;
        default:
            return 2;
        }
    }
    return MoveSatellites(unit);
}

/** Tags satellite `n` as having flown out along `path`. */
static inline void SetOutPath(BattleWork* wp, BTLUNIT* unit, s32 n, math::Vec3* path) {
    wp->m_Units[static_cast<u32>(GetSatelliteId(unit, n))]
        ->getParts(1)
        ->m_PartsWork[BARRIERN_SATELLITE_PARTS_WORK_PATH] = UnitWork(static_cast<void*>(path));
}

/**
 * The first `num` satellites (1 to 4) are tagged with the paths out they would fly, so that they fly back
 * along the matching ways back (the script function outSplineTableSet). The last satellite of each count is tagged once
 * after the switch.
 */
void BarriernOutSplineTableSet(s32 unitId, s32 num) {
    BTLUNIT* unit = GetUnit(unitId);
    BattleWork* wp = g_BattleWork;
    u32 id;
    math::Vec3* path;
    switch (num) {
    case 1:
        id = GetSatelliteId(unit, 0);
        path = barriern_path11;
        break;
    case 2:
        SetOutPath(wp, unit, 0, barriern_path12);
        id = GetSatelliteId(unit, 1);
        path = barriern_path13;
        break;
    case 3:
        SetOutPath(wp, unit, 0, barriern_path14);
        SetOutPath(wp, unit, 1, barriern_path15);
        id = GetSatelliteId(unit, 2);
        path = barriern_path16;
        break;
    case 4:
        SetOutPath(wp, unit, 0, barriern_path17);
        SetOutPath(wp, unit, 1, barriern_path18);
        SetOutPath(wp, unit, 2, barriern_path19);
        id = GetSatelliteId(unit, 3);
        path = barriern_path20;
        break;
    default:
        return;
    }
    wp->m_Units[id]->getParts(1)->m_PartsWork[BARRIERN_SATELLITE_PARTS_WORK_PATH] =
        UnitWork(static_cast<void*>(path));
}

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
