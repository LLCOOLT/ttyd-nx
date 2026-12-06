// A partner's CommandHint state (wld::fld::party::state::CommandHint): the partner stops and
// gives its hint, and goes back to staying once the hint script has ended.

#include "as/context.h"
#include "wld/fld/party/party.h"
#include "wld/fld/party/state.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {

// Starts the hint script (src/unknown/7100aa3148.cpp, 0x7100aa3700).
void StartHintCommand();
// The thread "party_hint_command" of the hint script (0x7102616c78).
extern __attribute__((visibility("hidden"))) as::ContextHandle g_HintContext;

namespace state {

CommandHint::CommandHint(const char* name, s32 id) : State(name, id) {}

// 0x7100aa5b20
void CommandHint::enter(Party* party) {
    party->changeAnime("静止", 0.0f, 0, false, false);
    party->m_MoveSpeed = 0.0f;
    // A copy of the partner's collision object is made and not used (as in Command::enter).
    chr::HitObj hitObj(*party->m_HitObj);
    // FIXME: main stores the frame alone and the four parameters as two 8-byte stores (each
    // with its own address); here MemCpyOpt merges the five into one memset (stp + str).
    party->m_Jump.step = 0;
    for (f32& param : party->m_Jump.params) {
        param = 0.0f;
    }
    party->m_Jump.falling = false;
    party->m_Jump.started = false;
    party->m_Following = false;
    party->m_StepJump = false;
    party->m_StepJumpUp = false;
    party->m_AirTime = 0;
    if ((party->m_StyleFlags & 0x200) != 0) {
        party->changeAnime("静止", 0.0f, 0, false, false);
        party->m_SlitModel->setAnime("静止", true);
    }
    party->m_StayTime = 0;
    party->m_StatusFlags |= 1;
    StartHintCommand();
}

// 0x7100aa5c00
void CommandHint::update(Party* party) {
    as::Context* hint = g_HintContext.get();
    if (hint != nullptr && hint->m_State == as::Context::STATE_RUNNING) {
        return;
    }
    party->changeState(STATE_STAY);
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
