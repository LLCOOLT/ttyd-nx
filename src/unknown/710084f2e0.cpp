// The follow mode of the punis (PUNI_MODE_PARENT_MAIN): a puni follows the character ahead of it
// in its line, with the stand or walk motion by its speed. Out of reach of the leader too long it
// strays; it changes to the wind, flight, gather, fall and maze search modes when they apply.

#include <algorithm>
#include <cmath>

#include "as/context.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

// The XZ distance of (`x`, `z`) from (`cx`, `cz`).
static inline f32 XZDistance(f32 x, f32 z, f32 cx, f32 cz) {
    return math::Vec3(x - cx, 0.0f, z - cz).Length();
}

// 0x710084f2e0
void puniModeParent(Puni* puni) {
    puni->m_Velocity.set_y(0.0f);
    // The line waits while the player comes in through a pipe.
    if (g_PuniSystem->m_MapFlags & PUNIGP_FLAG_PIPE) {
        as::Context* enter = wld::fld::g_Manager->m_MaplinkManager->m_EnterContext.get();
        if (enter != nullptr && enter->m_State == as::Context::STATE_RUNNING) {
            return;
        }
    }

    // The motion: a change is held off for 8 frames so that it does not flicker.
    s32 prevAnim = puni->m_AnimTime;
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    if (prevAnim == POSE_NOM_NUM || prevAnim == POSE_WLK_NUM) {
        puni->m_Anim = puni->m_MoveDistance >= PUNI_OPTION_STAY_WALK_SEP ? POSE_WLK_NUM : POSE_NOM_NUM;
        puni->m_AnimHold = 0.0f;
    } else {
        puni->m_Anim = puni->m_MoveDistance >= PUNI_OPTION_STAY_WALK_SEP ? POSE_WLK_NUM : POSE_NOM_NUM;
        puni->m_AnimHold += step;
        if (puni->m_AnimHold > PUNI_ANIME_KANKAKU) {
            puni->m_AnimHold = 0.0f;
        } else {
            puni->m_Anim = prevAnim;
        }
    }
    if (puni->m_Flags & PUNI_FLAG_NoMove) {
        return;
    }

    Puni* leader = puni->m_Leader;
    math::Vec3 offset = leader->m_Pos - puni->m_Pos;
    puni->m_LeaderDistance = (math::Vec3::Zero() - offset).Length();

    // Whether the puni counts as with its leader: `inReach` stops the stray time.
    bool inReach;
    bool counting = false;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr || (mario->m_Flags->event & 6)) {
        inReach = true;
    } else if (std::fabs(puni->m_Pos.get_y() - leader->m_Pos.get_y()) > PUNI_SAME_HIGH) {
        inReach = false;
    } else if (puni->m_LeaderDistance > PUNI_PARENT_HAGURE_DIST) {
        inReach = g_PuniLongReach && puni->m_LeaderDistance <= 30.0f;
    } else if (g_PuniFallCheckA) {
        // A spot of the map at (20, 13): the puni and the player must be on the same side of it.
        f32 marioY = mario->m_Position.get_y();
        bool marioIn = XZDistance(mario->m_Position.get_x(), mario->m_Position.get_z(), 20.0f, 13.0f) < 6.0f &&
                       std::fabs(marioY) < 1.0f;
        bool puniIn = XZDistance(puni->m_Pos.get_x(), puni->m_Pos.get_z(), 20.0f, 13.0f) < 6.0f &&
                      std::fabs(puni->m_Pos.get_y()) < 1.0f;
        if (marioIn == puniIn) {
            puni->m_StrayTime = 0.0f;
            inReach = true;
        } else {
            counting = true;
        }
    } else if (g_PuniSpotMap) {
        // A spot of the map at (-14.5, -20, -6.4): the player below it makes the puni stray at once.
        if (XZDistance(puni->m_Pos.get_x(), puni->m_Pos.get_z(), -14.5f, -6.4f) < 11.0f &&
            std::fabs(-20.0f - puni->m_Pos.get_y()) < 4.0f) {
            f32 marioY = mario->m_Position.get_y();
            if (XZDistance(mario->m_Position.get_x(), mario->m_Position.get_z(), -14.5f, -6.4f) < 11.0f &&
                marioY < -16.0f && marioY >= -22.95f) {
                puni->m_StrayTime = 30.0f;
            }
        }
        inReach = true;
    } else {
        puni->m_StrayTime = 0.0f;
        inReach = true;
    }

    if (!counting) {
        if (puni->m_LeaderDistance + PUNI_YURE_ASOBI <= puni->m_PrevLeaderDistance) {
            puni->m_StrayTime = 0.0f;
        } else if (!inReach) {
            counting = true;
        }
    }

    if (counting) {
        PuniMaze* maze = g_PuniMaze;
        if (!maze->m_Active) {
            puni->m_StrayTime += step;
            if (puni->m_StrayTime > PUNI_PARENT_HAGURE_TIME || puni->m_PrevMode == PUNI_MODE_MASS) {
                puni->m_SubMode = 0;
                puni->m_Mode = PUNI_MODE_HAGURE;
                puni->m_Rolling = false;
                puni->m_Roll = 0.0f;
                puni->m_RollScale = 0.0f;
                puni->m_RollSpeed = 0.0f;
                MakeFollowersStray(puni);
                ResetPuni(puni);
                return;
            }
        } else if (maze->m_Enabled) {
            // Lost in a maze: it searches the way out.
            s32 bx, bz;
            puniMapPos2Blk(puni->m_Pos.get_x(), puni->m_Pos.get_z(), &bx, &bz);
            u16 cell = maze->cell(bx, bz);
            if (cell != 0xffff && (cell & 0xfff) >= 3) {
                ResetPuni(puni);
                puni->m_SubMode = 0;
                puni->m_Mode = PUNI_MODE_SEARCH;
                puni->m_Rolling = false;
                puni->m_Roll = 0.0f;
                puni->m_RollScale = 0.0f;
                puni->m_RollSpeed = 0.0f;
                return;
            }
        }
    }
    puni->m_PrevLeaderDistance = puni->m_LeaderDistance;

    PuniSystem* system = g_PuniSystem;
    if (puni->m_Wind > 10.0f) {
        puni->m_PrevMode = puni->m_Mode;
        ResetPuni(puni);
        puni->m_Mode = PUNI_MODE_WIND;
        puni->m_SubMode = 0;
        puni->m_Rolling = false;
        puni->m_Roll = 0.0f;
        puni->m_RollScale = 0.0f;
        puni->m_RollSpeed = 0.0f;
        puni->m_Floor = system->m_KururinFloor;
        if (puni->m_Flags & PUNI_FLAG_ChibiToge) {
            return;
        }
        puni->m_WindSe = snd::se::PlayPos("SE_EVT_mri_Bubble_Voice1", "", puni->m_Pos.get_x(),
                                          puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f,
                                          1.0f);
        return;
    }
    if (puni->m_AwayTarget != -1 && puni->m_AwayTargetDistance < 100.0f) {
        system->m_Attack = PUNI_MODEALL_AWAY;
        return;
    }
    if (puni->m_MassTarget != -1) {
        ResetPuni(puni);
        puni->m_SubMode = 0;
        puni->m_Mode = PUNI_MODE_MASS;
        puni->m_Rolling = false;
        puni->m_Roll = 0.0f;
        puni->m_RollScale = 0.0f;
        puni->m_RollSpeed = 0.0f;
        return;
    }

    // On the maps with holes one puni a frame looks for the floor under it.
    if ((g_PuniFallCheckA || g_PuniFallCheckB) && static_cast<u32>(puni->m_Random) == g_PuniFrame % MIKATA_KAZU) {
        math::Vec3 hit;
        math::Vec3 start(puni->m_Pos.get_x() + 0.0f, puni->m_Pos.get_y() + 0.1f, puni->m_Pos.get_z() + 0.0f);
        math::Vec3 down(0.0f, -1.0f, 0.0f);
        if (!wld::fld::g_Manager->m_PuniManager->checkFloor(start, down, &hit, 1.0f)) {
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni->m_Mode = PUNI_MODE_FALL;
            puni->m_SubMode = 0;
            puni->m_Rolling = false;
            puni->m_Roll = 0.0f;
            puni->m_RollScale = 0.0f;
            puni->m_RollSpeed = 0.0f;
            puni->m_FallSe = snd::se::PlayPos("SE_EVT_mri_Bubble_FallDown", "", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
            puni->m_Anim = POSE_NOM_NUM;
            return;
        }
    }

    // Follow the leader: step towards it while too far.
    f32 reach = puni->m_Radius + leader->m_Radius + puni->m_Height + puni->m_Weight;
    if (puni->m_LeaderDistance <= reach) {
        math::Vec3 velocity = puni->m_Velocity;
        puni->m_Velocity = velocity;
        if (leader->m_Random == 0 || puni->m_LeaderDistance <= step * velocity.XZ_Length()) {
            puni->m_PrevMode = PUNI_MODE_PARENT_MAIN;
            return;
        }
    } else {
        math::Vec3 toward(offset.get_x(), 0.0f, offset.get_z());
        toward.Normalize();
        puni->m_Speed = PUNI_WALK_MAX_SPEED;
        puni->m_Velocity = puni->m_Velocity + math::Vec3(toward.get_x() * 0.1f, 0.0f, toward.get_z() * 0.1f);
        if (leader->m_Random == 0 || puni->m_Radius + reach <= puni->m_LeaderDistance ||
            puni->m_LeaderDistance <= step * puni->m_Velocity.XZ_Length()) {
            puni->m_PrevMode = PUNI_MODE_PARENT_MAIN;
            return;
        }
    }
    // Close behind a moving leader it rolls along.
    puni->m_Rolling = true;
    puni->m_PrevMode = PUNI_MODE_PARENT_MAIN;
}

}  // namespace mri
