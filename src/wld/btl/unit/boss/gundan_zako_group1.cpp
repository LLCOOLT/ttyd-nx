// The battle unit data file boss/gundan_zako_group1 (the X-Naut horde of chapter 5, the first formation): fixed
// data for the battle data module, the horde's work, and the tower of six members. After the GameCube game's
// unit_boss_gundan_zako_group1.c, which owns `zakogun` and `work` too.

#include <cstring>
#include <new>
#include <random>
#include <string>

#include "fake.h"
#include "math/interp.h"
#include "math/matrix.h"
#include "math/random.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/camera/constants.h"
#include "wld/btl/event.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/boss/boss.h"
#include "wld/btl/unit/boss/zakogun.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/nannpc/constants.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

ZakoGunWork* zakogun_work;
ZakoGun* zakogun;

/** The names of the models of the six members of the tower. */
static const char* const s_ZakoModelNames[6] = {"zako1", "zako2", "zako3", "zako4", "zako5", "zako6"};

void ZakogunExtInit() {
    StageWork* stage = g_BattleWork->m_StageWork;
    ZakoGunWork* work = static_cast<ZakoGunWork*>(g_BattleAllocator.Allocate(sizeof(ZakoGunWork), 0x20));
    zakogun_work = work;
    new (work) ZakoGunWork;
    zakogun_work->members = static_cast<ZakoGun*>(g_BattleAllocator.Allocate(ZAKOGUN_MAX * sizeof(ZakoGun), 0x20));
    memset(zakogun_work->members, 0, ZAKOGUN_MAX * sizeof(ZakoGun));
    zakogun = zakogun_work->members;
    zakogun_work->flag = ZAKOGUN_FORMATION_TOWER;

    // The iron frame hangs out of the way, and stays there.
    StageWork* stageWork = g_BattleWork->m_StageWork;
    StageObject* body = stageWork->m_Objects;
    while (body->m_Id == 0 || strcmp(body->m_FixData->m_Name, "if_body") != 0) {
        body++;
    }
    body->m_Position = math::Vec3(0.0f, 250.0f, 0.0f);
    stage->m_Flags |= STAGE_FLAG_IRON_FRAME_OFF | STAGE_FLAG_FRAME_FALLEN;

    // Kept (possibly original): the loop is unrolled.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 6; i++) {
        zakogun_work->models[i] = g_BattleWork->m_UnitModelManager->entry(s_ZakoModelNames[i], "c_zako_n");
        Model* model = zakogun_work->models[i].operator->();
        model->m_FootstepEnabled = true;
        if (!model->m_SoundActor.isValid()) {
            model->m_SoundActor = snd::g_Manager->GetActorHandle(model->m_Name, 0, -1);
        }
    }
}

/** Puts the member on its target. */
// FAKE: means `zako.pos = zako.target`. The original puts the vector together from its components, which the
// assignment operator does not do; the shuffle does.
static inline void LandOnTarget(ZakoGun& zako) {
    float32x4_t lanes = zako.target._v;
    float32x4_t xyz0 = vsetq_lane_f32(0.0f, lanes, 3);
    zako.pos._v = __builtin_shufflevector(xyz0, lanes, 0, 5, 6, 3);
}

/** A random number from 0 to `max`. */
static inline s32 RandInt(s32 max) {
    std::uniform_int_distribution<s32> dist(0, max);
    return dist(math::g_RandomEngine);
}

/** Moves a member up or down by its speed, and pulls it down by `gravity`. */
static inline void StepGravityY(ZakoGun& zako, f32 gravity) {
    for (f32 left = GetFieldTimeStep(); left > 0.0f;) {
        f32 dt = std::fmin(left, 1.0f);
        zako.pos.set_y(zako.pos.get_y() + zako.vel.get_y());
        zako.vel.set_y(zako.vel.get_y() + dt * gravity);
        left -= dt;
    }
}

/** A frame of a member's jump from where it started to its target. */
static inline void StepJumpMove(ZakoGun& zako, f32 gravity) {
    zako.pos.set_x(IntplValue(zako.start.get_x(), zako.target.get_x(), math::MOVE_TYPE_LINEAR,
                              (s32)(zako.timerMax - zako.timer), (s32)zako.timerMax, false));
    zako.pos.set_z(IntplValue(zako.start.get_z(), zako.target.get_z(), math::MOVE_TYPE_LINEAR,
                              (s32)(zako.timerMax - zako.timer), (s32)zako.timerMax, false));
    StepGravityY(zako, gravity);
}

