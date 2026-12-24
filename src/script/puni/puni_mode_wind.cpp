// The wind mode of the Punies (PUNI_MODE_WIND): the wind from the player blows a character away,
// spinning, up to a height set by the wind's strength; it slows down, lands, and goes back to its
// line (or, in a battle, is left dizzy). puniModeWind_sub moves it and stops it at walls.

#include <algorithm>
#include <cmath>

#include "collision/hit/hit_place.h"
#include "nn/util/util_VectorZeroW.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

// CollisionHit::m_Attribute: a water surface, and not the other kind (bit 3; its meaning is unknown).
const u64 WATER_FLOOR = collision::hit::COL_FLAG_IGNORE_WATERSURFACE;
const u64 WATER_FLOOR_MASK = WATER_FLOOR | 8;

/** The frames of this step, two at most. */
static inline f32 WindStep() {
    return std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
}

/**
 * The spin of a blown character: 10 degrees a frame, the way the wind blows it (puniModeWind_kaiten
 * of the GameCube game). A character down (motion 9) stops spinning.
 */
static inline void Spin(Puni* puni) {
    if (puni->m_Anim == POSE_END_NUM) {
        puni->m_Roll = 0.0f;
        puni->m_OffsetY = 0.0f;
        return;
    }
    f32 step = WindStep();
    u32 right = !(puni->m_Dir < 180.0f);
    if (puni->m_WindRight == right) {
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

/** The height a wind of `wind` blows a character to. */
static inline f32 WindHeight(f32 wind) {
    return (wind / 100.0f * 6.0f + 2.0f) * 0.1f;
}

/** Whether the Punies fight (a battle): only the ones of the field, not the dummies. */
static inline bool InBattle(Puni* puni) {
    return g_PuniSystem->m_Attack == PUNI_MODEALL_ATTACK && puni->m_Number < DUMMY_NUM;
}

/** How much stronger the push of the wind gets each frame, for a Puni or a Jabbi. */
static inline f32 WindInc(Puni* puni) {
    return (puni->m_Flags & PUNI_FLAG_Mikata) ? PUNI_WIND_INC_XZSPEED : TOGE_WIND_INC_XZSPEED;
}

/** How much weaker the push of the wind gets each frame, for a Puni or a Jabbi. */
static inline f32 WindDec(Puni* puni) {
    return (puni->m_Flags & PUNI_FLAG_Mikata) ? PUNI_WIND_DEC_XZSPEED : TOGE_WIND_DEC_XZSPEED;
}

/** Whether the wind still blows the character and it is more than 3 away from the player. */
static inline bool BlownPast(Puni* puni, wld::fld::player::Player* mario) {
    f32 dist = std::fabs(puni->m_Pos.get_x() - mario->m_Position.get_x());
    return puni->m_Wind > 0.0f && dist > 3.0f;
}

/** Puts the character into `mode`, its roll cleared. */
static inline void SetMode(Puni* puni, s32 mode) {
    puni->m_Mode = mode;
    puni->m_SubMode = 0;
    puni->m_Rolling = false;
    puni->m_Roll = 0.0f;
    puni->m_RollPivotY = 0.0f;
    puni->offset().set_y(0.0f);
}

/** Moves the character a third of its step and tests the floor below it. */
static inline bool StepOverFloor(Puni* puni, CollisionResult* result) {
    puni->m_Pos = puni->m_Pos + puni->m_Velocity * (1.0f / 3.0f);
    math::Vec3 start(nn::util::neon::VectorZeroW(puni->m_Pos._v));
    start.set_y(puni->m_Pos.get_y() + 0.1f * 0.2f);
    math::Vec3 end;
    end = start + math::Vec3(0.0f, -0.2f, 0.0f);
    CollisionSegment segment;
    segment.m_Start = start;
    // FAKE: stored twice, because the game clears the fourth component twice.
    segment.m_End = end;
    segment.m_End = end;
    return g_CollisionScene->checkSegment(result, segment, nullptr, COLLISION_MASK_FLOOR);
}

/** One frame of being blown away. */
void puniModeWind(Puni* puni) {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    // In a battle the Punies are blown past the player toward the enemy side.
    bool pastMario = InBattle(puni) && BlownPast(puni, mario);

    // m_ModeTimer is the push of the wind and m_ModeTimer2 its change a frame, m_JumpB the push it
    // rises to; m_MoveStart is the way it blows.
top:
    switch (puni->m_SubMode) {
    case 0: {
        u32 flags = puni->m_Flags & ~PUNI_FLAG_Option;
        puni->m_RollPivotY = 0.4f;
        puni->m_OffsetY = 0.6f;
        puni->m_Flags = flags;
        math::Vec3 marioPos = mario->m_Position;
        math::Vec3 push = puni->m_Pos - marioPos;
        puni->m_WindRight = !(push.get_x() < 0.0f);
        push.set_x(push.get_x() * PUNI_WIND_HOSEI_X);
        push.set_z(push.get_z() * PUNI_WIND_HOSEI_Z);
        f32 length = (math::Vec3::Zero() - push).Length();
        if (isnan(length)) {
            length = 0.0f;
        }
        math::Vec3 way;
        if (length == 0.0f) {
            way = math::Vec3(0.0f, 0.0f, 0.0f);
        } else {
            push.Normalize();
            way = push;
        }
        puni->m_JumpB = WindHeight(puni->m_Wind);
        puni->m_Anim = POSE_ROL_NUM;
        puni->m_MoveStart = way.XZ();
        puni->m_ModeTimer = 0.0f;
        puni->m_ModeTimer2 = 0.0f;
        puni->m_YSpeed = WindInc(puni);
        puni->m_SubMode = 1;
    }
        // fallthrough
    case 1: {
        // Rising: the push grows by m_YSpeed a frame up to m_JumpB.
        f32 step = WindStep();
        puni->m_JumpB = WindHeight(puni->m_Wind);
        puni->m_Velocity = (puni->m_MoveStart * puni->m_ModeTimer).XY();
        Spin(puni);
        for (f32 t = step; t > 0.0f; t -= 1.0f) {
            puni->m_ModeTimer += puni->m_ModeTimer2;
            puni->m_ModeTimer2 += puni->m_YSpeed;
        }
        if (puniModeWind_sub(puni) == 0 && (puni->m_ModeTimer >= puni->m_JumpB || pastMario)) {
            puni->m_YSpeed = WindDec(puni);
            puni->m_SubMode = 2;
            puni->m_ModeTimer2 = 0.0f;
        }
        break;
    }
    case 2: {
        // Slowing down; a stronger wind makes it rise again.
        f32 step = WindStep();
        f32 height = WindHeight(puni->m_Wind);
        if (height > puni->m_JumpB) {
            Spin(puni);
            puni->m_YSpeed = WindInc(puni);
            if (!pastMario) {
                puni->m_SubMode = 1;
                goto top;
            }
        }
        math::Vec3 velocity;
        velocity = (puni->m_MoveStart * puni->m_ModeTimer).XY();
        if (InBattle(puni)) {
            bool right = mario->m_Position.get_x() < puni->m_Pos.get_x();
            f32 dir = right ? 270.0f : 90.0f;
            velocity.set_x(right ? (1.0f / 60.0f) : -(1.0f / 60.0f));
            puni->m_Dir = dir;
        }
        puni->m_Velocity = velocity;
        Spin(puni);
        while (step > 0.0f) {
            if (pastMario) {
                // Past the player it drops at twice its slowing.
                puni->m_ModeTimer -= puni->m_ModeTimer2 + puni->m_ModeTimer2;
            } else {
                puni->m_ModeTimer2 += puni->m_YSpeed;
                puni->m_ModeTimer -= puni->m_ModeTimer2;
            }
            step -= 1.0f;
            if (puni->m_Anim != POSE_END_NUM) {
                puni->m_Anim = POSE_END_NUM;
            }
        }
        if (puniModeWind_sub(puni) == 0 && puni->m_ModeTimer < 0.0f) {
            puni->m_SubMode = 5;
        }
        break;
    }
    }

    s32 mode;
    switch (puni->m_SubMode) {
    case 3: {
        // Stopped by a wall: the push carries on along it.
        puni->m_Flags2 |= PUNI_FLAG2_ENEMY_HIT;
        puni->m_SubMode = 4;
        math::Vec3 vel = puni->m_LastVelocity;
        vel.Normalize();
        math::Vec3 unit;
        unit = vel;
        puni->m_Velocity = unit * puni->m_Radius;
    }
        // fallthrough
    case 4: {
        // Moved in three steps, each tested for the floor below; out over nothing (or a trap's edge)
        // it falls, unless the map holds it at the edge.
        math::Vec3 origPos = puni->m_Pos;
        bool fell = false;
        // FAKE: the loop over the three steps written out.
        {
            CollisionResult result;
            if (!StepOverFloor(puni, &result) || (result.m_Hit.m_Attribute & WATER_FLOOR_MASK) == WATER_FLOOR) {
                fell = true;
                if (g_IsMri05) {
                    puni->m_Pos = origPos + puni->m_Velocity * 2.0f;
                } else if (g_IsMri16) {
                    goto fall;
                }
            }
        }
        {
            CollisionResult result;
            if (!StepOverFloor(puni, &result) || (result.m_Hit.m_Attribute & WATER_FLOOR_MASK) == WATER_FLOOR) {
                fell = true;
                if (g_IsMri05) {
                    puni->m_Pos = origPos + puni->m_Velocity * 2.0f;
                } else if (g_IsMri16) {
                    goto fall;
                }
            }
        }
        {
            CollisionResult result;
            if (!StepOverFloor(puni, &result) || (result.m_Hit.m_Attribute & WATER_FLOOR_MASK) == WATER_FLOOR) {
                fell = true;
                if (g_IsMri05) {
                    puni->m_Pos = origPos + puni->m_Velocity * 2.0f;
                }
            }
        }
        if (!fell) {
            puni->m_SubMode = 5;
            return;
        }
    fall:
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        puni->m_FallSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_FallDown", puni->m_Pos.get_x(), puni->m_Pos.get_y(),
                                          puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        puni->m_Anim = POSE_NOM_NUM;
        mode = PUNI_MODE_FALL;
        break;
    }
    case 5: {
        Spin(puni);
        if (puni->m_Wind > 0.0f) {
            return;
        }
        // The wind is over.
        s32 attack = g_PuniSystem->m_Attack;
        puni->m_Roll = 0.0f;
        puni->m_RollPivotY = 0.0f;
        puni->offset().set_y(0.0f);
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        if (attack == PUNI_MODEALL_ATTACK) {
            mode = PUNI_MODE_PIYORI;
        } else {
            puni->m_Anim = POSE_NOM_NUM;
            SetMode(puni, PUNI_MODE_PARENT);
            if (puni->m_PrevMode != PUNI_MODE_TRAP) {
                return;
            }
            mode = PUNI_MODE_TRAP;
        }
        break;
    }
    default:
        return;
    }
    SetMode(puni, mode);
}

/** The wind's move of `puni`: 0 while it is blown, 1 as it lands, 2 as it hits a wall. */
s32 puniModeWind_sub(Puni* puni) {
    static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
    (void)s_Zero;
    math::Vec3 from;
    from = puni->m_Pos;
    wld::fld::g_Manager->m_PuniManager->move(puni, 0);
    if (g_PuniSystem->m_Attack == PUNI_MODEALL_ATTACK) {
        if (puni->m_HitKind[0] != PUNI_HIT_NONE || puni->m_HitKind[1] != PUNI_HIT_NONE) {
            puni->m_SubMode = 5;
            return 2;
        }
    } else if (puni->m_HitKind[0] != PUNI_HIT_NONE || puni->m_HitKind[1] != PUNI_HIT_NONE) {
        if (puni->m_HitKind[0] == PUNI_HIT_FLOOR || puni->m_HitKind[1] == PUNI_HIT_FLOOR) {
            // Over a floor: look back one step along the push and keep its way when no wall is ahead.
            math::Vec3 velocity = puni->m_Velocity;
            math::Vec3 dir = velocity;
            dir.Normalize();
            math::Vec3 base = from - velocity;
            math::Vec3 start = base + math::Vec3(0.0f, 0.1f * 0.2f, 0.0f);
            math::Vec3 unit;
            unit = dir;
            math::Vec3 push;
            push = unit * puni->m_Radius;
            math::Vec3 step = (puni->m_Pos - base) + push;
            math::Vec3 end;
            end = start + step;
            CollisionSegment segment;
            segment.m_Start = start;
            segment.m_End = end;
            segment.m_End = end;
            CollisionResult result;
            if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR) ||
                !(result.m_Hit.m_Attribute & 8)) {  // Unknown: what bit 3 of a mesh stands for
                math::Vec3 v = puni->m_Velocity;
                puni->m_LastVelocity = math::Vec3(v.get_x(), 0.0f, v.get_z());
            } else {
                puni->m_LastVelocity = step;
                puni->m_LastVelocity.set_y(0.0f);
                puni->m_Pos = result.m_Hit.m_Pos;
            }
            puni->m_SafePos = from;
            puni->m_SubMode = 3;
            return 1;
        }
        // Pushed back out of what it ran into.
        math::Vec3 back = puni->m_Velocity;
        back.Normalize();
        math::Vec3 unit;
        unit = back;
        math::Vec3 push;
        push = unit * puni->m_Radius;
        puni->m_Pos -= push;
        puni->m_SubMode = 5;
        return 2;
    }

    // Nothing hit: look back two steps; a wall ahead stops it there.
    math::Vec3 velocity = puni->m_Velocity;
    math::Vec3 dir = velocity;
    dir.Normalize();
    math::Vec3 base = from - (velocity + velocity);
    math::Vec3 start = base + math::Vec3(0.0f, 0.1f * 0.2f, 0.0f);
    math::Vec3 unit;
    unit = dir;
    math::Vec3 push;
    push = unit * puni->m_Radius;
    math::Vec3 step = (puni->m_Pos - base) + push;
    math::Vec3 end;
    end = start + step;
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = end;
    segment.m_End = end;
    CollisionResult result;
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR) ||
        !(result.m_Hit.m_Attribute & 8)) {
        return 0;
    }
    puni->m_LastVelocity = step;
    puni->m_LastVelocity.set_y(0.0f);
    puni->m_Pos = result.m_Hit.m_Pos;
    puni->m_SafePos = from;
    puni->m_SubMode = 3;
    return 1;
}

}  // namespace mri
