// The flight modes of the punis: the jump as they start to run away (PUNI_MODE_AWAY_JUMP), the run
// from a target of the puni system (PUNI_MODE_AWAY), and the hop and jumps of the Switch version
// (PUNI_MODE_HOP, PUNI_MODE_JUMP, PUNI_MODE_HIGH_JUMP) that end back in a line.

#include <cmath>
#include <random>

#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/sentai/puni/manager.h"
#include "nn/util/util_VectorZeroW.h"

namespace mri {

// The height of a jump `time` ms long; true once it has landed. Past halfway it counts as coming
// down (m_RouteEnd).
static inline bool UpdateJump(Puni* puni, s32 time) {
    nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - puni->m_StartTime)};
    s32 msec = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
    if (msec > time / 2) {
        if (puni->m_RouteEnd == 0) {
            puni->m_JumpFrame = 0;
            puni->m_RouteEnd = 1;
        }
        if (msec >= time) {
            return true;
        }
    }
    f32 t = msec / static_cast<f32>(time);
    f32 dy = t * (t * puni->m_JumpA + puni->m_JumpB);
    puni->m_Pos.set_y(puni->m_JumpBaseY + dy);
    return false;
}

// Starts a jump `height` high from where the character stands.
static inline void StartJump(Puni* puni, f32 height, s32 anim) {
    puni->m_StartTime = pouch::g_PouchData->fieldTime;
    puni->m_RouteEnd = 0;
    puni->m_JumpBaseY = puni->m_Pos.get_y();
    puni->m_JumpFrame = 0;
    puni->m_JumpA = -4.0f * height;
    puni->m_JumpB = 4.0f * height;
    puni->m_SubMode = 1;
    puni->m_Anim = anim;
}

// 0x7100859a40
void puniModeAwayjump(Puni* puni) {
    if (puni->m_SubMode == 0) {
        StartJump(puni, PUNI_AWAY_JUMP_HIGH, POSE_RUN2_NUM);
        puni->m_Flags |= PUNI_FLAG_PoseCount;
    } else if (puni->m_SubMode != 1) {
        return;
    }
    nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - puni->m_StartTime)};
    s32 msec = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
    if (msec > 100) {
        if (puni->m_RouteEnd == 0) {
            puni->m_JumpFrame = 0;
            puni->m_RouteEnd = 1;
            puni->m_Anim = POSE_RUN2_NUM;
        }
        if (msec <= static_cast<s32>(PUNI_AWAY_JUMP_TIME) - 1) {
            f32 t = msec / PUNI_AWAY_JUMP_TIME;
            f32 dy = t * (t * puni->m_JumpA + puni->m_JumpB);
            puni->m_Pos.set_y(puni->m_JumpBaseY + dy);
            return;
        }
        puni->m_Mode = PUNI_MODE_AWAY;
        puni->m_Anim = POSE_RUN2_NUM;
        puni->m_Pos.set_y(puni->m_JumpBaseY);
        puni->m_Flags &= ~PUNI_FLAG_PoseCount;
        puni->m_SubMode = 0;
        return;
    }
    f32 t = msec / PUNI_AWAY_JUMP_TIME;
    f32 dy = t * (t * puni->m_JumpA + puni->m_JumpB);
    puni->m_Pos.set_y(puni->m_JumpBaseY + dy);
}

// Whether there is floor just below `puni`. In its own function: inlined, its segment and result
// come first in the frame and end before the voice's handle, as in main.
static inline bool CheckFloorBelow(Puni* puni) {
    math::Vec3 start;
    start._v = nn::util::neon::VectorZeroW(puni->m_Pos._v);
    start.set_y(puni->m_Pos.get_y() + 0.1f + 0.020000001f);
    math::Vec3 end;
    end = start + math::Vec3(0.0f, -0.2f, 0.0f);
    CollisionSegment segment;
    segment.m_Start = start;
    // Lane 3 cleared again on the segment end (main's doubled mov v.s[3], wzr).
    segment.m_End = math::Vec3(nn::util::neon::VectorZeroW(end._v));
    CollisionResult result;
    puni->m_Flags2 |= PUNI_FLAG2_ENEMY_HIT;
    return g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR);
}

