// The battle unit data file enemy/chorobon_gundan (the Fuzzy Horde): fixed data for the battle data module, and the
// horde's thousand Fuzzies, drawn as the large crowd's poses (fld::nannpc::SetupWithCount, started by the script
// function chorogun_entry). The names follow the GameCube game's unit_chorobon_gundan.c.

#include <cmath>
#include <random>

#include "math/interp.h"
#include "math/matrix.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/enemy/enemy.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/nannpc/constants.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA chorobonGundan_data_table[] = {
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The horde's parts. */
data::UNITPARTSFIXDATA chorobonGundan_parts[] = {
    {1, "btl_un_chorobon_gundan", "c_chorobon", math::Vec3(0.0f, 0.0f, 0.0f),
     math::Vec3(0.0f, 25.0f, 0.0f), math::Vec3(0.0f, 30.0f, 0.0f), 0, 0, 20, 30, 255,
     "ENEMY_CHOROBON_GUNDAN_DEFENCE", "ENEMY_CHOROBON_GUNDAN_DEFENCE_ATTR",
     PARTSATTR_Body | PARTSATTR_DispOff | PARTSATTR_ShadowOff, 0,
     "chorobonGundan_pose_table"},
};

data::UNITFIXDATA unit_chorobon_gundan("ENEMY_CHOROBON_GUNDAN_BASIC_PARAM", UNITATTR_Leader | UNITATTR_NoSpin,
                                       "ENEMY_CHOROBON_GUNDAN_REGIST_STATUS", 1, "chorobonGundan_parts",
                                       "chorobonGundan_init_event", chorobonGundan_data_table);

Chorogun* chorogun;
s32 chorogun_targetId;

/** A random number from 0 to `max` - 1 (0 for no range; the GameCube release's irand). */
static inline s32 IRand(s32 max) {
    if (max == 0) {
        return 0;
    }
    std::uniform_int_distribution<s32> dist(0, (max < 0 ? -max : max) - 1);
    return dist(math::g_RandomEngine);
}

/** A random number from 0 to `range`. */
static inline f32 RandF(f32 range) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return dist(math::g_RandomEngine) * range / 32767.0f;
}

/** The Fuzzy Horde's unit (the GameCube release's chorogun_get_ptr), or null. */
static inline BTLUNIT* GetChorogunUnit(bool clobber = false) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: an empty asm, so that the loop reads g_BattleWork again for each unit.
        if (clobber) {
            FAKE_CLOBBER();
        }
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_KindBase == "UNITKIND_ENEMY_CHOROBON_GUNDAN") {
            return unit;
        }
    }
    return nullptr;
}

/**
 * The horde's set-up: the thousand Fuzzies allocated, each pose shown below the stage facing right, each Fuzzy
 * at rest with its place in the formation (50 a row, jittered), then 500 places swapped at random (the
 * GameCube release's chorogun_ext_init).
 */
void ChorogunExtInit() {
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    chorogun = static_cast<Chorogun*>(g_BattleAllocator.Allocate(sizeof(Chorogun) * CHOROGUN_NUM, 0x20));
    for (s32 i = 0; i < fld::nannpc::GetMassWorkOutOfLine().num; i++, pose++) {
        pose->flags = fld::nannpc::EXTPOSE_FLAG_DispOn;
        pose->mtx = math::Mtx43::Identity();
        pose->dir = 90.0f;
        pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
        Chorogun& c = chorogun[i];
        c.m_Flags = 0;
        c.m_State = CHOROGUN_STATE_NONE;
        c.m_Vel = math::Vec3(0.0f, 0.0f, 0.0f);
        if (i == 0) {
            c.m_Timer = 22.0f;
        } else {
            chorogun[i].m_Timer = IRand(45);
        }
        f32 x = (i % 50) * 5.0f - 50.0f + (RandF(10.0f) - 5.0f);
        chorogun[i].m_Pos.set_x(x);
        chorogun[i].m_Pos.set_y(0.0f);
        f32 z = (i / 50) * 5.0f - 50.0f + (RandF(5.0f) - 2.5f);
        chorogun[i].m_Pos.set_z(z);
    }
    for (s32 i = 0; i < CHOROGUN_NUM / 2; i++) {
        s32 a = IRand(fld::nannpc::GetMassWork().num);
        s32 b = IRand(fld::nannpc::GetMassWork().num);
        math::Vec3 pos = chorogun[a].m_Pos;
        chorogun[a].m_Pos = chorogun[b].m_Pos;
        chorogun[b].m_Pos = pos;
    }
}

