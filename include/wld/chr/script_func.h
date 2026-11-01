#pragma once

// A script function a character runs for one of its actions (0x70 bytes; the class has no RTTI).
// The NPC keeps one per action type; the npc Switch* natives replace them.

#include <string>

#include "angelscript.h"
#include "as/handle.h"
#include "types.h"

class CScriptAny;

namespace wld {
namespace chr {

class ScriptFunc {
public:
    // Sets the function `funcName` of `script` ("void <funcName>(void)" unless `arg` is given);
    // `category` names the slot in messages (0x710050eb48).
    void set(const char* category, const char* funcName, const as::ScriptHandle& script, bool enable,
             bool withArg, CScriptAny* arg);

    u8 pad_0[0x18];
    std::string m_FuncName;    // 0x18
    u8 pad_30[0x38 - 0x30];
    as::ScriptHandle m_Script;  // 0x38
    u8 pad_50[0x70 - 0x50];
};

}  // namespace chr
}  // namespace wld