// 0x7100859b90
void puniModeAway(Puni* puni) {
    if (puni->m_AwayTarget == -1) {
        // Nothing to run from: back to the line.
        Puni* leader = puni->m_Leader;
        puni->m_SubMode = 0;
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        puni->m_Mode = PUNI_MODE_PARENT;
        puni->m_PrevMode = PUNI_MODE_AWAY;
        puni->m_Anim = POSE_NOM_NUM;
        if (leader == nullptr) {
            wld::fld::g_Manager->m_PuniManager->m_Leaders.push_back(puni);
        } else {
            puni->m_SubMode = 0;
            puni->m_Mode = PUNI_MODE_PARENT_MAIN;
            puni->m_Rolling = false;
            puni->m_Roll = 0.0f;
            puni->m_RollScale = 0.0f;
            puni->m_RollSpeed = 0.0f;
            puni->m_Flags |= PUNI_FLAG_Parent | PUNI_FLAG_Option;
            math::Vec3 offset;
            offset = leader->m_Pos - puni->m_Pos;
            f32 distance = math::Vec3Static::Distance(math::Vec3Static::Zero(), offset);
            puni->m_StrayTime = 0.0f;
            puni->m_Anim = POSE_WLK_NUM;
            puni->m_LeaderDistance = distance;
            puni->m_PrevLeaderDistance = distance;
        }
        if (puni->m_Mode == PUNI_MODE_PARENT_MAIN) {
            puniModeParent(puni);
        }
        return;
    }

    PuniSystem* system = g_PuniSystem;
    if (puni->m_Wind > 10.0f) {
        puni->m_PrevMode = puni->m_Mode;
        puni->m_Floor = system->m_KururinFloor;
        puni->m_Mode = PUNI_MODE_WIND;
        if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
        }
        puni->m_SubMode = 0;
        return;
    }

    if (puni->m_SubMode == 0) {
        if (!(puni->m_AwayTargetDistance < PUNI_AWAY_DIST)) {
            puni->m_Anim = POSE_NOM2_NUM;
            return;
        }

        // Run straight away from the target.
        math::Vec3 away;
        away = puni->m_Pos - system->m_Targets[puni->m_AwayTarget].m_Pos;
        away.Normalize();
        puni->m_Speed = PUNI_RUN_MAX_SPEED;
        away.set_y(0.0f);
        away._v = nn::util::neon::VectorZeroW(away._v);
        math::Vec3 add;
        add = away * PUNI_RUN_SPEED;
        puni->m_Velocity = puni->m_Velocity + add;
        f32 speed = math::Vec3Static::Distance(math::Vec3Static::Zero(), puni->m_Velocity);
        wld::fld::g_Manager->m_PuniManager->move(puni, 0);
        if (speed > 0.1f) {
            puni->m_Dir = puni->m_Velocity.get_x() < 0.0f ? 270.0f : 90.0f;
        }
        bool hit = puni->m_HitKind[0] != PUNI_HIT_NONE || puni->m_HitKind[1] != PUNI_HIT_NONE;
        if (hit) {
            s32 subMode = 5;
            if (puni->m_HitKind[0] == PUNI_HIT_FLOOR || puni->m_HitKind[1] == PUNI_HIT_FLOOR) {
                subMode = 1;
                puni->m_LastVelocity = puni->m_Velocity;
            }
            puni->m_SubMode = subMode;
        }
        puni->m_Anim = POSE_RUN2_NUM;
    } else if (puni->m_SubMode == 1) {
        // Stopped at an edge: step over it the way it was running and fall if nothing is below.
        math::Vec3 dir = puni->m_LastVelocity;
        dir.Normalize();
        math::Vec3 step;
        step = dir;
        step = step * puni->m_Radius;
        puni->m_Velocity = step;
        puni->m_Pos = puni->m_Pos + step;
        if (!CheckFloorBelow(puni)) {
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni->m_Mode = PUNI_MODE_AWAY_FALL;
            puni->m_FallSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_FallDown", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
            puni->m_Anim = POSE_NOM2_NUM;
        }
        puni->m_SubMode = 0;
    }
}

// 0x710085a160
void puniModeHop(Puni* puni) {
    if (puni->m_SubMode == 0) {
        StartJump(puni, 0.45000002f, POSE_RUN_NUM);
        // A hop of 0.06 a frame in a random direction.
        std::uniform_real_distribution<f32> angle(0.0f, 360.0f);
        f32 radian = nn::util::DegreeToRadian(angle(math::g_RandomEngine));
        f32 s = std::sin(radian);
        f32 c = std::cos(radian);
        puni->m_Velocity = math::Vec3(c * 0.0f - s * (0.6f * 0.1f), 0.0f,
                                      s * 0.0f + c * (0.6f * 0.1f));
        puni->m_Flags |= PUNI_FLAG_PoseCount;
    } else if (puni->m_SubMode != 1) {
        return;
    }
    if (UpdateJump(puni, 200)) {
        puni->m_SearchDistance = PUNI_NONE_PARAM - 1.0f;
        puni->m_Mode = PUNI_MODE_PARENT;
        puni->m_Anim = POSE_RUN_NUM;
        puni->m_Pos.set_y(puni->m_JumpBaseY);
        puni->m_Flags &= ~PUNI_FLAG_PoseCount;
        puni->m_SubMode = 0;
    }
}

// 0x710085a400
void puniModeJump(Puni* puni) {
    if (puni->m_SubMode == 0) {
        StartJump(puni, 1.0f, POSE_RUN_NUM);
        puni->m_Velocity = math::Vec3::Zero();
        puni->m_Flags |= PUNI_FLAG_PoseCount;
    } else if (puni->m_SubMode != 1) {
        return;
    }
    if (UpdateJump(puni, 200)) {
        puni->m_SearchDistance = PUNI_NONE_PARAM - 1.0f;
        puni->m_Mode = PUNI_MODE_PARENT;
        puni->m_Anim = POSE_RUN_NUM;
        puni->m_Pos.set_y(puni->m_JumpBaseY);
        puni->m_Flags &= ~PUNI_FLAG_PoseCount;
        puni->m_SubMode = 0;
    }
}

// 0x710085a5a0
void puniModeHighJump(Puni* puni) {
    if (puni->m_SubMode == 0) {
        StartJump(puni, 1.5f, POSE_RUN_NUM);
        puni->m_Velocity = math::Vec3::Zero();
        puni->m_Flags |= PUNI_FLAG_PoseCount;
    } else if (puni->m_SubMode != 1) {
        return;
    }
    if (UpdateJump(puni, 300)) {
        puni->m_SearchDistance = PUNI_NONE_PARAM - 1.0f;
        puni->m_Mode = PUNI_MODE_PARENT;
        puni->m_Anim = POSE_RUN_NUM;
        puni->m_Pos.set_y(puni->m_JumpBaseY);
        puni->m_Flags &= ~PUNI_FLAG_PoseCount;
        puni->m_SubMode = 0;
    }
}

}  // namespace mri
