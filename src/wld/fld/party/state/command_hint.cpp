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
extern as::ContextHandle g_HintContext;

namespace state {

CommandHint::CommandHint(const char* name, s32 id) : State(name, id) {}

// 0x7100aa5b20
void CommandHint::enter(Party* party) {
    party->changeAnime("静止", 0.0f, 0, false, false);
    party->m_MoveSpeed = 0.0f;
    // TODO: a copy of the partner's hit object is made here (chr::HitObj's copy constructor,
    // 0x710042d100) and not used, as in Command::enter.
    party->m_JumpFrame = 0;
    for (f32& param : party->m_JumpParams) {
        param = 0.0f;
    }
    party->m_Culled = false;
    // TODO: the byte after m_Culled (0x9a1) is cleared with it.
    party->m_Following = false;
    party->m_StepJump = false;
    // TODO: the byte after m_StepJump (0x2431) is cleared with it.
    party->m_AirTime = 0;
    if ((party->m_StyleFlags & 0x200) != 0) {
        party->changeAnime("静止", 0.0f, 0, false, false);
        party->m_SlitModel->setAnime("静止");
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
