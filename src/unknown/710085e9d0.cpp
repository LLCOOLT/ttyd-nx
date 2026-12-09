// The wind mode of the punis (PUNI_MODE_WIND): the wind from the player blows a character away,
// spinning, up to a height set by the wind's strength; it slows down, lands, and goes back to its
// line (or, in a battle, is left dizzy). puniModeWind_sub moves it and stops it at walls.

#include <algorithm>
#include <cmath>

#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

// The spin of a blown character: 10 degrees a frame, the way the wind blows it (puniModeWind_kaiten
// of the GameCube game). A character down (motion 9) stops spinning.
static inline void Spin(Puni* puni, f32 step) {
    if (puni->m_Anim == 9) {
        puni->m_Roll = 0.0f;
        puni->m_RollSpeed = 0.0f;
        return;
    }
    if (puni->m_WindRight == static_cast<u32>(puni->m_Dir >= 180.0f)) {
        puni->m_Roll -= step * 10.0f;
        if (puni->m_Roll <= 0.0f) {
            puni->m_Roll += 360.0f;
        }
    } else {
        puni->m_Roll += step * 10.0f;
        if (puni->m_Roll >= 360.0f) {
            puni->m_Roll -= 360.0f;
        }
    }
}

// The height a wind of `wind` blows a character to.
static inline f32 WindHeight(f32 wind) {
    return (wind / 100.0f * 6.0f + 2.0f) * 0.1f;
}

