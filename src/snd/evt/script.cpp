#include "snd/evt/evt.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <new>
#include <string>

#include "snd/name.h"
#include "snd/proxy.h"

namespace snd {
namespace evt {

namespace {

// The token ReadToken builds (0x71024f4d28).
char s_Token[0x400];

// Tabs, line ends, spaces and commas separate words.
inline bool IsSeparator(u8 c) { return c == '\t' || c == '\n' || c == '\r' || c == ' ' || c == ','; }

// Allocates a step of the script.
template <typename T>
T* NewFunc(Script* script) {
    return new (snd::Alloc(sizeof(T), ALLOC_ALIGNMENT)) T(script);
}

// Frees the steps parsed so far and marks the script as broken.
inline bool Fail(Script* script) {
    script->DestroyFuncs(script->m_Begin);
    script->m_Begin = nullptr;
    script->m_End = nullptr;
    script->m_Error = true;
    return false;
}

}  // namespace

// FAKE: the null statement keeps clang from taking the destructor for a trivial one, which would
// leave out the store of the vtable pointer that main has.
Script::~Script() {
    ;
}

// 0x710008f57c
Script::Script(Manager* manager, const char* name)
    : Name(name), HandlePtr(), m_Manager(manager), m_Begin(nullptr), m_End(nullptr), m_Current(nullptr),
      m_Locals(), m_Voice(), m_Loops(), m_LoopDepth(0), m_Running(false), m_Finished(false), m_Error(false),
      m_FirstStep(false), m_SeqVoice(), m_Actor(), m_VibVoice() {}

// 0x710008f814
void Script::Parse(const char* text) {
    const char* cursor = text;
    while (*cursor != '\0' && ParseLine(&cursor)) {
    }
}

// 0x710008f9b8
void Script::SetSeqVoice(const Handle& voice) { m_SeqVoice = voice; }

// 0x710008f9cc
void Script::SetVibVoice(const Handle& voice) { m_VibVoice = voice; }

// 0x710008f9e0
void Script::SetActor(const Handle& actor) { m_Actor = actor; }

// 0x710008f9f4
s32 Script::ParseArg(const char* arg) {
    s32 value = 0;
    if (arg[0] == '$') {
        sscanf(arg + 1, "%d", &value);
        return LOCAL_BASE - value;
    }
    if (arg[0] == '#') {
        return FLAG_BASE - m_Manager->GetFlagIndex(arg + 1);
    }
    sscanf(arg, "%d", &value);
    return value;
}

// 0x710008fa8c
s32 Script::ReadArg(const char* arg) {
    s32 value = 0;
    if (arg[0] == '$') {
        sscanf(arg + 1, "%d", &value);
        return LOCAL_BASE - value;
    }
    if (arg[0] == '#') {
        return FLAG_BASE - m_Manager->GetFlagIndex(arg + 1);
    }
    sscanf(arg, "%d", &value);
    return value;
}

// 0x710008fb24
void Script::AddFunc(ScriptFuncBase* func) {
    if (m_Begin == nullptr) {
        m_Begin = func;
        m_End = func;
        return;
    }
    if (func->IsReturn()) {
        // The end of a block: continue after the step that opened it.
        m_End->m_Next = func;
        ScriptFuncBase* ret = m_End->m_Return;
        func->m_Return = ret;
        m_End = ret;
    } else if (m_End->IsBlock()) {
        m_End->m_Jump = func;
        func->m_Return = m_End;
        m_End = func;
    } else {
        m_End->m_Next = func;
        func->m_Return = m_End->m_Return;
        m_End = func;
    }
}

// 0x710008fbdc
void Script::DestroyFuncs(ScriptFuncBase* func) {
    while (func != nullptr) {
        if (func->m_Jump != nullptr) {
            DestroyFuncs(func->m_Jump);
        }
        ScriptFuncBase* next = func->m_Next;
        func->~ScriptFuncBase();
        snd::Free(func);
        func = next;
    }
}

// 0x7100092464
std::string Script::ReadToken(const char** cursor, bool raw) {
    if (*cursor == nullptr) {
        return "";
    }
    s_Token[0] = '\0';
    s32 length = 0;
    while (IsSeparator(**cursor)) {
        (*cursor)++;
    }
    while (**cursor != '\0') {
        u8 c = **cursor;
        if (c < 0x80) {
            if (IsSeparator(c)) {
                (*cursor)++;
                break;
            }
            // A brace ends the word before it and is a word of its own.
            if (length > 0 && (c == '{' || c == '}')) {
                break;
            }
            s_Token[length] = c;
            length++;
            (*cursor)++;
            if (c == '{' || c == '}') {
                break;
            }
        } else if (!raw) {
            // The first byte of a two-byte character.
            s_Token[length] = c;
            (*cursor)++;
            s_Token[length + 1] = **cursor;
            (*cursor)++;
            length += 2;
        } else {
            s_Token[length] = c;
            length++;
            (*cursor)++;
        }
    }
    if (s_Token[0] == '\0') {
        return "";
    }
    s_Token[length] = '\0';
    return std::string(s_Token);
}

// 0x710008fc58
// A statement is a keyword and its arguments in braces ("play { name vol fade }"); "loop" and
// "if" open a block instead ("if { a op b" ... "}"), and "}" ends it. A keyword not known here
// is offered to the parsers added to the manager. On an error the steps parsed so far are freed.
bool Script::ParseLine(const char** cursor) {
    std::string word = ReadToken(cursor, true);
    if (word == "") {
        return false;
    }
    if (word == "}") {
        AddFunc(NewFunc<ScriptFuncReturn>(this));
        return true;
    }
    if (word == "play") {
        ScriptFuncPlay* func = NewFunc<ScriptFuncPlay>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetName(word.c_str());
                state = 2;
                break;
            case 2:
                func->m_Volume = static_cast<f32>(ParseArg(word.c_str()));
                state = 3;
                break;
            case 3:
                func->m_Fade = static_cast<f32>(ParseArg(word.c_str()));
                state = 4;
                break;
            }
        }
    }
    if (word == "bgm_play") {
        ScriptFuncBgmPlay* func = NewFunc<ScriptFuncBgmPlay>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetName(word.c_str());
                state = 2;
                break;
            case 2:
                func->m_Volume = static_cast<f32>(ParseArg(word.c_str()));
                state = 3;
                break;
            case 3:
                func->m_Fade = static_cast<f32>(ParseArg(word.c_str()));
                state = 4;
                break;
            }
        }
    }
    if (word == "bgm_stop") {
        ScriptFuncBgmStop* func = NewFunc<ScriptFuncBgmStop>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->m_Fade = static_cast<f32>(ParseArg(word.c_str()));
                state = 2;
                break;
            }
        }
    }
    if (word == "bgm_pause") {
        ScriptFuncBgmPause* func = NewFunc<ScriptFuncBgmPause>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->m_Fade = static_cast<f32>(ParseArg(word.c_str()));
                state = 2;
                break;
            }
        }
    }
    if (word == "bgm_resume") {
        ScriptFuncBgmResume* func = NewFunc<ScriptFuncBgmResume>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->m_Fade = static_cast<f32>(ParseArg(word.c_str()));
                state = 2;
                break;
            }
        }
    }
    if (word == "bgm_silent") {
        ScriptFuncBgmSilent* func = NewFunc<ScriptFuncBgmSilent>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->m_Rate = static_cast<f32>(ParseArg(word.c_str()));
                state = 2;
                break;
            case 2:
                func->m_Fade = static_cast<f32>(ParseArg(word.c_str()));
                state = 3;
                break;
            }
        }
    }
    if (word == "slot_vol") {
        ScriptFuncSlotVol* func = NewFunc<ScriptFuncSlotVol>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetName(word.c_str());
                state = 2;
                break;
            case 2:
                func->m_Volume = static_cast<f32>(ParseArg(word.c_str()));
                state = 3;
                break;
            case 3:
                func->m_Fade = static_cast<f32>(ParseArg(word.c_str()));
                state = 4;
                break;
            }
        }
    }
    if (word == "slot_lpf") {
        ScriptFuncSlotLpf* func = NewFunc<ScriptFuncSlotLpf>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetName(word.c_str());
                state = 2;
                break;
            case 2:
                func->m_Rate = static_cast<f32>(ParseArg(word.c_str()));
                state = 3;
                break;
            case 3:
                func->m_Fade = static_cast<f32>(ParseArg(word.c_str()));
                state = 4;
                break;
            }
        }
    }
    if (word == "event") {
        ScriptFuncEvent* func = NewFunc<ScriptFuncEvent>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetName(word.c_str());
                state = 2;
                break;
            }
        }
    }
    if (word == "wait") {
        ScriptFuncWait* func = NewFunc<ScriptFuncWait>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetTime(ParseArg(word.c_str()));
                state = 2;
                break;
            }
        }
    }
    if (word == "loop") {
        ScriptFuncLoop* func = NewFunc<ScriptFuncLoop>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetCount(ReadArg(word.c_str()));
                return true;
            }
        }
    }
    if (word == "set") {
        ScriptFuncSet* func = NewFunc<ScriptFuncSet>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetVar(ReadArg(word.c_str()));
                state = 2;
                break;
            case 2:
                func->SetValue(ReadArg(word.c_str()));
                state = 3;
                break;
            }
        }
    }
    if (word == "add") {
        ScriptFuncAdd* func = NewFunc<ScriptFuncAdd>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetVar(ReadArg(word.c_str()));
                state = 2;
                break;
            case 2:
                func->SetValue(ReadArg(word.c_str()));
                state = 3;
                break;
            }
        }
    }
    if (word == "sub") {
        ScriptFuncSub* func = NewFunc<ScriptFuncSub>(this);
        AddFunc(func);
        s32 state = 0;
        while (true) {
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            if (word == "}") {
                return true;
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetVar(ReadArg(word.c_str()));
                state = 2;
                break;
            case 2:
                func->SetValue(ReadArg(word.c_str()));
                state = 3;
                break;
            }
        }
    }
    if (word == "if") {
        ScriptFuncIf* func = NewFunc<ScriptFuncIf>(this);
        AddFunc(func);
        for (s32 state = 0;;) {
            if (state > 3) {
                break;
            }
            word = ReadToken(cursor, true);
            if (word == "") {
                return Fail(this);
            }
            switch (state) {
            case 0:
                if (word != "{") {
                    return Fail(this);
                }
                state = 1;
                break;
            case 1:
                func->SetLhs(ReadArg(word.c_str()));
                state = 2;
                break;
            case 2:
                func->SetOp(word.c_str());
                state = 3;
                break;
            case 3:
                func->SetRhs(ReadArg(word.c_str()));
                state = 4;
                break;
            }
        }
        return true;
    }
    // FIXME: the parsers are kept in the manager's list of steps (see RegisterScriptParsers).
    IScriptParser* parser = nullptr;
    for (IScriptParser* next = reinterpret_cast<IScriptParser*>(m_Manager->m_ScriptFuncs.Front());
         next != nullptr;) {
        IScriptParser* it = next;
        next = it->m_Link.next;
        if (it->GetName() == word) {
            parser = it;
            break;
        }
    }
    if (parser == nullptr) {
        return true;
    }
    for (s32 phase = 0;;) {
        word = ReadToken(cursor, true);
        if (word == "") {
            break;
        }
        if (parser->Parse(this, phase++, word) == IScriptParser::PARSE_DONE) {
            return true;
        }
    }
    return Fail(this);
}

