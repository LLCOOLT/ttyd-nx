// The battle unit data file boss/gundan_zako_group2 (the X-Naut horde of chapter 5, the second formation): fixed
// data for the battle data module, and the 25 members that hang from the ceiling.

#include <cmath>
#include <cstring>
#include <random>
#include <string>

#include "fake.h"
#include "math/interp.h"
#include "math/matrix.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/camera/constants.h"
#include "wld/btl/constants.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/boss/boss.h"
#include "wld/btl/unit/boss/zakogun.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The stage object called `name`, or null. */
static inline StageObject* FindStageObject(const char* name) {
    StageObject* objects = g_BattleWork->m_StageWork->m_Objects;
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        if (objects[i].m_Id != 0 && std::strcmp(objects[i].m_FixData->m_Name, name) == 0) {
            return &objects[i];
        }
    }
    return nullptr;
}

/**
 * The ceiling's height on its move from the work's start to its end; true once the move is over,
 * with the ceiling at the end.
 */
static inline bool MoveCeil(StageObject* body) {
    body->m_Position.set_y(IntplValue(zakogun_work->start.get_y(), zakogun_work->end.get_y(), math::MOVE_TYPE_DECEL,
                                      (s32)(zakogun_work->steps - zakogun_work->timer2), (s32)zakogun_work->steps,
                                      false));
    zakogun_work->timer2 -= pouch::g_PouchData->fieldTimeStep;
    if (zakogun_work->timer2 < 0.0f) {
        body->m_Position.set_y(zakogun_work->end.get_y());
        return true;
    }
    return false;
}

/**
 * Lowers the ceiling (the stage object if_body) from 250 to 130 over 120 frames; 2 once it is down (the
 * GameCube release's down_ceil).
 */
s32 DownCeil(bool isFirstCall) {
    StageWork* stage = g_BattleWork->m_StageWork;
    StageObject* body = FindStageObject("if_body");
    if (isFirstCall) {
        ZakoGunWork* work = zakogun_work;
        work->start = math::Vec3(0.0f, 250.0f, 0.0f);
        work->end = math::Vec3(0.0f, 130.0f, 0.0f);
        work->timer2 = 120.0f;
        work->steps = 120.0f;
        stage->m_Flags &= ~STAGE_FLAG_IRON_FRAME_OFF;
        BTLUNIT* unit = FindZakoGroup();
        f32 x = unit->m_Position.get_x();
        f32 y = unit->m_Position.get_y();
        f32 z = unit->m_Position.get_z();
        const char* name = "SE_BTL_GDNN_Ceiling_Appear";
        f32 scale = btl::ui::g_DispScale;
        x = scale * x;
        y = scale * y;
        z = scale * z;
        std::string signal = GetSoundSignalName(unit, name);
        snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
    }
    if (MoveCeil(body)) {
        return 2;
    }
    return 0;
}

/**
 * Raises the ceiling from 130 back to 250 over 120 frames; 2 once it is up, with the iron frame taken away
 * (the GameCube release's up_ceil).
 */
s32 UpCeil(bool isFirstCall) {
    StageWork* stage = g_BattleWork->m_StageWork;
    StageObject* body = FindStageObject("if_body");
    if (isFirstCall) {
        ZakoGunWork* work = zakogun_work;
        work->start = math::Vec3(0.0f, 130.0f, 0.0f);
        work->end = math::Vec3(0.0f, 250.0f, 0.0f);
        work->timer2 = 120.0f;
        work->steps = 120.0f;
        snd::se::Play("", "SE_BTL_GDNN_Ceiling_Disappear", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    if (MoveCeil(body)) {
        stage->m_Flags |= STAGE_FLAG_IRON_FRAME_OFF;
        return 2;
    }
    return 0;
}

/** Starts the second formation: selects it and sets up its 25 members. */
void ZakogunExtInit2() {
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    zakogun_work->flag = ZAKOGUN_FORMATION_CEILING;
    for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++, pose++) {
        ZakogunExtInitCommon(pose, i);
    }
}

/** A random number from 0 to `max`. */
static inline s32 RandInt(s32 max) {
    std::uniform_int_distribution<s32> dist(0, max);
    return dist(math::g_RandomEngine);
}

/** Gives `zako` the texture `base`, animated over `num` frames of `div` frames each. */
static inline void SetPose(ZakoGun& zako, s32 base, s32 num, s32 div) {
    zako.poseBase = base;
    zako.poseNum = num;
    zako.poseDiv = div;
    zako.poseCount = 0;
}

/** Moves `zako` by its velocity under gravity, in steps of at most a frame over this frame's step. */
static inline void Fall(ZakoGun& zako) {
    for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f;) {
        f32 dt = std::fmin(step, 1.0f);
        zako.pos.set_x(zako.pos.get_x() + zako.vel.get_x());
        zako.pos.set_y(zako.pos.get_y() + zako.vel.get_y());
        zako.pos.set_z(zako.pos.get_z() + zako.vel.get_z());
        zako.vel.set_y(zako.vel.get_y() + dt * -0.5f);
        step -= dt;
    }
}

