// The follow mode of the Punies (PUNI_MODE_PARENT_MAIN): a Puni follows the character ahead of it
// in its line, with the stand or walk motion by its speed. Out of reach of the leader too long it
// strays; it changes to the wind, flight, gather, fall and maze search modes when they apply.

#include <algorithm>
#include <cmath>

#include "as/context.h"
#include "fake.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

/** The distance from (`x`, `z`) to (`cx`, `cz`), 0 for NaN; the same helper is in puni_core.cpp. */
static inline f32 DistanceXZ(f32 x, f32 z, f32 cx, f32 cz) {
    float32x2_t dx0 = {x - cx, 0.0f};
    float32x2_t dz0 = {z - cz, 0.0f};
    f32 distance = math::Vec3(vcombine_f32(dx0, dz0)).Length();
    return isnan(distance) ? 0.0f : distance;
}

/** The cell of the maze at (`x`, `z`), 0xffff for none. */
static inline u16 MazeCell(s32 x, s32 z) {
    s32 index = x + g_PuniMaze->m_Width * z;
    u16 info = g_PuniMaze->m_Cells[index];
    return (info & 0xff) == 0 ? 0xffff : info;
}

/**
 * Whether `puni` counts as with its leader, which stops the stray time. `apart` is set when the
 * player and the Puni are on different sides of the map's spot.
 */
static inline bool IsLeaderInReach(Puni* puni, wld::fld::player::Player* mario, bool* apart) {
    if (mario == nullptr || (mario->m_Flags->event & (wld::fld::player::EVENT_ENTER |
                                                      wld::fld::player::EVENT_EXIT))) {
        return true;
    }
    if (std::fabs(puni->m_Pos.get_y() - puni->m_Leader->m_Pos.get_y()) > PUNI_SAME_HIGH) {
        return false;
    }
    f32 distance = puni->m_LeaderDistance;
    if (distance > PUNI_PARENT_HAGURE_DIST) {
        // FAKE: the barrier keeps a branch for each of the two tests, as in the game.
        if (!g_IsMri01 || ({
                FAKE_BARRIER();
                distance > 30.0f;
            })) {
            return false;
        }
        return true;
    }
    if (g_IsMri05) {
        // A spot of the map at (20, 13): the Puni and the player must be on the same side of it.
        const math::Vec3& pos = mario->m_Position;
        bool marioIn = DistanceXZ(pos.get_x(), pos.get_z(), 20.0f, 13.0f) < 6.0f && std::fabs(pos.get_y()) < 1.0f;
        if (marioIn) {
            if (!(DistanceXZ(puni->m_Pos.get_x(), puni->m_Pos.get_z(), 20.0f, 13.0f) < 6.0f &&
                  std::fabs(puni->m_Pos.get_y()) < 1.0f)) {
                *apart = true;
                return false;
            }
        } else if (DistanceXZ(puni->m_Pos.get_x(), puni->m_Pos.get_z(), 20.0f, 13.0f) < 6.0f &&
                   std::fabs(puni->m_Pos.get_y()) < 1.0f) {
            *apart = true;
            return false;
        }
    } else if (g_IsMri12) {
        // A spot of the map at (-14.5, -20, -6.4): the player outside it makes a Puni in it stray at once.
        if (DistanceXZ(puni->m_Pos.get_x(), puni->m_Pos.get_z(), -14.5f, -6.4f) < 11.0f &&
            std::fabs(-20.0f - puni->m_Pos.get_y()) < 4.0f) {
            const math::Vec3& pos = mario->m_Position;
            if (!(DistanceXZ(pos.get_x(), pos.get_z(), -14.5f, -6.4f) < 11.0f && pos.get_y() <= -16.0f &&
                  pos.get_y() > -22.95)) {
                puni->m_StrayTime = 30.0f;
            }
        }
        return true;
    }
    puni->m_StrayTime = 0.0f;
    return true;
}