void Script::Update() {
    if (!m_Running || m_Finished) {
        return;
    }
    while (m_Current != nullptr) {
        m_Current->m_Script = this;
        ScriptFuncBase* next;
        switch (m_Current->Execute(m_FirstStep)) {
        case ScriptFuncBase::RESULT_RETURN:
            next = m_Current->m_Return;
            break;
        case ScriptFuncBase::RESULT_NEXT:
            next = m_Current->m_Next;
            break;
        case ScriptFuncBase::RESULT_JUMP:
            next = m_Current->m_Jump;
            break;
        case ScriptFuncBase::RESULT_WAIT:
            m_FirstStep = false;
        default:
            if (m_Current != nullptr) {
                return;
            }
            m_Running = false;
            m_Finished = true;
            return;
        }
        m_FirstStep = true;
        m_Current = next;
    }
    m_Running = false;
    m_Finished = true;
}

void Script::Assign(const Script& script) {
    m_Begin = script.m_Begin;
    m_End = script.m_End;
    m_Running = false;
}

void Script::Start() {
    if (m_Current == nullptr) {
        m_Current = m_Begin;
    }
    m_LoopDepth = 0;
    m_FirstStep = true;
    m_Running = true;
    m_Finished = false;
}

bool Script::IsRunning() const { return m_Current != nullptr; }

s32 Script::GetLocal(s32 index) const { return m_Locals[index]; }

s32 Script::GetVar(s32 arg) {
    if (arg <= FLAG_BASE) {
        Handle flag = m_Manager->GetFlag(FLAG_BASE - arg);
        return static_cast<EventFlag*>(flag.GetPtr())->m_Value;
    }
    if (arg <= LOCAL_BASE) {
        return m_Locals[static_cast<u32>(LOCAL_BASE - arg)];
    }
    return arg;
}

void Script::SetVar(s32 arg, s32 value) {
    value = std::min(std::max(value, -0x8000), 0x7fff);
    if (arg <= FLAG_BASE) {
        Handle flag = m_Manager->GetFlag(FLAG_BASE - arg);
        static_cast<EventFlag*>(flag.GetPtr())->m_Value = value;
    } else if (arg <= LOCAL_BASE) {
        m_Locals[static_cast<u32>(LOCAL_BASE - arg)] = value;
    }
}

}  // namespace evt
}  // namespace snd