/** Fall without the depth: z stays. */
static inline void FallXY(ZakoGun& zako) {
    for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f;) {
        f32 dt = std::fmin(step, 1.0f);
        zako.pos.set_x(zako.pos.get_x() + zako.vel.get_x());
        zako.pos.set_y(zako.pos.get_y() + zako.vel.get_y());
        zako.vel.set_y(zako.vel.get_y() + dt * -0.5f);
        step -= dt;
    }
}

/**
 * The position on `zako`'s timed swing along the ceiling from start to target; the height arrives half way.
 */
static inline void MoveHop(ZakoGun& zako) {
    zako.pos.set_x(IntplValue(zako.start.get_x(), zako.target.get_x(), math::MOVE_TYPE_DECEL,
                              (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
    zako.pos.set_y(IntplValue(zako.start.get_y(), zako.target.get_y(), math::MOVE_TYPE_DECEL,
                              (s32)(zako.timerMax - zako.timer) * 2,
                              (s32)zako.timerMax, false));
}

/**
 * The position on `zako`'s timed jump from start to target: along the ground on a line, the
 * height under gravity.
 */
static inline void MoveJump(ZakoGun& zako) {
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

/**
 * The large crowd's frame of the second formation (the GameCube release's zakogun_ext_main2): each of the 25
 * members through its state, and its pose placed under the ceiling. The timers count in frames.
 */
void ZakogunExtMain2() {
    BTLUNIT* unit = FindZakoGroup();
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    if (unit == nullptr) {
        return;
    }
    StageObject* body = FindStageObject("if_body");
    u8 allInLine = 1;  // 1 while every member seen so far hangs in its place
    for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++, pose++) {
        ZakoGun& zako = zakogun[i];
        pose->texId = zako.poseBase;
        switch (zako.state) {
        case ZAKO_STATE_INIT:
            zako.state = ZAKO2_STATE_APPEAR;
            zako.rot.z = 0.0f;
            zako.rot.y = 0.0f;
            zako.rot.x = 0.0f;
            SetPose(zako, ZAKO_POSE_HANG, 4, 6);
            break;
        case ZAKO2_STATE_APPEAR: {
            f32 x = body->m_Position.get_x() - 250.0f + i * 20.0f;
            zako.home.set_x(x);
            zako.pos.set_x(x);
            f32 y = body->m_Position.get_y() - 35.0f;
            zako.home.set_y(y);
            zako.pos.set_y(y);
            zako.home.set_z(0.0f);
            zako.pos.set_z(zakogun[i].home.get_z());
            zako.state = ZAKO2_STATE_HANG;
            break;
        }
        case ZAKO2_STATE_HANG: {
            f32 x = body->m_Position.get_x() + unit->m_Position.get_x() - 250.0f + i * 20.0f;
            zako.home.set_x(x);
            zako.pos.set_x(x);
            f32 y = body->m_Position.get_y() - 35.0f;
            zako.home.set_y(y);
            zako.pos.set_y(y);
            s32 div = 6;
            s32 num = 4;
            s32 base = ZAKO_POSE_HANG;
            // Shaken by the Earth Tremor special move, and pushed above its place: the damage pose.
            if (unit->m_UnitFlags & UNITFLAG_DekaBounding) {
                bool under = y < unit->m_Position.get_y();
                base = under ? ZAKO_POSE_HANG_DAMAGE : base;
                num = under ? 3 : num;
                div = under ? 2 : div;
            }
                        ZakoGun& self = zakogun[i];
            zako.poseBase = base;
            zako.home.set_z(-10.0f);
            zako.poseNum = num;
            zako.poseDiv = div;
            zako.poseCount = 0;
            zako.pos.set_z(self.home.get_z());
            break;
        }
        case ZAKO2_STATE_ATTACK: {
            f32 targetX = g_BattleWork->m_Units[static_cast<u32>(zakogun_work->targetId)]->m_Position.get_x();
            zako.start = zako.pos;
            f32 x = zako.pos.get_x();
            if (x >= targetX) {
                zako.target.set_x(x - 30.0f);
                zako.rot.y = 0.0f;
            } else {
                zako.target.set_x(x + 15.0f);
            }
            zako.state = ZAKO2_STATE_SWING;
            zako.timer = 8.0f;
            zako.timerMax = 8.0f;
            zako.target.set_y(zako.pos.get_y() - 2.0f);
        }
            // fall through
        case ZAKO2_STATE_SWING:
            MoveHop(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.pos.set_x(zako.target.get_x());
                zako.pos.set_y(zako.start.get_y());
                f32 targetX = g_BattleWork->m_Units[static_cast<u32>(zakogun_work->targetId)]->m_Position.get_x();
                if (std::fabs(zako.pos.get_x() - targetX) <= 20.0f) {
                    zako.state = ZAKO2_STATE_DROP;
                } else {
                    // FAKE: an empty barrier, so that the choice stays a branch.
                    FAKE_BARRIER();
                    zako.state = ZAKO2_STATE_ATTACK;
                }
            }
            break;
        case ZAKO2_STATE_DROP: {
            f32 targetY = g_BattleWork->m_Units[static_cast<u32>(zakogun_work->targetId)]->m_Position.get_y();
            zako.vel = math::Vec3(RandInt(0x7fff) / 32767.0f - 0.5f, 0.0f, 1.5f);
            s32 count = zakogun_work->count;
            zako.state = ZAKO2_STATE_FALL;
            SetPose(zako, ZAKO_POSE_DROP, 1, 1);
            zako.target.set_y(targetY + count * 2.0f);
            {
                const char* name = "SE_BTL_GDNN_Ceiling_FallAttack";
                f32 x = unit->m_Position.get_x();
                f32 y = unit->m_Position.get_y();
                f32 z = unit->m_Position.get_z();
                f32 scale = btl::ui::g_DispScale;
                x = scale * x;
                y = scale * y;
                z = scale * z;
                std::string signal = GetSoundSignalName(unit, name);
                snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
            // fall through
        case ZAKO2_STATE_FALL:
            Fall(zako);
            if (zako.pos.get_y() < zako.target.get_y()) {
                zako.pos.set_y(zako.target.get_y());
                zako.state = ZAKO2_STATE_LANDED;
                // The final hit waits until every member has landed.
                if (++zakogun_work->count == ZAKOGUN_GROUP2_NUM) {
                    unit->m_UnitWork[0] = UnitWork(1);
                }
                {
                    const char* name = "SE_BTL_GDNN_Ceiling_FallAttack_Landing";
                    f32 x = unit->m_Position.get_x();
                    f32 y = unit->m_Position.get_y();
                    f32 z = unit->m_Position.get_z();
                    f32 scale = btl::ui::g_DispScale;
                    x = scale * x;
                    y = scale * y;
                    z = scale * z;
                    std::string signal = GetSoundSignalName(unit, name);
                    snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
            break;
        case ZAKO2_STATE_LANDED:
            if (zakogun_work->count == ZAKOGUN_GROUP2_NUM) {
                zako.state = ZAKO2_STATE_ASIDE_WAIT;
                zako.timer = RandInt(59);
            }
            break;
        case ZAKO2_STATE_ASIDE_WAIT:
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.vel.set_x(-5.0f);
                zako.vel.set_y(3.0f);
                zako.state = ZAKO2_STATE_ASIDE_HOP;
                SetPose(zako, ZAKO_POSE_JUMP, 1, 1);
                zako.rot.y = 0.0f;
            }
            break;
        case ZAKO2_STATE_ASIDE_HOP:
            FallXY(zako);
            if (zako.pos.get_y() < 0.0f) {
                SetPose(zako, ZAKO_POSE_RUN, 10, 1);
                zako.pos.set_y(0.0f);
                zako.state = ZAKO2_STATE_ASIDE_RUN;
            }
            if (!zakogun_work->fallAsideSe) {
                snd::se::Play("", "SE_BTL_GDNN_Ceiling_FallAttack_Aside", snd::Fade(0.0f), 0.0f, 1.0f);
                zakogun_work->fallAsideSe = true;
            }
            break;
        case ZAKO2_STATE_ASIDE_RUN:
            for (f32 left = pouch::g_PouchData->fieldTimeStep; left > 0.0f;) {
                zako.pos.set_x(zako.pos.get_x() + zako.vel.get_x());
                left -= std::fmin(left, 1.0f);
            }
            if (zako.pos.get_x() <= -300.0f) {
                zako.pos = math::Vec3(300.0f, zako.home.get_y(), zako.home.get_z());
                zako.state = ZAKO2_STATE_RETURN;
                SetPose(zako, ZAKO_POSE_HANG, 4, 6);
            }
            break;
        case ZAKO2_STATE_RETURN: {
            f32 x = zako.pos.get_x() - 30.0f;
            zako.state = ZAKO2_STATE_RETURN_SWING;
            zako.rot.y = 0.0f;
            zako.timer = 8.0f;
            zako.timerMax = 8.0f;
            zako.start = zako.pos;
            zako.target.set_x(x);
            if (x < zako.home.get_x()) {
                zako.target.set_x(zako.home.get_x());
            }
            zako.target.set_y(zako.pos.get_y() - 2.0f);
            g_BattleWork->m_Camera->setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        }
            // fall through
        case ZAKO2_STATE_RETURN_SWING:
            MoveHop(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.pos.set_x(zako.target.get_x());
                zako.pos.set_y(zako.start.get_y());
                if (zako.target.get_x() <= zako.home.get_x()) {
                    zako.pos.set_x(zako.home.get_x());
                    zako.state = ZAKO2_STATE_HANG;
                } else {
                    zako.state = ZAKO2_STATE_RETURN;
                }
            }
            if (!zakogun_work->fallReturnSe) {
                snd::se::Play("", "SE_BTL_GDNN_Ceiling_FallAttack_Return", snd::Fade(0.0f), 0.0f, 1.0f);
                zakogun_work->fallReturnSe = true;
            }
            break;
        case ZAKO2_STATE_SHAKE:
            SetPose(zako, ZAKO_POSE_HANG_SHAKE, 3, 6);
            zako.state = ZAKO2_STATE_SHAKE_WAIT;
            zako.timer = 120.0f;
            // fall through
        case ZAKO2_STATE_SHAKE_WAIT:
            zako.pos.set_x(body->m_Position.get_x() - 250.0f + i * 20.0f);
            zako.pos.set_y(body->m_Position.get_y() - 35.0f);
            zako.pos.set_z(0.0f);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = ZAKO2_STATE_HANG;
                SetPose(zako, ZAKO_POSE_HANG, 4, 6);
            }
            break;
        case ZAKO_STATE_DEAD:
            zako.timer = RandInt(9);
            zako.state = ZAKO2_STATE_DEAD_WAIT;
            // fall through
        case ZAKO2_STATE_DEAD_WAIT:
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.state = ZAKO2_STATE_DEAD_DROP;
                zako.vel.set_y(0.0f);
            }
            break;
        case ZAKO2_STATE_DEAD_DROP:
            // As Fall, but the velocity changes before the height.
            for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f;) {
                f32 dt = std::fmin(step, 1.0f);
                f32 g = dt * -0.5f;
                zako.vel.set_y(zako.vel.get_y() + g);
                zako.pos.set_y(zako.pos.get_y() + zako.vel.get_y());
                step -= dt;
            }
            if (zako.pos.get_y() <= 0.0f) {
                zako.state = ZAKO2_STATE_DEAD_BOUNCE;
                zako.pos.set_y(0.0f);
                SetPose(zako, ZAKO_POSE_DAMAGE, 3, 3);
            }
            break;
        case ZAKO2_STATE_DEAD_BOUNCE:
            zako.start = zako.pos;
            zako.target.set_x(zako.start.get_x() + RandInt(99) - 50.0f);
            zako.target.set_y(0.0f);
            zako.target.set_z(zako.start.get_z() + RandInt(19) - 10.0f);
            zako.state = ZAKO2_STATE_DEAD_BOUNCE_JUMP;
            zako.timer = 20.0f;
            zako.timerMax = 20.0f;
            zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 200.0f) / 40.0f);
            // fall through
        case ZAKO2_STATE_DEAD_BOUNCE_JUMP:
            MoveJump(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = ZAKO2_STATE_DEAD_BOUNCE2;
            }
            break;
        case ZAKO2_STATE_DEAD_BOUNCE2:
            zako.start = zako.pos;
            zako.target.set_x(zako.start.get_x() + RandInt(49) - 25.0f);
            zako.target.set_y(0.0f);
            zako.target.set_z(zako.start.get_z() + RandInt(9) - 5.0f);
            zako.state = ZAKO2_STATE_DEAD_BOUNCE2_JUMP;
            zako.timer = 10.0f;
            zako.timerMax = 10.0f;
            zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 50.0f) / 20.0f);
            // fall through
        case ZAKO2_STATE_DEAD_BOUNCE2_JUMP:
            MoveJump(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = ZAKO2_STATE_DEAD_SPIN;
                zako.pos = math::Vec3(zako.target.get_x(), zako.pos.get_y(), zako.target.get_z());
                zako.rot.y = 0.0f;
                zako.timer = 48.0f;
            }
            break;
        case ZAKO2_STATE_DEAD_SPIN: {
            f32 spin = zako.timer > pouch::g_PouchData->fieldTimeStep ? pouch::g_PouchData->fieldTimeStep : zako.timer;
            zako.rot.y = zako.rot.y + spin * -15.0f;
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.rot.y = 0.0f;
                zako.state = ZAKO2_STATE_DEAD_FALL;
            }
            break;
        }
        case ZAKO2_STATE_DEAD_FALL:
            zako.rot.x += pouch::g_PouchData->fieldTimeStep * 3.0f;
            if (zako.rot.x >= 90.0f) {
                zako.state = ZAKO_STATE_GONE;
                zako.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            }
            break;
        case ZAKO_STATE_ESCAPE:
            zako.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            zako.state = ZAKO_STATE_GONE;
            break;
        }

        pose->mtx = math::Mtx43::Identity();
        math::Mtx43 rot;
        rot.SetRotateAxis('x', zako.rot.x);
        pose->mtx = rot * pose->mtx;
        rot.SetRotateAxis('y', zako.rot.y);
        pose->mtx = rot * pose->mtx;
        f32 oz;
        f32 oy;
        f32 ox;
        if (ox != static_cast<f32>(Same)) {
            ox = unit->m_DispOffset.get_x();
        }
        if (oy != static_cast<f32>(Same)) {
            oy = unit->m_DispOffset.get_y();
        }
        if (oz != static_cast<f32>(Same)) {
            oz = unit->m_DispOffset.get_z();
        }
        math::Vec3 offset(ox, oy, oz);
        // The members at the ceiling hang the higher the further they are from the middle, up to 5.
        f32 sway = 0.0f;
        if (zako.state < ZAKO_STATE_DEAD && zako.pos.get_y() > 50.0f) {
            sway = IntplValue(0.0f, 5.0f, math::MOVE_TYPE_DOUBLE_ACCEL, (s32)std::fabs(zako.pos.get_x()), 200, false);
        }
        f32 scale = btl::ui::g_DispScale;
        pose->pos.set_x(scale * (offset.get_x() + zako.pos.get_x()));
        pose->pos.set_y(scale * (sway + (offset.get_y() + zako.pos.get_y())));
        pose->pos.set_z(scale * (i * 0.25f + (offset.get_z() + zako.pos.get_z())));
        allInLine = (zako.state == ZAKO2_STATE_HANG) & allInLine;
    }
    if (allInLine) {
        zakogun_work->fallAsideSe = false;
        zakogun_work->fallReturnSe = false;
    }
}

