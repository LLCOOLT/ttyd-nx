// The exit mode of the punis (PUNI_MODE_EXIT): a puni walks to the near end of the link it
// leaves by, then to the far end (shrinking on the maps with side links), and is put away below
// the map.

#include <algorithm>
#include <cmath>

#include "pouch/pouch.h"
#include "wld/fld/map/mri.h"

namespace mri {

// Where a puni that has left the map is kept.
static const math::Vec3 s_ExitedPos(0.0f, -1000.0f, 0.0f);

// 0x7100850f10
void puniModeExit(Puni* puni) {
    switch (puni->m_SubMode) {
    case 0: {
        PuniSystem* system = g_PuniSystem;
        if (system->m_MapFlags & PUNIGP_FLAG_PIPE) {
            puni->m_ExitShrink = true;
        } else {
            puni->m_DokanEnabled = false;
        }
        math::Vec3 offset = system->m_WinStart - puni->m_Pos;
        f32 distance = offset.LengthSquared();
        if (std::isnan(distance)) {
            distance = 0.0f;
        }
        if (distance > system->m_WinStartSpeed) {
            offset.XZ_Normalize();
            offset.set_y(0.0f);
            if (distance > 5.0f) {
                puni->m_Dash = true;
                puni->m_Velocity = offset * std::max(distance / 15.0f, PUNI_EXIT_SPEED);
            } else {
                puni->m_Dash = false;
                puni->m_Velocity = puni->m_Velocity + offset * PUNI_EXIT_SPEED;
            }
        } else {
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni->m_Flags &= ~(PUNI_FLAG_Atari | PUNI_FLAG_Option);
            if (system->m_MapFlags & PUNIGP_FLAG_PIPE_YOKO) {
                puni->m_ModeTimer = 0.0f;
                puni->m_Model->m_Flags |= 4;
            }
            puni->m_Dash = false;
            puni->m_SubMode = 1;
        }
        break;
    }
    case 1: {
        PuniSystem* system = g_PuniSystem;
        if (system->m_MapFlags & PUNIGP_FLAG_PIPE_YOKO) {
            f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
            puni->m_ModeTimer += step;
            if (puni->m_ModeTimer >= 10.0f) {
                puni->m_Scale += step * -0.3f;
                if (puni->m_Scale <= 0.0f) {
                    puni->m_Scale = 0.0f;
                }
            }
        }
        math::Vec3 offset = system->m_WinEnd - puni->m_Pos;
        f32 distance = offset.LengthSquared();
        if (std::isnan(distance)) {
            distance = 0.0f;
        }
        if (distance > system->m_WinEndSpeed) {
            offset.XZ_Normalize();
            offset.set_y(0.0f);
            puni->m_Velocity = puni->m_Velocity + offset * PUNI_EXIT_SPEED2;
        } else {
            puni->m_SubMode = 0;
            puni->m_Dash = false;
            puni->m_Mode = PUNI_MODE_FREE;
            puni->m_Flags &= ~PUNI_FLAG_Option;
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni->m_Pos = s_ExitedPos;
            puni->m_PrevPos = s_ExitedPos;
        }
        break;
    }
    default:
        break;
    }
}

}  // namespace mri
