// The exit mode of the Punies (PUNI_MODE_EXIT): a Puni walks to the near end of the link it
// leaves by, then to the far end (shrinking on the maps with side links), and is put away below
// the map.

#include <algorithm>
#include <cmath>

#include "nn/util/util_VectorZeroW.h"
#include "pouch/pouch.h"
#include "wld/fld/map/mri.h"

namespace mri {

namespace {

/**
 * The direction of `v` on the ground: `v` scaled to length 1, its height included, and then its height taken
 * away.
 */
inline math::Vec3 FlatDirection(const math::Vec3& v) {
    f32 lengthSquared;
    float32x4_t dir = nn::util::neon::VectorNormalize(&lengthSquared, vsetq_lane_f32(0.0f, v._v, 3));
    float32x4_t flat = nn::util::neon::VectorZeroW(vsetq_lane_f32(0.0f, dir, 1));
    // FAKE: no code; keeps the clearing of the fourth component before the multiplication by
    // PUNI_EXIT_SPEED2.
    FAKE_VALUE_FP(flat);
    return math::Vec3(flat);
}

/** `v` times `f`, with the unused fourth component cleared. */
inline math::Vec3 Scale(const math::Vec3& v, f32 f) {
    return math::Vec3(nn::util::neon::VectorZeroW(vmulq_n_f32(v._v, f)));
}

/** `v` times `f`, with the fourth component cleared in another way than Scale does, as the game has both. */
inline math::Vec3 ScaleF(const math::Vec3& v, f32 f) {
    return math::Vec3(vsetq_lane_f32(0.0f, vmulq_n_f32(v._v, f), 3));
}

}  // namespace

/** One frame of leaving the map, to the near end of the link and then to the far end. */
void puniModeExit(Puni* puni) {
    switch (puni->m_SubMode) {
    case 0: {  // to the near end
        PuniSystem* system = g_PuniSystem;
        if (system->m_MapFlags & PUNIGP_FLAG_PIPE) {
            puni->m_ExitShrink = true;
        } else {
            puni->m_DokanEnabled = false;
        }
        math::Vec3 offset = math::Vec3(system->m_WinStart) - puni->m_Pos;
        f32 distance = offset.LengthSquared();
        if (std::isnan(distance)) {
            distance = 0.0f;
        }
        if (distance > system->m_WinStartReachSq) {
            math::Vec3 dir = FlatDirection(offset);
            if (distance > 5.0f) {
                puni->m_Dash = true;
                puni->m_Velocity = Scale(dir, std::max(distance / 15.0f, PUNI_EXIT_SPEED));
            } else {
                puni->m_Velocity = ScaleF(dir, PUNI_EXIT_SPEED) + puni->m_Velocity;
                puni->m_Dash = false;
            }
        } else {
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni->m_Flags &= ~(PUNI_FLAG_Atari | PUNI_FLAG_Option);
            if (system->m_MapFlags & PUNIGP_FLAG_PIPE_YOKO) {
                puni->m_ModeTimer = 0.0f;
                puni->m_Model->m_Flags |= PUNI_MODEL_FLAG_HIDE;
            }
            puni->m_Dash = false;
            puni->m_SubMode = 1;
        }
        break;
    }
    case 1: {  // to the far end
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
        math::Vec3 offset = math::Vec3(system->m_WinEnd) - puni->m_Pos;
        f32 distance = offset.LengthSquared();
        if (std::isnan(distance)) {
            distance = 0.0f;
        }
        if (distance > system->m_WinEndReachSq) {
            puni->m_Velocity = puni->m_Velocity + Scale(FlatDirection(offset), PUNI_EXIT_SPEED2);
            puni->m_Dash = false;
        } else {
            puni->m_SubMode = 0;
            puni->m_Dash = false;
            puni->m_Mode = PUNI_MODE_FREE;
            puni->m_Flags &= ~PUNI_FLAG_Option;
            puni->m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            puni->m_PrevPos = math::Vec3(0.0f, -1000.0f, 0.0f);
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        break;
    }
    default:
        break;
    }
}

}  // namespace mri