// 0x710085e9d0
void puniModeWind(Puni* puni) {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    PuniSystem* system = g_PuniSystem;
    // In a battle the punis are blown past the player toward the enemy side.
    bool battle = system->m_Attack == PUNI_MODEALL_ATTACK && puni->m_Random < DUMMY_NUM;
    bool pastMario = battle && puni->m_Wind > 0.0f &&
                     std::fabs(puni->m_Pos.get_x() - mario->m_Position.get_x()) > 3.0f;
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    f32 inc = (puni->m_Flags & PUNI_FLAG_Mikata) ? PUNI_WIND_INC_XZSPEED : TOGE_WIND_INC_XZSPEED;
    f32 dec = (puni->m_Flags & PUNI_FLAG_Mikata) ? PUNI_WIND_DEC_XZSPEED : TOGE_WIND_DEC_XZSPEED;

    // m_ModeTimer is the push of the wind and m_ModeTimer2 its change a frame, m_JumpB the push it
    // rises to; m_MoveStart is the way it blows.
    switch (puni->m_SubMode) {
    case 0: {
        puni->m_RollScale = 0.4f;
        puni->m_RollSpeed = 0.6f;
        puni->m_Flags &= ~PUNI_FLAG_Option;
        math::Vec3 offset = puni->m_Pos - mario->m_Position;
        math::Vec3 push(offset.get_x() * PUNI_WIND_HOSEI_X, offset.get_y(), offset.get_z() * PUNI_WIND_HOSEI_Z);
        puni->m_WindRight = offset.get_x() >= 0.0f;
        if ((math::Vec3::Zero() - push).Length() == 0.0f) {
            push = math::Vec3(0.0f, 0.0f, 0.0f);
        } else {
            push.Normalize();
        }
        puni->m_SubMode = 1;
        puni->m_MoveStart = math::Vec3(push.get_x(), 0.0f, push.get_z());
        puni->m_ModeTimer = 0.0f;
        puni->m_ModeTimer2 = 0.0f;
        puni->m_JumpB = WindHeight(puni->m_Wind);
        puni->m_Anim = POSE_ROL_NUM;
        puni->m_YSpeed = inc;
    }
        // fallthrough
    case 1: {
        // Rising: the push grows by m_YSpeed a frame up to m_JumpB.
        puni->m_JumpB = WindHeight(puni->m_Wind);
        puni->m_Velocity = puni->m_MoveStart * puni->m_ModeTimer;
        Spin(puni, step);
        for (f32 t = step; t > 0.0f; t -= 1.0f) {
            puni->m_ModeTimer += puni->m_ModeTimer2;
            puni->m_ModeTimer2 += puni->m_YSpeed;
        }
        if (puniModeWind_sub(puni) == 0 && (puni->m_JumpB <= puni->m_ModeTimer || pastMario)) {
            puni->m_ModeTimer2 = 0.0f;
            puni->m_SubMode = 2;
            puni->m_YSpeed = dec;
        }
        return;
    }
    case 2: {
        // Slowing down; a stronger wind makes it rise again.
        if (puni->m_JumpB < WindHeight(puni->m_Wind)) {
            Spin(puni, step);
            puni->m_YSpeed = inc;
            if (!pastMario) {
                puni->m_SubMode = 1;
                // Rise into case 1 this frame.
                puni->m_JumpB = WindHeight(puni->m_Wind);
                puni->m_Velocity = puni->m_MoveStart * puni->m_ModeTimer;
                Spin(puni, step);
                for (f32 t = step; t > 0.0f; t -= 1.0f) {
                    puni->m_ModeTimer += puni->m_ModeTimer2;
                    puni->m_ModeTimer2 += puni->m_YSpeed;
                }
                if (puniModeWind_sub(puni) == 0 && (puni->m_JumpB <= puni->m_ModeTimer || pastMario)) {
                    puni->m_ModeTimer2 = 0.0f;
                    puni->m_SubMode = 2;
                    puni->m_YSpeed = dec;
                }
                return;
            }
        }
        math::Vec3 velocity = puni->m_MoveStart * puni->m_ModeTimer;
        if (battle) {
            bool left = puni->m_Pos.get_x() <= mario->m_Position.get_x();
            puni->m_Dir = left ? 90.0f : 270.0f;
            velocity.set_x(left ? -(1.0f / 60.0f) : (1.0f / 60.0f));
        }
        puni->m_Velocity = velocity;
        Spin(puni, step);
        if (step != 0.0f) {
            if (pastMario) {
                // Past the player it drops at twice its slowing.
                puni->m_Anim = 9;
                for (f32 t = step - 1.0f;; t -= 1.0f) {
                    puni->m_ModeTimer -= puni->m_ModeTimer2 + puni->m_ModeTimer2;
                    if (!(t > 0.0f)) {
                        break;
                    }
                }
            } else {
                puni->m_Anim = 9;
                for (f32 t = step - 1.0f;; t -= 1.0f) {
                    puni->m_ModeTimer2 += puni->m_YSpeed;
                    puni->m_ModeTimer -= puni->m_ModeTimer2;
                    if (!(t > 0.0f)) {
                        break;
                    }
                }
            }
        }
        if (puniModeWind_sub(puni) != 0 || puni->m_ModeTimer >= 0.0f) {
            break;
        }
        puni->m_SubMode = 5;
    }
        // fallthrough
    case 5: {
        Spin(puni, step);
        if (puni->m_Wind > 0.0f) {
            return;
        }
        // The wind is over.
        puni->m_Roll = 0.0f;
        puni->m_RollScale = 0.0f;
        puni->m_RollSpeed = 0.0f;
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        if (system->m_Attack == PUNI_MODEALL_ATTACK) {
            puni->m_Mode = PUNI_MODE_PIYORI;
        } else {
            puni->m_Mode = PUNI_MODE_PARENT;
            puni->m_Anim = POSE_NOM_NUM;
            puni->m_SubMode = 0;
            puni->m_Rolling = false;
            puni->m_Roll = 0.0f;
            puni->m_RollScale = 0.0f;
            if (puni->m_PrevMode != PUNI_MODE_TRAP) {
                return;
            }
            puni->m_Mode = PUNI_MODE_TRAP;
        }
        puni->m_SubMode = 0;
        puni->m_Rolling = false;
        puni->m_Roll = 0.0f;
        puni->m_RollScale = 0.0f;
        return;
    }
    case 3: {
        // Stopped by a wall: the push carries on along it.
        puni->m_Flags2 |= PUNI_FLAG2_ENEMY_HIT;
        puni->m_SubMode = 4;
        math::Vec3 vel = puni->m_LastVelocity;
        vel.Normalize();
        puni->m_Velocity = vel * puni->m_Radius;
        break;
    }
    case 4:
        break;
    default:
        return;
    }
    if (puni->m_SubMode != 3 && puni->m_SubMode != 4) {
        return;
    }

    // Moved in three steps, each tested for the floor below; out over nothing (or a trap's edge)
    // it falls, unless the map holds it at the edge.
    math::Vec3 origPos = puni->m_Pos;
    bool fell = false;

    auto stepCheck = [&](bool isLast) __attribute__((always_inline)) -> bool {
        puni->m_Pos = puni->m_Pos + puni->m_Velocity * (1.0f / 3.0f);
        math::Vec3 start(puni->m_Pos.get_x(), puni->m_Pos.get_y() + 0.02f, puni->m_Pos.get_z());
        CollisionSegment segment(start, start + math::Vec3(0.0f, -0.2f, 0.0f));
        CollisionResult result;
        if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR) ||
            (result.m_Hit.m_Attribute & 0x80000008) == 0x80000000) {
            if (g_PuniFallCheckA) {
                puni->m_Pos = origPos + puni->m_Velocity + puni->m_Velocity;
                fell = true;
                return false;
            }
            if (isLast || g_PuniFallCheckC) {
                return true;
            }
            fell = true;
        }
        return false;
    };

    if (!stepCheck(false) && !stepCheck(false)) {
        stepCheck(true);
    } else {
        fell = true;
    }
    if (!fell) {
        puni->m_SubMode = 5;
        return;
    }
    puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
    puni->m_FallSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_FallDown", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                      puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
    puni->m_RollSpeed = 0.0f;
    puni->m_Anim = POSE_NOM_NUM;
    puni->m_Mode = PUNI_MODE_FALL;
    puni->m_SubMode = 0;
    puni->m_Rolling = false;
    puni->m_Roll = 0.0f;
    puni->m_RollScale = 0.0f;
}