/**
 * The horde's frame, in steps of at most one frame of the field clock (the GameCube release's
 * chorogun_ext_main): each Fuzzy moves its pose by its velocity (with the horde's display offset; the poses
 * are in display units, g_DispScale to a battle unit), then follows its state (CHOROGUN_STATE_*).
 */
void ChorogunExtMain() {
    BTLUNIT* unit = GetChorogunUnit(true);
    s32 alive = 0;
    for (s64 i = 0; i < fld::nannpc::GetMassWork().num; i++) {
        alive += chorogun[i].m_Flags & CHOROGUN_FLAG_ALIVE;
    }
    s32 gone = CHOROGUN_NUM - alive;

    for (f32 left = pouch::g_PouchData->fieldTimeStep, step; left > 0.0f; left -= step) {
        step = std::fmin(left, 1.0f);
        fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
        for (s32 i = 0; i < fld::nannpc::GetMassWork().num; i++, pose++) {
            pose->texId = i % 20;
            Chorogun& c = chorogun[i];
            f32 ox, oy, oz;
            if (BTLUNIT* u = GetChorogunUnit(true)) {
                if (ox != unit::POSITION_KEEP) {
                    ox = u->m_DispOffset.get_x();
                }
                if (oy != unit::POSITION_KEEP) {
                    oy = u->m_DispOffset.get_y();
                }
                if (oz != unit::POSITION_KEEP) {
                    oz = u->m_DispOffset.get_z();
                }
            } else {
                ox = 0.0f;
                oy = 0.0f;
                oz = 0.0f;
            }
            f32 vx = ox + c.m_Vel.get_x();
            f32 px = pose->pos.get_x();
            // FAKE: twenty unused copies of `px`. They make no code, but without their debug information the
            // compiler stores only the changed part of the vector below.
            [[maybe_unused]] f32 k0 = px, k1 = px, k2 = px, k3 = px, k4 = px, k5 = px, k6 = px, k7 = px,
                                 k8 = px, k9 = px, k10 = px, k11 = px, k12 = px, k13 = px, k14 = px,
                                 k15 = px, k16 = px, k17 = px, k18 = px, k19 = px;
            pose->pos.set_x(px + ui::g_DispScale * vx);
            f32 vy = ui::g_DispScale * (oy + c.m_Vel.get_y());
            pose->pos.set_y(pose->pos.get_y() + vy);
            f32 vz = ui::g_DispScale * (oz + c.m_Vel.get_z());
            pose->pos.set_z(pose->pos.get_z() + vz);
            switch (c.m_State) {
            case CHOROGUN_STATE_APPEAR:
                c.m_Timer -= step;
                if (c.m_Timer <= 0.0f) {
                    pose->pos.set_x((RandF(500.0f) - 250.0f) * ui::g_DispScale);
                    pose->pos.set_y((RandF(100.0f) + 250.0f) * ui::g_DispScale);
                    pose->pos.set_z((RandF(800.0f) - 100.0f) * ui::g_DispScale);
                    c.m_Speed = 3.0f;
                    c.m_Timer = 0.0f;
                    c.m_Vel = math::Vec3(0.0f, 0.0f, 0.0f);
                    c.m_State = CHOROGUN_STATE_APPEAR_FALL;
                }
                break;
            case CHOROGUN_STATE_APPEAR_FALL:
                if (pose->pos.get_y() <= 0.0f) {
                    c.m_State = CHOROGUN_STATE_APPEAR_HOP;
                } else {
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.25f);
                }
                break;
            case CHOROGUN_STATE_APPEAR_HOP:
                if (pose->pos.get_y() <= 0.0f) {
                    f32 dx = c.m_Pos.get_x() - pose->pos.get_x() / ui::g_DispScale;
                    f32 dz = c.m_Pos.get_z() - pose->pos.get_z() / ui::g_DispScale;
                    f32 d = std::sqrt(dx * dx + dz * dz);
                    if (d <= 100.0f) {
                        c.m_State = CHOROGUN_STATE_SETTLE;
                        break;
                    }
                    c.m_Vel = math::Vec3(c.m_Speed * (dx / d), c.m_Speed, c.m_Speed * (dz / d));
                    pose->pos.set_y(0.0f);
                } else {
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                }
                break;
            case CHOROGUN_STATE_SETTLE:
                pose->pos.set_y(0.0f);
                c.m_Vel = math::Vec3(0.0f, c.m_Speed, 0.0f);
                c.m_State = CHOROGUN_STATE_SETTLED;
                break;
            case CHOROGUN_STATE_SETTLED:
                // The more Fuzzies are gone, the closer the places move to the horde's home.
                if (unit != nullptr) {
                    f32 px = IntplValue(c.m_Pos.get_x(), unit->m_HomePosition.get_x(), math::MOVE_TYPE_LINEAR, gone,
                                        CHOROGUN_NUM, false);
                    math::Vec3 upos = unit->m_Position;
                    math::Vec3 home = unit->m_HomePosition;
                    f32 pz = IntplValue(c.m_Pos.get_z(), home.get_z(), math::MOVE_TYPE_LINEAR, gone, CHOROGUN_NUM,
                                        false);
                    f32 py = pose->pos.get_y();
                    f32 uy = unit->m_Position.get_y();
                    if (py / ui::g_DispScale <= uy) {
                        f32 tz = pz + (unit->m_Position.get_z() - unit->m_HomePosition.get_z());
                        f32 dx = px + (upos.get_x() - home.get_x()) -
                                 pose->pos.get_x() / ui::g_DispScale;
                        f32 dz = tz - pose->pos.get_z() / ui::g_DispScale;
                        f32 d = std::sqrt(dx * dx + dz * dz);
                        c.m_Speed = RandF(0.5f) + 3.0f;
                        c.m_Vel = math::Vec3(c.m_Speed * (dx / d), c.m_Speed, c.m_Speed * (dz / d));
                        pose->pos.set_y(unit->m_Position.get_y() * ui::g_DispScale);
                    } else {
                        c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                    }
                }
                break;
            case CHOROGUN_STATE_APPROACH: {
                c.m_State = CHOROGUN_STATE_APPROACH_HOP;
                c.m_Timer = 0.0f;
                math::Vec3 tpos = g_BattleWork->m_Units[static_cast<u32>(chorogun_targetId)]->m_Position;
                f32 tz = tpos.get_z();
                c.m_Target.set_x(tpos.get_x() + (RandF(50.0f) - 25.0f));
                c.m_Target.set_z(tz + (RandF(50.0f) - 25.0f));
                c.m_Reached = false;
            }
                // fall through
            case CHOROGUN_STATE_APPROACH_HOP:
                if (pose->pos.get_y() <= 0.0f) {
                    f32 dx = c.m_Target.get_x() - pose->pos.get_x() / ui::g_DispScale;
                    f32 dz = c.m_Target.get_z() - pose->pos.get_z() / ui::g_DispScale;
                    f32 d = std::sqrt(dx * dx + dz * dz);
                    if (c.m_Timer >= 8.0f || c.m_Reached) {
                        c.m_Vel = math::Vec3(0.0f, c.m_Speed, 0.0f);
                        c.m_State = CHOROGUN_STATE_APPROACHED;
                        break;
                    }
                    dx = dx / d;
                    dz = dz / d;
                    c.m_Vel = math::Vec3(c.m_Speed * dx, c.m_Speed, c.m_Speed * dz);
                    pose->pos.set_y(0.0f);
                    c.m_Timer += 1.0f;
                } else {
                    if (!c.m_Reached) {
                        f32 dx = c.m_Target.get_x() - pose->pos.get_x() / ui::g_DispScale;
                        f32 dz = c.m_Target.get_z() - pose->pos.get_z() / ui::g_DispScale;
                        f32 d = std::sqrt(dx * dx + dz * dz);
                        if (d <= 10.0f) {
                            c.m_Reached = true;
                        }
                    }
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                }
                break;
            case CHOROGUN_STATE_APPROACHED:
                if (pose->pos.get_y() <= 0.0f) {
                    pose->pos.set_y(0.0f);
                    c.m_Vel = math::Vec3(0.0f, c.m_Speed, 0.0f);
                } else {
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                }
                break;
            case CHOROGUN_STATE_DIVE:
                c.m_Timer -= step;
                if (c.m_Timer <= 0.0f) {
                    c.m_Timer = 0.0f;
                    c.m_Vel.set_y(0.0f);
                } else {
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                }
                break;
            case CHOROGUN_STATE_BOUND:
                c.m_State = CHOROGUN_STATE_BOUND_FLY;
                c.m_Timer = 0.0f;
                c.m_Vel.set_y(6.0f);
                if (pose->pos.get_y() <= 0.0f) {
                    pose->pos.set_y(0.1f);
                }
                // fall through
            case CHOROGUN_STATE_BOUND_FLY:
                if (pose->pos.get_y() <= 0.0f) {
                    c.m_State = CHOROGUN_STATE_APPROACHED;
                    pose->pos.set_y(0.0f);
                    c.m_Vel = math::Vec3(0.0f, c.m_Speed, 0.0f);
                } else {
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                }
                break;
            case CHOROGUN_STATE_COUNTERED:
                c.m_State = CHOROGUN_STATE_COUNTER_FLY;
                c.m_Timer = 0.0f;
                c.m_Vel.set_x(-4.0f);
                c.m_Vel.set_y(10.0f);
                if (pose->pos.get_y() <= 0.0f) {
                    pose->pos.set_y(0.1f);
                }
                // fall through
            case CHOROGUN_STATE_COUNTER_FLY:
                if (pose->pos.get_y() <= 0.0f) {
                    c.m_State = CHOROGUN_STATE_APPROACHED;
                    pose->pos.set_y(0.0f);
                    c.m_Vel = math::Vec3(0.0f, c.m_Speed, 0.0f);
                    math::Vec3 tpos = g_BattleWork->m_Units[static_cast<u32>(chorogun_targetId)]->m_Position;
                    pose->pos.set_x(tpos.get_x() * 0.1f);
                    pose->pos.set_z(tpos.get_z() * 0.1f);
                } else {
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                }
                break;
            case CHOROGUN_STATE_RETURN:
                c.m_State = CHOROGUN_STATE_SETTLE;
                break;
            case CHOROGUN_STATE_RETURN_FLY:
                if (pose->pos.get_y() <= 0.0f) {
                    c.m_State = CHOROGUN_STATE_RETURN;
                    pose->pos.set_y(0.0f);
                    c.m_Vel = math::Vec3(0.0f, c.m_Speed, 0.0f);
                    math::Vec3 tpos = g_BattleWork->m_Units[static_cast<u32>(chorogun_targetId)]->m_Position;
                    pose->pos.set_x(tpos.get_x() * 0.1f);
                    pose->pos.set_z(tpos.get_z() * 0.1f);
                } else {
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                }
                break;
            case CHOROGUN_STATE_ESCAPE:
                c.m_State = CHOROGUN_STATE_ESCAPE_HOP;
                break;
            case CHOROGUN_STATE_ESCAPE_HOP:
                if (pose->pos.get_y() <= 0.0f) {
                    pose->pos.set_y(0.0f);
                    c.m_Vel.set_x(5.0f);
                    c.m_Vel.set_y(c.m_Speed + IRand(5));
                    c.m_Vel.set_z(0.0f);
                } else {
                    c.m_Vel.set_y(c.m_Vel.get_y() - step * 0.5f);
                }
                if (pose->pos.get_x() / ui::g_DispScale >= 250.0f) {
                    c.m_State = CHOROGUN_STATE_HIDDEN;
                }
                break;
            case CHOROGUN_STATE_HIDDEN:
                pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
                break;
            }
        }
    }
}

