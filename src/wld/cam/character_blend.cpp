// The character whose blend phase the field camera follows (wld::cam::CharacterBlend; its
// update sits after the map object state manager in main).

#include <cmath>

#include "fake.h"
#include "math/interp.h"
#include "wld/cam/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace cam {

// The conversion of milliseconds to frames (60 a second).
static const f32 MS_TO_FRAMES = 0.06f;

static void SetPair(nn::util::Float2& pair, const math::Vec2& value) {
    pair.x = value.x;
    pair.y = value.y;
}

// The zoom Manager::update hands to the bottom state's projection.
static void SetZoom(CharacterBlend* b, f32 x, f32 y, f32 scale, f32 alpha) {
    b->m_ZoomCenterX = x;
    b->m_ZoomCenterY = y;
    b->m_ZoomScale = scale;
    b->m_ZoomAlpha = alpha;
}

// 0x710056b4c8
CharacterBlend::CharacterBlend() {
    m_ZoomCenterX = 0.0f;
    m_ZoomCenterY = 0.0f;
    m_ZoomScale = 1.0f;
    m_ZoomAlpha = 0.0f;
    m_ZoomSpare[0] = 0.0f;
    m_ZoomSpare[1] = 0.0f;
    m_ZoomSpare[2] = 1.0f;
    m_ZoomSpare[3] = 0.0f;
    m_Current = 0.0f;
    m_Step = 0.0f;
    m_Target = 0.0f;
    m_NextStep = 0.0f;
    m_NextTarget = 0.0f;
    SetPair(m_Spare[0], math::Vec2Static::Zero());
    SetPair(m_Spare[1], math::Vec2Static::Zero());
    SetPair(m_Spare[2], math::Vec2Static::Zero());
    SetPair(m_Follow.m_From, math::Vec2Static::Zero());
    SetPair(m_Follow.m_To, math::Vec2Static::Zero());
    SetPair(m_Follow.m_Out, math::Vec2Static::Zero());
    SetPair(m_Smooth.m_From, math::Vec2Static::Zero());
    SetPair(m_Smooth.m_To, math::Vec2Static::Zero());
    // FAKE: the smoothing output is overwritten below; main keeps the static's guard check but no store,
    // while SetPair here leaves a store that is scheduled ahead of the rest.
    (void)math::Vec2Static::Zero();
    m_ScaleMax = 2.0f;
    m_ScaleBlend = 0.0f;
    m_FollowAccel = 0.0f;
    m_FollowEnabled = true;
    m_Enabled2 = true;
    m_Changed = false;
    m_Enabled3 = false;
    m_PhaseBase = 0.0f;
    m_Phase = 0.0f;
    m_PrevPhase = 0.0f;
    m_PhaseSpeed = 0.0f;
    m_PhaseAccel = 0.0f;
    m_Rate = 1.0f;
    m_FollowMode = 2;
    m_Following = false;
    m_FollowWalked = 0.0f;
    m_FollowDistance = 100.0f;
    m_FollowFarthest = 0.0f;
    m_FollowReach = 40.0f;
    m_FollowTime = 0.0f;
    m_FollowMs = 5000.0f;
    m_FadeOut = true;
    m_FadeTime = 0.0f;
    m_FadeHoldMs = 10000.0f;
    m_FadeMs = 3000.0f;
    m_HeadOffsetY = -0.1f;
    m_SmoothedY = 0.0f;
    m_SmoothTime = 0.0f;
    m_SmoothMs = 500.0f;
    m_Dead = 0.1f;
    m_Smooth.m_Out = {0.0f, 0.0f};
    m_HalfHeight = 0.0f;
    m_HeightZoom = 0.0f;
    m_FollowBase = 0.0f;
    m_FollowValue = 0.0f;
    m_FollowPrev = 0.0f;
    m_FollowSpeed = 0.0f;
    m_Points[0]._v = nn::util::neon::VectorSet(0.1f, 1.0f, 0.0f, 0.0f);
    m_Points[1]._v = nn::util::neon::VectorSet(0.2f, 0.7f, -75.0f, 0.0f);
    m_Points[2]._v = nn::util::neon::VectorSet(0.5f, 0.1f, 0.0f, 0.0f);
}

