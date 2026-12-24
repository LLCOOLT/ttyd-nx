// The gather mode of the Punies (PUNI_MODE_MASS): they crowd at a target of the Puni system and
// go back to their line, or to the trap, once it is gone.

#include <algorithm>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

/** One frame of crowding at the target. */
void puniModeMass(Puni* puni) {
    PuniSystem* system = g_PuniSystem;
    s32 target = puni->m_MassTarget;
    if (target == -1) {
        if (puni->m_PrevMode == PUNI_MODE_TRAP || puni->m_PrevMode == PUNI_MODE_STOP) {
            puni->m_Anim = POSE_NOM_NUM;
            puni->m_SubMode = 0;
            puni->m_Mode = PUNI_MODE_TRAP;
            puni->m_PrevMode = PUNI_MODE_MASS;
            return;
        }
        puni->m_Anim = POSE_NOM_NUM;
        puni->m_SubMode = 0;
        puni->m_Mode = PUNI_MODE_PARENT;
        puni->m_PrevMode = PUNI_MODE_MASS;
        Puni* leader = puni->m_Leader;
        if (leader != nullptr) {
            puni->m_SubMode = 0;
            puni->m_Mode = PUNI_MODE_PARENT_MAIN;
            puni->m_Flags |= PUNI_FLAG_Parent | PUNI_FLAG_Option;
            puni->m_Rolling = false;
            puni->m_Roll = 0.0f;
            puni->m_RollPivotY = 0.0f;
            puni->m_OffsetY = 0.0f;
            math::Vec3 offset;
            offset = leader->m_Pos - puni->m_Pos;
            f32 distance = math::Vec3Static::Distance(math::Vec3::Zero(), offset);
            puni->m_StrayTime = 0.0f;
            puni->m_Anim = POSE_WLK_NUM;
            puni->m_LeaderDistance = distance;
            puni->m_PrevLeaderDistance = distance;
        } else {
            wld::fld::g_Manager->m_PuniManager->m_Leaders.push_back(puni);
        }
        if (puni->m_Mode == PUNI_MODE_PARENT_MAIN) {
            puniModeParent(puni);
        }
        g_PuniSystem->m_FollowSeWait = 4.0f;
        return;
    }

    if (puni->m_AwayTarget != -1 && puni->m_AwayTargetDistance < 100.0f) {
        system->m_Attack = PUNI_MODEALL_AWAY;
        return;
    }

    // The wind is checked for one Puni in 16 each frame (every Puni at once in mri_17, whose area code is 18).
    u32 frame = static_cast<u32>(g_PuniRetraceCount) & 0xf;
    u32 slot = puni->m_Number & 0xf;
    if (system->m_AreaCode == 18) {
        frame = slot;
    }
    if (frame == slot && puni->m_Wind > 10.0f) {
        ResetPuni(puni);
        puni->m_Opponent = g_PuniSystem->m_Mario;
        puni->m_Mode = PUNI_MODE_WIND;
        if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
        }
        puni->m_SubMode = 0;
        return;
    }

    PuniTarget& mass = system->m_Targets[target];
    f32 distance = puni->m_MassTargetDistance;
    // In mri_17 and mri_12 (an area code is the number of the map plus one) they come closer.
    if ((system->m_AreaCode == 18 || system->m_AreaCode == 13) ? distance > 0.2f : distance > PUNI_MASS_DIST) {
        if (distance < PUNI_MASS_DIST_REV && static_cast<u32>(system->Random()) % 3 == 0) {
            // Now and then a Puni near the target backs off.
            math::Vec3 offset;
            offset = puni->m_Pos - mass.m_Pos;
            math::Vec3 dir = offset;
            dir.Normalize();
            offset = dir;
            offset.set_y(0.0f);
            math::Vec3 step;
            step = offset * PUNI_MASS_SPEED_REV;
            puni->m_Velocity = puni->m_Velocity + step;
        } else {
            math::Vec3 offset;
            offset = mass.m_Pos - puni->m_Pos;
            math::Vec3 dir = offset;
            dir.Normalize();
            offset = dir;
            offset.set_y(0.0f);
            math::Vec3 step;
            step = offset * PUNI_MASS_SPEED;
            puni->m_Velocity = puni->m_Velocity + step;
        }
    } else {
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
    }

    math::Vec3 toward = system->m_Targets[target].m_Pos - puni->m_Pos;
    toward.Normalize();
    puni->m_Dir = toward.get_x() < 0.0f ? 270.0f : 90.0f;
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    switch (puni->m_SubMode) {
    case 0:  // starts
        puni->m_Dir = puni->m_Velocity.get_x() < 0.0f ? 270.0f : 90.0f;
        puni->m_SubMode = 1;
        puni->m_SubMode = system->m_AreaCode == 13 ? 10 : 1;  // 13 is mri_12
        if (system->m_AreaCode == 18) {
            puni->m_SubMode = 10;
        }
        puni->m_ModeTimer = 0.0f;
        puni->m_ModeTimer2 = 0.0f;
        break;
    case 5:  // on its way
        // A Puni stuck in place for a while steps aside along z.
        if (puni->m_ModeTimer >= 120.0f) {
            puni->m_ModeTimer = 0.0f;
            puni->m_ModeTimer2 = 0.0f;
            std::uniform_int_distribution<s32> side(0, 0x7fff);
            if ((side(math::g_RandomEngine) & 1) == 0) {
                puni->m_MoveStart = math::Vec3(0.0f, 0.0f, -0.2f);
            } else {
                puni->m_MoveStart = math::Vec3(0.0f, 0.0f, 0.2f);
            }
            puni->m_SubMode = 6;
        } else if (puni->m_Pos.get_x() == puni->m_PrevPos.get_x() &&
                   puni->m_Pos.get_y() == puni->m_PrevPos.get_y()) {
            puni->m_ModeTimer += step;
        }
        break;
    case 6:  // steps aside
        if (puni->m_ModeTimer2 >= 30.0f) {
            puni->m_SubMode = 5;
        } else {
            puni->m_Velocity = puni->m_Velocity + puni->m_MoveStart;
            puni->m_ModeTimer2 += step;
        }
        break;
    default:
        break;
    }
}

}  // namespace mri