/** The unit of the Fuzzy Horde, or null (GetChorogunUnit once more, for ChorogunDiveTarget, which ignores the result). */
static inline BTLUNIT* GetChorogunUnitDive() {
    u32 i = 0;
    for (;;) {
        if (i >= UNIT_MAX) {
            i++;
            continue;
        }
        // FAKE: an empty asm that counts as a write to memory, so that values are read again after it.
        FAKE_CLOBBER();
        // FAKE: hides the index from the optimiser, so that the loop stays as it is.
        u32 idx = __builtin_annotation(i, "fake");
        BTLUNIT* unit = g_BattleWork->m_Units[idx];
        if (unit != nullptr && unit->m_KindBase.size() == 0x1e) {
            if (unit->m_KindBase == "UNITKIND_ENEMY_CHOROBON_GUNDAN") {
                return unit;
            }
        }
        i++;
        // FAKE: hides the next index too, so that the loop's end is tested here.
        u32 next = __builtin_annotation(i, "fake");
        if (next != UNIT_MAX) {
            continue;
        }
        return nullptr;
    }
}

/**
 * A random living Fuzzy dives at the target over `frame` frames: its velocity to land there under the dive's
 * gravity (the GameCube release's chorogun_dive_target; the Switch keeps its use of the pose's z for the
 * height). The Fuzzy's index.
 */
