#include "snd/fade.h"

#include <cstring>
#include <new>

#include "snd/data/data.h"

namespace snd {

namespace {

// Converts a time in milliseconds to audio frames.
inline f32 ToFrames(f32 time) { return time / g_Proxy->GetFrameMilliSeconds(); }

// The fade data's envelope times are in milliseconds of 60 frames a second.
const f32 DATA_FRAME_MSEC = 1000.0f / 60.0f;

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

// 0x7100098af8
Fade::CtrlTypeTime::CtrlTypeTime(f32 start, f32 target, f32 time)
    : m_Time(0.0f), m_Curve(0), m_UseTime(false), m_Start(0.0f), m_Target(0.0f), m_Elapsed(0.0f), m_Duration(0.0f),
      m_CurrentCurve(0) {
    m_Value = start;
    m_Start = start;
    m_Target = target;
    m_Elapsed = 0.0f;
    m_Duration = ToFrames(time);
    m_CurrentCurve = 0;
}

// 0x7100098b70
bool Fade::CtrlTypeTime::Update(f32 frames) {
    f32 duration = m_Duration;
    if (duration == 0.0f) {
        return duration != 0.0f;
    }
    m_Elapsed += frames;
    m_Value = Interpolate(m_CurrentCurve, m_Start, m_Target, m_Elapsed, duration);
    if (m_Elapsed >= m_Duration) {
        m_Elapsed = 0.0f;
        m_Duration = 0.0f;
    }
    return duration != 0.0f;
}

// 0x7100098bf0
void Fade::CtrlTypeTime::Start(f32 target) {
    m_Start = m_Value;
    m_Target = target;
    if (m_UseTime) {
        f32 time = m_Time;
        f32 duration;
        if (time == 0.0f) {
            m_Value = target;
            m_Elapsed = 0.0f;
            duration = 0.0f;
        } else {
            m_Elapsed = 0.0f;
            duration = ToFrames(time);
            m_CurrentCurve = m_Curve;
        }
        m_Duration = duration;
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

Fade::Fade(const char* name) : m_Storage(), m_Ctrl(nullptr), m_Type(TYPE_TIME), m_Active(false) { Load(name); }

Fade::Fade(const Fade& fade) : m_Storage(), m_Ctrl(nullptr), m_Type(TYPE_TIME), m_Active(false) { Assign(fade); }

// 0x710009848c
void Fade::Load(const char* name) {
    const data::FadeData* data = data::GetFadeData(name);
    if (data == nullptr) {
        return;
    }
    switch (data->type) {
    case TYPE_TIME: {
        const data::FadeData::Time* params = static_cast<const data::FadeData::Time*>(data->params);
        CtrlTypeTime* ctrl = new (&m_Storage) CtrlTypeTime();
        m_Type = TYPE_TIME;
        m_Ctrl = ctrl;
        if (params != nullptr) {
            ctrl->m_Time = params->time;
            ctrl->m_Curve = params->curve;
            ctrl->m_UseTime = true;
            ctrl->m_Duration = params->time;
            ctrl->m_CurrentCurve = params->curve;
        }
        break;
    }
    case TYPE_AHDSR: {
        const data::FadeData::AHDSR* params = static_cast<const data::FadeData::AHDSR*>(data->params);
        CtrlTypeAHDSR* ctrl = new (&m_Storage) CtrlTypeAHDSR();
        m_Type = TYPE_AHDSR;
        m_Ctrl = ctrl;
        ctrl->m_Value = 1.0f;
        if (params != nullptr) {
            memcpy(&ctrl->m_DataAttack, params, sizeof(data::FadeData::AHDSR));
            ctrl->m_UseData = true;
            ctrl->m_Sustain = ctrl->m_DataSustain;
            ctrl->m_AttackCurve = ctrl->m_DataAttackCurve;
            ctrl->m_DecayCurve = ctrl->m_DataDecayCurve;
            ctrl->m_ReleaseCurve = ctrl->m_DataReleaseCurve;
            // As in the game, the data's times are turned into frames of 16.67 ms.
            ctrl->m_Attack = ctrl->m_DataAttack / DATA_FRAME_MSEC;
            ctrl->m_Hold = ctrl->m_DataHold / DATA_FRAME_MSEC;
            ctrl->m_Decay = ctrl->m_DataDecay / DATA_FRAME_MSEC;
            ctrl->m_Release = ctrl->m_DataRelease / DATA_FRAME_MSEC;
        }
        break;
    }
    case TYPE_POINT: {
        const data::FadeData::Point* points = static_cast<const data::FadeData::Point*>(data->params);
        CtrlTypePoint* ctrl = new (&m_Storage) CtrlTypePoint();
        m_Type = TYPE_POINT;
        m_Ctrl = ctrl;
        if (points != nullptr) {
            memcpy(ctrl->m_Points, points, sizeof(ctrl->m_Points));
            ctrl->m_From = 0.0f;
            ctrl->m_Elapsed = 0.0f;
            ctrl->m_UseData = true;
            ctrl->m_To = ctrl->m_Points[0].value;
            ctrl->m_Duration = ToFrames(ctrl->m_Points[0].time);
            ctrl->m_Curve = ctrl->m_Points[0].curve;
            ctrl->m_Index = 0;
        }
        break;
    }
    default:
        break;
    }
}

// 0x7100098780
void Fade::Assign(const Fade& fade) {
    if (m_Ctrl == nullptr || m_Type != fade.m_Type) {
        switch (fade.m_Type) {
        case TYPE_TIME:
            m_Ctrl = new (&m_Storage) CtrlTypeTime();
            m_Type = TYPE_TIME;
            break;
        case TYPE_AHDSR:
            m_Ctrl = new (&m_Storage) CtrlTypeAHDSR();
            m_Type = TYPE_AHDSR;
            break;
        case TYPE_POINT:
            m_Ctrl = new (&m_Storage) CtrlTypePoint();
            m_Type = TYPE_POINT;
            break;
        }
    }
    switch (fade.m_Type) {
    case TYPE_TIME:
        *GetCtrl<CtrlTypeTime>(TYPE_TIME) = *fade.GetCtrl<CtrlTypeTime>(TYPE_TIME);
        break;
    case TYPE_AHDSR:
        *GetCtrl<CtrlTypeAHDSR>(TYPE_AHDSR) = *fade.GetCtrl<CtrlTypeAHDSR>(TYPE_AHDSR);
        break;
    case TYPE_POINT:
        *GetCtrl<CtrlTypePoint>(TYPE_POINT) = *fade.GetCtrl<CtrlTypePoint>(TYPE_POINT);
        break;
    }
}

void Fade::Set(f32 target, const Fade& fade) {
    if (m_Ctrl != nullptr) {
        f32 value = m_Ctrl->GetValue();
        Assign(fade);
        m_Ctrl->SetValue(value);
    } else {
        Assign(fade);
        m_Ctrl->SetValue(0.0f);
    }
    m_Ctrl->Start(target);
}

// 0x7100098cd0
Fade::CtrlTypeAHDSR::CtrlTypeAHDSR()
    : m_DataAttack(0.0f), m_DataAttackCurve(0), m_DataHold(0.0f), m_DataDecay(0.0f), m_DataDecayCurve(0),
      m_DataSustain(0.0f), m_DataRelease(0.0f), m_DataReleaseCurve(0), m_UseData(false) {
    m_Value = 1.0f;
    m_AttackCurve = 0;
    m_DecayCurve = 0;
    m_ReleaseCurve = 0;
    m_Sustain = 1.0f;
    m_ReleaseElapsed = 0.0f;
    m_Attack = 0.0f;
    m_Hold = 0.0f;
    m_Decay = 0.0f;
    m_Release = 0.0f;
    m_From = 0.0f;
    m_State = STATE_START;
    m_AttackElapsed = 0.0f;
    m_HoldElapsed = 0.0f;
    m_DecayElapsed = 0.0f;
}

bool Fade::CtrlTypeAHDSR::Update(f32 frames) {
    if (m_State == STATE_START) {
        m_Value = 0.0f;
        m_From = 0.0f;
        m_State = STATE_ATTACK;
    }
    if (m_State == STATE_ATTACK) {
        m_AttackElapsed += frames;
        m_Value = Interpolate(m_AttackCurve, 0.0f, 1.0f, m_AttackElapsed, m_Attack);
        if (m_AttackElapsed >= m_Attack) {
            m_State = STATE_HOLD;
        }
        m_From = m_Value;
    }
    if (m_State == STATE_HOLD) {
        m_HoldElapsed += frames;
        if (m_HoldElapsed >= m_Hold) {
            m_State = STATE_DECAY;
        }
        m_From = m_Value;
    }
    if (m_State == STATE_DECAY) {
        m_DecayElapsed += frames;
        m_Value = Interpolate(m_DecayCurve, 1.0f, m_Sustain, m_DecayElapsed, m_Decay);
        if (m_DecayElapsed >= m_Decay) {
            m_State = STATE_SUSTAIN;
        }
        m_From = m_Value;
    }
    if (m_State == STATE_RELEASE) {
        m_ReleaseElapsed += frames;
        m_Value = Interpolate(m_ReleaseCurve, m_From, 0.0f, m_ReleaseElapsed, m_Release);
        if (m_ReleaseElapsed >= m_Release) {
            m_State = STATE_DONE;
        }
    }
    return true;
}

// 0x7100098eb4
void Fade::CtrlTypeAHDSR::Start(f32 target) {
    if (m_UseData) {
        m_Value = 1.0f;
        m_AttackElapsed = 0.0f;
        m_HoldElapsed = 0.0f;
        m_DecayElapsed = 0.0f;
        m_Sustain = m_DataSustain;
        m_ReleaseElapsed = 0.0f;
        m_Attack = m_DataAttack / DATA_FRAME_MSEC;
        m_Hold = m_DataHold / DATA_FRAME_MSEC;
        m_Decay = m_DataDecay / DATA_FRAME_MSEC;
        m_Release = m_DataRelease / DATA_FRAME_MSEC;
        m_AttackCurve = m_DataAttackCurve;
        m_DecayCurve = m_DataDecayCurve;
        m_ReleaseCurve = m_DataReleaseCurve;
    }
    m_State = STATE_START;
}

void Fade::CtrlTypeAHDSR::Set(f32 attack, f32 hold, f32 decay, f32 sustain, f32 release) {
    m_Value = 1.0f;
    m_AttackElapsed = 0.0f;
    m_HoldElapsed = 0.0f;
    m_DecayElapsed = 0.0f;
    m_Sustain = sustain;
    m_ReleaseElapsed = 0.0f;
    m_Attack = ToFrames(attack);
    m_Hold = ToFrames(hold);
    m_Decay = ToFrames(decay);
    m_Release = ToFrames(release);
    m_AttackCurve = 0;
    m_DecayCurve = 0;
    m_ReleaseCurve = 0;
    m_State = STATE_START;
}

void Fade::CtrlTypeAHDSR::SetRelease(f32 release) { m_Release = ToFrames(release); }

// 0x7100099030
void Fade::CtrlTypeAHDSR::SetRelease(Fade fade, bool force) {
    CtrlTypeTime* time = fade.GetCtrl<CtrlTypeTime>(TYPE_TIME);
    if (time != nullptr) {
        f32 release = time->m_Duration;
        // FAKE: branch weight (docs/FAKES.md): main lays the release update out after the return.
        if (__builtin_expect_with_probability(force || release > m_Release, 0, 0.6)) {
            m_Release = release;
            m_ReleaseCurve = time->m_CurrentCurve;
        }
    }
}

bool Fade::CtrlTypePoint::Update(f32 frames) {
    if (m_Index < 0) {
        return false;
    }
    if (m_Elapsed == 0.0f && m_Duration == 0.0f) {
        return false;
    }
    m_Elapsed += frames;
    m_Value = Interpolate(m_Curve, m_From, m_To, m_Elapsed, m_Duration);
    if (m_Elapsed >= m_Duration) {
        s32 index = m_Index++;
        if (index >= POINT_COUNT - 1) {
            m_Index = -1;
        } else {
            m_From = m_Value;
            m_To = m_Points[m_Index].value;
            m_Elapsed = 0.0f;
            m_Duration = ToFrames(m_Points[m_Index].time);
            m_Curve = m_Points[m_Index].curve;
        }
    }
    return true;
}

void Fade::CtrlTypePoint::Start(f32 target) {
    if (m_UseData) {
        m_Elapsed = 0.0f;
        m_From = m_Value;
        m_To = m_Points[0].value;
        m_Duration = ToFrames(m_Points[0].time);
        m_Curve = m_Points[0].curve;
        m_Index = 0;
    } else {
        m_Index = -1;
    }
}

Fade::~Fade() {
    if (m_Ctrl != nullptr) {
        m_Ctrl = nullptr;
    }
}

}  // namespace snd
