// The battle unit data file boss/gundan_zako_group2: fixed data for the battle data module, and
// the second formation of the X-Naut horde with the ceiling it hangs from.

#include <cmath>
#include "fake.h"
#include <cstring>
#include <random>
#include <string>

#include "math/matrix.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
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
    body->m_Position.set_y(IntplValue(zakogun_work->start.get_y(), zakogun_work->end.get_y(), 4,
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
    zakogun_work->flag = 1;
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

/** The same without the depth (z keeps its place and the velocity its z). */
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
 * The position on `zako`'s timed hop from start to target, the height twice as fast (the timer is
 * read again for each call).
 */
static inline void MoveHop(ZakoGun& zako) {
    zako.pos.set_x(IntplValue(zako.start.get_x(), zako.target.get_x(), 4, (s32)(zako.timerMax - zako.timer),
                              (s32)zako.timerMax, false));
    zako.pos.set_y(IntplValue(zako.start.get_y(), zako.target.get_y(), 4, (s32)(zako.timerMax - zako.timer) * 2,
                              (s32)zako.timerMax, false));
}

/**
 * The position on `zako`'s timed jump from start to target: along the ground on a line, the
 * height under gravity.
 */
static inline void MoveJump(ZakoGun& zako) {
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

/**
 * The large crowd's frame of the second formation (the GameCube release's zakogun_ext_main2): each of the 25
 * members through its state, and its pose placed under the ceiling. The timers count in frames of the field
 * clock's step (PouchData::fieldTimeStep).
 */
void ZakogunExtMain2() {
    BTLUNIT* unit = FindZakoGroup();
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    if (unit == nullptr) {
        return;
    }
    StageObject* body = FindStageObject("if_body");
    u8 allInLine = 1; // 1 while every member seen so far stands in line (state 10)
    for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++, pose++) {
        ZakoGun& zako = zakogun[i];
        pose->texId = zako.poseBase;
        switch (zako.state) {
        case 0:
            zako.state = 5;
            zako.rot.z = 0.0f;
            zako.rot.y = 0.0f;
            zako.rot.x = 0.0f;
            SetPose(zako, 0x25, 4, 6);
            break;
        case 5: {
            f32 x = body->m_Position.get_x() - 250.0f + i * 20.0f;
            zako.home.set_x(x);
            zako.pos.set_x(x);
            f32 y = body->m_Position.get_y() - 35.0f;
            zako.home.set_y(y);
            zako.pos.set_y(y);
            zako.home.set_z(0.0f);
            zako.pos.set_z(zakogun[i].home.get_z());
            zako.state = 10;
            break;
        }
        case 10: {
            f32 x = body->m_Position.get_x() + unit->m_Position.get_x() - 250.0f + i * 20.0f;
            zako.home.set_x(x);
            zako.pos.set_x(x);
            f32 y = body->m_Position.get_y() - 35.0f;
            zako.home.set_y(y);
            zako.pos.set_y(y);
            s32 div = 6;
            s32 num = 4;
            s32 base = 0x25;
            // Squeezed under the lowered ceiling: the crouching texture.
            if (unit->m_UnitFlags & UNITFLAG_DekaBounding) {
                bool under = y < unit->m_Position.get_y();
                base = under ? 0x2d : base;
                num = under ? 3 : num;
                div = under ? 2 : div;
            }
            // Looked up again: the depth is copied from the home position read back through it.
            ZakoGun& self = zakogun[i];
            zako.poseBase = base;
            zako.home.set_z(-10.0f);
            zako.poseNum = num;
            zako.poseDiv = div;
            zako.poseCount = 0;
            zako.pos.set_z(self.home.get_z());
            break;
        }
        case 20: {
            f32 targetX = g_BattleWork->m_Units[static_cast<u32>(zakogun_work->targetId)]->m_Position.get_x();
            zako.start = zako.pos;
            f32 x = zako.pos.get_x();
            if (x >= targetX) {
                zako.target.set_x(x - 30.0f);
                zako.rot.y = 0.0f;
            } else {
                zako.target.set_x(x + 15.0f);
            }
            zako.state = 25;
            zako.timer = 8.0f;
            zako.timerMax = 8.0f;
            zako.target.set_y(zako.pos.get_y() - 2.0f);
        }
            // fallthrough
        case 25:
            MoveHop(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.pos.set_x(zako.target.get_x());
                zako.pos.set_y(zako.start.get_y());
                f32 targetX = g_BattleWork->m_Units[static_cast<u32>(zakogun_work->targetId)]->m_Position.get_x();
                if (std::fabs(zako.pos.get_x() - targetX) <= 20.0f) {
                    zako.state = 30;
                } else {
                    FAKE_BARRIER(); // FAKE: keeps the branch; without it the two states become a select
                    zako.state = 20;
                }
            }
            break;
        case 30: {
            f32 targetY = g_BattleWork->m_Units[static_cast<u32>(zakogun_work->targetId)]->m_Position.get_y();
            zako.vel = math::Vec3(RandInt(0x7fff) / 32767.0f - 0.5f, 0.0f, 1.5f);
            s32 count = zakogun_work->count;
            zako.state = 35;
            SetPose(zako, 0x2c, 1, 1);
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
            // fallthrough
        case 35:
            Fall(zako);
            if (zako.pos.get_y() < zako.target.get_y()) {
                zako.pos.set_y(zako.target.get_y());
                zako.state = 40;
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
        case 40:
            if (zakogun_work->count == ZAKOGUN_GROUP2_NUM) {
                zako.state = 45;
                zako.timer = RandInt(59);
            }
            break;
        case 45:
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.vel.set_x(-5.0f);
                zako.vel.set_y(3.0f);
                zako.state = 48;
                SetPose(zako, 0x24, 1, 1);
                zako.rot.y = 0.0f;
            }
            break;
        case 48:
            FallXY(zako);
            if (zako.pos.get_y() < 0.0f) {
                SetPose(zako, 0x16, 10, 1);
                zako.pos.set_y(0.0f);
                zako.state = 49;
            }
            if (!zakogun_work->fallAsideSe) {
                snd::se::Play("", "SE_BTL_GDNN_Ceiling_FallAttack_Aside", snd::Fade(0.0f), 0.0f, 1.0f);
                zakogun_work->fallAsideSe = true;
            }
            break;
        case 49:
            for (f32 left = pouch::g_PouchData->fieldTimeStep; left > 0.0f;) {
                zako.pos.set_x(zako.pos.get_x() + zako.vel.get_x());
                left -= std::fmin(left, 1.0f);
            }
            if (zako.pos.get_x() <= -300.0f) {
                zako.pos = math::Vec3(300.0f, zako.home.get_y(), zako.home.get_z());
                zako.state = 50;
                SetPose(zako, 0x25, 4, 6);
            }
            break;
        case 50: {
            f32 x = zako.pos.get_x() - 30.0f;
            zako.state = 55;
            zako.rot.y = 0.0f;
            zako.timer = 8.0f;
            zako.timerMax = 8.0f;
            zako.start = zako.pos;
            zako.target.set_x(x);
            if (x < zako.home.get_x()) {
                zako.target.set_x(zako.home.get_x());
            }
            zako.target.set_y(zako.pos.get_y() - 2.0f);
            g_BattleWork->m_Camera->setMode(0, 0);
        }
            // fallthrough
        case 55:
            MoveHop(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.pos.set_x(zako.target.get_x());
                zako.pos.set_y(zako.start.get_y());
                if (zako.target.get_x() <= zako.home.get_x()) {
                    zako.pos.set_x(zako.home.get_x());
                    zako.state = 10;
                } else {
                    zako.state = 50;
                }
            }
            if (!zakogun_work->fallReturnSe) {
                snd::se::Play("", "SE_BTL_GDNN_Ceiling_FallAttack_Return", snd::Fade(0.0f), 0.0f, 1.0f);
                zakogun_work->fallReturnSe = true;
            }
            break;
        case 60:
            SetPose(zako, 0x29, 3, 6);
            zako.state = 65;
            zako.timer = 120.0f;
            // fallthrough
        case 65:
            zako.pos.set_x(body->m_Position.get_x() - 250.0f + i * 20.0f);
            zako.pos.set_y(body->m_Position.get_y() - 35.0f);
            zako.pos.set_z(0.0f);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = 10;
                SetPose(zako, 0x25, 4, 6);
            }
            break;
        case 80:
            zako.timer = RandInt(9);
            zako.state = 82;
            // fallthrough
        case 82:
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.state = 83;
                zako.vel.set_y(0.0f);
            }
            break;
        case 83:
            // The velocity first here: the height takes the new one.
            for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f;) {
                f32 dt = std::fmin(step, 1.0f);
                f32 g = dt * -0.5f;
                zako.vel.set_y(zako.vel.get_y() + g);
                zako.pos.set_y(zako.pos.get_y() + zako.vel.get_y());
                step -= dt;
            }
            if (zako.pos.get_y() <= 0.0f) {
                zako.state = 84;
                zako.pos.set_y(0.0f);
                SetPose(zako, 0x21, 3, 3);
            }
            break;
        case 84:
            zako.start = zako.pos;
            zako.target.set_x(zako.start.get_x() + RandInt(99) - 50.0f);
            zako.target.set_y(0.0f);
            zako.target.set_z(zako.start.get_z() + RandInt(19) - 10.0f);
            zako.state = 85;
            zako.timer = 20.0f;
            zako.timerMax = 20.0f;
            zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 200.0f) / 40.0f);
            // fallthrough
        case 85:
            MoveJump(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = 86;
            }
            break;
        case 86:
            zako.start = zako.pos;
            zako.target.set_x(zako.start.get_x() + RandInt(49) - 25.0f);
            zako.target.set_y(0.0f);
            zako.target.set_z(zako.start.get_z() + RandInt(9) - 5.0f);
            zako.state = 87;
            zako.timer = 10.0f;
            zako.timerMax = 10.0f;
            zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 50.0f) / 20.0f);
            // fallthrough
        case 87:
            MoveJump(zako);
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer < 0.0f) {
                zako.state = 88;
                zako.pos = math::Vec3(zako.target.get_x(), zako.pos.get_y(), zako.target.get_z());
                zako.rot.y = 0.0f;
                zako.timer = 48.0f;
            }
            break;
        case 88: {
            f32 spin = zako.timer > pouch::g_PouchData->fieldTimeStep ? pouch::g_PouchData->fieldTimeStep : zako.timer;
            zako.rot.y = zako.rot.y + spin * -15.0f;
            zako.timer -= pouch::g_PouchData->fieldTimeStep;
            if (zako.timer <= 0.0f) {
                zako.rot.y = 0.0f;
                zako.state = 89;
            }
            break;
        }
        case 89:
            zako.rot.x += pouch::g_PouchData->fieldTimeStep * 3.0f;
            if (zako.rot.x >= 90.0f) {
                zako.state = -1;
                zako.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            }
            break;
        case 90:
            zako.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            zako.state = -1;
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
        // Members standing high sway with their distance from the middle.
        f32 sway = 0.0f;
        if (zako.state < 80 && zako.pos.get_y() > 50.0f) {
            sway = IntplValue(0.0f, 5.0f, 2, (s32)std::fabs(zako.pos.get_x()), 200, false);
        }
        f32 scale = btl::ui::g_DispScale;
        pose->pos.set_x(scale * (offset.get_x() + zako.pos.get_x()));
        pose->pos.set_y(scale * (sway + (offset.get_y() + zako.pos.get_y())));
        pose->pos.set_z(scale * (i * 0.25f + (offset.get_z() + zako.pos.get_z())));
        allInLine = (zako.state == 10) & allInLine;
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
 * The formation's fall attack: every member to state 20 at the first call; 2 once all 25 are back at state 10
 * (the GameCube release's zakogun_attack2).
 */
s32 ZakogunAttack2(bool isFirstCall) {
    if (isFirstCall) {
        zakogun_work->count = 0;
        for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++) {
            zakogun[i].state = 20;
        }
    }
    return CountGroup2State(10) == ZAKOGUN_GROUP2_NUM ? 2 : 0;
}

/** The formation's shaking attack: every member to state 60; 2 once all 25 are back at state 10. */
s32 ZakogunAttack2Yusuri(bool isFirstCall) {
    if (isFirstCall) {
        for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++) {
            zakogun[i].state = 60;
        }
    }
    return CountGroup2State(10) == ZAKOGUN_GROUP2_NUM ? 2 : 0;
}

/** Sends the formation running (state 90); 2 once all 25 have left (state -1). */
s32 ZakogunEscape2(bool isFirstCall) {
    if (isFirstCall) {
        for (s32 i = 0; i < ZAKOGUN_GROUP2_NUM; i++) {
            zakogun[i].state = 90;
        }
    }
    return CountGroup2State(-1) == ZAKOGUN_GROUP2_NUM ? 2 : 0;
}

/** The unit's events by index. */
data::BATTLEDATA gundan_zako_group2_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gundan_zako_group2("ENEMY_GUNDAN_ZAKO_GROUP2_BASIC_PARAM", 0x200002,
                                          "ENEMY_GUNDAN_ZAKO_GROUP2_REGIST_STATUS", 1, "bossGundanZakoGroup2_parts",
                                          "bossGundanZakoGroup2_init_event", gundan_zako_group2_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