s32 ChorogunDiveTarget(bool isFirstCall, s32 frame) {
    s32 list[CHOROGUN_NUM];
    fld::nannpc::MassNpc* poses = fld::nannpc::GetMassWork().table.get();
    s32 n = 0;
    for (s64 i = 0; i < fld::nannpc::GetMassWork().num; i++) {
        if (chorogun[i].m_Flags & CHOROGUN_FLAG_ALIVE) {
            list[n++] = i;
        }
    }
    f32 t = frame;
    s32 sel = list[n != 0 ? IRand(n) : 0];
    Chorogun& c = chorogun[sel];
    c.m_State = CHOROGUN_STATE_DIVE;
    c.m_Timer = t;
    u32 tid = static_cast<u32>(chorogun_targetId);
    BattleWork* bw = g_BattleWork;
    BTLUNIT* target = bw->m_Units[tid];
    f32 halfT = t * 0.5f;
    fld::nannpc::MassNpc* pose = &poses[sel];
    f32 ds = ui::g_DispScale;
    f32 px = pose->pos.get_x() / ds;
    f32 pz = pose->pos.get_z() / ds;
    f32 tx = target->m_Position.get_x();
    f32 ty = target->m_Position.get_y();
    f32 tz = target->m_Position.get_z();
    f32 dx = tx - px;
    f32 dy = ty - pz;
    f32 dz = tz - pz;
    c.m_Vel = math::Vec3(dx / t, (halfT * t + (dy + dy)) / (t + t), dz / t);
    // The GameCube release plays SFX_BOSS_TEAM_CHORO_ATTACK1 on the horde here; the Switch looks
    // the horde up and plays nothing.
    GetChorogunUnitDive();
    return sel;
}

