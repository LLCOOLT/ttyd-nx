// wld::cam::PartyShift: the shift of the field camera's view that follows the party.

#include "wld/cam/manager.h"

#include <math.h>

#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"

namespace wld {
namespace cam {

// 0x71008682a4
void PartyShift::reset() {
    m_Value = 0.0f;
    m_Speed = 0.0f;
    m_Rate = 0.0f;
    m_Count = 0.0f;
    m_Moving = 0.0f;
    m_PrevPos[0] = 0.0f;
    m_PrevPos[1] = 0.0f;
    m_Velocity._v = vsetq_lane_f32(0.0f, m_Velocity._v, 0);
    m_Velocity._v = vsetq_lane_f32(0.0f, m_Velocity._v, 1);
    m_Damp = 0.0f;
    m_LastValue = 0.0f;
    m_Paused = false;
}

// The partner type whose gust (Flurrie's cloud wind) turns the shift to her facing.
const s32 PARTY_MEMBER_TYPE_CLOUD = 5;

// The shift that follows the party: like Shift::update, but the shift moves its value towards
// its speed (the damped maximum, scaled by `rate`) and is returned as a share of `rate`. The
// damping decays by m_DampRate a frame, over step * 1.7 frames, and starts again from
// m_DampStart while the following partner blows her gust; then the drive is her facing.
// `maxSpeed` is not read.
// 0x71008682d8
f32 PartyShift::update(f32 maxSpeed, f32 rate, f32 step, Target* target, bool reset, const math::Mtx43* viewMtx) {
    (void)maxSpeed;
    if (m_Paused) {
        return m_LastValue;
    }
    f32 frames = step * 1.7f;
    fld::party::Party* partner = fld::g_Manager->m_PartyManager->m_Following;
    bool gust = partner != nullptr && partner->m_PartyMemberType == PARTY_MEMBER_TYPE_CLOUD &&
                fld::party::g_Manager->m_CloudWindTime > 0.0f;
    f32 damp;
    if (!gust) {
        damp = m_Damp;
        if (frames > 0.0f) {
            f32 left = frames;
            do {
                damp = damp * (m_DampRate * fminf(left, 1.0f));
                left -= 1.0f;
            } while (left > 0.0f);
            m_Damp = damp;
        }
    } else {
        damp = m_DampStart;
        m_Damp = damp;
    }

    bool stopped = !m_Use || reset;
    f32 move;
    if (stopped) {
        move = 0.0f;
        m_Rate = 1.0f;
        m_Moving = 1.0f;
        m_Speed = -damp * rate;
    } else {
        f32 drive;
        if (!m_Inverted) {
            f32 offset = target->getOffsetY();
            f32 other = target->getOffsetZ();
            if (gust) {
                drive = partner->m_Direction.isLeft() ? 1.0f : -1.0f;
            } else {
                drive = offset * (1.0f - fabsf(other));
            }
        } else {
            f32 offset = target->getOffsetZ();
            f32 other = target->getOffsetY();
            drive = offset * (1.0f - fabsf(other));
        }
        f32 wanted = drive * 100.0f;
        f32 clamped = 25.0f;
        if (wanted < 25.0f) {
            clamped = wanted < -25.0f ? -25.0f : wanted;
        }
        if (m_AutoCentering && (target->getOffsetY() != 0.0f || target->getOffsetZ() != 0.0f) &&
            drive < 0.2f && drive > -0.2f) {
            clamped = 0.0f;
            m_Value *= 0.97f;
            m_Rate *= 0.97f;
        }
        // As in Shift::update: the drive on the ground, against the target's smoothed move.
        nn::util::Vector3f pos = target->getPos();
        f32 dx = pos._v[0] - m_PrevPos[0];
        f32 dz = target->getPos()._v[2] - m_PrevPos[1];
        math::Vec3 right(viewMtx->_m.val[0][0], 0.0f, viewMtx->_m.val[2][0]);
        f32 rightLength;
        right._v = nn::util::neon::VectorNormalize(&rightLength, right._v);
        if (rightLength == 0.0f) {
            right = math::Vec3(1.0f, 0.0f, 0.0f);
        }
        math::Vec3 forward(viewMtx->_m.val[0][2], 0.0f, viewMtx->_m.val[2][2]);
        f32 forwardLength;
        forward._v = nn::util::neon::VectorNormalize(&forwardLength, forward._v);
        if (forwardLength == 0.0f) {
            forward = math::Vec3(0.0f, 0.0f, -1.0f);
        }
        f32 driveX = target->getOffsetY() * right.get_x() - target->getOffsetZ() * forward.get_x();
        f32 driveZ = target->getOffsetY() * right.get_z() - target->getOffsetZ() * forward.get_z();
        f32 vx = m_Velocity._v[0] + (dx - m_Velocity._v[0]) * 0.2f;
        f32 vz = m_Velocity._v[1] + (dz - m_Velocity._v[1]) * 0.2f;
        m_Velocity._v = vsetq_lane_f32(vz, vsetq_lane_f32(vx, m_Velocity._v, 0), 1);
        // A gust drives the shift even while the target stands.
        move = gust ? clamped : 0.0f;
        if (driveX * vx + driveZ * vz >= 0.1f) {
            move = clamped;
        }
        m_PrevPos[0] = target->getPos()._v[0];
        m_PrevPos[1] = target->getPos()._v[2];
        if (move == 0.0f) {
            if (m_Speed <= 0.0f) {
                m_Speed = -damp * rate;
            } else {
                m_Speed = damp * rate;
            }
        } else {
            f32 count = frames * move;
            if (move >= 0.0f) {
                if (m_Count >= 0.0f) {
                    count += m_Count;
                }
                m_Count = count;
                if (count >= m_ReserveCount) {
                    m_Moving = 1.0f;
                    if (m_Speed < 0.0f) {
                        m_Rate = 0.0f;
                    }
                    m_Speed = damp * rate;
                    m_Count = m_ReserveCount;
                }
            } else {
                if (m_Count <= 0.0f) {
                    count += m_Count;
                }
                m_Count = count;
                if (count <= -m_ReserveCount) {
                    m_Moving = 1.0f;
                    if (m_Speed > 0.0f) {
                        m_Rate = 0.0f;
                    }
                    m_Speed = -damp * rate;
                    m_Count = -m_ReserveCount;
                }
            }
        }
    }
    if (m_Moving != 0.0f) {
        m_Rate += frames * m_Accel;
        if (m_Rate > 1.0f) {
            m_Rate = 1.0f;
        }
    }

    // The value moves towards m_Speed by m_Rate of the way, at most m_Max a frame.
    f32 value = m_Value;
    f32 goal = m_Speed;
    f32 diff = goal - value;
    f32 share;
    if (diff == 0.0f) {
        share = 0.0f;
        m_Rate = 0.0f;
        m_Moving = 0.0f;
    } else {
        share = m_Rate;
    }
    f32 speed = diff * share;
    f32 velocity;
    if (diff <= 0.0f) {
        velocity = diff <= -0.0001f ? speed : diff;
        if (velocity < -m_Max) {
            velocity = -m_Max;
        }
    } else {
        velocity = diff >= 0.0001f ? speed : diff;
        if (velocity > m_Max) {
            velocity = m_Max;
        }
    }
    // Past the goal's size: back towards it, a tenth of the way a frame.
    f32 size = fabsf(goal);
    if (size < fabsf(value)) {
        move = 0.0f;
        if (value < 0.0f) {
            f32 back = value + ((0.5f - size) - value) * 0.1f;
            value = back <= -size ? back : -size;
        } else {
            f32 back = value + ((size - 0.5f) - value) * 0.1f;
            value = size <= back ? back : size;
        }
        m_Value = value;
    }
    if (move == 0.0f && !stopped) {
        m_Rate = 0.0f;
    } else {
        value = frames * velocity + value;
        m_Value = value;
        if (goal >= 0.0f ? value > goal : value < goal) {
            m_Value = goal;
            value = goal;
        }
    }
    m_LastValue = value / rate;
    return value / rate;
}

// 0x7100868984
f32 PartyShift::getValue() { return -m_Value; }

// 0x7100868980
void PartyShift::calc() {}

}  // namespace cam
}  // namespace wld