// The height of the curve through `from` and `to` (the x of each is the height on the screen, the
// y the zoom and the z the slope's angle in degrees) at `height`, between the two.
// FAKE: always_inline, as the game has it inlined at its calls.
__attribute__((always_inline)) static f32 EvalPointCurve(float32x4_t fromPoint, float32x4_t toPoint, f32 height) {
    math::Vec4 from(fromPoint);
    math::Vec4 to(toPoint);
    // The span between the points as a vector: its x is the width, its y the rise.
    f32 width = to.get_x() - from.get_x();
    math::Vec4 span = to - from;
    f32 t = (height - from.get_x()) / width;
    f32 angleFrom = from.get_z();
    f32 base = from.get_y();
    f32 slopeFrom = width * tanf(angleFrom * 0.017453289f);
    f32 tanTo = tanf(to.get_z() * 0.017453289f);
    f32 t2 = t * t;
    f32 t3 = t * t2;
    f32 rise = span.get_y();
    f32 t3x2 = t3 + t3;
    f32 t2x3 = t2 * 3.0f;
    f32 h01 = t2x3 - t3x2;
    f32 t2x2 = t2 + t2;
    f32 slopeTo = width * tanTo;
    f32 h10 = t3 - t2x2;
    f32 th = t + h10;
    f32 h11 = t3 - t2;
    f32 riseTerm = h01 * rise;
    f32 fromTerm = th * slopeFrom;
    f32 sum = riseTerm + fromTerm;
    f32 toTerm = h11 * slopeTo;
    f32 total = sum + toTerm;
    return base + total;
}

// FAKE: the same curve as EvalPointCurve with its statements in another order, for the upper two points:
// the game's two inlined copies are scheduled differently.
__attribute__((always_inline)) static f32 EvalHighPointCurve(float32x4_t fromPoint, float32x4_t toPoint, f32 height) {
    math::Vec4 from(fromPoint);
    math::Vec4 to(toPoint);
    // The span between the points as a vector: its x is the width, its y the rise.
    f32 width = to.get_x() - from.get_x();
    math::Vec4 span = to - from;
    f32 t = (height - from.get_x()) / width;
    f32 angleFrom = from.get_z();
    f32 base = from.get_y();
    f32 slopeFrom = width * tanf(angleFrom * 0.017453289f);
    f32 tanTo = tanf(to.get_z() * 0.017453289f);
    f32 t2 = t * t;
    f32 t3 = t * t2;
    f32 t3x2 = t3 + t3;
    f32 t2x2 = t2 + t2;
    f32 h10 = t3 - t2x2;
    f32 rise = span.get_y();
    f32 t2x3 = t2 * 3.0f;
    f32 h01 = t2x3 - t3x2;
    f32 th = t + h10;
    f32 h11 = t3 - t2;
    f32 riseTerm = h01 * rise;
    f32 fromTerm = th * slopeFrom;
    f32 sum = riseTerm + fromTerm;
    f32 slopeTo = width * tanTo;
    f32 toTerm = h11 * slopeTo;
    f32 total = sum + toTerm;
    return base + total;
}

// The follow curve: HermiteSpan::eval(), written out for the follow value.
// FAKE: always_inline, the statement order and the FAKE_VALUE_FP marks. The marks give main's operand order
// (Reassociate ranks the marked values by position) and its schedule; no instruction comes from them.
__attribute__((always_inline)) static void EvalFollow(HermiteSpan& c, f32 t, f32 span) {
    f32 to = c.m_To.x;
    f32 startSlope = c.m_From.y;
    FAKE_VALUE_FP(startSlope);
    f32 endSlope = c.m_To.y;
    FAKE_VALUE_FP(endSlope);
    f32 t2 = t * t;
    f32 t2x3 = t2 * 3.0f;
    f32 slopeTo = span * endSlope;
    f32 from = c.m_From.x;
    f32 slopeFrom = span * startSlope;
    // FAKE: an empty asm hides `t2x3` from the optimiser.
    FAKE_VALUE_FP(t2x3);
    f32 t3 = t * t2;
    f32 t3x2 = t3 + t3;
    f32 t2x2 = t2 + t2;
    f32 h01 = t2x3 - t3x2;
    f32 h10 = t3 - t2x2;
    f32 h11 = t3 - t2;
    f32 diff = to - from;
    // FAKE: an empty asm hides `diff` from the optimiser.
    FAKE_VALUE_FP(diff);
    f32 riseTerm = diff * h01;
    f32 th = t + h10;
    f32 base = from + riseTerm;
    f32 fromTerm = th * slopeFrom;
    FAKE_VALUE_FP(slopeTo);
    // FAKE: an empty asm hides `fromTerm` from the optimiser.
    FAKE_VALUE_FP(fromTerm);
    f32 sum = fromTerm + base;
    f32 toTerm = h11 * slopeTo;
    f32 value = toTerm + sum;
    f32 t2x6 = t2 * 6.0f;
    // FAKE: an empty asm hides `t2x6` from the optimiser.
    FAKE_VALUE_FP(t2x6);
    f32 tx6 = t * 6.0f;
    f32 rate = tx6 - t2x6;
    c.m_Out.x = value;
    f32 dy = diff * rate;
    f32 tx4 = t * -4.0f;
    f32 tx2 = t + t;
    f32 part = t2x3 + tx4;
    f32 fromRate = part + 1.0f;
    f32 fromY = slopeFrom * fromRate;
    // FAKE: an empty asm hides `fromY` from the optimiser.
    FAKE_VALUE_FP(fromY);
    f32 toRate = t2x3 - tx2;
    f32 toY = toRate * slopeTo;
    f32 rateSum = dy + fromY;
    f32 total = toY + rateSum;
    c.m_Out.y = total / span;
}

