#include "snd/evt/evt.h"

#include <string.h>

#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/target/base.h"

namespace snd {
namespace evt {

namespace {

// A float argument of a step: at or below Script::LOCAL_BASE it names a local variable.
inline f32 GetFloatArg(Script* script, f32 arg) {
    if (arg <= static_cast<f32>(Script::LOCAL_BASE)) {
        return static_cast<f32>(script->GetLocal(static_cast<s32>(static_cast<f32>(Script::LOCAL_BASE) - arg)));
    }
    return arg;
}

}  // namespace

// Sets the name of the sound to play.
// 0x7100092838
void ScriptFuncPlay::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

// Plays the sound, at the script's actor when it has one.
// 0x7100092848
ScriptFuncBase::Result ScriptFuncPlay::Execute(bool first) {
    if (m_Name[0] == '\0') {
        return RESULT_NEXT;
    }
    f32 volume = GetFloatArg(m_Script, m_Volume);
    f32 fade = GetFloatArg(m_Script, m_Fade);
    VoiceHandle voice;
    if (m_Script->m_Actor.isValid()) {
        voice = se::Play("", m_Name, m_Script->m_Actor, Fade(fade), 0.0f, volume / 100.0f);
    } else {
        voice = se::Play("", m_Name, Fade(fade), 0.0f, volume / 100.0f);
    }
    m_Script->m_Voice = voice;
    return RESULT_NEXT;
}

// Sets the name of the music to play.
// 0x71000929e8
void ScriptFuncBgmPlay::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

// Plays the music. The step's volume is in percent.
// 0x71000929f8
ScriptFuncBase::Result ScriptFuncBgmPlay::Execute(bool first) {
    if (m_Name[0] != '\0') {
        f32 volume = GetFloatArg(m_Script, m_Volume);
        f32 fade = GetFloatArg(m_Script, m_Fade);
        bgm::Play(m_Name, fade, 0.0f, volume / 100.0f, 0);
    }
    return RESULT_NEXT;
}

// Stops the music.
// 0x7100092ab8
ScriptFuncBase::Result ScriptFuncBgmStop::Execute(bool first) {
    bgm::Stop(GetFloatArg(m_Script, m_Fade));
    return RESULT_NEXT;
}

// Pauses the music.
// 0x7100092b08
ScriptFuncBase::Result ScriptFuncBgmPause::Execute(bool first) {
    bgm::Pause(GetFloatArg(m_Script, m_Fade));
    return RESULT_NEXT;
}

// Goes on with paused music.
// 0x7100092b58
ScriptFuncBase::Result ScriptFuncBgmResume::Execute(bool first) {
    bgm::ResumePause(GetFloatArg(m_Script, m_Fade));
    return RESULT_NEXT;
}

// Turns the music down to the step's percentage.
// 0x7100092ba8
ScriptFuncBase::Result ScriptFuncBgmSilent::Execute(bool first) {
    f32 rate = GetFloatArg(m_Script, m_Rate);
    f32 fade = GetFloatArg(m_Script, m_Fade);
    bgm::Silent(rate / 100.0f, fade);
    return RESULT_NEXT;
}

// Sets the name of the mixer slot.
// 0x7100092c50
void ScriptFuncSlotVol::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

// Sets the volume of the mixer slot, in percent.
// 0x7100092c60
ScriptFuncBase::Result ScriptFuncSlotVol::Execute(bool first) {
    if (m_Name[0] != '\0') {
        f32 volume = GetFloatArg(m_Script, m_Volume);
        f32 fade = GetFloatArg(m_Script, m_Fade);
        slot::SetVolume(m_Name, volume / 100.0f, fade);
    }
    return RESULT_NEXT;
}

// Sets the name of the mixer slot.
// 0x7100092d18
void ScriptFuncSlotLpf::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

// Sets the low-pass filter of the mixer slot, in percent.
// 0x7100092d28
ScriptFuncBase::Result ScriptFuncSlotLpf::Execute(bool first) {
    if (m_Name[0] != '\0') {
        f32 rate = GetFloatArg(m_Script, m_Rate);
        f32 fade = GetFloatArg(m_Script, m_Fade);
        slot::SetLPF(m_Name, rate / 100.0f, fade);
    }
    return RESULT_NEXT;
}

// Sets the name of the event to run.
// 0x7100092de0
void ScriptFuncEvent::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

// Runs another event.
// 0x7100092df0
ScriptFuncBase::Result ScriptFuncEvent::Execute(bool first) {
    if (m_Name[0] != '\0') {
        evt::Run(m_Name);
    }
    return RESULT_NEXT;
}

// Sets the time to wait.
// 0x7100092e1c
void ScriptFuncWait::SetTime(s32 arg) {
    m_Arg = arg;
    m_Time = static_cast<f32>(m_Script->GetVar(arg));
}

// Waits until the time has passed. It is counted in frames.
// 0x7100092e4c
ScriptFuncBase::Result ScriptFuncWait::Execute(bool first) {
    if (first) {
        s32 arg = m_Arg;
        m_Time = static_cast<f32>(m_Script->GetVar(arg));
    }
    m_Time -= g_Target->GetFrameCount();
    return m_Time > 0.0f ? RESULT_WAIT : RESULT_NEXT;
}

// 0x7100092eac
void ScriptFuncLoop::SetCount(s32 arg) {
    m_Arg = arg;
    m_Count = m_Script->GetVar(arg);
}

// 0x7100093070
void ScriptFuncIf::SetLhs(s32 lhs) { m_Lhs = lhs; }

// 0x7100093078
void ScriptFuncIf::SetRhs(s32 rhs) { m_Rhs = rhs; }

// Jumps back to the start of the loop until it has run the given number of times.
ScriptFuncBase::Result ScriptFuncLoop::Execute(bool first) {
    if (first && !m_Script->PopLoop()) {
        m_Count = m_Script->GetVar(m_Arg);
    }
    if (--m_Count < 0) {
        return RESULT_NEXT;
    }
    m_Script->PushLoop();
    return RESULT_JUMP;
}

void ScriptFuncIf::SetOp(const char* op) {
    if (strcmp(op, "==") == 0) {
        m_Op = OP_EQ;
    } else if (strcmp(op, "!=") == 0) {
        m_Op = OP_NE;
    } else if (strcmp(op, ">=") == 0) {
        m_Op = OP_GE;
    } else if (strcmp(op, "<=") == 0) {
        m_Op = OP_LE;
    } else if (strcmp(op, ">") == 0) {
        m_Op = OP_GT;
    } else if (strcmp(op, "<") == 0) {
        m_Op = OP_LT;
    }
}

// As in the game, ">=" opens the block whatever the result, and ">" and "<" never do.
ScriptFuncBase::Result ScriptFuncIf::Execute(bool first) {
    if (first && m_Script->PopLoop()) {
        return RESULT_NEXT;
    }
    s32 lhs = m_Script->GetVar(m_Lhs);
    s32 rhs = m_Script->GetVar(m_Rhs);
    switch (m_Op) {
    case OP_EQ:
        if (lhs == rhs) {
            m_Script->PushLoop();
            return RESULT_JUMP;
        }
        return RESULT_NEXT;
    case OP_NE:
        if (lhs != rhs) {
            m_Script->PushLoop();
            return RESULT_JUMP;
        }
        return RESULT_NEXT;
    case OP_GE:
        m_Script->PushLoop();
        return lhs >= rhs ? RESULT_JUMP : RESULT_NEXT;
    case OP_LE:
        if (lhs <= rhs) {
            m_Script->PushLoop();
            return RESULT_JUMP;
        }
        return RESULT_NEXT;
    case OP_GT:
        return lhs > rhs ? RESULT_JUMP : RESULT_NEXT;
    case OP_LT:
        return lhs < rhs ? RESULT_JUMP : RESULT_NEXT;
    default:
        return RESULT_NEXT;
    }
}

// Sets the variable to write.
void ScriptFuncSet::SetVar(s32 var) { m_Var = var; }

// Sets the value to write.
void ScriptFuncSet::SetValue(s32 value) { m_Value = value; }

// Stores the value in the variable.
ScriptFuncBase::Result ScriptFuncSet::Execute(bool first) {
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

// Sets the variable to write.
void ScriptFuncAdd::SetVar(s32 var) { m_Var = var; }

// Sets the value to add.
void ScriptFuncAdd::SetValue(s32 value) { m_Value = value; }

// The variable is read but not used: the game's Add (and Sub) store the plain value, as Set does.
ScriptFuncBase::Result ScriptFuncAdd::Execute(bool first) {
    m_Script->GetVar(m_Var);
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

// Sets the variable to write.
void ScriptFuncSub::SetVar(s32 var) { m_Var = var; }

// Sets the value to subtract.
void ScriptFuncSub::SetValue(s32 value) { m_Value = value; }

// Stores the plain value, as Add does: nothing is subtracted.
ScriptFuncBase::Result ScriptFuncSub::Execute(bool first) {
    m_Script->GetVar(m_Var);
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

}  // namespace evt
}  // namespace snd
