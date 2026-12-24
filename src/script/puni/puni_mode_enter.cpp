// The entry mode of the Punies (PUNI_MODE_ENTER): as the player comes into a map the Punies follow,
// out of the pipe after the player leaves it (or after a short wait on a map without pipes), to
// the spot they gather at, and then join their line.

#include <algorithm>
#include <string_view>

#include "pouch/pouch.h"
#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/sentai/puni/manager.h"

namespace mri {

/** One frame of coming into the map. */
void puniModeEnter(Puni* puni) {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    // The player is still coming out of the pipe while its motion is one of these.
    std::string_view anime(mario->m_ModelLoads.m_AnimeNames[0].c_str());

    switch (puni->m_SubMode) {
    case 0:  // starts
        if (!(g_PuniSystem->m_MapFlags & PUNIGP_FLAG_PIPE)) {
            puni->m_StartTime = pouch::g_PouchData->fieldTime;
            puni->m_ModeWait = PUNI_ENTER_BASEWAIT;
            puni->m_SubMode = 1;
            return;
        }
        if (g_PuniSystem->m_MapFlags & (PUNIGP_FLAG_PIPE_YOKO | PUNIGP_FLAG_PIPE_DOWN)) {
            // Out of a side or bottom pipe: hidden and grown as it comes out.
            puni->m_JumpBaseY = 0.0f;
            puni->m_Scale = 0.0f;
            puni->m_Model->m_Flags |= PUNI_MODEL_FLAG_HIDE;
        }
        puni->m_DokanEnabled = true;
        if (anime.find("土管出る") == std::string_view::npos) {
            return;
        }
        puni->m_SubMode = 5;
        return;
    case 1: {  // waits, without a pipe
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - puni->m_StartTime)};
        s32 msec = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (static_cast<f32>(msec) > puni->m_ModeWait) {
            puni->m_SubMode = 2;
        }
        return;
    }
    case 5:  // until the player is out of the pipe
        if (anime.find("土管出る") != std::string_view::npos) {
            return;
        }
        puni->m_SubMode = 2;
        return;
    case 2: {  // walks in
        if (g_PuniSystem->m_MapFlags & (PUNIGP_FLAG_PIPE_YOKO | PUNIGP_FLAG_PIPE_DOWN)) {
            puni->m_JumpBaseY += std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
        }
        if (math::Vec3Static::DistanceSquared(puni->m_MoveStart, puni->m_Pos) > PUNI_ENTER_DIST * PUNI_ENTER_DIST) {
            puni->m_Scale = 1.0f;
            math::Vec3 dir;
            dir = puni->m_MoveStart - puni->m_Pos;
            math::Vec3 velocity = puni->m_Velocity;
            dir.Normalize();
            float32x4_t step = {dir.get_x(), 0.0f, dir.get_z(), 0.0f};
            puni->m_Velocity = velocity + math::Vec3(step);
            return;
        }
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        puni->m_Flags |= PUNI_FLAG_Atari;
        puni->m_Scale = 1.0f;
        puni->m_Model->m_Flags &= ~PUNI_MODEL_FLAG_HIDE;
        puni->m_SubMode = 3;
        return;
    }
    case 3: {  // joins the line
        Puni* leader = puni->m_Leader;
        if (leader == nullptr) {
            wld::fld::g_Manager->m_PuniManager->m_Leaders.push_back(puni);
            return;
        }
        puni->m_Mode = PUNI_MODE_PARENT_MAIN;
        puni->m_Flags |= PUNI_FLAG_Parent | PUNI_FLAG_Option;
        math::Vec3 offset;
        offset = leader->m_Pos - puni->m_Pos;
        const math::Vec3& zero = math::Vec3::Zero();
        puni->m_StrayTime = 0.0f;
        puni->m_SubMode = 0;
        puni->m_Anim = POSE_WLK_NUM;
        f32 distance = math::Vec3Static::Distance(zero, offset);
        puni->m_LeaderDistance = distance;
        puni->m_PrevLeaderDistance = distance;
        return;
    }
    default:
        return;
    }
}

}  // namespace mri
