#include "snd/fade.h"

#include <new>

namespace snd {

namespace {

// Converts a time in milliseconds to audio frames.
inline f32 ToFrames(f32 time) { return time / g_Proxy->GetFrameMilliSeconds(); }

}  // namespace

void Fade::CtrlTypeTime::Set(f32 target, f32 time) {
    m_Start = m_Value;
    m_Target = target;
    if (time == 0.0f) {
        m_Value = target;
        m_Elapsed = 0.0f;
        m_Duration = 0.0f;
    } else {
        m_Elapsed = 0.0f;
        m_Duration = ToFrames(time);
    }
}

Fade::Fade(f32 time) : m_Storage(), m_Ctrl(nullptr), m_Type(TYPE_TIME), m_Active(false) {
    CtrlTypeTime* ctrl = new (&m_Storage) CtrlTypeTime();
    m_Ctrl = ctrl;
    ctrl->Set(0.0f, time);
}

Fade::Fade(s32 time) : m_Storage(), m_Ctrl(nullptr), m_Type(TYPE_TIME), m_Active(false) {
    CtrlTypeTime* ctrl = new (&m_Storage) CtrlTypeTime();
    m_Ctrl = ctrl;
    ctrl->Set(0.0f, static_cast<f32>(time));
}

Fade::Fade(f32 value, f32 time) : m_Storage(), m_Ctrl(nullptr), m_Type(TYPE_TIME), m_Active(false) {
    CtrlTypeTime* ctrl = new (&m_Storage) CtrlTypeTime();
    m_Ctrl = ctrl;
    ctrl->m_Value = value;
    ctrl->Set(value, time);
}

void Fade::Update(f32 frames) {
    if (m_Ctrl != nullptr) {
        m_Active = m_Ctrl->Update(frames);
    }
}

f32 Fade::GetValue() const {
    if (m_Ctrl != nullptr) {
        return m_Ctrl->GetValue();
    }
    return 0.0f;
}

Fade::CtrlTypeTime::CtrlTypeTime(f32 start, f32 target, f32 time) : CtrlTypeTime() {
    m_Value = start;
    m_Start = start;
    m_Target = target;
    m_Elapsed = 0.0f;
    m_Duration = ToFrames(time);
    m_CurrentCurve = 0;
}

bool Fade::CtrlTypeTime::Update(f32 frames) {
    f32 duration = m_Duration;
    bool active = duration != 0.0f;
    if (!active) {
        return active;
    }
    m_Elapsed += frames;
    m_Value = Interpolate(m_CurrentCurve, m_Start, m_Target, m_Elapsed, duration);
    if (m_Elapsed >= m_Duration) {
        m_Elapsed = 0.0f;
        m_Duration = 0.0f;
    }
    return active;
}

void Fade::CtrlTypeTime::Start(f32 target) {
    m_Start = m_Value;
    m_Target = target;
    if (m_UseTime) {
        f32 time = m_Time;
        if (time == 0.0f) {
            m_Value = target;
            m_Elapsed = 0.0f;
            m_Duration = 0.0f;
        } else {
            m_Elapsed = 0.0f;
            m_Duration = ToFrames(time);
            m_CurrentCurve = m_Curve;
        }
    } else if (m_Duration == 0.0f) {
        m_Value = target;
        m_Elapsed = 0.0f;
        m_Duration = 0.0f;
    } else {
        m_Elapsed = 0.0f;
    }
}

void Fade::CtrlTypeTime::Reset(f32 start, f32 target, f32 frames) {
    m_Value = start;
    m_Start = start;
    m_Target = target;
    m_Elapsed = 0.0f;
    m_Duration = frames;
}

Fade::~Fade() {
    if (m_Ctrl != nullptr) {
        m_Ctrl = nullptr;
    }
}

}  // namespace snd
