// A partner's state machine (wld::fld::party::PartyStateManager).

#include <memory>

#include <cmath>

#include "fake.h"
#include "math/angle.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_Vector.h"
#include "script/game.h"
#include "sys/system.h"
#include "wld/base/model.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/system.h"

// Kept (possibly original): instantiated here, the file that has the code in the game.
template class wld::base::State<wld::fld::party::Party>;
template class wld::base::StateManager<wld::fld::party::Party, wld::fld::party::PartyStateId>;

namespace wld {
namespace fld {
namespace party {

PartyStateManager::PartyStateManager(Party* party) : StateManager(party, STATE_NUM) {
    m_Party = party;
    m_States[STATE_INIT] = std::make_unique<state::Init>("Init", STATE_INIT);
    m_States[STATE_STAY] = std::make_unique<state::Stay>("Stay", STATE_STAY);
    m_States[STATE_WALK] = std::make_unique<state::Walk>("Walk", STATE_WALK);
    m_States[STATE_DASH] = std::make_unique<state::Dash>("Dash", STATE_DASH);
    m_States[STATE_JUMP] = std::make_unique<state::Jump>("Jump", STATE_JUMP);
    m_States[STATE_JUMP_DIR] = std::make_unique<state::JumpDir>("JumpDir", STATE_JUMP_DIR);
    m_States[STATE_FALL] = std::make_unique<state::Fall>("Fall", STATE_FALL);
    m_States[STATE_FALL_DIR] = std::make_unique<state::FallDir>("FallDir", STATE_FALL_DIR);
    m_States[STATE_LANDING] = std::make_unique<state::Landing>("Landing", STATE_LANDING);
    m_States[STATE_RETURN] = std::make_unique<state::Return>("Return", STATE_RETURN);
    m_States[STATE_STOP] = std::make_unique<state::Stop>("Stop", STATE_STOP);
    m_States[STATE_COMMAND] = std::make_unique<state::Command>("Command", STATE_COMMAND);
    m_States[STATE_COMMAND_HINT] = std::make_unique<state::CommandHint>("CommandHint", STATE_COMMAND_HINT);
    m_States[STATE_BEGIN_SLIT_MODE] = std::make_unique<state::BeginSlitMode>("BeginSlitMode", STATE_BEGIN_SLIT_MODE);
    m_States[STATE_END_SLIT_MODE] = std::make_unique<state::EndSlitMode>("EndSlitMode", STATE_END_SLIT_MODE);
    change(STATE_INIT);
}

PartyStateManager::~PartyStateManager() {}

// The collision kinds of the rays checkStep casts.
static const u64 STEP_COLLISION_MASK = COL_FLAG_IGNORE_PARTY_MASK | 1ULL << 48;

/** Whether a ray from `from` to `to` hits the field; `res` gets the hit. */
static inline bool CheckStepRay(CollisionResult& res, const math::Vec3& from, const math::Vec3& to) {
    CollisionSegment seg;
    seg.m_End = to;
    seg.m_Start = from;
    return g_CollisionScene->checkSegment(&res, seg, nullptr, STEP_COLLISION_MASK);
}

/** The same without the hit. */
static inline bool CheckStepRay(const math::Vec3& from, const math::Vec3& to) {
    CollisionSegment seg;
    seg.m_Start = from;
    seg.m_End = to;
    CollisionResult res;
    return g_CollisionScene->checkSegment(&res, seg, nullptr, STEP_COLLISION_MASK);
}

/** Whether the floor is missing at `pos` and `side` beside it. */
static inline bool IsCliff(const math::Vec3& pos, const math::Vec3& side) {
    math::Vec3 top = pos + math::Vec3(0.0f, 1.2f, 0.0f);
    math::Vec3 bottom = pos + math::Vec3(0.0f, -5.0f, 0.0f);
    math::Vec3 sideTop = side + top;
    math::Vec3 sideBottom = side + bottom;
    bool center = CheckStepRay(top, bottom);
    bool beside = CheckStepRay(sideTop, sideBottom);
    return !center && !beside;
}

/** CheckStepRay with its two ends the other way round. */
static inline bool CheckStepRayTo(const math::Vec3& to, const math::Vec3& from) {
    return CheckStepRay(from, to);
}

/** Whether a wall stands within three quarters of `width` of `from` in the direction `dir`. */
static inline bool IsWall(const math::Vec3& from, const math::Vec3& dir, f32 width) {
    return CheckStepRay(from, from + dir * (width * 0.75f));
}

/** The partner's direction as a vector. */
static inline math::Vec3 GetDirVec(f32 dir) {
    math::Vec3 vec(0.0f, 0.0f, -1.0f);
    math::RotateDir(vec, dir);
    return vec;
}

void Party::checkStep() {
    if (m_Data != nullptr && m_Data->floating) {
        return;
    }
    m_FollowMinDistance = 0.0f;
    f32 rate = player::GetMario()->isMoonGravity() ? 0.3f : 1.0f;
    if (m_StepJump) {
        math::Vec3 dir = GetDirVec(m_Dir);
        math::Vec3 pos = m_Position;
        bool atEdge = false;
        f32 distance = 0.0f;
        // The first gap in the floor ahead, up to ten units away.
        while (distance < 10.0f) {
            pos._v = vaddq_f32(dir._v, pos._v);
            distance += 1.0f;
            if (CheckStepRay(pos + math::Vec3(0.0f, 0.5f, 0.0f), pos + math::Vec3(0.0f, -5.0f, 0.0f))) {
                continue;
            }
            if (distance <= 1.0f) {
                player::Player* mario = player::GetMario();
                if (mario != nullptr && math::Vec3Static::XZ_Distance(m_Position, mario->m_Position) < 4.0f) {
                    atEdge = true;
                    m_BaseSpeed = rate * 0.3f;
                } else {
                    atEdge = true;
                    m_BaseSpeed = rate * 0.45f;
                }
            } else {
                math::Vec3 start;
                start = m_Position;
                if (!IsWall(start + math::Vec3(0.0f, 1.8f, 0.0f), dir, m_HitWidth)) {
                    m_StepJumpUp = true;
                    return;
                }
                m_BaseSpeed = rate * 0.45f;
            }
            break;
        }
        // A steep wall right ahead that is not flat is to stop the jump.
        // BUG: the second ray is the same as the first, so the two distances never differ and nothing stops here.
        pos = m_Position;
        {
            math::Vec3 start = pos + math::Vec3(0.0f, 1.2f, 0.0f);
            math::Vec3 from;
            from = start;
            bool steep;
            f32 firstDistance;
            {
                CollisionResult res;
                // FAKE: a branch hint.
                steep = __builtin_expect_with_probability(
                            CheckStepRay(res, start, start + dir * (m_HitWidth * 0.75f)), 1, 0.6) &&
                        res.m_Hit.m_Normal.get_y() < 0.8f;
                firstDistance = res.m_Distance;
            }
            if (steep) {
                CollisionResult res;
                math::Vec3 to;
                pos = from;
                to = start + dir * (m_HitWidth * 0.75f);
                steep = CheckStepRay(res, pos, to);
                if (steep) {
                    math::Vec3 normal = res.m_Hit.m_Normal;
                    FAKE_USE_FP_VOLATILE(normal._v);  // FAKE: makes the game's read of the whole vector
                    steep = normal.get_y() < 0.8f && std::fabs(firstDistance - res.m_Distance) > 0.2f;
                }
            }
            if (steep) {
                m_StepJump = false;
                m_StepJumpUp = false;
                return;
            }
        }
        if (!atEdge) {
            pos = m_Position;
            if (IsWall(pos + math::Vec3(0.0f, 1.8f, 0.0f), dir, m_HitWidth)) {
                f32 speed = rate * 0.45f;
                math::Vec3 high = pos + math::Vec3(0.0f, 3.5f, 0.0f);
                math::Vec3 to;
                pos = high;
                to = high + dir * (m_HitWidth * 0.75f);
                m_BaseSpeed = speed;
                if (CheckStepRay(pos, to)) {
                    m_StepJump = false;
                    m_StepJumpUp = false;
                    return;
                }
            }
        }
        // Something overhead.
        if (CheckStepRayTo(m_Position + math::Vec3(0.0f, 4.0f, 0.0f), m_Position + math::Vec3(0.0f, 0.1f, 0.0f))) {
            m_StepJump = false;
            m_StepJumpUp = false;
            return;
        }
        m_MoveSpeed = m_BaseSpeed;
        m_StepJump = false;
        m_StepJumpUp = false;
        changeState(STATE_JUMP);
    } else {
        if (m_MoveVec.XZ_Length() > 0.0f) {
            math::Vec3 dir = GetDirVec(m_Dir);
            dir.Normalize();
            math::Vec3 ahead = dir * 0.5f;
            math::Vec3 side = dir * 0.1f;
            math::Vec3 pos = m_Position;
            bool cliff = false;
            for (s32 i = 0; i < 2; i++) {
                pos += ahead;
                if (IsCliff(pos, side)) {
                    cliff = true;
                    break;
                }
            }
            if (cliff) {
                m_StepJump = true;
                checkStep();
                return;
            }
        }
        math::Vec3 dir = GetDirVec(m_Dir);
        math::Vec3 pos = m_Position;
        bool wall = IsWall(pos + math::Vec3(0.0f, 1.8f, 0.0f), dir, m_HitWidth);
        math::Vec3 left(0.0f, 1.8f, -0.5f);
        math::RotateDir(left, wld::GetCamDir());
        math::Vec3 leftFrom;
        math::Vec3 leftTo;
        leftFrom = pos + left;
        leftTo = pos + left + dir * (m_HitWidth * 0.75f);
        bool leftWall = CheckStepRay(leftFrom, leftTo);
        math::Vec3 right(0.0f, 1.8f, 0.5f);
        math::RotateDir(right, wld::GetCamDir());
        math::Vec3 rightFrom;
        math::Vec3 rightTo;
        rightFrom = pos + right;
        rightTo = pos + right + dir * (m_HitWidth * 0.75f);
        bool rightWall = CheckStepRay(rightFrom, rightTo);
        if (wall || leftWall || rightWall) {
            if (math::Vec3Static::XZ_Distance(player::GetMario()->m_Position, m_Position) < 8.0f) {
                m_FollowMinDistance = 8.0f;
                return;
            }
            if (m_StepCount >= 3) {
                m_StepCheckRecursive = true;
                m_FollowMinDistance = 12.0f;
                return;
            }
            if (m_MoveVec.XZ_Length() > 0.0f) {
                m_BaseSpeed = rate * 0.45f;
                m_StepJump = true;
                m_StepCheckRecursive = true;
                m_StepCount++;
                checkStep();
                return;
            }
        }
    }
    if (!m_StepCheckRecursive) {
        m_StepCount = 0;
    }
    m_StepCheckRecursive = false;
}

void Party::postCollisionCommon() {
    if (!(m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) && !(m_StatusFlags & chr::STATUS_NO_HIT_MAP) &&
        !(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_BERO)) &&
        (m_Data == nullptr || !m_Data->floating)) {
        changeState(STATE_FALL);
    }
    if (static_cast<u32>(m_StateTime) > 7 && !(m_MoveSpeed < 0.05f) && checkFollowJump()) {
        m_FollowJumpCount++;
        changeState(STATE_JUMP);
    }
}

void Party::checkSlitMode() {
    player::Player* mario = player::GetMario();
    if (mario == nullptr) {
        return;
    }
    if (mario->isPeraType(chr::PERA_SLIT) && !(m_StyleFlags & chr::STYLE_SLIT_MODE) &&
        !mario->isState(player::STATE_SLIT_MODE_END) && !player::Player::isRunning(m_DamageEvent)) {
        changeState(STATE_BEGIN_SLIT_MODE);
        return;
    }
    if (!mario->isState(player::STATE_SLIT_MODE_END) && mario->isPeraSlit()) {
        return;
    }
    if (!(m_StyleFlags & chr::STYLE_SLIT_MODE)) {
        return;
    }
    // Back from paper once it is out of the gap: neither in front of the partner nor behind it are there walls on
    // both sides, 1.2 away as seen from the camera.
    math::Vec3 pos = m_Position + math::Vec3(0.0f, 2.0f, 0.0f);
    f32 rad = m_ModelLoads.m_Model->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 sin = std::sin(rad);
    f32 cos = std::cos(rad);
    math::Vec3 along(nn::util::neon::VectorSetLanes(cos * 1.2f - sin * 0.0f, 0.0f, sin * 1.2f + cos * 0.0f));
    rad = m_ModelLoads.m_Model->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    sin = std::sin(rad);
    cos = std::cos(rad);
    math::Vec3 side(nn::util::neon::VectorSetLanes(cos * 0.0f - sin * 1.2f, 0.0f, sin * 0.0f + cos * 1.2f));
    CollisionResult frontOutRes;
    CollisionResult frontInRes;
    CollisionResult backOutRes;
    CollisionResult backInRes;
    math::Vec3 front = pos + side;
    CollisionSegment frontOutSeg(front, front + along);
    CollisionSegment frontInSeg(front, front - along);
    math::Vec3 back = pos - side;
    CollisionSegment backOutSeg(back, back + along);
    CollisionSegment backInSeg(back, back - along);
    bool frontOut = g_CollisionScene->checkSegment(&frontOutRes, frontOutSeg, nullptr, getCollisionMask());
    bool frontIn = g_CollisionScene->checkSegment(&frontInRes, frontInSeg, nullptr, getCollisionMask());
    bool backOut = g_CollisionScene->checkSegment(&backOutRes, backOutSeg, nullptr, getCollisionMask());
    bool backIn = g_CollisionScene->checkSegment(&backInRes, backInSeg, nullptr, getCollisionMask());
    if ((frontOut && frontIn) || (backOut && backIn)) {
        return;
    }
    changeState(STATE_END_SLIT_MODE);
}

}  // namespace party
}  // namespace fld
}  // namespace wld
