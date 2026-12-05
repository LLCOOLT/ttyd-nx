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

}  // namespace

// FAKE: the null statement keeps clang from taking the destructor for a trivial one, which would
// leave out the store of the vtable pointer that main has.
Script::~Script() {
    ;
}

// 0x710008f57c
Script::Script(Manager* manager, const char* name)
    // The constructor clears the byte at 0x7a too.
    : Name(name), HandlePtr(), m_Manager(manager), m_Begin(nullptr), m_End(nullptr), m_Current(nullptr),
      m_Locals(), m_Voice(), m_Loops(), m_LoopDepth(0), m_Running(false), m_Finished(false), pad_7a(),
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
        return std::string();
    }
    s_Token[0] = '\0';
    while (IsSeparator(**cursor)) {
        (*cursor)++;
    }
    s32 length = 0;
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
            s_Token[length++] = c;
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
            s_Token[length++] = c;
            (*cursor)++;
        }
    }
    if (s_Token[0] == '\0') {
        return std::string();
    }
    s_Token[length] = '\0';
    return std::string(s_Token);
}

// 0x710008fc58
// TODO: drafted from the keyword order and the steps it builds; the 10 KB original was not
// followed branch by branch (the parser registry lookup at the end in particular).
bool Script::ParseLine(const char** cursor) {
    std::string word = ReadToken(cursor, true);
    if (word.empty()) {
        return false;
    }
    if (word == "}") {
        AddFunc(NewFunc<ScriptFuncReturn>(this));
        return true;
    }
    if (word == "play") {
        ScriptFuncPlay* func = NewFunc<ScriptFuncPlay>(this);
        func->SetName(ReadToken(cursor, false).c_str());
        func->m_Volume = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        func->m_Fade = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "bgm_play") {
        ScriptFuncBgmPlay* func = NewFunc<ScriptFuncBgmPlay>(this);
        func->SetName(ReadToken(cursor, false).c_str());
        func->m_Volume = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        func->m_Fade = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "bgm_stop") {
        ScriptFuncBgmStop* func = NewFunc<ScriptFuncBgmStop>(this);
        func->m_Fade = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "bgm_pause") {
        ScriptFuncBgmPause* func = NewFunc<ScriptFuncBgmPause>(this);
        func->m_Fade = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "bgm_resume") {
        ScriptFuncBgmResume* func = NewFunc<ScriptFuncBgmResume>(this);
        func->m_Fade = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "bgm_silent") {
        ScriptFuncBgmSilent* func = NewFunc<ScriptFuncBgmSilent>(this);
        func->m_Rate = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        func->m_Fade = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "slot_vol") {
        ScriptFuncSlotVol* func = NewFunc<ScriptFuncSlotVol>(this);
        func->SetName(ReadToken(cursor, false).c_str());
        func->m_Volume = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        func->m_Fade = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "slot_lpf") {
        ScriptFuncSlotLpf* func = NewFunc<ScriptFuncSlotLpf>(this);
        func->SetName(ReadToken(cursor, false).c_str());
        func->m_Rate = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        func->m_Fade = static_cast<f32>(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "event") {
        ScriptFuncEvent* func = NewFunc<ScriptFuncEvent>(this);
        func->SetName(ReadToken(cursor, false).c_str());
        AddFunc(func);
        return true;
    }
    if (word == "wait") {
        ScriptFuncWait* func = NewFunc<ScriptFuncWait>(this);
        func->SetTime(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "loop") {
        ScriptFuncLoop* func = NewFunc<ScriptFuncLoop>(this);
        func->SetCount(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        // The block opens with "{".
        return ReadToken(cursor, false) == "{";
    }
    if (word == "if") {
        ScriptFuncIf* func = NewFunc<ScriptFuncIf>(this);
        func->SetLhs(ReadArg(ReadToken(cursor, false).c_str()));
        func->SetOp(ReadToken(cursor, false).c_str());
        func->SetRhs(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return ReadToken(cursor, false) == "{";
    }
    if (word == "set") {
        ScriptFuncSet* func = NewFunc<ScriptFuncSet>(this);
        func->SetVar(ReadArg(ReadToken(cursor, false).c_str()));
        func->SetValue(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "add") {
        ScriptFuncAdd* func = NewFunc<ScriptFuncAdd>(this);
        func->SetVar(ReadArg(ReadToken(cursor, false).c_str()));
        func->SetValue(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    if (word == "sub") {
        ScriptFuncSub* func = NewFunc<ScriptFuncSub>(this);
        func->SetVar(ReadArg(ReadToken(cursor, false).c_str()));
        func->SetValue(ReadArg(ReadToken(cursor, false).c_str()));
        AddFunc(func);
        return true;
    }
    // TODO: the statements of the parsers added with Manager::AddParser: each parser whose
    // GetName() equals `word` gets Parse(this, 0, word), then Parse(this, 1, <next word>).
    return false;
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
