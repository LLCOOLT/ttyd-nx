// A partner's CommandHint state (wld::fld::party::state::CommandHint): the partner stops and
// gives its hint, and goes back to staying once the hint script has ended.

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/script.h"
#include "wld/fld/party/party.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {

/** Starts the hint script (src/wld/fld/party/party_hint.cpp). */
void StartHintCommand();
// The thread "party_hint_command" of the hint script.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) as::ContextHandle g_HintContext;

// Three steps of SelectHint's script condition (src/wld/fld/party/party_hint.cpp).
// FAKE: functions of their own for what the game has inlined; the file they belong to is not known.
as::Script* FindHintScript(const as::ScriptHandle& handle);
as::ScriptHandle GetHintScript(const as::ScriptHandle& handle);
void RunHintContext(const as::ContextHandle& context, bool* result);

/** The script of `handle` while it is registered in the handle table: ScriptHandle(handle.get()).get(). */
as::Script* FindHintScript(const as::ScriptHandle& handle) {
    if (handle.m_Index != as::HandlePtr::INVALID_INDEX) {
        as::HandleEntry& entry = as::g_HandleTable[handle.m_Index];
        as::Script* script = static_cast<as::Script*>(entry.ptr);
        if (script == nullptr) {
            goto none;
        }
        if (entry.serial != handle.m_Serial) {
            goto none;
        }
        u32 index = script->m_HandleIndex;
        // FAKE: its own return; the other failed tests share the exit below.
        if (index == as::HandlePtr::INVALID_INDEX) {
            return nullptr;
        }
        if (as::g_HandleTable[index].ptr != script) {
            goto none;
        }
        return script;
    }
none:
    return nullptr;
}

/** A new handle to the script of `handle`. */
as::ScriptHandle GetHintScript(const as::ScriptHandle& handle) {
    return as::ScriptHandle(handle.get());
}

/** Runs the thread of a hint's condition; `result` gets what its function returns. */
void RunHintContext(const as::ContextHandle& context, bool* result) {
    if (context.get() == nullptr) {
        return;
    }
    as::g_Manager->executeContext(context, result);
}

namespace state {

CommandHint::CommandHint(const char* name, s32 id) : PartyState(name, id) {}

/** The partner stands still and tells its hint. */
void CommandHint::enter(Party* party) {
    party->changeAnime("静止", 0, 0.0f, false, false);
    party->m_MoveSpeed = 0.0f;
    StopJump(party);
    if ((party->m_StyleFlags & chr::STYLE_SLIT_MODE) != 0) {
        party->changeAnime("静止", 0, 0.0f, false, false);
        party->m_SlitModel->setAnime("静止", true);
    }
    party->m_StayTime = 0;
    party->m_StatusFlags |= chr::STATUS_GROUND;
    StartHintCommand();
}

/** Back to standing once the hint is over. */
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
