// The battle unit data file boss/gundan_zako_group3 (the X-Naut horde of chapter 5, the third formation): fixed
// data for the battle data module, and the crowd of 500 members with the ball it rolls as.

#include <cmath>
#include <random>
#include <string>

#include "math/interp.h"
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

/** A random number from 0 to `max`. */
static inline s32 RandInt(s32 max) {
    std::uniform_int_distribution<s32> dist(0, max);
    return dist(math::g_RandomEngine);
}

/**
 * Starts the third formation: selects it, sets up its 500 members in rows of 12 around the commander (none
 * closer than 30) and shuffles their places (the GameCube release's zakogun_ext_init3).
 */
void ZakogunExtInit3() {
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    zakogun_work->flag = ZAKOGUN_FORMATION_CROWD;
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
        // The commander's unit (UNITKIND_ENEMY_KANBU3; the last one).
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
            // Pushed out to 30 from the commander.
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

/** Gives `zako` the texture `base`, animated over `num` frames of `div` frames each. */
static inline void SetPose(ZakoGun& zako, s32 base, s32 num, s32 div) {
    zako.poseBase = base;
    zako.poseNum = num;
    zako.poseDiv = div;
    zako.poseCount = 0;
}

/**
 * Moves `zako` along the ground from start to target on its timer, its height by its velocity under gravity.
 */
static inline void MoveLeap(ZakoGun& zako) {
    zako.pos.set_x(IntplValue(zako.start.get_x(), zako.target.get_x(), math::MOVE_TYPE_LINEAR,
                              (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
    zako.pos.set_z(IntplValue(zako.start.get_z(), zako.target.get_z(), math::MOVE_TYPE_LINEAR,
                              (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
    for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f;) {
        f32 dt = std::fmin(step, 1.0f);
        zako.pos.set_y(zako.pos.get_y() + zako.vel.get_y());
        zako.vel.set_y(zako.vel.get_y() + dt * -0.5f);
        step -= dt;
    }
}

/** Moves `zako` from start to `end` on its timer, the height too when `y` is set. */
static inline void MoveLine(ZakoGun& zako, const math::Vec3& end, bool y) {
    zako.pos.set_x(IntplValue(zako.start.get_x(), end.get_x(), math::MOVE_TYPE_LINEAR,
                              (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
    if (y) {
        zako.pos.set_y(IntplValue(zako.start.get_y(), end.get_y(), math::MOVE_TYPE_LINEAR,
                                  (s32)(zako.timerMax - zako.timer),
                                  (s32)zako.timerMax, false));
    }
    zako.pos.set_z(IntplValue(zako.start.get_z(), end.get_z(), math::MOVE_TYPE_LINEAR,
                              (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
}

/** Puts the member at `from`. */
// FAKE: means `zako.pos = from`. The original puts the vector together from its components, which the assignment
// operator does not do; the shuffle does.
static inline void PlaceAt(ZakoGun& zako, const math::Vec3& from) {
    float32x4_t lanes = from._v;
    float32x4_t xyz0 = vsetq_lane_f32(0.0f, lanes, 3);
    zako.pos._v = __builtin_shufflevector(xyz0, lanes, 0, 5, 6, 3);
}

/**
 * The large crowd's frame of the third formation (the GameCube release's zakogun_ext_main3): each of the 500
 * members through its state (running in, standing in line, gathering into the ball of ZakogunAttack32 and
 * breaking out of it, falling and running off), its pose turned and placed in display units. The timers count
 * in frames. The ball's turn is applied to the matrix only, not the place.
 */
void ZakogunExtMain3() {
    BTLUNIT* unit = FindZakoGroup();
    u8 allInLine = 1;  // 1 while every member seen so far stands in its place
    // The display offsets (of a member on the ball, of one off it) are read only into components that are not
    // POSITION_KEEP: they start unset and keep the previous member's values.
    // FAKE: declared in the order z, y, x: only so the values are kept as in the original.
    f32 offsetZ, offsetY, offsetX;
    f32 ballOffsetZ, ballOffsetY, ballOffsetX;
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < ZAKOGUN_GROUP3_NUM; i++, pose++) {
        ZakoGun& zako = zakogun[i];
        pose->texId = zako.poseBase;
        switch (zako.state) {
        case ZAKO_STATE_INIT:
            zako.poseBase = ZAKO_POSE_WAIT;
            zako.state = ZAKO3_STATE_WAIT;
            zako.timer = 0.0f;
            zako.rot.z = 0.0f;
            zako.rot.y = 0.0f;
            zako.rot.x = 0.0f;
            SetPose(zako, ZAKO_POSE_WAIT, 20, 2);
            break;
        case ZAKO3_STATE_WAIT:
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.state = ZAKO3_STATE_ENTER;
                zako.timer = 0.0f;
            }
            break;
        case ZAKO3_STATE_ENTER:
            zako.start.set_x(300.0f);
            zako.start.set_y(0.0f);
            zako.start.set_z((RandInt(0x7fff) * 100.0f) / 32767.0f - 75.0f);
            zako.timer = zako.timerMax = RandInt(29) + 60.0f;
            zako.state = ZAKO3_STATE_ENTER_RUN;
            SetPose(zako, ZAKO_POSE_RUN, 10, 1);
            // fall through
        case ZAKO3_STATE_ENTER_RUN:
            MoveLine(zako, zako.home, true);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = ZAKO3_STATE_STAND;
                zako.pos = zako.home;
                SetPose(zako, ZAKO_POSE_WAIT, 20, 2);
            }
            break;
        case ZAKO3_STATE_STAND: {
            zako.pos.set_x(zako.home.get_x() + (unit->m_Position.get_x() - unit->m_HomePosition.get_x()));
            zako.pos.set_y(zako.home.get_y());
            if (zako.pos.get_y() < unit->m_Position.get_y()) {
                zako.pos.set_y(unit->m_Position.get_y());
            }
            zako.pos.set_z(zako.home.get_z());
            break;
        }
        case ZAKO3_STATE_GATHER: {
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
            zako.state = ZAKO3_STATE_GATHER_WAIT;
            zako.timer = (f32)(s32)zako.target.get_y();
        }
            // fall through
        case ZAKO3_STATE_GATHER_WAIT:
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.state = ZAKO3_STATE_GATHER_JUMP;
                zako.timer = 30.0f;
                zako.timerMax = 30.0f;
                SetPose(zako, ZAKO_POSE_JUMP, 1, 1);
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
        case ZAKO3_STATE_GATHER_JUMP:
            MoveLeap(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = ZAKO3_STATE_ON_BALL_WAIT;
                PlaceAt(zako, zako.target);
                zako.rot.z = (RandInt(0x7fff) * 360.0f) / 32767.0f;
                zako.ofs.set_x(zako.pos.get_x() - zakogun_work->pos.get_x());
                zako.ofs.set_y(zako.pos.get_y() - zakogun_work->pos.get_y());
                SetPose(zako, ZAKO_POSE_WAIT, 20, 2);
                zakogun_work->count++;
            }
            break;
        case ZAKO3_STATE_ON_BALL_WAIT:
            // Every member has to be on the ball first.
            if (zakogun_work->count == ZAKOGUN_GROUP3_NUM) {
                zako.state = ZAKO3_STATE_ON_BALL;
            }
            break;
        case ZAKO3_STATE_SCATTER:
            zako.start = zako.pos;
            zako.target.set_x((RandInt(0x7fff) * 200.0f) / 32767.0f - 100.0f);
            zako.target.set_y(0.0f);
            zako.target.set_z((RandInt(0x7fff) * 150.0f) / 32767.0f - 75.0f);
            zako.rot.z = 0.0f;
            zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 200.0f) / 40.0f);
            zako.state = ZAKO3_STATE_SCATTER_JUMP;
            zako.timer = 20.0f;
            zako.timerMax = 20.0f;
            SetPose(zako, ZAKO_POSE_JUMP, 1, 1);
            if (!zakogun_work->fallReturnSe) {
                snd::se::Play("", "SE_BTL_GDNN_LargeCrowd_BigBall_Divide", snd::Fade(0.0f), 0.0f, 1.0f);
                zakogun_work->fallReturnSe = true;
            }
            // fall through
        case ZAKO3_STATE_SCATTER_JUMP:
            MoveLeap(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = ZAKO3_STATE_RETURN;
                PlaceAt(zako, zako.target);
                SetPose(zako, ZAKO_POSE_WAIT, 20, 2);
            }
            break;
        case ZAKO3_STATE_RETURN:
            zako.start = math::Vec3(zako.pos.get_x(), zako.start.get_y(), zako.pos.get_z());
            zako.timer = zako.timerMax = RandInt(29) + 30.0f;
            zako.state = ZAKO3_STATE_RETURN_RUN;
            SetPose(zako, ZAKO_POSE_RUN, 10, 1);
            // fall through
        case ZAKO3_STATE_RETURN_RUN:
            MoveLine(zako, zako.home, false);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = ZAKO3_STATE_STAND;
                PlaceAt(zako, zako.home);
                SetPose(zako, ZAKO_POSE_WAIT, 20, 2);
            }
            break;
        case ZAKO_STATE_DEAD:
            zako.rot.y = 0.0f;
            zako.timer = RandInt(4) + 48.0f;
            zako.state = ZAKO3_STATE_DEAD_SPIN;
            // fall through
        case ZAKO3_STATE_DEAD_SPIN: {
            // Spins in the last 48 frames, and for the part of this step that lies in them.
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
                zako.state = ZAKO3_STATE_DEAD_FALL;
            }
            break;
        }
        case ZAKO3_STATE_DEAD_FALL:
            zako.rot.x += pouch::g_PouchData->fieldTimeStep * 3.0f;
            if (zako.rot.x >= 90.0f) {
                zako.state = ZAKO_STATE_GONE;
                zako.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            }
            break;
        case ZAKO_STATE_ESCAPE:
            zako.rot.y = 180.0f;
            zako.pos.set_x(pouch::g_PouchData->fieldTimeStep * 5.0f + zako.pos.get_x());
            if (zako.pos.get_x() >= 300.0f) {
                zako.state = ZAKO_STATE_GONE;
                zako.rot.y = 0.0f;
            }
            if (!zakogun_work->disappearSe) {
                snd::se::Play("", "SE_BTL_GDNN_LargeCrowd_Disappear", snd::Fade(0.0f), 0.0f, 1.0f);
                zakogun_work->disappearSe = true;
            }
            break;
        }

        if ((u8)(zako.state - ZAKO3_STATE_ON_BALL_WAIT) < ZAKO3_STATE_ON_BALL + 1 - ZAKO3_STATE_ON_BALL_WAIT) {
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
            LoadDispOffset(unit, &ballOffsetX, &ballOffsetY, &ballOffsetZ);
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
            LoadDispOffset(unit, &offsetX, &offsetY, &offsetZ);
            math::Vec3 offset(offsetX, offsetY, offsetZ);
            f32 px = offset.get_x() + zako.pos.get_x();
            f32 scale = btl::ui::g_DispScale;
            pose->pos.set_x(scale * px);
            pose->pos.set_y(scale * (offset.get_y() + zako.pos.get_y()));
            f32 pz = offset.get_z() + zako.pos.get_z();
            pose->pos.set_z(scale * (i * 0.03f + pz));
        }
        allInLine = (zako.state == ZAKO3_STATE_STAND) & allInLine;
    }
    if (allInLine) {
        zakogun_work->fallAsideSe = false;
        zakogun_work->fallReturnSe = false;
        zakogun_work->disappearSe = false;
    }
}

/**
 * The third formation's ball attack (the GameCube release's zakogun_attack3_2): the ball rolls right to 50,
 * stops for 45 frames, rolls left past the target (unit work 0 set once it reaches it) to -400, comes back in
 * from 300 and stops; 2 twenty frames after that.
 */
s32 ZakogunAttack32(bool isFirstCall) {
    BTLUNIT* unit = FindZakoGroup();
    ZakoGunWork* work = zakogun_work;
    if (isFirstCall) {
        work->count = 0;
        work->state = ZAKO_BALL_STATE_START;
    }
    if (work->ballSe.isValid()) {
        f32 x = zakogun_work->pos.get_x() * btl::ui::g_DispScale;
        f32 y = zakogun_work->pos.get_y() * btl::ui::g_DispScale;
        f32 z = btl::ui::g_DispScale * zakogun_work->pos.get_z();
        snd::se::SetPos(zakogun_work->ballSe, x, y, z);
    }
    work = zakogun_work;
    switch (work->state) {
    case ZAKO_BALL_STATE_START: {
        work->speed.set_x(0.0f);
        work->state = ZAKO_BALL_STATE_BACK_UP;
        const char* name = "SE_BTL_GDNN_LargeCrowd_BigBall_Move_lp";
        f32 x = work->pos.get_x() * btl::ui::g_DispScale;
        f32 y = work->pos.get_y() * btl::ui::g_DispScale;
        f32 z = btl::ui::g_DispScale * work->pos.get_z();
        zakogun_work->ballSe = snd::se::PlayPos(name, GetSoundSignalName(unit, name).c_str(), x, y, z,
                                                snd::Fade(0.0f), 0.0f, 1.0f);
    }
        // fall through
    case ZAKO_BALL_STATE_BACK_UP:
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
            work->state = ZAKO_BALL_STATE_STOP;
            break;
        }
        return 0;
    case ZAKO_BALL_STATE_STOP: {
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
            work->state = ZAKO_BALL_STATE_CHARGE;
            break;
        }
        return 0;
    }
    case ZAKO_BALL_STATE_CHARGE:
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
            work->state = ZAKO_BALL_STATE_RETURN;
            break;
        }
        return 0;
    case ZAKO_BALL_STATE_RETURN:
        work->pos.set_x(300.0f);
        work->state = ZAKO_BALL_STATE_ROLL_IN;
        work->speed.set_x(-7.0f);
        break;
    case ZAKO_BALL_STATE_ROLL_IN:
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
            work->state = ZAKO_BALL_STATE_END;
            snd::se::Stop(work->ballSe, snd::Fade(0.0f));
            zakogun_work->timer = 20.0f;
        }
        break;
    case ZAKO_BALL_STATE_END:
        work->timer -= pouch::g_PouchData->fieldTimeStep;
        if (work->timer < 0.0f) {
            return 2;
        }
        break;
    }
    return 0;
}

/** The unit's events by index. */
data::BATTLEDATA gundan_zako_group3_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gundan_zako_group3("ENEMY_GUNDAN_ZAKO_GROUP3_BASIC_PARAM", UNITATTR_NoSpin,
                                          "ENEMY_GUNDAN_ZAKO_GROUP3_REGIST_STATUS", 1, "bossGundanZakoGroup3_parts",
                                          "bossGundanZakoGroup3_init_event", gundan_zako_group3_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
