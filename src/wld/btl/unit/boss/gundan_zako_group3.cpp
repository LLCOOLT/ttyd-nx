// The battle unit data file boss/gundan_zako_group3: fixed data for the battle data module, and
// the third formation of the X-Naut horde with its ball.

#include <cmath>
#include <random>
#include <string>

#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/boss/boss.h"
#include "wld/btl/unit/boss/zakogun.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

// A random number from 0 to `max`.
static inline s32 RandInt(s32 max) {
    std::uniform_int_distribution<s32> dist(0, max);
    return dist(math::g_RandomEngine);
}

// Starts the third formation: selects it, sets up its 500 members in rows of 12 around the
// commander (none closer than 30) and shuffles their places (the GameCube release's
// zakogun_ext_init3).
// 0x71006ff740
void ZakogunExtInit3() {
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    zakogun_work->flag = 2;
    for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++, pose++) {
        ZakogunExtInitCommon(pose, i);
        u16 column = (u16)i % 12;
        u16 row = (u16)i / 12;
        f32 x = column * 20.0f - 50.0f + ((RandInt(0x7fff) * 5.0f) / 32767.0f - 2.5f);
        zakogun[i].home.set_x(x);
        zakogun[i].home.set_y(0.0f);
        f32 z;
        if (i < 300) {
            z = row * 3.4f - 80.0f + (RandInt(0x7fff) / 32767.0f - 2.5f);
        } else {
            z = row * 3.0f - 80.0f + (RandInt(0x7fff) * 25.0f / 32767.0f - 1.5f);
        }
        zakogun[i].home.set_z(z);
        // The commander's unit (UNITKIND_ENEMY_KANBU3; the last one), searched as the GameCube
        // release's zakogun_get_kanbu_id, written out: main indexes with the battle work read
        // before the loop and tests the count before the increment.
        BattleWork* work = g_BattleWork;
        u32 found = -1;
        for (s32 j = 0; j < UNIT_MAX; j++) {
            BTLUNIT* unit = g_BattleWork->m_Units[j];
            if (unit != nullptr && unit->m_KindBase == "UNITKIND_ENEMY_KANBU3") {
                found = j;
            }
        }
        BTLUNIT* kanbu = work->m_Units[found];
        math::Vec3 d = zakogun[i].home - kanbu->m_HomePosition;
        f32 dist = std::sqrt(d.get_x() * d.get_x() + d.get_y() * d.get_y() + d.get_z() * d.get_z());
        if (dist <= 30.0f) {
            // Pushed out to 30 from the commander. The x quotient before the copy and the y
            // offset before its set give main's instruction order, and so its registers.
            f32 nx = d.get_x() / dist;
            math::Vec3 home = zakogun[i].home;
            home.set_x(home.get_x() + nx * 30.0f);
            f32 oy = (d.get_y() / dist) * 30.0f;
            home.set_y(home.get_y() + oy);
            home.set_z(home.get_z() + (d.get_z() / dist) * 30.0f);
            zakogun[i].home = home;
        }
    }
    for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM / 2; i++) {
        s32 a = RandInt(ZAKOGUN_GROUP3_NUM - 1);
        s32 b = RandInt(ZAKOGUN_GROUP3_NUM - 1);
        math::Vec3 home = zakogun[a].home;
        zakogun[a].home = zakogun[b].home;
        zakogun[b].home = home;
    }
}

// Gives `zako` the texture `base`, animated over `num` frames of `div` frames each.
static inline void SetPose(ZakoGun& zako, s32 base, s32 num, s32 div) {
    zako.poseBase = base;
    zako.poseNum = num;
    zako.poseDiv = div;
    zako.poseCount = 0;
}