// 0x710085f5e0
s32 puniModeWind_sub(Puni* puni) {
    // Nothing reads it; main still builds it on the first call.
    static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
    (void)s_Zero;
    math::Vec3 from = puni->m_Pos;
    wld::fld::g_Manager->m_PuniManager->move(puni, 0);
    s32 hit0 = puni->m_HitKind[0];
    s32 hit1 = puni->m_HitKind[1];
    bool battle = g_PuniSystem->m_Attack == PUNI_MODEALL_ATTACK;
    bool floor = hit0 == PUNI_HIT_FLOOR || hit1 == PUNI_HIT_FLOOR;
    if (battle ? (hit0 != PUNI_HIT_NONE || hit1 != PUNI_HIT_NONE)
               : (!floor && (hit0 != PUNI_HIT_NONE || hit1 != PUNI_HIT_NONE))) {
        if (!battle) {
            // Pushed back out of what it ran into.
            math::Vec3 back = puni->m_Velocity;
            back.Normalize();
            puni->m_Pos = puni->m_Pos - back * puni->m_Radius;
        }
        puni->m_SubMode = 5;
        return 2;
    }

    // A wall ahead along the push: stand against it and slide. Over a floor it looks back one
    // step and keeps its way when there is none, otherwise it looks back two and has nothing to
    // do. Main keeps the two checks apart, so the body is expanded at both.
    math::Vec3 velocity = puni->m_Velocity;
    math::Vec3 dir = velocity;
    dir.Normalize();
#define WIND_WALL_CHECK(BEHIND, NO_WALL)                                                                    {                                                                                                           math::Vec3 base = from - (BEHIND);                                                                      math::Vec3 start = base + math::Vec3(0.0f, 0.02f, 0.0f);                                                math::Vec3 step = (puni->m_Pos - base) + dir * puni->m_Radius;                                          math::Vec3 end = start + step;                                                                          CollisionSegment segment(start, end);                                                                   CollisionResult result;                                                                                 if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR) ||                     !(result.m_Hit.m_Attribute & 8)) {                                                                      NO_WALL                                                                                             } else {                                                                                                    puni->m_LastVelocity = math::Vec3(step.get_x(), 0.0f, step.get_z());                                    puni->m_Pos = result.m_Hit.m_Pos;                                                                   }                                                                                                   }
    if (floor && !battle) {
        WIND_WALL_CHECK(velocity, puni->m_LastVelocity = math::Vec3(velocity.get_x(), 0.0f, velocity.get_z());)
    } else {
        WIND_WALL_CHECK(velocity + velocity, return 0;)
    }
#undef WIND_WALL_CHECK
    puni->m_SafePos = from;
    puni->m_SubMode = 3;
    return 1;
}

}  // namespace mri