/**
 * One frame of following: picks the motion, notices a lost leader, wind, enemies, targets and holes, and
 * walks on.
 */
void puniModeParent(Puni* puni) {
    s32 bx, bz;
    puni->m_Velocity.set_y(0.0f);
    // The line waits while the player comes in through a pipe.
    if (g_PuniSystem->m_MapFlags & PUNIGP_FLAG_PIPE) {
        as::Context* enter = wld::fld::g_Manager->m_MaplinkManager->m_EnterContext.get();
        if (enter != nullptr && enter->m_State == as::Context::STATE_RUNNING) {
            return;
        }
    }

    // The motion: a change is held off for 8 frames so that it does not flicker.
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    s32 prevAnim = puni->m_PrevAnim;
    switch (prevAnim) {
    case POSE_NOM_NUM:
    case POSE_WLK_NUM:
        puni->m_Anim = puni->m_MoveDistance < PUNI_OPTION_STAY_WALK_SEP ? POSE_NOM_NUM : POSE_WLK_NUM;
        puni->m_AnimHold = 0.0f;
        break;
    default:
        if (puni->m_MoveDistance < PUNI_OPTION_STAY_WALK_SEP) {
            puni->m_Anim = POSE_NOM_NUM;
        } else {
            puni->m_Anim = POSE_WLK_NUM;
        }
        if (prevAnim != puni->m_Anim) {
            puni->m_AnimHold += step;
            if (puni->m_AnimHold <= PUNI_ANIME_KANKAKU) {
                puni->m_Anim = prevAnim;
            } else {
                puni->m_AnimHold = 0.0f;
            }
        } else {
            puni->m_AnimHold = 0.0f;
        }
        break;
    }
    if (puni->m_Flags & PUNI_FLAG_NoMove) {
        return;
    }

    math::Vec3 offset;
    offset = puni->m_Leader->m_Pos - puni->m_Pos;
    puni->m_LeaderDistance = math::Vec3Static::Distance(math::Vec3::Zero(), offset);

    bool counting = false;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    bool inReach = IsLeaderInReach(puni, mario, &counting);
    if (!counting) {
        if (puni->m_LeaderDistance + PUNI_YURE_ASOBI <= puni->m_PrevLeaderDistance) {
            puni->m_StrayTime = 0.0f;
        } else if (!inReach) {
            counting = true;
        }
    }

    if (counting) {
        if (!g_PuniMaze->m_Active) {
            puni->m_StrayTime += step;
            if (puni->m_StrayTime > PUNI_PARENT_HAGURE_TIME || puni->m_PrevMode == PUNI_MODE_MASS) {
                puni->m_SubMode = 0;
                puni->m_Mode = PUNI_MODE_HAGURE;
                puni->m_Rolling = false;
                puni->m_Roll = 0.0f;
                puni->m_RollPivotY = 0.0f;
                puni->m_OffsetY = 0.0f;
                puniHagureFollows(puni);
                ResetPuni(puni);
                return;
            }
        } else if (g_PuniMaze->m_Enabled) {
            // Lost in a maze: it searches the way out.
            puniMapPos2Blk(puni->m_Pos.get_x(), puni->m_Pos.get_z(), &bx, &bz);
            u16 cell = MazeCell(bx, bz);
            if (cell != 0xffff && (cell & 0xfff) > 2) {
                ResetPuni(puni);
                puni->m_Mode = PUNI_MODE_SEARCH;
                puni->m_SubMode = 0;
                puni->m_Rolling = false;
                puni->m_Roll = 0.0f;
                puni->m_RollPivotY = 0.0f;
                puni->m_OffsetY = 0.0f;
                return;
            }
        }
    }
    puni->m_PrevLeaderDistance = puni->m_LeaderDistance;

    if (puni->m_Wind > 10.0f) {
        puni->m_PrevMode = puni->m_Mode;
        ResetPuni(puni);
        puni->m_Opponent = g_PuniSystem->m_Mario;
        puni->m_Mode = PUNI_MODE_WIND;
        puni->m_SubMode = 0;
        puni->m_Rolling = false;
        puni->m_Roll = 0.0f;
        puni->m_RollPivotY = 0.0f;
        puni->m_OffsetY = 0.0f;
        if (puni->m_Flags & PUNI_FLAG_ChibiToge) {
            return;
        }
        puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice1", puni->m_Pos.get_x(),
                                          puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f), 0.0f,
                                          1.0f);
        return;
    }
    if (puni->m_AwayTarget != -1 && puni->m_AwayTargetDistance < 100.0f) {
        g_PuniSystem->m_Attack = PUNI_MODEALL_AWAY;
        return;
    }
    if (puni->m_MassTarget != -1) {
        ResetPuni(puni);
        puni->m_Mode = PUNI_MODE_MASS;
        puni->m_SubMode = 0;
        puni->m_Rolling = false;
        puni->m_Roll = 0.0f;
        puni->m_RollPivotY = 0.0f;
        puni->m_OffsetY = 0.0f;
        return;
    }

    // On the maps with holes one Puni a frame looks for the floor under it.
    if ((g_IsMri05 || g_IsMri06) && static_cast<u32>(puni->m_Number) == g_PuniFrame % MIKATA_KAZU) {
        wld::fld::sentai::puni::Manager* manager = wld::fld::g_Manager->m_PuniManager;
        math::Vec3 hit;
        math::Vec3 start(puni->m_Pos + math::Vec3(0.0f, 0.1f, 0.0f));
        math::Vec3 down(0.0f, -1.0f, 0.0f);
        if (!manager->checkFloor(start, down, &hit, 1.0f)) {
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni->m_Mode = PUNI_MODE_FALL;
            puni->m_SubMode = 0;
            puni->m_Rolling = false;
            puni->m_Roll = 0.0f;
            puni->m_RollPivotY = 0.0f;
            puni->m_OffsetY = 0.0f;
            puni->m_FallSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_FallDown", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
            puni->m_Anim = POSE_NOM_NUM;
            puni->m_Roll = 0.0f;
            puni->m_RollPivotY = 0.0f;
            puni->m_OffsetY = 0.0f;
            return;
        }
    }

    // Follow the leader: step towards it while too far.
    Puni* leader = puni->m_Leader;
    f32 radius = puni->m_Radius;
    f32 reach = radius + leader->m_Radius + puni->m_Territory + puni->m_ParentTerritory;
    if (puni->m_LeaderDistance > reach) {
        math::Vec3 toward;
        toward = math::Vec3Static::Normalize(offset);
        toward.set_y(0.0f);
        puni->m_Speed = PUNI_WALK_MAX_SPEED;
        math::Vec3 velocity = puni->m_Velocity + toward * 0.1f;
        puni->m_Velocity = velocity;
        // FAKE: the game reads m_LeaderDistance again after the store.
        FAKE_CLOBBER();
        if (leader->m_Number == 0 || !(puni->m_LeaderDistance < radius + reach) ||
            !(puni->m_LeaderDistance > step * velocity.XZ_Length())) {
            puni->m_PrevMode = PUNI_MODE_PARENT_MAIN;
            return;
        }
    } else {
        math::Vec3 velocity = puni->m_Velocity;
        puni->m_Velocity = velocity;
        // FAKE: memory is read again after this, as above.
        FAKE_CLOBBER();
        if (leader->m_Number == 0 || !(puni->m_LeaderDistance > step * velocity.XZ_Length())) {
            puni->m_PrevMode = PUNI_MODE_PARENT_MAIN;
            return;
        }
    }
    // Close behind a moving leader it rolls along.
    puni->m_Rolling = true;
    puni->m_PrevMode = PUNI_MODE_PARENT_MAIN;
}

}  // namespace mri