/** The number of the formation's 25 members in `state`. */
static inline s32 CountGroup2State(s8 state) {
    s32 count = 0;
    for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++) {
        if (zakogun[i].state == state) {
            count++;
        }
    }
    return count;
}

/**
 * The formation's fall attack: every member swings to the target, drops on it and comes back; 2 once all 25
 * hang in their places again (the GameCube release's zakogun_attack2).
 */
s32 ZakogunAttack2(bool isFirstCall) {
    if (isFirstCall) {
        zakogun_work->count = 0;
        for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++) {
            zakogun[i].state = ZAKO2_STATE_ATTACK;
        }
    }
    return CountGroup2State(ZAKO2_STATE_HANG) == ZAKOGUN_GROUP2_NUM ? 2 : 0;
}

/** The formation's shaking attack: every member shakes for 120 frames; 2 once all 25 hang still again. */
s32 ZakogunAttack2Yusuri(bool isFirstCall) {
    if (isFirstCall) {
        for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++) {
            zakogun[i].state = ZAKO2_STATE_SHAKE;
        }
    }
    return CountGroup2State(ZAKO2_STATE_HANG) == ZAKOGUN_GROUP2_NUM ? 2 : 0;
}

/** Takes the formation away at once; 2 once all 25 have gone. */
s32 ZakogunEscape2(bool isFirstCall) {
    if (isFirstCall) {
        for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++) {
            zakogun[i].state = ZAKO_STATE_ESCAPE;
        }
    }
    return CountGroup2State(ZAKO_STATE_GONE) == ZAKOGUN_GROUP2_NUM ? 2 : 0;
}

/** The unit's events by index. */
data::BATTLEDATA gundan_zako_group2_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gundan_zako_group2("ENEMY_GUNDAN_ZAKO_GROUP2_BASIC_PARAM", UNITATTR_Ceil | UNITATTR_NoSpin,
                                          "ENEMY_GUNDAN_ZAKO_GROUP2_REGIST_STATUS", 1, "bossGundanZakoGroup2_parts",
                                          "bossGundanZakoGroup2_init_event", gundan_zako_group2_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
