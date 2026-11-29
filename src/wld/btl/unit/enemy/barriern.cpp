// The battle unit data file enemy/barriern: fixed data for the battle data module, and the paths
// its satellites fly along, and the natives that fly them.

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

data::ENTRYUNIT entry_barriern_satellite_normal = {"プチバリアン", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

// Five points each, relative to the barriern: x, y, and 1 for the point the satellite rests at
// (-1 for the others).
math::Vec3 barriern_path1[] = {
    math::Vec3(25.0f, 0.0f, 1.0f),  math::Vec3(20.0f, -30.0f, -1.0f), math::Vec3(12.5f, -40.0f, -1.0f),
    math::Vec3(5.0f, -30.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path2[] = {
    math::Vec3(25.0f, 0.0f, 1.0f),  math::Vec3(20.0f, -30.0f, -1.0f), math::Vec3(12.5f, -40.0f, -1.0f),
    math::Vec3(5.0f, -30.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path3[] = {
    math::Vec3(-25.0f, 0.0f, 1.0f),  math::Vec3(-20.0f, 30.0f, -1.0f), math::Vec3(-12.5f, 30.0f, -1.0f),
    math::Vec3(-5.0f, 30.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path4[] = {
    math::Vec3(0.0f, 25.0f, 1.0f),  math::Vec3(0.0f, 45.0f, -1.0f), math::Vec3(0.0f, 50.0f, -1.0f),
    math::Vec3(0.0f, 25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path5[] = {
    math::Vec3(25.0f, -25.0f, 1.0f),  math::Vec3(40.0f, -40.0f, -1.0f), math::Vec3(30.0f, -35.0f, -1.0f),
    math::Vec3(20.0f, -25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path6[] = {
    math::Vec3(-25.0f, -25.0f, 1.0f),  math::Vec3(-40.0f, -40.0f, -1.0f), math::Vec3(-30.0f, -35.0f, -1.0f),
    math::Vec3(-20.0f, -25.0f, -1.0f), math::Vec3(-0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path7[] = {
    math::Vec3(25.0f, 25.0f, 1.0f),  math::Vec3(30.0f, 35.0f, -1.0f), math::Vec3(40.0f, 45.0f, -1.0f),
    math::Vec3(20.0f, 25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path8[] = {
    math::Vec3(-25.0f, 25.0f, 1.0f),  math::Vec3(-30.0f, 35.0f, -1.0f), math::Vec3(-40.0f, 45.0f, -1.0f),
    math::Vec3(-20.0f, 25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path9[] = {
    math::Vec3(25.0f, -25.0f, 1.0f),  math::Vec3(30.0f, -35.0f, -1.0f), math::Vec3(40.0f, -45.0f, -1.0f),
    math::Vec3(20.0f, -25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path10[] = {
    math::Vec3(-25.0f, -25.0f, 1.0f),  math::Vec3(-30.0f, -35.0f, -1.0f), math::Vec3(-40.0f, -45.0f, -1.0f),
    math::Vec3(-20.0f, -25.0f, -1.0f), math::Vec3(-0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path11[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),   math::Vec3(-35.0f, -35.0f, -1.0f), math::Vec3(-40.0f, 0.0f, -1.0f),
    math::Vec3(30.0f, 40.0f, -1.0f), math::Vec3(25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path12[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),   math::Vec3(5.0f, 30.0f, -1.0f), math::Vec3(12.5f, 40.0f, -1.0f),
    math::Vec3(20.0f, 30.0f, -1.0f), math::Vec3(25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path13[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),     math::Vec3(-5.0f, -30.0f, -1.0f), math::Vec3(-12.5f, -40.0f, -1.0f),
    math::Vec3(-20.0f, -30.0f, -1.0f), math::Vec3(-25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path14[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),  math::Vec3(0.0f, 25.0f, -1.0f), math::Vec3(0.0f, 50.0f, -1.0f),
    math::Vec3(0.0f, 45.0f, -1.0f), math::Vec3(0.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path15[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),     math::Vec3(25.0f, -20.0f, -1.0f), math::Vec3(45.0f, -30.0f, -1.0f),
    math::Vec3(30.0f, -25.0f, -1.0f), math::Vec3(25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path16[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),      math::Vec3(-25.0f, -20.0f, -1.0f), math::Vec3(-45.0f, -30.0f, -1.0f),
    math::Vec3(-30.0f, -25.0f, -1.0f), math::Vec3(-25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path17[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),    math::Vec3(25.0f, 20.0f, -1.0f), math::Vec3(45.0f, 30.0f, -1.0f),
    math::Vec3(30.0f, 25.0f, -1.0f), math::Vec3(25.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path18[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),     math::Vec3(-25.0f, 20.0f, -1.0f), math::Vec3(-45.0f, 30.0f, -1.0f),
    math::Vec3(-30.0f, 25.0f, -1.0f), math::Vec3(-25.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path19[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),     math::Vec3(25.0f, -20.0f, -1.0f), math::Vec3(45.0f, -30.0f, -1.0f),
    math::Vec3(30.0f, -25.0f, -1.0f), math::Vec3(25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path20[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),      math::Vec3(-25.0f, -20.0f, -1.0f), math::Vec3(-45.0f, -30.0f, -1.0f),
    math::Vec3(-30.0f, -25.0f, -1.0f), math::Vec3(-25.0f, -25.0f, 1.0f),
};

data::BATTLEDATA barriern_data_table[] = {
    {62, "btldefaultevt_Reaction_Barriern"},
    {53, "barriern_dead_event"},
    {50, "barriern_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_barriern("ENEMY_BARRIERN_BASIC_PARAM", 0x4, "ENEMY_BARRIERN_REGIST_STATUS", 9, "btl_barriern_parts",
                                "btl_barriern_init_event", barriern_data_table);

// The unit id of satellite `n` (-1 for none).
static inline s32 GetSatelliteId(BTLUNIT* unit, s32 n) {
    return unit->m_UnitWork[BARRIERN_WORK_SATELLITE + n].getInt();
}

// Part 1 of the satellite with unit id `id`, which keeps the path it flew out along.
static inline UNITPARTS* GetSatelliteParts(s32 id) {
    return g_BattleWork->m_Units[id]->getParts(1);
}

// Satellite `n` starts its move along `path`: the spline built from the path's five points, and
// the path kept in the satellite's part work (the GameCube release's barriernSatelliteTo_Init).
// 0x7100708990
bool BarriernSatelliteToInit(BTLUNIT* unit, s32 n, math::Vec3* path) {
    if (GetSatelliteId(unit, n) == -1) {
        return false;
    }
    SatelliteSpline* spline =
        static_cast<SatelliteSpline*>(g_BattleAllocator.Allocate(sizeof(SatelliteSpline), 0x20));
    unit->m_UnitWork[BARRIERN_WORK_SATELLITE_SPLINE + n] = UnitWork(static_cast<void*>(spline));
    spline->m_PointNum = 5;
    spline->m_Points = path;
    spline->m_Frame = 0;
    SplineMakeTable(5, path, spline->m_Times, spline->m_Table);
    UNITPARTS* parts = GetSatelliteParts(GetSatelliteId(unit, n));
    parts->m_PartsWork[BARRIERN_SATELLITE_PARTS_WORK_PATH] = UnitWork(static_cast<void*>(path));
    return true;
}

// Satellite `n` moves one step along its spline (eased over 60 frames, counted on the field
// clock's step) around the Yux, mirrored by the Yux's facing; its home moves with it. False once
// it has arrived (the spline is freed) or when there is none (barriernSatelliteTo_Main).
// 0x7100708b80
bool BarriernSatelliteToMain(BTLUNIT* unit, s32 n) {
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (GetSatelliteId(unit, n) == -1) {
        return false;
    }
    UnitWork& work = unit->m_UnitWork[BARRIERN_WORK_SATELLITE_SPLINE + n];
    if (work.m_Type != UNITWORK_INT && work.m_Type != UNITWORK_STRING && work.m_Type != UNITWORK_POINTER) {
        return false;
    }
    SatelliteSpline* spline = static_cast<SatelliteSpline*>(work.m_Value.pointer);
    if (spline == nullptr) {
        return false;
    }
    if (spline->m_Frame >= BARRIERN_SATELLITE_MOVE_FRAMES) {
        g_BattleAllocator.Free(spline);
        work = UnitWork(0);
        return false;
    }
    f32 t = IntplValue(0.0f, 1.0f, 4, spline->m_Frame, BARRIERN_SATELLITE_MOVE_FRAMES, false);
    SplineGetValue(&pos, t, spline->m_PointNum, spline->m_Points, spline->m_Times, spline->m_Table);
    BTLUNIT* satellite = g_BattleWork->getUnit(GetSatelliteId(unit, n));
    if (satellite == nullptr) {
        return false;
    }
    math::Vec3 to(unit->m_Position.get_x() + unit->m_FaceDirection * pos.get_x(),
                  unit->m_Position.get_y() + pos.get_y(), unit->m_Position.get_z() + pos.get_z());
    satellite->m_Position = to;
    satellite->m_HomePosition = to;
    f32 frame = spline->m_Frame + pouch::g_PouchData->fieldTimeStep;
    if (frame > BARRIERN_SATELLITE_MOVE_FRAMES) {
        frame = BARRIERN_SATELLITE_MOVE_FRAMES;
    }
    spline->m_Frame = static_cast<s32>(frame);
    return true;
}

// The way back of each path out (barriern_path11-20 to barriern_path1-10).
static math::Vec3* GetInsidePath(const void* outside) {
    if (outside == barriern_path11) return barriern_path1;
    if (outside == barriern_path12) return barriern_path2;
    if (outside == barriern_path13) return barriern_path3;
    if (outside == barriern_path14) return barriern_path4;
    if (outside == barriern_path15) return barriern_path5;
    if (outside == barriern_path16) return barriern_path6;
    if (outside == barriern_path17) return barriern_path7;
    if (outside == barriern_path18) return barriern_path8;
    if (outside == barriern_path19) return barriern_path9;
    if (outside == barriern_path20) return barriern_path10;
    return nullptr;
}

// The moves of the four satellites one frame on: 0 while one moves, 2 once all have arrived.
static inline s32 MoveSatellites(BTLUNIT* unit) {
    bool moving0 = BarriernSatelliteToMain(unit, 0);
    bool moving1 = BarriernSatelliteToMain(unit, 1);
    bool moving2 = BarriernSatelliteToMain(unit, 2);
    bool moving3 = BarriernSatelliteToMain(unit, 3);
    return (moving0 | moving1 | moving2 | moving3) ? 0 : 2;
}

// The satellites fly back to the Yux, each along the way back of the path it flew out along
// (the native barriernSatelliteToInside).
// 0x7100708630
s32 BarriernSatelliteToInside(bool isFirstCall, s32 unitId) {
    BTLUNIT* unit = GetUnit(unitId);
    if (isFirstCall) {
        for (s32 i = 0; i < BARRIERN_SATELLITE_MAX; i++) {
            s32 id = GetSatelliteId(unit, i);
            if (id == -1) {
                continue;
            }
            UnitWork& path = GetSatelliteParts(id)->m_PartsWork[BARRIERN_SATELLITE_PARTS_WORK_PATH];
            if (path.m_Type != UNITWORK_INT && path.m_Type != UNITWORK_STRING && path.m_Type != UNITWORK_POINTER) {
                continue;
            }
            math::Vec3* inside = GetInsidePath(path.m_Value.pointer);
            if (inside != nullptr) {
                BarriernSatelliteToInit(unit, i, inside);
            }
        }
    }
    return MoveSatellites(unit);
}

// The next satellite from slot `i` on starts along `path`; the slot after it.
static inline s32 SendSatellite(BTLUNIT* unit, s32 i, math::Vec3* path) {
    while (!BarriernSatelliteToInit(unit, i, path)) {
        i++;
    }
    return i + 1;
}

// The first `num` satellites (1 to 4) fly out from the Yux along their paths out (the native
// barriernSatelliteToOutside).
// 0x7100708e20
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

// Satellite `n` is tagged as having flown out along `path`.
static inline void SetOutPath(BTLUNIT* unit, s32 n, math::Vec3* path) {
    GetSatelliteParts(GetSatelliteId(unit, n))->m_PartsWork[BARRIERN_SATELLITE_PARTS_WORK_PATH] =
        UnitWork(static_cast<void*>(path));
}

// The first `num` satellites (1 to 4) are tagged with the paths out they would fly, so that
// they fly back along the matching ways back (the native outSplineTableSet).
// 0x71007090b0
void BarriernOutSplineTableSet(s32 unitId, s32 num) {
    BTLUNIT* unit = GetUnit(unitId);
    switch (num) {
    case 1:
        SetOutPath(unit, 0, barriern_path11);
        break;
    case 2:
        SetOutPath(unit, 0, barriern_path12);
        SetOutPath(unit, 1, barriern_path13);
        break;
    case 3:
        SetOutPath(unit, 0, barriern_path14);
        SetOutPath(unit, 1, barriern_path15);
        SetOutPath(unit, 2, barriern_path16);
        break;
    case 4:
        SetOutPath(unit, 0, barriern_path17);
        SetOutPath(unit, 1, barriern_path18);
        SetOutPath(unit, 2, barriern_path19);
        SetOutPath(unit, 3, barriern_path20);
        break;
    }
}

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
