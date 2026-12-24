#include "snd/evt/evt.h"

#include <string.h>

#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/target/base.h"

namespace snd {
namespace evt {

namespace {

/** A float argument of a step: at or below Script::LOCAL_BASE it names a local variable. */
inline f32 GetFloatArg(Script* script, f32 arg) {
    if (arg <= static_cast<f32>(Script::LOCAL_BASE)) {
        return static_cast<f32>(script->GetLocal(static_cast<s32>(static_cast<f32>(Script::LOCAL_BASE) - arg)));
    }
    return arg;
}

}  // namespace

/** Sets the name of the sound to play. */
void ScriptFuncPlay::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

/** Plays the sound, at the script's actor when it has one. */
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
    m_Script->m_PlayedVoice = voice;
    return RESULT_NEXT;
}

/** Sets the name of the music to play. */
void ScriptFuncBgmPlay::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

/** Plays the music. The step's volume is in percent. */
ScriptFuncBase::Result ScriptFuncBgmPlay::Execute(bool first) {
    if (m_Name[0] != '\0') {
        f32 volume = GetFloatArg(m_Script, m_Volume);
        f32 fade = GetFloatArg(m_Script, m_Fade);
        bgm::Play(m_Name, fade, 0.0f, volume / 100.0f, 0);
    }
    return RESULT_NEXT;
}

/** Stops the music. */
ScriptFuncBase::Result ScriptFuncBgmStop::Execute(bool first) {
    bgm::Stop(GetFloatArg(m_Script, m_Fade));
    return RESULT_NEXT;
}

/** Pauses the music. */
ScriptFuncBase::Result ScriptFuncBgmPause::Execute(bool first) {
    bgm::Pause(GetFloatArg(m_Script, m_Fade));
    return RESULT_NEXT;
}

/** Goes on with paused music. */
ScriptFuncBase::Result ScriptFuncBgmResume::Execute(bool first) {
    bgm::ResumePause(GetFloatArg(m_Script, m_Fade));
    return RESULT_NEXT;
}

/** Turns the music down to the step's percentage. */
ScriptFuncBase::Result ScriptFuncBgmSilent::Execute(bool first) {
    f32 rate = GetFloatArg(m_Script, m_Rate);
    f32 fade = GetFloatArg(m_Script, m_Fade);
    bgm::Silent(rate / 100.0f, fade);
    return RESULT_NEXT;
}

/** Sets the name of the mixer slot. */
void ScriptFuncSlotVol::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

/** Sets the volume of the mixer slot, in percent. */
ScriptFuncBase::Result ScriptFuncSlotVol::Execute(bool first) {
    if (m_Name[0] != '\0') {
        f32 volume = GetFloatArg(m_Script, m_Volume);
        f32 fade = GetFloatArg(m_Script, m_Fade);
        slot::SetVolume(m_Name, volume / 100.0f, fade);
    }
    return RESULT_NEXT;
}

/** Sets the name of the mixer slot. */
void ScriptFuncSlotLpf::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

/** Sets the low-pass filter of the mixer slot, in percent. */
ScriptFuncBase::Result ScriptFuncSlotLpf::Execute(bool first) {
    if (m_Name[0] != '\0') {
        f32 rate = GetFloatArg(m_Script, m_Rate);
        f32 fade = GetFloatArg(m_Script, m_Fade);
        slot::SetLPF(m_Name, rate / 100.0f, fade);
    }
    return RESULT_NEXT;
}

/** Sets the name of the event to run. */
void ScriptFuncEvent::SetName(const char* name) {
    if (name != nullptr) {
        strcpy(m_Name, name);
    }
}

/** Runs another event. */
ScriptFuncBase::Result ScriptFuncEvent::Execute(bool first) {
    if (m_Name[0] != '\0') {
        evt::Run(m_Name);
    }
    return RESULT_NEXT;
}

/** Sets the time to wait. */
void ScriptFuncWait::SetTime(s32 arg) {
    m_Arg = arg;
    m_Time = static_cast<f32>(m_Script->GetVar(arg));
}

/** Waits until the time has passed. It is counted in frames. */
ScriptFuncBase::Result ScriptFuncWait::Execute(bool first) {
    if (first) {
        s32 arg = m_Arg;
        m_Time = static_cast<f32>(m_Script->GetVar(arg));
    }
    m_Time -= g_Target->GetFrameCount();
    return m_Time > 0.0f ? RESULT_WAIT : RESULT_NEXT;
}

/** Takes the count argument and reads it once. */
void ScriptFuncLoop::SetCount(s32 arg) {
    m_Arg = arg;
    m_Count = m_Script->GetVar(arg);
}

/** Sets the left operand. */
void ScriptFuncIf::SetLhs(s32 lhs) {
    m_Lhs = lhs;
}

/** Sets the right operand. */
void ScriptFuncIf::SetRhs(s32 rhs) {
    m_Rhs = rhs;
}

/** Jumps back to the start of the loop until it has run the given number of times. */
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

/** Takes the operator from its script spelling ("==", "!=", ">=", "<=", ">", "<"). */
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

/**
 * Runs its block if the comparison is true. The end of the block comes back here, and the mark left by PushLoop says
 * that it has run.
 */
// BUG: ">" and "<" leave no mark, so their block runs again as long as the comparison is true; ">=" leaves one even
// when it does not run its block.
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

/** Sets the variable to write. */
void ScriptFuncSet::SetVar(s32 var) {
    m_Var = var;
}

/** Sets the value to write. */
void ScriptFuncSet::SetValue(s32 value) {
    m_Value = value;
}

/** Stores the value in the variable. */
ScriptFuncBase::Result ScriptFuncSet::Execute(bool first) {
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

/** Sets the variable to write. */
void ScriptFuncAdd::SetVar(s32 var) {
    m_Var = var;
}

/** Sets the value to add. */
void ScriptFuncAdd::SetValue(s32 value) {
    m_Value = value;
}

/** Should add the value to the variable. */
ScriptFuncBase::Result ScriptFuncAdd::Execute(bool first) {
    // BUG: the variable is read but not used, so the step stores the plain value, as Set does.
    m_Script->GetVar(m_Var);
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

/** Sets the variable to write. */
void ScriptFuncSub::SetVar(s32 var) {
    m_Var = var;
}

/** Sets the value to subtract. */
void ScriptFuncSub::SetValue(s32 value) {
    m_Value = value;
}

/** Should subtract the value from the variable. */
ScriptFuncBase::Result ScriptFuncSub::Execute(bool first) {
    // BUG: the variable is read but not used, so the step stores the plain value, as Set does.
    m_Script->GetVar(m_Var);
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

}  // namespace evt
}  // namespace snd
