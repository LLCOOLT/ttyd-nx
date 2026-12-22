// A partner's Fall state (wld::fld::party::state::Fall).

#include <cstring>
#include <string_view>

#include "sys/time/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Fall::Fall(const char* name, s32 id) : State(name, id), m_Time(0.0f), m_AnimeTime(0.0f), m_ChangeAnime(false) {}

void Fall::postCollision(Party* party) {
    if (!party->isDrawn()) {
        return;
    }
    party->changeState(std::strcmp(party->m_Name, "P_KPAO") == 0 ? STATE_LANDING : STATE_STAY);
}

// 0x7100573690
void Fall::enter(Party* party) {
    // Main copies the collision object and resets the copy (not the object).
    chr::HitObj hitObj(*party->m_HitObj);
    hitObj.isResolved = false;
    hitObj.m_Rising = false;
    hitObj.m_Airborne = true;
    for (s32 i = 0; i < 5; i++) {
        hitObj.pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    hitObj.pushCount = 0;
    const chr::JumpData* data = party->m_Jump.data;
    std::memcpy(party->m_Jump.params, data->fallParams, sizeof(party->m_Jump.params));
    party->m_Jump.step = 0;
    party->m_AirTime = 0;
    party->m_Following = true;
    party->m_FollowJump = false;
    party->m_Jump.falling = true;
    base::State<Party>* prev = party->m_StateManager->m_Prev;
    if (prev == nullptr || prev->m_Id != STATE_JUMP) {
        m_ChangeAnime = true;
    }
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("ジャンプ下り", 0, 0.0f, false, false);
        party->m_SlitModel->setAnime("ジャンプ下り", true);
        m_ChangeAnime = false;
    }
    m_Time = 0.0f;
    m_AnimeTime = 0.0f;
    party->m_StatusFlags = (party->m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL)) |
                           chr::STATUS_JUMP | chr::STATUS_FALL;
}

// 0x71005737ac
void Fall::update(Party* party) {
    player::Player* mario = player::GetMario();
    bool stopped = mario->m_StopWait->isStop();
    sys::time::Timer& timer = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD];
    if (!stopped) {
        m_Time += timer.m_Rate;
    }
    m_AnimeTime += timer.m_Rate;
    if (m_ChangeAnime && m_AnimeTime > 2.0f) {
        base::State<Party>* prev = party->m_StateManager->m_Prev;
        if (prev == nullptr || prev->m_Id != STATE_JUMP) {
            party->changeAnime("ジャンプ下り", 0, 0.0f, false, false);
            m_ChangeAnime = false;
        }
    }
    bool notJumpAnime = std::string_view(party->m_ModelLoads.m_AnimeNames[0].c_str()) != "ジャンプ";
    base::State<Party>* prev = party->m_StateManager->m_Prev;
    if (prev != nullptr &&
        !(((prev->m_Id != STATE_JUMP) | !(party->m_Jump.params[0] < player::g_MoveWork.jumpFallSpeed)) ||
          notJumpAnime)) {
        party->changeAnime("ジャンプ下り", 0, 0.0f, false, false);
        m_ChangeAnime = false;
    }
    if (m_Time > 320.0f) {
        party->returnToTarget();
    }
    ApplyMoonAnimeSpeed(party);
}

void Fall::exit(Party* party) {
    if (!party->m_KeepHidden && m_AnimeTime > 4.0f && !party->m_StopRequest.get()) {
        party->updateDispModel(true);
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
