// wld::cam::Shift: the horizontal and vertical shifts of the field camera's view (the GC
// decomp's cam_shift.c).

#include "wld/cam/manager.h"

#include <math.h>

namespace wld {
namespace cam {

// 0x71003d723c
void Shift::reset() {
    m_PrevPos[0] = 0.0f;
    m_PrevPos[1] = 0.0f;
    m_Value = 0.0f;
    m_Speed = 0.0f;
    m_Rate = 0.0f;
    m_Count = 0.0f;
    m_Moving = 0.0f;
    m_Velocity.set_x(0.0f);
    m_Velocity.set_y(0.0f);
}

// 0x71003d7264
f32 Shift::update(f32 maxSpeed, f32 rate, f32 step, Target* target, bool reset, const math::Mtx43* viewMtx) {
    // A shift that is off, or told to reset, runs back towards zero.
    bool stopped = !m_Use;
    f32 move = 0.0f;
    f32 limit;
    if (stopped || reset) {
        m_Speed = 0.0f;
        m_Rate = 1.0f;
        m_Moving = 1.0f;
        goto restart;
    }
    {
        // The target's two offsets, the other way round for an inverted shift.
        f32 offset = m_Inverted ? target->getOffsetZ() : target->getOffsetY();
        f32 other = m_Inverted ? target->getOffsetY() : target->getOffsetZ();
        f32 drive = offset * (1.0f - fabsf(other));
        f32 wanted = drive * 100.0f;
        move = 25.0f;
        if (wanted < 25.0f) {
            move = wanted < -25.0f ? -25.0f : wanted;
        }
        if (m_AutoCentering && (target->getOffsetY() != 0.0f || target->getOffsetZ() != 0.0f) &&
            drive < 0.2f && drive > -0.2f) {
            move = 0.0f;
            m_Value *= 0.97f;
            m_Rate *= 0.97f;
        }
        // The view's right and forward directions on the ground (from the view matrix; +x and
        // -z when they vanish).
        nn::util::Vector3f pos = target->getPos();
        f32 dx = pos._v[0] - m_PrevPos[0];
        f32 dz = target->getPos()._v[2] - m_PrevPos[1];
        math::Vec3 right(viewMtx->_m.val[0][0], 0.0f, viewMtx->_m.val[2][0]);
        if (!right.Normalize()) {
            right = math::Vec3(1.0f, 0.0f, 0.0f);
        }
        math::Vec3 forward(viewMtx->_m.val[0][2], 0.0f, viewMtx->_m.val[2][2]);
        if (!forward.Normalize()) {
            forward = math::Vec3(0.0f, 0.0f, -1.0f);
        }
        // Where the target's offsets point on the ground, and its smoothed move.
        f32 driveX = target->getOffsetY() * right.get_x() - target->getOffsetZ() * forward.get_x();
        f32 driveZ = target->getOffsetY() * right.get_z() - target->getOffsetZ() * forward.get_z();
        f32 vx = m_Velocity._v[0] + (dx - m_Velocity._v[0]) * 0.2f;
        f32 vz = m_Velocity._v[1] + (dz - m_Velocity._v[1]) * 0.2f;
        m_Velocity._v = vsetq_lane_f32(vz, vsetq_lane_f32(vx, m_Velocity._v, 0), 1);
        m_PrevPos[0] = target->getPos()._v[0];
        m_PrevPos[1] = target->getPos()._v[2];
        // It moves only while the target goes where its offsets point.
        f32 along = driveX * vx + driveZ * vz;
        if (along < 0.1f || move == 0.0f) {
            move = 0.0f;
            goto restart;
        }
        f32 count = move * step;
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
                m_Speed = maxSpeed * rate;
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
                m_Speed = -maxSpeed * rate;
                m_Count = -m_ReserveCount;
            }
        }
        goto moved;
    }
restart:
    if (m_Speed <= 0.0f) {
        maxSpeed = -maxSpeed;
    }
    m_Speed = maxSpeed * rate;
moved:
    if (m_Moving != 0.0f) {
        m_Rate += m_Accel * step;
        if (m_Rate > 1.0f) {
            m_Rate = 1.0f;
        }
    }
    f32 speed = m_Speed * m_Rate;
    if (speed == 0.0f) {
        m_Rate = 0.0f;
        m_Moving = 0.0f;
    }
    limit = m_Max;
    if (fabsf(m_Value) > limit) {
        // Back inside the limit, a tenth of the way a frame.
        f32 back = m_Value < 0.0f ? m_Value + ((0.5f - limit) - m_Value) * 0.1f
                                  : m_Value + ((limit - 0.5f) - m_Value) * 0.1f;
        m_Value = m_Value < 0.0f ? (back <= -limit ? back : -limit) : (back >= limit ? back : limit);
        move = 0.0f;
    }
    if (move != 0.0f || stopped || reset) {
        m_Value += speed * step;
        if (m_Value > limit) {
            m_Value = limit;
        } else if (m_Value < -limit) {
            m_Value = -limit;
        }
    } else {
        m_Rate = 0.0f;
    }
    return m_Value;
}

// 0x71003d7824
void Shift::calc() {}

// 0x71003d7828
f32 Shift::getValue() { return m_Value; }

}  // namespace cam
}  // namespace wld
