// A partner's state machine (wld::fld::party::PartyStateManager).

#include <memory>

#include <cmath>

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

// 0x7100577390
void Party::checkStep() {
    if (m_FloatState != nullptr && m_FloatState->floating) {
        return;
    }
    m_LostTime = 0.0f;
    f32 rate = player::GetMario()->isMoonGravity() ? 0.3f : 1.0f;
    const u64 mask = 0x0213b6e080318b0dULL;
    CollisionResult res;
    if (m_StepJump) {
        f32 rad = m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        math::Vec3 dir(std::sin(rad), 0.0f, -std::cos(rad));
        bool nearMario = false;
        f32 stepDist = 0.0f;
        while (stepDist < 10.0f) {
            math::Vec3 base = m_Position + dir * stepDist;
            stepDist += 1.0f;
            res = CollisionResult();
            if (!g_CollisionScene->checkSegment(
                    &res,
                    CollisionSegment(base + math::Vec3(0.0f, 0.5f, 0.0f), base + math::Vec3(0.0f, -5.0f, 0.0f)),
                    nullptr, mask)) {
                if (stepDist > 1.0f) {
                    math::Vec3 start = m_Position + math::Vec3(0.0f, 1.8f, 0.0f);
                    res = CollisionResult();
                    if (!g_CollisionScene->checkSegment(
                            &res, CollisionSegment(start, start + dir * (m_HitWidth * 0.75f)), nullptr, mask)) {
                        m_StepJumpUp = true;
                        return;
                    }
                    goto after_mario;
                }
                player::Player* mario = player::g_Manager->find("mario");
                if (mario != nullptr) {
                    f32 d = math::Vec3(m_Position.get_x() - mario->m_Position.get_x(), 0.0f,
                                       m_Position.get_z() - mario->m_Position.get_z())
                                .Length();
                    if (d < 4.0f) {
                        m_BaseSpeed = rate * 0.3f;
                        nearMario = true;
                        goto after_mario_set;
                    }
                }
                goto after_mario;
            }
        }
        goto after_mario_set;
    after_mario:
        m_BaseSpeed = rate * 0.45f;
    after_mario_set:
        {
            math::Vec3 start = m_Position + math::Vec3(0.0f, 1.2f, 0.0f);
            res = CollisionResult();
            if (g_CollisionScene->checkSegment(
                    &res, CollisionSegment(start, start + dir * (m_HitWidth * 0.75f)), nullptr, mask) &&
                res.m_Hit.m_Normal.get_y() < 0.8f) {
                f32 dist0 = res.m_Distance;
                res = CollisionResult();
                if (g_CollisionScene->checkSegment(
                        &res, CollisionSegment(start, start + dir * (m_HitWidth * 0.75f)), nullptr, mask) &&
                    res.m_Hit.m_Normal.get_y() < 0.8f && std::fabs(dist0 - res.m_Distance) > 0.2f) {
                    m_StepJump = false;
                    m_StepJumpUp = false;
                    return;
                }
            }
        }
        if (!nearMario) {
            math::Vec3 start = m_Position + math::Vec3(0.0f, 1.8f, 0.0f);
            res = CollisionResult();
            if (g_CollisionScene->checkSegment(
                    &res, CollisionSegment(start, start + dir * (m_HitWidth * 0.75f)), nullptr, mask)) {
                m_BaseSpeed = rate * 0.45f;
                math::Vec3 high = m_Position + math::Vec3(0.0f, 3.5f, 0.0f);
                res = CollisionResult();
                if (g_CollisionScene->checkSegment(
                        &res, CollisionSegment(high, high + dir * (m_HitWidth * 0.75f)), nullptr, mask)) {
                    m_StepJump = false;
                    m_StepJumpUp = false;
                    return;
                }
            }
        }
        res = CollisionResult();
        if (g_CollisionScene->checkSegment(&res,
                                           CollisionSegment(m_Position + math::Vec3(0.0f, 4.0f, 0.0f),
                                                            m_Position + math::Vec3(0.0f, 0.1f, 0.0f)),
                                           nullptr, mask)) {
            m_StepJump = false;
            m_StepJumpUp = false;
            return;
        }
        m_StepJump = false;
        m_StepJumpUp = false;
        m_MoveSpeed = m_BaseSpeed;
        changeState(STATE_JUMP);
        if (!m_StepCheckRecursive) {
            m_StepCount = 0;
        }
        m_StepCheckRecursive = false;
        return;
    } else {
        f32 moved = math::Vec3(m_MoveVec.get_z(), 0.0f, m_MoveVec.get_x()).Length();
        if (moved > 0.0f) {
            f32 rad = m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
            math::Vec3 dir(std::sin(rad), 0.0f, -std::cos(rad));
            dir.Normalize();
            math::Vec3 ahead = m_Position + dir * 0.5f;
            math::Vec3 step = dir * 0.1f;
            res = CollisionResult();
            bool hit0 = g_CollisionScene->checkSegment(
                &res, CollisionSegment(ahead + math::Vec3(0.0f, 1.2f, 0.0f), ahead + math::Vec3(0.0f, -5.0f, 0.0f)),
                nullptr, mask);
            res = CollisionResult();
            bool hit1 = g_CollisionScene->checkSegment(
                &res,
                CollisionSegment(ahead + math::Vec3(0.0f, 1.2f, 0.0f) + step,
                                 ahead + math::Vec3(0.0f, -5.0f, 0.0f) + step),
                nullptr, mask);
            if (!hit0 && !hit1) {
                m_StepJump = true;
                checkStep();
                return;
            }
            math::Vec3 ahead2 = m_Position + step;
            res = CollisionResult();
            bool hit2 = g_CollisionScene->checkSegment(
                &res, CollisionSegment(ahead2 + math::Vec3(0.0f, 1.2f, 0.0f), ahead2 + math::Vec3(0.0f, -5.0f, 0.0f)),
                nullptr, mask);
            res = CollisionResult();
            bool hit3 = g_CollisionScene->checkSegment(
                &res,
                CollisionSegment(ahead2 + math::Vec3(0.0f, 1.2f, 0.0f) + dir * 0.5f,
                                 ahead2 + math::Vec3(0.0f, -5.0f, 0.0f) + dir * 0.5f),
                nullptr, mask);
            if (!hit2 && !hit3) {
                m_StepJump = true;
                checkStep();
                return;
            }
        }
    }
    f32 rad = m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    math::Vec3 dir(std::sin(rad), 0.0f, -std::cos(rad));
    math::Vec3 start = m_Position + math::Vec3(0.0f, 1.8f, 0.0f);
    res = CollisionResult();
    bool c0 = g_CollisionScene->checkSegment(&res, CollisionSegment(start, start + dir * (m_HitWidth * 0.75f)), nullptr,
                                             mask);
    f32 radCam0 = wld::GetCamDir() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    math::Vec3 side0(std::sin(radCam0) * 0.5f, 0.0f, -std::cos(radCam0) * 0.5f);
    res = CollisionResult();
    bool c1 = g_CollisionScene->checkSegment(
        &res, CollisionSegment(start + side0, start + side0 + dir * (m_HitWidth * 0.75f)), nullptr, mask);
    f32 radCam1 = wld::GetCamDir() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    math::Vec3 side1(-std::sin(radCam1) * 0.5f, 0.0f, std::cos(radCam1) * 0.5f);
    res = CollisionResult();
    bool c2 = g_CollisionScene->checkSegment(
        &res, CollisionSegment(start + side1, start + side1 + dir * (m_HitWidth * 0.75f)), nullptr, mask);
    if (c0 || c1 || c2) {
        player::Player* mario = player::g_Manager->find("mario");
        f32 d = math::Vec3(mario->m_Position.get_x() - m_Position.get_x(), 0.0f,
                           mario->m_Position.get_z() - m_Position.get_z())
                    .Length();
        if (d < 8.0f) {
            m_LostTime = 8.0f;
            return;
        }
        if (m_StepCount >= 3) {
            m_StepCheckRecursive = true;
            m_LostTime = 12.0f;
            return;
        }
        f32 moved2 = math::Vec3(m_MoveVec.get_x(), 0.0f, m_MoveVec.get_z()).Length();
        if (moved2 > 0.0f) {
            m_StepCount++;
            m_StepJump = true;
            m_StepCheckRecursive = true;
            m_BaseSpeed = rate * 0.45f;
            checkStep();
            return;
        }
    }
    if (!m_StepCheckRecursive) {
        m_StepCount = 0;
    }
    m_StepCheckRecursive = false;
}