// How many Fuzzies leave the horde at once.
const s32 CHOROGUN_ESCAPE_MAX = 50;

/**
 * Up to 50 of the living Fuzzies leave the horde and run off the stage: the first 50 found, and past them the
 * ones within 50 of the horde's home, sorted by the distance with the GameCube release's sort (whose inner
 * loop starts at 1, so the result is not quite sorted).
 */
void ChorogunEscape() {
    f32 dist[CHOROGUN_NUM];
    s32 idx[CHOROGUN_NUM];
    BTLUNIT* unit = GetChorogunUnit(true);
    Chorogun* cs = chorogun;
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    s32 n = 0;
    for (s64 i = 0; i < fld::nannpc::GetMassWork().num; i++, pose++) {
        if (!(cs[i].m_Flags & CHOROGUN_FLAG_ALIVE)) {
            continue;
        }
        f32 dx = unit->m_HomePosition.get_x() - pose->pos.get_x() / ui::g_DispScale;
        f32 dz = unit->m_HomePosition.get_z() - pose->pos.get_z() / ui::g_DispScale;
        f32 d = dx * dx + dz * dz;
        if (n >= CHOROGUN_ESCAPE_MAX) {
            if (d <= 2500.0f) {
                dist[n] = d;
                idx[n] = i;
                n++;
            }
        } else {
            dist[n] = d;
            idx[n] = i;
            n++;
        }
    }
    for (s32 i = 0; i < n - 1; i++) {
        for (s32 j = 1; j < n; j++) {
            if (dist[i] > dist[j]) {
                f32 tf = dist[i];
                s32 ti = idx[i];
                dist[i] = dist[j];
                idx[i] = idx[j];
                dist[j] = tf;
                idx[j] = ti;
            }
        }
    }
    s32 m = n >= CHOROGUN_ESCAPE_MAX ? CHOROGUN_ESCAPE_MAX : n;
    for (s32 i = 0; i < m; i++) {
        Chorogun& c = cs[idx[i]];
        c.m_Flags &= ~CHOROGUN_FLAG_ALIVE;
        c.m_State = CHOROGUN_STATE_ESCAPE;
    }
}

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