// 0x710056b988
void CharacterBlend::update(f32 step, MainCamera* camera) {
    // The body sits inside `step != 0` (an early `return` puts the bare `ret` first in the
    // layout), and the head's screen position is declared at its top: its lifetime end gives the
    // later returns their own block, so the prologue is shrink-wrapped past the step test.
    if (step != 0.0f) {
        nn::util::Vector3fType headScreen;
        fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        f32 stepNow = m_Step;
        f32 current = stepNow + m_Current;
        f32 target = m_Target;
        m_Current = current;
        if ((stepNow > 0.0f && current > target) || (stepNow < 0.0f && current < target)) {
            m_Current = target;
            m_Step = 0.0f;
            current = target;
        }
        m_Phase = current;
        m_PhaseSpeed = (current - m_PrevPhase) / step;
        m_PrevPhase = current;

        // Mario's position on the ground.
        math::Vec3 pos;
        if (mario != nullptr) {
            pos._v = mario->m_Position._v;
            pos.set_y(0.0f);
        }

        m_Rate = 1.0f;
        // A new character starts the follow over.
        bool restart = false;
        if (m_FollowEnabled && m_Changed) {
            m_Changed = false;
            restart = true;
            m_FollowTime = 0.0f;
            m_FollowWalked = 0.0f;
            m_FollowFarthest = 0.0f;
            m_FadeTime = 0.0f;
            m_Following = true;
            m_Follow.m_From.y = 0.0f;
            m_Follow.m_From.x = 1.0f;
            m_Follow.m_To = {0.0f, 0.0f};
            m_StartPos = pos;
        }

        if (m_Following) {
            // How far along the follow is: t over a length `span` in the units of its mode.
            f32 t = 0.0f;
            f32 span = 0.0f;
            bool moving = true;
            switch (m_FollowMode) {
            case 0: {
                f32 time = m_FollowTime + step;
                span = m_FollowMs * MS_TO_FRAMES;
                m_FollowTime = time;
                if (time >= span) {
                    m_Following = false;
                }
                t = time / span;
                break;
            }
            case 1: {
                f32 dist = (pos - math::Vec3(m_LastPos._v)).Length();
                m_FollowWalked = dist;
                span = m_FollowDistance;
                if (dist >= span) {
                    m_Following = false;
                }
                t = dist / span;
                break;
            }
            case 2: {
                f32 dist = (pos - math::Vec3(m_StartPos._v)).Length();
                if (m_FollowFarthest < dist) {
                    m_FollowFarthest = dist;
                }
                span = m_FollowReach;
                if (m_FollowFarthest >= span) {
                    m_Following = false;
                }
                t = m_FollowFarthest / span;
                break;
            }
            default:
                moving = false;
                break;
            }
            if (moving) {
                if (t < 0.0f) {
                    t = 0.0f;
                } else if (t > 1.0f) {
                    t = 1.0f;
                }
                EvalFollow(m_Follow, t, span);
                m_FollowValue = m_Follow.m_Out.x;
            }
            if (m_FadeOut) {
                m_FadeTime += step;
                f32 hold = m_FadeHoldMs * MS_TO_FRAMES;
                if (m_FadeTime >= hold) {
                    f32 into = m_FadeTime - hold;
                    f32 fade = m_FadeMs * MS_TO_FRAMES;
                    if (into >= fade) {
                        m_Following = false;
                    }
                    m_FollowValue = intplGetValue(math::MOVE_TYPE_DOUBLE_SIN, 1.0f, 0.0f, into, fade) * m_FollowValue;
                }
            }
        }

        m_FollowSpeed = (m_FollowValue - m_FollowPrev) / step;
        m_FollowPrev = m_FollowValue;
        m_ScaleBlend = intplGetValue(math::MOVE_TYPE_LINEAR, m_FollowValue, 1.0f, m_Phase, 1.0f);
        m_LastPos = pos;
        if (mario == nullptr) {
            return;
        }

        // Mario's head and feet on the screen.
        // The feet's vector is built only after the head's call (main reloads the position there).
        if (!camera->calcScreenPosNoEft(
                reinterpret_cast<math::Vec3*>(&headScreen),
                math::Vec3(mario->m_Position.get_x(), mario->m_Position.get_y() + mario->m_HitHeight,
                           mario->m_Position.get_z()))) {
            return;
        }
        nn::util::Vector3fType feetScreen;
        if (!camera->calcScreenPosNoEft(
                reinterpret_cast<math::Vec3*>(&feetScreen),
                math::Vec3(mario->m_Position.get_x(), mario->m_Position.get_y(), mario->m_Position.get_z()))) {
            return;
        }

        // The height the zoom aims at follows the head, smoothly, and is left alone for a move
        // inside the dead zone.
        f32 aim = vgetq_lane_f32(headScreen._v, 1) + m_HeadOffsetY;
        f32 delta = aim - m_Smooth.m_To.x;
        if (delta < m_Dead * -0.5f || delta > m_Dead * 0.5f || restart) {
            m_Smooth.m_To = {aim, 0.0f};
            m_Smooth.m_From.x = m_Smooth.m_Out.x;
            m_Smooth.m_From.y = m_Smooth.m_Out.y;
            m_SmoothTime = 0.0f;
        }
        m_SmoothTime += step;
        f32 smoothSpan = m_SmoothMs * MS_TO_FRAMES;
        f32 smoothT = m_SmoothTime / smoothSpan;
        if (smoothT < 0.0f) {
            smoothT = 0.0f;
        } else if (smoothT > 1.0f) {
            smoothT = 1.0f;
        }
        m_Smooth.evalSmooth(smoothT, smoothSpan);
        f32 smoothedY = m_Smooth.m_Out.x;
        m_SmoothedY = smoothedY;
        f32 height = (vgetq_lane_f32(headScreen._v, 1) - vgetq_lane_f32(feetScreen._v, 1)) * 0.5f;
        m_HalfHeight = height;

        // Keep the three points in order, at least 0.01 apart.
        math::Vec4& low = static_cast<math::Vec4&>(m_Points[0]);
        math::Vec4& mid = static_cast<math::Vec4&>(m_Points[1]);
        math::Vec4& high = static_cast<math::Vec4&>(m_Points[2]);
        if (low.get_x() >= mid.get_x()) {
            low.set_x(mid.get_x() - 0.01f);
            if (low.get_x() < 0.0f) {
                low.set_x(0.0f);
                mid.set_x(0.01f);
            }
        }
        if (mid.get_x() >= high.get_x()) {
            mid.set_x(high.get_x() - 0.01f);
            if (mid.get_x() <= low.get_x()) {
                mid.set_x(low.get_x() + 0.01f);
                high.set_x(low.get_x() + 0.02f);
            }
        }

        // The zoom for that height: flat outside the points, a Hermite curve between them.
        // The points are read once here, before the tests.
        math::Vec4 lowPoint = low;
        math::Vec4 midPoint = mid;
        math::Vec4 highPoint = high;
        f32 zoom;
        if (highPoint.get_x() < height) {
            zoom = highPoint.get_y();
        } else if (midPoint.get_x() < height) {
            zoom = EvalHighPointCurve(midPoint._v, highPoint._v, height);
        } else if (lowPoint.get_x() < height) {
            zoom = EvalPointCurve(lowPoint._v, midPoint._v, height);
        } else {
            zoom = lowPoint.get_y();
        }
        f32 blend = m_ScaleBlend;
        m_HeightZoom = zoom;

        m_ZoomSpare[0] = 0.0f;
        m_ZoomSpare[1] = 0.0f;
        m_ZoomSpare[2] = 1.0f;
        m_ZoomSpare[3] = 0.0f;
        SetZoom(this, vgetq_lane_f32(headScreen._v, 0), smoothedY, m_ScaleMax, zoom * blend);
    }
}

}  // namespace cam
}  // namespace wld