// 0x7100577f90
void Party::postCollisionCommon() {
    if (!(m_DrawFlags & chr::DRAW_FLAG_DRAWN) && !(m_StatusFlags & chr::STATUS_NO_HIT_MAP) &&
        !(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_BERO)) &&
        (m_FloatState == nullptr || !m_FloatState->floating)) {
        changeState(STATE_FALL);
    }
    if (static_cast<u32>(m_StateTime) > 7 && !(m_MoveSpeed < 0.05f) && checkFollowJump()) {
        m_FollowJumpCount++;
        changeState(STATE_JUMP);
    }
}

// 0x7100578120
void Party::checkSlitMode() {
    player::Player* mario = player::GetMario();
    if (mario == nullptr) {
        return;
    }
    if (mario->m_Pera->m_Type == chr::PERA_SLIT) {
        base::State<player::Player>* marioState = mario->m_StateManager->m_Current;
        if (!(m_StyleFlags & chr::STYLE_SLIT_MODE) &&
            (marioState == nullptr || marioState->m_Id != player::STATE_SLIT_MODE_END) &&
            !player::Player::isRunning(m_DamageEvent)) {
            changeState(STATE_BEGIN_SLIT_MODE);
            return;
        }
        if (marioState == nullptr || marioState->m_Id != player::STATE_SLIT_MODE_END) {
            return;
        }
    }
    if (!(m_StyleFlags & chr::STYLE_SLIT_MODE)) {
        return;
    }
    // Out of the gap once neither side is closed: two segments either way along the camera,
    // 1.2 either side of the partner.
    math::Vec3 pos(m_Position.get_x() + 0.0f, m_Position.get_y() + 2.0f, m_Position.get_z() + 0.0f);
    f32 rad = m_ModelLoads.m_Model->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 sin = std::sin(rad);
    f32 cos = std::cos(rad);
    math::Vec3 along(nn::util::neon::VectorSetLanes(cos * 1.2f - sin * 0.0f, 0.0f, sin * 1.2f + cos * 0.0f));
    rad = m_ModelLoads.m_Model->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    sin = std::sin(rad);
    cos = std::cos(rad);
    math::Vec3 side(nn::util::neon::VectorSetLanes(cos * 0.0f - sin * 1.2f, 0.0f, sin * 0.0f + cos * 1.2f));
    math::Vec3 front = pos + side;
    math::Vec3 back = pos - side;
    CollisionResult results[4];
    bool frontOut = g_CollisionScene->checkSegment(&results[0], CollisionSegment(front, front + along), nullptr,
                                                   getCollisionMask());
    bool frontIn = g_CollisionScene->checkSegment(&results[1], CollisionSegment(front, front - along), nullptr,
                                                  getCollisionMask());
    bool backOut = g_CollisionScene->checkSegment(&results[2], CollisionSegment(back, back + along), nullptr,
                                                  getCollisionMask());
    bool backIn = g_CollisionScene->checkSegment(&results[3], CollisionSegment(back, back - along), nullptr,
                                                 getCollisionMask());
    if (frontOut && frontIn) {
        return;
    }
    if (backOut & backIn) {
        return;
    }
    changeState(STATE_END_SLIT_MODE);
}

}  // namespace party
}  // namespace fld
}  // namespace wld
