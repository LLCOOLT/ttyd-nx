// wld::cam::Shift: the horizontal and vertical shifts of the field camera's view (the GC
// decomp's cam_shift.c).

#include "wld/cam/manager.h"

#include <math.h>

namespace wld {
namespace cam {

// 0x71003d723c
void Shift::reset() {
    m_Value = 0.0f;
    m_Speed = 0.0f;
    m_Rate = 0.0f;
    m_Count = 0.0f;
    m_Moving = 0.0f;
    m_PrevPos[0] = 0.0f;
    m_PrevPos[1] = 0.0f;
    m_Velocity._v = vsetq_lane_f32(0.0f, m_Velocity._v, 0);
    m_Velocity._v = vsetq_lane_f32(0.0f, m_Velocity._v, 1);
}

// 0x71003d7264
f32 Shift::update(f32 maxSpeed, f32 rate, f32 step, Target* target, bool reset, const math::Mtx43* viewMtx) {
    // A shift that is off, or told to reset, runs back towards zero.
    bool stopped = !m_Use || reset;
    f32 move = 0.0f;
    f32 limit;
    if (stopped) {
        m_Speed = 0.0f;
        m_Rate = 1.0f;
        m_Moving = 1.0f;
        goto restart;
    }
    {
        // The target's two offsets, the other way round for an inverted shift.
        bool inverted = m_Inverted;
        f32 offset = inverted ? target->getOffsetZ() : target->getOffsetY();
        f32 other = inverted ? target->getOffsetY() : target->getOffsetZ();
        f32 drive = offset * (1.0f - fabsf(other));
        f32 wanted = drive * 100.0f;
        move = 25.0f;
        if (!(wanted >= 25.0f)) {
            move = wanted;
            if (wanted < -25.0f) {
                move = -25.0f;
            }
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
        // Where the target's offsets point on the ground, and its smoothed move.
        f32 driveX = target->getOffsetY() * right.get_x() - target->getOffsetZ() * forward.get_x();
        f32 driveZ = target->getOffsetY() * right.get_z() - target->getOffsetZ() * forward.get_z();
        f32 vx = m_Velocity._v[0] + (dx - m_Velocity._v[0]) * 0.2f;
        f32 vz = m_Velocity._v[1] + (dz - m_Velocity._v[1]) * 0.2f;
        m_Velocity._v = vsetq_lane_f32(vz, vsetq_lane_f32(vx, m_Velocity._v, 0), 1);
        // It moves only while the target goes where its offsets point.
        f32 along = driveX * vx + driveZ * vz;
        m_PrevPos[0] = target->getPos()._v[0];
        m_PrevPos[1] = target->getPos()._v[2];
        if (along < 0.1f) {
            move = 0.0f;
            goto restart;
        }
        if (move != 0.0f) {
            f32 prev = m_Count;
            if (!(move < 0.0f)) {
                bool keep = prev < 0.0f;
                f32 count = move * step;
                if (!keep) {
                    count += prev;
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
                bool keep = prev > 0.0f;
                f32 count = move * step;
                if (!keep) {
                    count += prev;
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
    }
restart:
    if (m_Speed > 0.0f) {
        m_Speed = maxSpeed * rate;
    } else {
        m_Speed = -maxSpeed * rate;
    }
moved:
    if (m_Moving != 0.0f) {
        m_Rate += m_Accel * step;
        if (m_Rate > 1.0f) {
            m_Rate = 1.0f;
        }
    }
    f32 diff = m_Speed - m_Value;
    if (diff == 0.0f) {
        m_Rate = 0.0f;
        m_Moving = 0.0f;
    }
    f32 stepSpeed = diff * m_Rate;
    if (diff > 0.0f) {
        if (diff < 0.0001f) {
            stepSpeed = diff;
        }
        if (stepSpeed > m_Max) {
            stepSpeed = m_Max;
        }
    } else {
        if (diff > -0.0001f) {
            stepSpeed = diff;
        }
        if (stepSpeed < -m_Max) {
            stepSpeed = -m_Max;
        }
    }
    f32 valueAbs = fabsf(m_Value);
    f32 speedAbs = fabsf(m_Speed);
    if (valueAbs > speedAbs) {
        // Back inside the speed limit, a tenth of the way a frame.
        if (m_Value < 0.0f) {
            f32 limit = -speedAbs;
            f32 back = m_Value + ((0.5f - speedAbs) - m_Value) * 0.1f;
            m_Value = back > limit ? limit : back;
        } else {
            f32 back = m_Value + ((speedAbs - 0.5f) - m_Value) * 0.1f;
            m_Value = back < speedAbs ? speedAbs : back;
        }
        move = 0.0f;
    }
    if (!((move == 0.0f) & !stopped)) {
        m_Value += stepSpeed * step;
        if (!(m_Speed < 0.0f)) {
            if (m_Value > m_Speed) {
                m_Value = m_Speed;
            }
        } else {
            if (m_Value < m_Speed) {
                m_Value = m_Speed;
            }
        }
    } else {
        m_Rate = 0.0f;
    }
    return m_Value / rate;
}

// 0x71003d7824
void Shift::calc() {}

// 0x71003d7828
f32 Shift::getValue() { return m_Value; }

}  // namespace cam
}  // namespace wld