/** Tips a member over by 15 degrees a frame, up to 45. */
static inline void StepTiltZ(ZakoGun& zako) {
    f32 timer = zako.timer;
    f32 dt = GetFieldTimeStep();
    dt = timer > dt ? dt : timer;
    f32 rz = dt * 15.0f + zako.rot.z;
    if (rz > 45.0f) {
        rz = 45.0f;
    }
    zako.rot.z = rz;
}

/**
 * The large crowd's frame of the first formation, and the call of the other two's: the six members run in, build
 * a tower (three, two and one), attack as one, fall over or run away, as their states say. Then each member's pose
 * and model are placed; the model is shown once it is loaded, the pose until then.
 */
void ZakogunExtMain() {
    switch (zakogun_work->flag) {
    case ZAKOGUN_FORMATION_TOWER: {
        BTLUNIT* unit = FindZakoGroup();
        fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
        for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++, pose++) {
            ZakoGun& zako = zakogun[i];
            pose->texId = zako.poseBase;
            if (i == 1 && zako.state >= ZAKO1_STATE_LIFT && zako.state < ZAKO_STATE_DEAD) {
                unit->m_Position.set_x(zako.pos.get_x());
            }
            switch (zako.state) {
            case ZAKO_STATE_INIT:
                zako.state = ZAKO1_STATE_WAIT;
                zako.timer = 0.0f;
                zako.rot.z = 0.0f;
                zako.rot.x = 0.0f;
                zako.rot.y = 0.0f;
                ZakogunSetPose(&zako, ZAKO_POSE_WAIT, 20, 2);
                break;
            case ZAKO1_STATE_WAIT:
                zako.timer -= GetFieldTimeStep();
                if (zako.timer <= 0.0f) {
                    zako.timer = 0.0f;
                    zako.state = ZAKO1_STATE_APPEAR;
                }
                break;
            case ZAKO1_STATE_APPEAR: {
                f32 x = RandInt(99) + 300.0f;
                zako.start.set_x(x);
                zako.start.set_y(0.0f);
                zako.pos.set_x(x);
                zako.pos.set_y(0.0f);
                f32 z = RandInt(99) - 50.0f;
                zako.rot.y = 0.0f;
                zako.state = ZAKO1_STATE_RETURN;
                zako.start.set_z(z);
                zako.pos.set_z(z);
            }
                // fall through
            case ZAKO1_STATE_RETURN: {
                math::Vec3 home = unit->m_HomePosition;
                f32 hx = home.get_x();
                f32 hz = home.get_z();
                switch (i) {
                case 0:
                    home.set_x(hx - 10.0f);
                    home.set_z(hz - 10.0f);
                    zako.target = home;
                    break;
                case 1:
                    zako.target = home;
                    break;
                case 2:
                    home.set_x(hx + 10.0f);
                    home.set_z(hz + 10.0f);
                    zako.target = home;
                    break;
                case 3:
                    home.set_x(hx + 45.0f);
                    home.set_z(hz - 5.0f);
                    zako.target = home;
                    break;
                case 4:
                    home.set_x(hx + 55.0f);
                    home.set_z(hz + 5.0f);
                    zako.target = home;
                    break;
                case 5:
                    home.set_x(hx + 75.0f);
                    zako.target = home;
                    break;
                }
                zako.state = ZAKO1_STATE_RUN_HOME;
                zako.timer = zako.timerMax = RandInt(39) + 40.0f;
                ZakogunSetPose(&zako, ZAKO_POSE_RUN, 10, 1);
                break;
            }
            case ZAKO1_STATE_RUN_HOME:
                zako.pos.set_x(IntplValue(zako.start.get_x(), zako.target.get_x(), math::MOVE_TYPE_LINEAR,
                                          (s32)(zako.timerMax - zako.timer), (s32)zako.timerMax, false));
                zako.pos.set_y(IntplValue(zako.start.get_y(), zako.target.get_y(), math::MOVE_TYPE_LINEAR,
                                          (s32)(zako.timerMax - zako.timer), (s32)zako.timerMax, false));
                zako.pos.set_z(IntplValue(zako.start.get_z(), zako.target.get_z(), math::MOVE_TYPE_LINEAR,
                                          (s32)(zako.timerMax - zako.timer), (s32)zako.timerMax, false));
                zako.timer -= GetFieldTimeStep();
                if (zako.timer < 0.0f) {
                    zako.timer = -1.0f;
                    zako.rot.y = 0.0f;
                    zako.pos = zako.target;
                    if (i >= 3) {
                        switch (i) {
                        case 3:
                        case 4:
                            if ((zakogun[0].state == ZAKO1_STATE_STAND) + (zakogun[1].state == ZAKO1_STATE_STAND) +
                                    (zakogun[2].state == ZAKO1_STATE_STAND) ==
                                3) {
                                zako.state = ZAKO1_STATE_CLIMB;
                            }
                            break;
                        case 5:
                            if ((zakogun[3].state == ZAKO1_STATE_STAND) + (zakogun[4].state == ZAKO1_STATE_STAND) ==
                                2) {
                                zako.state = ZAKO1_STATE_CLIMB;
                            }
                            break;
                        }
                    } else {
                        zako.state = ZAKO1_STATE_STAND;
                        zako.timer = 0.0f;
                        ZakogunSetPose(&zako, ZAKO_POSE_STAND, 1, 1);
                        if (i == 0) {
                            const char* name = "SE_BTL_GDNN_GymnasticFormation_LieDown";
                            f32 x = unit->m_HomePosition.get_x();
                            f32 y = unit->m_HomePosition.get_y();
                            f32 z = unit->m_HomePosition.get_z();
                            f32 scale = btl::ui::g_DispScale;
                            x = scale * x;
                            y = scale * y;
                            z = scale * z;
                            std::string signal = GetSoundSignalName(unit, name);
                            snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    }
                }
                break;
            case ZAKO1_STATE_CLIMB: {
                math::Vec3 home = unit->m_HomePosition;
                f32 hx = home.get_x();
                f32 hy = home.get_y();
                f32 hz = home.get_z();
                zako.start = zako.pos;
                if (i == 4) {
                    zako.target = math::Vec3(hx + 5.0f, hy + 10.0f, hz + 5.0f);
                } else if (i == 3) {
                    zako.target = math::Vec3(hx - 5.0f, hy + 10.0f, hz - 5.0f);
                    const char* name = "SE_BTL_GDNN_GymnasticFormation_Jump2";
                    f32 x = unit->m_HomePosition.get_x();
                    f32 y = unit->m_HomePosition.get_y();
                    f32 z = unit->m_HomePosition.get_z();
                    f32 scale = btl::ui::g_DispScale;
                    x = scale * x;
                    y = scale * y;
                    z = scale * z;
                    std::string signal = GetSoundSignalName(unit, name);
                    snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
                } else if (i == 5) {
                    home.set_y(hy + 20.0f);
                    zako.target = home;
                    const char* name = "SE_BTL_GDNN_GymnasticFormation_Jump1";
                    f32 x = unit->m_HomePosition.get_x();
                    f32 y = unit->m_HomePosition.get_y();
                    f32 z = unit->m_HomePosition.get_z();
                    f32 scale = btl::ui::g_DispScale;
                    x = scale * x;
                    y = scale * y;
                    z = scale * z;
                    std::string signal = GetSoundSignalName(unit, name);
                    snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
                }
                zako.state = ZAKO1_STATE_CLIMB_JUMP;
                zako.timer = 20.0f;
                zako.timerMax = 20.0f;
                zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 200.0f) / 40.0f);
                ZakogunSetPose(&zako, ZAKO_POSE_JUMP, 1, 1);
                break;
            }
            case ZAKO1_STATE_CLIMB_JUMP:
                StepJumpMove(zako, -0.5f);
                zako.timer -= GetFieldTimeStep();
                if (zako.timer < 0.0f) {
                    LandOnTarget(zako);
                    zako.state = ZAKO1_STATE_STAND;
                    zako.timer = 0.0f;
                    ZakogunSetPose(&zako, ZAKO_POSE_STAND, 1, 1);
                    if (i == 3) {
                        const char* name = "SE_BTL_GDNN_GymnasticFormation_RideOn2";
                        f32 x = unit->m_HomePosition.get_x();
                        f32 y = unit->m_HomePosition.get_y();
                        f32 z = unit->m_HomePosition.get_z();
                        f32 scale = btl::ui::g_DispScale;
                        x = scale * x;
                        y = scale * y;
                        z = scale * z;
                        std::string signal = GetSoundSignalName(unit, name);
                        snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
                    } else if (i == 5) {
                        const char* name = "SE_BTL_GDNN_GymnasticFormation_RideOn1";
                        f32 x = unit->m_HomePosition.get_x();
                        f32 y = unit->m_HomePosition.get_y();
                        f32 z = unit->m_HomePosition.get_z();
                        f32 scale = btl::ui::g_DispScale;
                        x = scale * x;
                        y = scale * y;
                        z = scale * z;
                        std::string signal = GetSoundSignalName(unit, name);
                        snd::se::PlayPos(name, signal.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                break;
            case ZAKO1_STATE_STAND: {
                if (unit == nullptr) {
                    break;
                }
                f32 x;
                f32 y;
                f32 z;
                if (unit->m_UnitFlags & UNITFLAG_DekaBounding) {
                    x = unit->m_Position.get_x();
                    y = unit->m_Position.get_y();
                    z = unit->m_Position.get_z();
                    ZakogunSetPose(&zako, ZAKO_POSE_DAMAGE, 3, 3);
                } else {
                    x = unit->m_HomePosition.get_x();
                    y = unit->m_HomePosition.get_y();
                    z = unit->m_HomePosition.get_z();
                    ZakogunSetPose(&zako, ZAKO_POSE_STAND, 1, 1);
                }
                zako.timer += GetFieldTimeStep();
                f32 t = zakogun[0].timer;
                if (t >= 30.0f) {
                    t -= 30.0f;
                }
                zako.timer = t;
                switch (i) {
                case 0:
                    zako.pos = zako.home = math::Vec3(x - 10.0f, y, z - 10.0f);
                    break;
                case 1:
                    zako.pos = zako.home = math::Vec3(x, y, z);
                    break;
                case 2:
                    zako.pos = zako.home = math::Vec3(x + 10.0f, y, z + 10.0f);
                    break;
                case 3:
                    {
                        f32 by = y + 10.0f;
                        zako.home = math::Vec3(x - 5.0f, by, z - 5.0f);
                        zako.pos = zako.home;
                        if (t < 10.0f) {
                            by += t * -0.1f;
                        } else if (t < 20.0f) {
                            by += -1.0f;
                        } else {
                            by += -1.0f;
                            by += (t - 20.0f) * 0.1f;
                        }
                        zako.home = math::Vec3(x - 5.0f, by, z - 5.0f);
                    }
                    zako.pos = zako.home;
                    break;
                case 4:
                    {
                        f32 by = y + 10.0f;
                        zako.home = math::Vec3(x + 5.0f, by, z + 5.0f);
                        zako.pos = zako.home;
                        if (t < 10.0f) {
                            by += t * -0.1f;
                        } else if (t < 20.0f) {
                            by += -1.0f;
                        } else {
                            by += -1.0f;
                            by += (t - 20.0f) * 0.1f;
                        }
                        zako.home = math::Vec3(x + 5.0f, by, z + 5.0f);
                    }
                    zako.pos = zako.home;
                    break;
                case 5: {
                    f32 oy = y + 20.0f;
                    zako.home = math::Vec3(x, oy, z);
                    zako.pos = zako.home;
                    if (t < 15.0f) {
                        oy += t * -0.15f;
                    } else {
                        oy += -2.25f;
                        oy += (t - 15.0f) * 0.15f;
                    }
                    zako.home = math::Vec3(x, oy, z);
                    zako.pos = zako.home;
                    break;
                }
                }
                break;
            }
            case ZAKO1_STATE_ATTACK:
                if (i < 3) {
                    ZakogunSetPose(&zako, ZAKO_POSE_LIFT, 1, 1);
                    if (i == 0) {
                        const char* name = "SE_BTL_GDNN_GymnasticFormation_LiftUp";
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
                zako.state = ZAKO1_STATE_LIFT;
                zako.timer = 5.0f;
                // fall through
            case ZAKO1_STATE_LIFT: {
                if (i >= 3) {
                    f32 timer = zako.timer;
                    f32 dt = GetFieldTimeStep();
                    dt = timer > dt ? dt : timer;
                    zako.pos.set_y(dt * 3.0f + zako.pos.get_y());
                }
                zako.timer -= GetFieldTimeStep();
                if (zako.timer < 0.0f) {
                    zako.state = ZAKO1_STATE_LIFTED;
                    zako.timer = 30.0f;
                }
                break;
            }
            case ZAKO1_STATE_LIFTED: {
                zako.timer -= GetFieldTimeStep();
                if (i < 3) {
                    if (zako.timer + GetFieldTimeStep() > 15.0f && zako.timer <= 15.0f) {
                        ZakogunSetPose(&zako, ZAKO_POSE_RUN, 10, 1);
                    }
                }
                if (zako.timer <= 0.0f) {
                    zako.state = ZAKO1_STATE_CHARGE;
                }
                break;
            }
            case ZAKO1_STATE_CHARGE: {
                f32 targetX = g_BattleWork->m_Units[static_cast<u32>(zakogun_work->targetId)]->m_Position.get_x();
                zako.state = ZAKO1_STATE_CHARGE_RUN;
                zako.timer = 40.0f;
                zako.timerMax = 40.0f;
                math::Vec3 target = zako.pos;
                target.set_x(targetX + 100.0f);
                zako.start = zako.pos;
                zako.target = target;
            }
                // fall through
            case ZAKO1_STATE_CHARGE_RUN:
                zako.pos.set_x(IntplValue(zako.start.get_x(), zako.target.get_x(), math::MOVE_TYPE_LINEAR,
                                          (s32)(zako.timerMax - zako.timer), (s32)zako.timerMax, false));
                zako.timer -= GetFieldTimeStep();
                if (zako.timer < 0.0f) {
                    zako.pos.set_x(zako.target.get_x());
                    zako.state = ZAKO1_STATE_LEAP;
                    zako.timer = 0.0f;
                }
                break;
            case ZAKO1_STATE_LEAP: {
                static const f32 s_AttackOffsets[6] = {-20.0f, -10.0f, 0.0f, 10.0f, 20.0f, 30.0f};
                f32 targetX = g_BattleWork->m_Units[static_cast<u32>(zakogun_work->targetId)]->m_Position.get_x();
                zako.start = zako.pos;
                // FAKE: means `Vec3(targetX - s_AttackOffsets[i], 0.0f, zako.start.get_z())`; see LandOnTarget.
                float32x4_t x000 = {targetX - s_AttackOffsets[i], 0.0f, 0.0f, 0.0f};
                zako.target._v = __builtin_shufflevector(x000, zako.start._v, 0, 1, 6, 3);
                zako.state = ZAKO1_STATE_LEAP_JUMP;
                zako.timer = 40.0f;
                zako.timerMax = 40.0f;
                zako.vel.set_y(((zako.target.get_y() - zako.start.get_y()) * 2.0f + 320.0f) / 80.0f);
                ZakogunSetPose(&zako, ZAKO_POSE_ATTACK, 1, 1);
                if (i == 0) {
                    const char* name = "SE_BTL_GDNN_GymnasticFormation_JumpAttack";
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
                break;
            }
            case ZAKO1_STATE_LEAP_JUMP:
                StepJumpMove(zako, -0.2f);
                zako.timer -= GetFieldTimeStep();
                if (zako.timer <= 10.0f) {
                    zako.state = ZAKO1_STATE_LEAP_HIT;
                    if (i == 0) {
                        if (unit->m_UnitWork[0].m_Type == UNITWORK_INT) {
                            unit->m_UnitWork[0].m_Value.i += 1;
                        } else if (unit->m_UnitWork[0].m_Type == UNITWORK_FLOAT) {
                            unit->m_UnitWork[0].m_Value.f += 1.0f;
                        }
                        ZakogunSetPose(&zako, ZAKO_POSE_WAIT, 20, 2);
                    }
                }
                break;
            case ZAKO1_STATE_LEAP_HIT:
                StepJumpMove(zako, -0.2f);
                zako.timer -= GetFieldTimeStep();
                if (zako.timer < 0.0f) {
                    LandOnTarget(zako);
                    zako.state = ZAKO1_STATE_LANDED;
                    zako.timer = 30.0f;
                    ZakogunSetPose(&zako, ZAKO_POSE_STAND, 1, 1);
                    if (i == 0) {
                        const char* name = "SE_BTL_GDNN_GymnasticFormation_Landing";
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
            case ZAKO1_STATE_LANDED:
                zako.timer -= GetFieldTimeStep();
                if (zako.timer <= 0.0f) {
                    zako.state = ZAKO1_STATE_ATTACK_END;
                    ZakogunSetPose(&zako, ZAKO_POSE_RUN, 10, 1);
                }
                break;
            case ZAKO1_STATE_ATTACK_END:
                zako.state = ZAKO1_STATE_RETURN;
                zako.start = zako.pos;
                unit->m_Position = unit->m_HomePosition;
                g_BattleWork->m_Camera->setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
                break;
            case ZAKO_STATE_DEAD:
                zako.state = ZAKO1_STATE_DEAD_TIP_LOWER;
                zako.rot.z = 0.0f;
                zako.timer = 6.0f;
                // fall through
            case ZAKO1_STATE_DEAD_TIP_LOWER: {
                f32 timer = zako.timer;
                if (i < 3) {
                    f32 dt = GetFieldTimeStep();
                    dt = timer > dt ? dt : timer;
                    f32 rz = dt * 15.0f + zako.rot.z;
                    if (rz > 45.0f) {
                        rz = 45.0f;
                    }
                    zako.rot.z = rz;
                }
                zako.timer -= GetFieldTimeStep();
                if (zako.timer <= 0.0f) {
                    zako.state = ZAKO1_STATE_DEAD_TIP_MIDDLE;
                    zako.timer = 10.0f;
                    zako.vel.set_y(0.0f);
                    if (i < 3) {
                        zako.rot.z = 45.0f;
                    }
                }
                break;
            }
            case ZAKO1_STATE_DEAD_TIP_MIDDLE:
                if (i == 3 || i == 4) {
                    StepTiltZ(zako);
                    StepGravityY(zako, -0.5f);
                    if (zako.pos.get_y() < 0.0f) {
                        zako.pos.set_y(0.0f);
                    }
                }
                zako.timer -= GetFieldTimeStep();
                if (zako.timer <= 0.0f) {
                    zako.state = ZAKO1_STATE_DEAD_TIP_TOP;
                    zako.timer = 20.0f;
                    zako.vel.set_y(0.0f);
                    if (i == 3 || i == 4) {
                        zako.rot.z = 45.0f;
                        zako.pos.set_y(0.0f);
                    }
                }
                break;
            case ZAKO1_STATE_DEAD_TIP_TOP:
                if (i == 5) {
                    StepTiltZ(zako);
                    StepGravityY(zako, -0.5f);
                    if (zako.pos.get_y() < 0.0f) {
                        zako.pos.set_y(0.0f);
                    }
                }
                zako.timer -= GetFieldTimeStep();
                if (zako.timer <= 0.0f) {
                    zako.state = ZAKO1_STATE_DEAD_SPIN;
                    zako.rot.y = 0.0f;
                    zako.timer = 48.0f;
                    if (i == 5) {
                        zako.pos.set_y(0.0f);
                        zako.rot.z = 45.0f;
                    }
                }
                break;
            case ZAKO1_STATE_DEAD_SPIN:
                if (zako.timer <= 48.0f) {
                    f32 dt = GetFieldTimeStep();
                    dt = zako.timer > dt ? dt : zako.timer;
                    zako.rot.y = dt * -15.0f + zako.rot.y;
                }
                zako.timer -= GetFieldTimeStep();
                if (zako.timer <= 0.0f) {
                    zako.rot.y = 0.0f;
                    zako.state = ZAKO1_STATE_DEAD_FALL;
                }
                break;
            case ZAKO1_STATE_DEAD_FALL:
                zako.rot.x += GetFieldTimeStep() * 3.0f;
                if (zako.rot.x >= 90.0f) {
                    zako.state = ZAKO_STATE_GONE;
                    zako.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
                }
                break;
            case ZAKO_STATE_ESCAPE:
                zako.pos.set_x(GetFieldTimeStep() * 5.0f + zako.pos.get_x());
                if (zako.pos.get_x() >= 300.0f) {
                    ZakogunSetPose(&zako, ZAKO_POSE_WAIT, 20, 2);
                    zako.state = ZAKO_STATE_GONE;
                }
                break;
            case ZAKO1_STATE_HOLD:
            case ZAKO1_STATE_HOLD_SHAKE: {
                math::Vec3 base = unit->m_Position;
                f32 shake = 0.0f;
                if (zako.state == ZAKO1_STATE_HOLD_SHAKE) {
                    zako.timer += GetFieldTimeStep();
                    zako.timer = zakogun[0].timer;
                    shake = ((s32)zako.timer & 2) ? -1.0f : 1.0f;
                }
                f32 x = base.get_x();
                f32 y = base.get_y();
                // FAKE: hides y from the optimiser, so that the cases below share their code as in the original.
                FAKE_VALUE_FP(y);
                f32 z = base.get_z();
                switch (i) {
                case 0:
                    zako.pos = zako.home = math::Vec3(x - 10.0f + shake, y, z - 10.0f);
                    break;
                case 1:
                    // FAKE: means `math::Vec3(x + shake, y, z)`; see LandOnTarget.
                    zako.pos._v = zako.home._v = __builtin_shufflevector(
                        vsetq_lane_f32(x + shake, vdupq_n_f32(0.0f), 0), base._v, 0, 5, 6, 3);
                    break;
                case 2:
                    zako.pos = zako.home = math::Vec3(x + 10.0f + shake, y, z + 10.0f);
                    break;
                case 3:
                    zako.pos = zako.home = math::Vec3(x - 5.0f + shake, y + 20.0f, z - 5.0f);
                    break;
                case 4:
                    zako.pos = zako.home = math::Vec3(x + 5.0f + shake, y + 20.0f, z + 5.0f);
                    break;
                case 5:
                    zako.pos = zako.home = math::Vec3(x + shake, y + 40.0f, z);
                    break;
                }
                break;
            }
            }

            pose->mtx = math::Mtx43::Identity();
            math::Mtx43 rot;
            rot.SetRotateAxis('x', zako.rot.x);
            pose->mtx = rot * pose->mtx;
            rot.SetRotateAxis('y', zako.rot.y);
            pose->mtx = rot * pose->mtx;
            rot.SetRotateAxis('z', zako.rot.z);
            pose->mtx = rot * pose->mtx;

            f32 ox;
            f32 oy;
            f32 oz;
            if (unit != nullptr) {
                if (ox != static_cast<f32>(Same)) {
                    ox = unit->m_DispOffset.get_x();
                }
                if (oy != static_cast<f32>(Same)) {
                    oy = unit->m_DispOffset.get_y();
                }
                if (oz != static_cast<f32>(Same)) {
                    oz = unit->m_DispOffset.get_z();
                }
            } else {
                ox = 0.0f;
                oy = 0.0f;
                oz = 0.0f;
            }
            math::Vec3 offset(ox, oy, oz);
            f32 px = offset.get_x() + zako.pos.get_x();
            f32 py = offset.get_y() + zako.pos.get_y();
            f32 scale = btl::ui::g_DispScale;
            f32 pz = offset.get_z() + zako.pos.get_z();
            math::Vec3 dispPos(scale * px, scale * py, scale * (i * 0.25f + pz));
            pose->pos = dispPos;

            Model* model = zakogun_work->models[i].get();
            if (model != nullptr && model->m_StateReady) {
                model->show();
                model->m_Position = dispPos;
                model->m_Rot = math::Vec3(zako.rot.x, 0.0f, zako.rot.z);
                model->m_Dir = 270.0f - zako.rot.y;
                if (zako.posePrev != zako.poseBase) {
                    const char* anime = nullptr;
                    if (zako.poseBase < ZAKO_POSE_LIFT) {
                        anime = "N_WaitA1";
                    } else if (zako.poseBase == ZAKO_POSE_LIFT) {
                        anime = "N_StopB1";
                    } else if (zako.poseBase == ZAKO_POSE_STAND) {
                        anime = "N_StopC1";
                    } else if (zako.poseBase < ZAKO_POSE_ATTACK) {
                        anime = "N_RunA1";
                    } else if (zako.poseBase == ZAKO_POSE_ATTACK) {
                        anime = "N_AttackC1";
                    } else if (zako.poseBase < ZAKO_POSE_JUMP) {
                        anime = "N_DamageA1";
                    } else if (zako.poseBase == ZAKO_POSE_JUMP) {
                        anime = "N_JumpA1";
                    }
                    if (anime != nullptr) {
                        model->changeAnime(anime, 0, 0.0f, false, false);
                        zako.posePrev = zako.poseBase;
                    }
                }
                pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            }
        }
        break;
    }
    case ZAKOGUN_FORMATION_CEILING:
        ZakogunExtMain2();
        break;
    case ZAKOGUN_FORMATION_CROWD:
        ZakogunExtMain3();
        break;
    }
}

void ZakogunDamagePoseCancel(bool isFirstCall) {
    if (!isFirstCall || zakogun == nullptr) {
        return;
    }
    for (s32 i = 0; i < ZAKOGUN_MAX; i++) {
        if (zakogun == nullptr) {
            continue;
        }
        ZakoGun* zako = &zakogun[i];
        switch (zakogun_work->flag) {
        case ZAKOGUN_FORMATION_TOWER:
            ZakogunSetPose(zako, ZAKO_POSE_STAND, 1, 1);
            break;
        case ZAKOGUN_FORMATION_CEILING:
            ZakogunSetPose(zako, ZAKO_POSE_HANG, 4, 6);
            break;
        case ZAKOGUN_FORMATION_CROWD:
            ZakogunSetPose(zako, ZAKO_POSE_WAIT, 20, 2);
            break;
        }
    }
}

/** The first unit of one of the three formations, or null. */
BTLUNIT* FindZakoGroup() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr &&
            (unit->m_KindBase == "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP1" ||
             unit->m_KindBase == "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP2" ||
             unit->m_KindBase == "UNITKIND_ENEMY_GUNDAN_ZAKO_GROUP3")) {
            return unit;
        }
    }
    return nullptr;
}

/** Starts the first formation: selects it and sets up its six members. */
void ZakogunExtInit1() {
    fld::nannpc::MassNpc* poses = fld::nannpc::GetMassWork().table.get();
    zakogun_work->flag = ZAKOGUN_FORMATION_TOWER;
    for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++) {
        ZakogunExtInitCommon(&poses[i], i);
    }
}

void ZakogunExtInitCommon(fld::nannpc::MassNpc* pose, s32 i) {
    pose->flags = fld::nannpc::EXTPOSE_FLAG_DispOn | fld::nannpc::EXTPOSE_FLAG_DirectMtx;
    pose->mtx = math::Mtx43::Identity();
    pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
    pose->dir = 90.0f;
    zakogun[i].reserved = 0;
    zakogun[i].state = ZAKO_STATE_INIT;
    zakogun[i].timer = 0.0f;
    zakogun[i].pos = math::Vec3(0.0f, -1000.0f, 0.0f);
    zakogun[i].home = math::Vec3(0.0f, 0.0f, 0.0f);
    zakogun[i].rot.y = 0.0f;
    zakogun[i].posePrev = -1;
    zakogun[i].poseBase = 0;
}

/** Makes the six members flee. Returns 2 once all have gone, 0 before. */
s32 ZakogunEscape1(bool isFirstCall) {
    if (isFirstCall) {
        for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++) {
            ZakoGun* zako = &zakogun[i];
            zako->state = ZAKO_STATE_ESCAPE;
            ZakogunSetPose(zako, ZAKO_POSE_RUN, 10, 1);
        }
    }
    s32 gone = 0;
    for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++) {
        if (zakogun[i].state == ZAKO_STATE_GONE) {
            gone++;
        }
    }
    return gone == ZAKOGUN_GROUP1_NUM ? 2 : 0;
}

/** Lets the members that are not defeated hold still where the unit is; with `arg` 1 they shake as well. */
void ZakogunStartSukima(s32 arg) {
    for (s32 i = 0; i < ZAKOGUN_GROUP1_NUM; i++) {
        ZakoGun* zako = &zakogun[i];
        if (zako->state >= ZAKO_STATE_DEAD && zako->state < ZAKO_STATE_ESCAPE) {
        } else {
            if (arg == 1) {
                zako->state = ZAKO1_STATE_HOLD_SHAKE;
                zako->timer = 0.0f;
            } else {
                zako->state = ZAKO1_STATE_HOLD;
            }
        }
    }
}

/** The unit's events by index. */
data::BATTLEDATA gundan_zako_group1_data_table[] = {
    {BATTLEDATAINDEX_DMG_KAITEN_HAMMER, "damage_event_kaiten_hammer"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gundan_zako_group1("ENEMY_GUNDAN_ZAKO_GROUP1_BASIC_PARAM", UNITATTR_NoSpin,
                                          "ENEMY_GUNDAN_ZAKO_GROUP1_REGIST_STATUS", 1, "bossGundanZakoGroup1_parts",
                                          "bossGundanZakoGroup1_init_event", gundan_zako_group1_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
