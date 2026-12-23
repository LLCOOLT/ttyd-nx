#include <new>
#include <string>

#include "snd/evt/evt.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"

namespace snd {
namespace evt {

// FIXME: the parsers go into the list of script steps (Manager::AddScriptFunc), so
// IScriptParser is likely a ScriptFuncBase.
// 0x7100093340
void RegisterScriptParsers() {
    snd::Manager::s_Instance->m_EvtManager->AddScriptFunc(reinterpret_cast<ScriptFuncBase*>(
        new (snd::Alloc(sizeof(ScriptParserPrintMsg), ALLOC_ALIGNMENT)) ScriptParserPrintMsg()));
    snd::Manager::s_Instance->m_EvtManager->AddScriptFunc(reinterpret_cast<ScriptFuncBase*>(
        new (snd::Alloc(sizeof(ScriptParserPrintVal), ALLOC_ALIGNMENT)) ScriptParserPrintVal()));
}

// The command's name in the sound scripts.
// 0x7100093404
std::string ScriptParserPrintMsg::GetName() const { return "print_msg"; }

// Reads a "print_msg" command: makes its step, then takes the message.
// 0x7100093428
IScriptParser::ParseResult ScriptParserPrintMsg::Parse(Script* script, s32 phase, const std::string& arg) {
    switch (phase) {
    case 0:
        script->AddFunc(new (snd::Alloc(sizeof(ScriptFuncPrintMsg), ALLOC_ALIGNMENT)) ScriptFuncPrintMsg(script));
        return PARSE_MORE;
    case 1:
        static_cast<ScriptFuncPrintMsg*>(script->m_End)->m_Message = arg;
        return PARSE_DONE;
    default:
        return PARSE_MORE;
    }
}

// Prints nothing in this version.
// 0x7100093548
ScriptFuncBase::Result ScriptFuncPrintMsg::Execute(bool first) { return RESULT_NEXT; }

// The command's name in the sound scripts.
// 0x7100093554
std::string ScriptParserPrintVal::GetName() const { return "print_val"; }

// Reads a "print_val" command: makes its step, then takes the value to print.
// 0x7100093578
IScriptParser::ParseResult ScriptParserPrintVal::Parse(Script* script, s32 phase, const std::string& arg) {
    switch (phase) {
    case 0:
        script->AddFunc(new (snd::Alloc(sizeof(ScriptFuncPrintVal), ALLOC_ALIGNMENT)) ScriptFuncPrintVal(script));
        return PARSE_MORE;
    case 1: {
        ScriptFuncPrintVal* func = static_cast<ScriptFuncPrintVal*>(script->m_End);
        func->m_Arg = script->ParseArg(arg.c_str());
        return PARSE_DONE;
    }
    default:
        return PARSE_MORE;
    }
}

// Prints nothing in this version.
// 0x7100093630
ScriptFuncBase::Result ScriptFuncPrintVal::Execute(bool first) { return RESULT_NEXT; }

}  // namespace evt
}  // namespace snd
