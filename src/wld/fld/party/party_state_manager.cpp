// A partner's state machine (wld::fld::party::PartyStateManager).

#include <memory>

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "script/game.h"
#include "sys/system.h"
#include "wld/base/model.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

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
    player::GetMario();
    f32 rate = player::IsMoonGravity() ? 0.3f : 1.0f;
    (void)rate;
    if (!m_StepJump) {
        // Moving: segment tests from half a step ahead (the direction m_Dir), down to 5 below
        // and up to 1.2 above the feet, look for a step the partner can hop onto.
        f32 moved = std::sqrt(m_MoveVec.get_z() * m_MoveVec.get_z() + m_MoveVec.get_x() * m_MoveVec.get_x() + 0.0f);
        if (0.0f < moved) {
            f32 rad = m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
            math::Vec3 dir(std::sin(rad), 0.0f, -std::cos(rad));
            math::Vec3 ahead = m_Position + dir * 0.5f;
            CollisionResult result;
            bool low = g_CollisionScene->checkSegment(
                &result,
                CollisionSegment(math::Vec3(ahead.get_x(), ahead.get_y() + 1.2f, ahead.get_z()),
                                 math::Vec3(ahead.get_x(), ahead.get_y() - 5.0f, ahead.get_z())),
                nullptr, state::FOLLOW_COLLISION_MASK);
            (void)low;
            // TODO: the rest of the step tests (0x71005774bc-0x7100577834): the hits are
            // compared with 0.8 of the normal and 0.2 of height, m_StepJump is set and the
            // function runs again for the second hop.
        }
        return;
    }
    // Hopping: the tests 0.75 of the hit width ahead decide whether the hop goes on.
    // TODO: 0x7100577868-0x7100577ec4: on a clear way m_MoveSpeed is reset from m_BaseSpeed,
    // m_StepJump and m_StepJumpUp are cleared and the state changes to Jump; m_LostTime is set
    // from Mario's distance (under 8, then under 4).
    m_StepJump = false;
    m_StepJumpUp = false;
}

// 0x7100577f90
void Party::postCollisionCommon() {
    if (!(m_DrawFlags & chr::DRAW_FLAG_DRAWN) && !(m_StatusFlags & chr::STATUS_NO_HIT_MAP) &&
        !(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_BERO)) &&
        (m_FloatState == nullptr || !m_FloatState->floating)) {
        changeState(STATE_FALL);
    }
    if (static_cast<u32>(m_StateTime) > 7 && m_MoveSpeed >= 0.05f && checkFollowJump()) {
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
    math::Vec3 along(cos * 1.2f - sin * 0.0f, 0.0f, sin * 1.2f + cos * 0.0f);
    rad = m_ModelLoads.m_Model->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    sin = std::sin(rad);
    cos = std::cos(rad);
    math::Vec3 side(cos * 0.0f - sin * 1.2f, 0.0f, sin * 0.0f + cos * 1.2f);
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