// Moves `zako` along the ground from start to target on its timer (read again for each call), its
// height by its velocity under gravity over this frame's step.
static inline void MoveLeap(ZakoGun& zako) {
    zako.pos.set_x(IntplValue(zako.start.get_x(), zako.target.get_x(), 0, (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
    zako.pos.set_z(IntplValue(zako.start.get_z(), zako.target.get_z(), 0, (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
    for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f;) {
        f32 dt = std::fmin(step, 1.0f);
        zako.pos.set_y(zako.pos.get_y() + zako.vel.get_y());
        zako.vel.set_y(zako.vel.get_y() + dt * -0.5f);
        step -= dt;
    }
}

// Moves `zako` from start to `end` on its timer, the height too when `y` is set.
static inline void MoveLine(ZakoGun& zako, const math::Vec3& end, bool y) {
    zako.pos.set_x(IntplValue(zako.start.get_x(), end.get_x(), 0, (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
    if (y) {
        zako.pos.set_y(IntplValue(zako.start.get_y(), end.get_y(), 0, (s32)(zako.timerMax - zako.timer),
                                  (s32)zako.timerMax, false));
    }
    zako.pos.set_z(IntplValue(zako.start.get_z(), end.get_z(), 0, (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
}

// FAKE: `zako.pos = from` after a move, as LandOnTarget of gundan_zako_group1.cpp (docs/FAKES.md): main rebuilds
// (x, y, z, 0) with `mov; mov v.s[3], wzr` and four `ext`s; the assignment operator folds to one `mov`.
static inline void PlaceAt(ZakoGun& zako, const math::Vec3& from) {
    float32x4_t lanes = from._v;
    float32x4_t xyz0 = vsetq_lane_f32(0.0f, lanes, 3);
    zako.pos._v = __builtin_shufflevector(xyz0, lanes, 0, 5, 6, 3);
}

// The display offset of `unit` into those of `x`, `y`, `z` that are not POSITION_KEEP; all 0
// without a unit.
static inline void GetDispOffset(BTLUNIT* unit, f32& x, f32& y, f32& z) {
    if (unit == nullptr) {
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
        return;
    }
    if (x != POSITION_KEEP) {
        x = unit->m_DispOffset.get_x();
    }
    if (y != POSITION_KEEP) {
        y = unit->m_DispOffset.get_y();
    }
    if (z != POSITION_KEEP) {
        z = unit->m_DispOffset.get_z();
    }
}

// The large crowd's frame of the third formation (the GameCube release's zakogun_ext_main3):
// each of the 500 members through its state (running in, standing in line, gathering into the
// ball of ZakogunAttack32 and breaking out of it, falling and running off), its pose turned and
// placed in display units. The timers count in frames of the field clock's step.
// The ball's turn is applied to the matrix only, not the place, as in main.
// 0x7100700520
void ZakogunExtMain3() {
    BTLUNIT* unit = FindZakoGroup();
    u8 allInLine = 1; // 1 while every member seen so far stands in line (state 15)
    // The display offsets (of a member on the ball, of one off it) are read only into components that are
    // not POSITION_KEEP: as in main, they start unset and keep the previous member's values.
    // FAKE: the order of this declaration (docs/FAKES.md): it decides the loop's floating-point registers.
    f32 ballOffsetX, offsetZ, ballOffsetY, offsetY, offsetX, ballOffsetZ;
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++, pose++) {
        ZakoGun& zako = zakogun[i];
        pose->texId = zako.poseBase;
        switch (zako.state) {
        case 0:
            zako.poseBase = 0;
            zako.state = 3;
            zako.timer = 0.0f;
            zako.rot.z = 0.0f;
            zako.rot.y = 0.0f;
            zako.rot.x = 0.0f;
            SetPose(zako, 0, 20, 2);
            break;
        case 3:
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.state = 5;
                zako.timer = 0.0f;
            }
            break;
        case 5:
            zako.start.set_x(300.0f);
            zako.start.set_y(0.0f);
            zako.start.set_z((RandInt(0x7fff) * 100.0f) / 32767.0f - 75.0f);
            zako.timer = zako.timerMax = RandInt(29) + 60.0f;
            zako.state = 10;
            SetPose(zako, 0x16, 10, 1);
            // fallthrough
        case 10:
            MoveLine(zako, zako.home, true);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = 15;
                zako.pos = zako.home;
                SetPose(zako, 0, 20, 2);
            }
            break;
        case 15: {
            zako.pos.set_x(zako.home.get_x() + (unit->m_Position.get_x() - unit->m_HomePosition.get_x()));
            zako.pos.set_y(zako.home.get_y());
            if (zako.pos.get_y() < unit->m_Position.get_y()) {
                zako.pos.set_y(unit->m_Position.get_y());
            }
            zako.pos.set_z(zako.home.get_z());
            break;
        }
        case 20: {
            // A place on a 22 by 22 grid over the ball, or its middle when that falls outside it.
            if ((u32)i < 484) {
                math::Vec3 ball = zakogun_work->pos;
                f32 r = zakogun_work->radius;
                u16 n = (u16)i;
                f32 left = ball.get_x() - r;
                f32 top = ball.get_y() + r;
                zako.target.set_x(left + ((r + r) / 22.0f) * (u16)(n % 22));
                f32 row = (u16)(n / 22);
                zako.target.set_y(top - ((zakogun_work->radius + zakogun_work->radius) / 22.0f) * row);
                zako.target.set_z(zakogun_work->pos.get_z() + RandInt(0x7fff) / 32767.0f - 0.5f);
                f32 dx = zakogun_work->pos.get_x() - zako.target.get_x();
                f32 dy = zakogun_work->pos.get_y() - zako.target.get_y();
                if (std::sqrt(dx * dx + dy * dy) > zakogun_work->radius) {
                    zako.target.set_x(zakogun_work->pos.get_x());
                    zako.target.set_y(zakogun_work->pos.get_y());
                    zako.target.set_z(zakogun_work->pos.get_z() - 10.0f);
                }
            } else {
                zako.target.set_x(zakogun_work->pos.get_x());
                zako.target.set_y(zakogun_work->pos.get_y());
                zako.target.set_z(zakogun_work->pos.get_z() - 10.0f);
            }
            zako.start = zako.pos;
            zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 200.0f) / 40.0f);
            zako.state = 25;
            zako.timer = (f32)(s32)zako.target.get_y();
        }
            // fallthrough
        case 25:
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.state = 30;
                zako.timer = 30.0f;
                zako.timerMax = 30.0f;
                SetPose(zako, 0x24, 1, 1);
                if (!zakogun_work->fallAsideSe) {
                    const char* name = "SE_BTL_GDNN_LargeCrowd_BigBall";
                    f32 x = unit->m_Position.get_x();
                    f32 y = unit->m_Position.get_y();
                    f32 z = unit->m_Position.get_z();
                    f32 scale = btl::ui::g_DispScale;
                    x = scale * x;
                    y = scale * y;
                    z = scale * z;
                    {
                        std::string signal = GetSoundSignalName(unit, name);
                        snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    zakogun_work->fallAsideSe = true;
                }
            }
            break;
        case 30:
            MoveLeap(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = 35;
                PlaceAt(zako, zako.target);
                zako.rot.z = (RandInt(0x7fff) * 360.0f) / 32767.0f;
                zako.ofs.set_x(zako.pos.get_x() - zakogun_work->pos.get_x());
                zako.ofs.set_y(zako.pos.get_y() - zakogun_work->pos.get_y());
                SetPose(zako, 0, 20, 2);
                zakogun_work->count++;
            }
            break;
        case 35:
            // Every member has to be on the ball first.
            if (zakogun_work->count == ZAKOGUN_GROUP3_NUM) {
                zako.state = 40;
            }
            break;
        case 50:
            zako.start = zako.pos;
            zako.target.set_x((RandInt(0x7fff) * 200.0f) / 32767.0f - 100.0f);
            zako.target.set_y(0.0f);
            zako.target.set_z((RandInt(0x7fff) * 150.0f) / 32767.0f - 75.0f);
            zako.rot.z = 0.0f;
            zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 200.0f) / 40.0f);
            zako.state = 55;
            zako.timer = 20.0f;
            zako.timerMax = 20.0f;
            SetPose(zako, 0x24, 1, 1);
            if (!zakogun_work->fallReturnSe) {
                snd::se::Play("", "SE_BTL_GDNN_LargeCrowd_BigBall_Divide", snd::Fade(0.0f), 0.0f, 1.0f);
                zakogun_work->fallReturnSe = true;
            }
            // fallthrough
        case 55:
            MoveLeap(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = 60;
                PlaceAt(zako, zako.target);
                SetPose(zako, 0, 20, 2);
            }
            break;
        case 60:
            zako.start = math::Vec3(zako.pos.get_x(), zako.start.get_y(), zako.pos.get_z());
            zako.timer = zako.timerMax = RandInt(29) + 30.0f;
            zako.state = 65;
            SetPose(zako, 0x16, 10, 1);
            // fallthrough
        case 65:
            MoveLine(zako, zako.home, false);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = 15;
                PlaceAt(zako, zako.home);
                SetPose(zako, 0, 20, 2);
            }
            break;
        case 80:
            zako.rot.y = 0.0f;
            zako.timer = RandInt(4) + 48.0f;
            zako.state = 82;
            // fallthrough
        case 82: {
            // Spins for the part of the pouch::g_PouchData->fieldTimeStep under 48 frames left.
            f32 timer = zako.timer;
            bool crosses = timer > 48.0f && timer - pouch::g_PouchData->fieldTimeStep < 48.0f;
            if (timer <= 48.0f || crosses) {
                f32 frameStep = pouch::g_PouchData->fieldTimeStep;
                f32 spin = timer > frameStep ? frameStep : timer;
                if (crosses) {
                    spin = (frameStep - timer) + 48.0f;
                }
                zako.rot.y = zako.rot.y + spin * -15.0f;
            }
            zako.timer = timer - pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.rot.y = 0.0f;
                zako.state = 85;
            }
            break;
        }
        case 85:
            zako.rot.x += pouch::g_PouchData->fieldTimeStep * 3.0f;
            if (zako.rot.x >= 90.0f) {
                zako.state = -1;
                zako.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            }
            break;
        case 90:
            zako.rot.y = 180.0f;
            zako.pos.set_x(pouch::g_PouchData->fieldTimeStep * 5.0f + zako.pos.get_x());
            if (zako.pos.get_x() >= 300.0f) {
                zako.state = -1;
                zako.rot.y = 0.0f;
            }
            if (!zakogun_work->disappearSe) {
                snd::se::Play("", "SE_BTL_GDNN_LargeCrowd_Disappear", snd::Fade(0.0f), 0.0f, 1.0f);
                zakogun_work->disappearSe = true;
            }
            break;
        }

        if ((u8)(zako.state - 35) < 6) {
            // On the ball: turned on it, moved to its place on the ball, then with the ball's turn.
            math::Mtx43 rot;
            pose->mtx = math::Mtx43::Identity();
            rot.SetRotateAxis('z', zako.rot.z);
            pose->mtx = rot * pose->mtx;
            const ZakoGunWork* work = zakogun_work;
            f32 x = zako.ofs.get_x();
            f32 scale = btl::ui::g_DispScale;
            pose->pos.set_x(x * scale);
            pose->pos.set_y(scale * zako.ofs.get_y());
            f32 near = work->pos.get_z() - 15.0f;
            pose->pos.set_z(scale * (i * 0.18f + near));
            rot.SetRotateAxis('z', work->angle);
            pose->mtx = pose->mtx * rot;
            GetDispOffset(unit, ballOffsetX, ballOffsetY, ballOffsetZ);
            f32 poseX = pose->pos.get_x();
            math::Vec3 offset(ballOffsetX, ballOffsetY, ballOffsetZ);
            f32 px = offset.get_x() + zakogun_work->pos.get_x();
            scale = btl::ui::g_DispScale;
            pose->pos.set_x(poseX + scale * px);
            pose->pos.set_y(pose->pos.get_y() + scale * (offset.get_y() + zakogun_work->pos.get_y()));
            pose->pos.set_z(pose->pos.get_z() + scale * (offset.get_z() + zakogun_work->pos.get_z()));
            zako.pos.set_x(pose->pos.get_x() / scale);
            zako.pos.set_y(pose->pos.get_y() / scale);
            zako.pos.set_z(pose->pos.get_z() / scale);
        } else {
            pose->mtx = math::Mtx43::Identity();
            math::Mtx43 rot;
            rot.SetRotateAxis('x', zako.rot.x);
            pose->mtx = rot * pose->mtx;
            rot.SetRotateAxis('y', zako.rot.y);
            pose->mtx = rot * pose->mtx;
            rot.SetRotateAxis('z', zako.rot.z);
            pose->mtx = rot * pose->mtx;
            GetDispOffset(unit, offsetX, offsetY, offsetZ);
            math::Vec3 offset(offsetX, offsetY, offsetZ);
            f32 px = offset.get_x() + zako.pos.get_x();
            f32 scale = btl::ui::g_DispScale;
            pose->pos.set_x(scale * px);
            pose->pos.set_y(scale * (offset.get_y() + zako.pos.get_y()));
            f32 pz = offset.get_z() + zako.pos.get_z();
            pose->pos.set_z(scale * (i * 0.03f + pz));
        }
        allInLine = (zako.state == 15) & allInLine;
    }
    if (allInLine) {
        zakogun_work->fallAsideSe = false;
        zakogun_work->fallReturnSe = false;
        zakogun_work->disappearSe = false;
    }
}

// The third formation's ball attack (the GameCube release's zakogun_attack3_2): the ball rolls
// right to 50, stops for 45 frames, rolls left past the target (unit work 0 set once it reaches
// it) to -400, comes back in from 300 and stops; 2 twenty frames after that.
// 0x7100700f70
s32 ZakogunAttack32(bool isFirstCall) {
    BTLUNIT* unit = FindZakoGroup();
    ZakoGunWork* work = zakogun_work;
    if (isFirstCall) {
        work->count = 0;
        work->state = 0;
    }
    if (work->ballSe.isValid()) {
        f32 x = zakogun_work->pos.get_x() * btl::ui::g_DispScale;
        f32 y = zakogun_work->pos.get_y() * btl::ui::g_DispScale;
        f32 z = btl::ui::g_DispScale * zakogun_work->pos.get_z();
        snd::se::SetPos(zakogun_work->ballSe, x, y, z);
    }
    work = zakogun_work;
    switch (work->state) {
    case 0: {
        work->speed.set_x(0.0f);
        work->state = 5;
        const char* name = "SE_BTL_GDNN_LargeCrowd_BigBall_Move_lp";
        f32 x = work->pos.get_x() * btl::ui::g_DispScale;
        f32 y = work->pos.get_y() * btl::ui::g_DispScale;
        f32 z = btl::ui::g_DispScale * work->pos.get_z();
        zakogun_work->ballSe = snd::se::PlayPos(name, GetSoundSignalName(unit, name).c_str(), x, y, z,
                                                snd::Fade(0.0f), 0.0f, 1.0f);
    }
        // fallthrough
    case 5:
        work = zakogun_work;
        {
            f32 step = pouch::g_PouchData->fieldTimeStep;
            while (step > 0.0f) {
                f32 dt = std::fmin(step, 1.0f);
                f32 move = dt * work->speed.get_x();
                work->pos.set_x(work->pos.get_x() + move);
                work->angle -= move;
                work->speed.set_x(work->speed.get_x() + dt * 0.08f);
                if (work->pos.get_x() >= 50.0f) {
                    break;
                }
                step -= dt;
            }
        }
        if (work->pos.get_x() >= 50.0f) {
            work->stopTime = 0.0f;
            work->state = 6;
            break;
        }
        return 0;
    case 6: {
        f32 step = pouch::g_PouchData->fieldTimeStep;
        work->stopTime += step;
        while (step > 0.0f) {
            if (work->speed.get_x() <= 0.0f) {
                work->speed.set_x(0.0f);
                break;
            }
            f32 dt = std::fmin(step, 1.0f);
            f32 move = work->speed.get_x() * dt;
            f32 x = move + work->pos.get_x();
            f32 angle = work->angle - move;
            work->pos.set_x(x);
            work->angle = angle;
            work->speed.set_x(work->speed.get_x() + dt * -0.08f);
            step -= dt;
        }
        if (work->stopTime >= 45.0f) {
            work->state = 7;
            break;
        }
        return 0;
    }
    case 7:
        {
            f32 step = pouch::g_PouchData->fieldTimeStep;
            while (step > 0.0f) {
                f32 dt = std::fmin(step, 1.0f);
                f32 move = dt * work->speed.get_x();
                work->pos.set_x(work->pos.get_x() + move);
                work->angle -= move;
                work->speed.set_x(work->speed.get_x() + dt * -0.18f);
                if (work->pos.get_x() <= -400.0f) {
                    break;
                }
                step -= dt;
            }
        }
        if (work->targetId != -1) {
            unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(work->targetId)];
            if (work->pos.get_x() <= target->m_Position.get_x() + 30.0f) {
                unit->m_UnitWork[0] = UnitWork(1);
            }
        }
        if (work->pos.get_x() <= -400.0f) {
            work->state = 8;
            break;
        }
        return 0;
    case 8:
        work->pos.set_x(300.0f);
        work->state = 9;
        work->speed.set_x(-7.0f);
        break;
    case 9:
        {
            f32 step = pouch::g_PouchData->fieldTimeStep;
            while (step > 0.0f) {
                f32 dt = std::fmin(step, 1.0f);
                f32 move = dt * work->speed.get_x();
                work->pos.set_x(work->pos.get_x() + move);
                work->angle -= move;
                work->speed.set_x(work->speed.get_x() + dt * 0.12f);
                if (work->speed.get_x() >= 0.0f) {
                    break;
                }
                step -= dt;
            }
        }
        if (work->speed.get_x() >= 0.0f) {
            work->state = 15;
            snd::se::Stop(work->ballSe, snd::Fade(0.0f));
            zakogun_work->timer = 20.0f;
        }
        break;
    case 15:
        work->timer -= pouch::g_PouchData->fieldTimeStep;
        if (work->timer < 0.0f) {
            return 2;
        }
        break;
    }
    return 0;
}

data::BATTLEDATA gundan_zako_group3_data_table[] = {
    {52, "dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_gundan_zako_group3("ENEMY_GUNDAN_ZAKO_GROUP3_BASIC_PARAM", 0x200000,
                                          "ENEMY_GUNDAN_ZAKO_GROUP3_REGIST_STATUS", 1, "bossGundanZakoGroup3_parts",
                                          "bossGundanZakoGroup3_init_event", gundan_zako_group3_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
