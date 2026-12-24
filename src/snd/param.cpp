#include "snd/param.h"

#include <math.h>
#include <stdlib.h>

#include <algorithm>

#include "snd/proxy.h"

namespace snd {

namespace {

/** Converts a time in milliseconds to audio frames. */
inline f32 ToFrames(f32 time) {
    return time / g_Proxy->GetFrameMilliSeconds();
}

/** A random value between `a` and `b`. */
inline f32 Random(f32 a, f32 b) {
    f32 high = a > b ? a : b;
    f32 low = a > b ? b : a;
    f32 range = fabsf(high - low);
    f32 unit = static_cast<f32>(rand()) * (1.0f / 2147483648.0f);
    f32 offset = unit * range;
    return low + offset;
}

/** A random value between `min` and `max`. */
inline f32 RandomIfRange(f32 min, f32 max) {
    if (min == max) {
        return min;
    }
    return Random(min, max);
}

/** Starts the swing `ctrl` with the settings kept in `param`. */
inline void StartSwing(Param* self, Fade::CtrlTypeTime Param::* ctrl, Param::Swing Param::* param, f32 min,
                       f32 max, f32 timeMin, f32 timeMax) {
    if (timeMin == 0.0f) {
        (self->*ctrl).Reset(0.0f, 0.0f, 0.0f);
        return;
    }
    (self->*param).min = min;
    (self->*param).max = max;
    (self->*param).timeMin = timeMin;
    (self->*param).timeMax = timeMax;
    f32 target = RandomIfRange(min, max);
    f32 time = RandomIfRange(timeMin, timeMax);
    (self->*ctrl).Set(target, time);
}

}  // namespace

/** Full volume, no pan, normal pitch, no filters. */
Param::Param()
    : m_BaseVolume(1.0f), m_VolumeRate(1.0f), m_Volume(1.0f, 0.0f), m_VolumeEx(1.0f, 1.0f, 0.0f), m_VolumeExEx(1.0f, 1.0f, 0.0f), m_ElementVolume(1.0f, 1.0f, 0.0f), m_UserVolume(1.0f, 1.0f, 0.0f), m_FadeVolume(1.0f, 0.0f), m_DataVolume(1.0f), m_Pan(0.0f, 0.0f, 0.0f), m_Span(0.0f, 0.0f, 0.0f), m_Pitch(0.0f, 0.0f), m_Silent(1.0f, 0.0f), m_MuteVolume(1.0f, 1.0f, 0.0f), m_PauseVolume(1.0f, 1.0f, 0.0f), m_Pos(0.0f, 0.0f, 0.0f), m_SurroundPos(0.0f, 0.0f, 0.0f), m_Angle(0.0f), m_Delay(0.0f), m_Priority(0), m_RandomVolume(0.0f), m_RandomPan(0.0f), m_RandomSpan(0.0f), m_RandomPitch(0.0f), m_RandomDelay(0.0f), m_VolumeSwing(0.0f, 0.0f, 0.0f), m_VolumeSwingParam(), m_PitchSwing(0.0f, 0.0f, 0.0f), m_PitchSwingParam(), m_SpanSwing(0.0f, 0.0f, 0.0f), m_SpanSwingParam(), m_PlayFrames(0.0f), m_TotalFrames(0.0f), m_Envelope(), m_DistanceVolume(1.0f), m_DistanceLpf(0.0f), m_Biquad(0.0f, 0.0f, 0.0f), m_Hpf(0.0f, 0.0f, 0.0f), m_Lpf(0.0f, 0.0f, 0.0f), m_LpfEx(0.0f, 0.0f, 0.0f), m_SendAuxA(0.0f, 0.0f, 0.0f), m_SendAuxB(0.0f, 0.0f, 0.0f), m_SendAuxBEx(0.0f, 0.0f, 0.0f), m_SendAuxC(0.0f, 0.0f, 0.0f), m_SubMixSend(), m_Levels(), m_OffsetA(0.0f, 0.0f, 0.0f), m_OffsetB(0.0f, 0.0f, 0.0f), m_EnvVolume(1.0f, 1.0f, 0.0f), m_UseMixVolume(false), m_MixVolume{1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f} {
    m_Levels[0] = 1.0f;
    for (s32 i = 1; i < LEVEL_COUNT; i++) {
        m_Levels[i] = 0.0f;
    }
}

/** Has nothing to free. */
Param::~Param() {}

/**
 * Moves the main volume to `vol` over `fade`. The volumes below are further stages: all of them are
 * multiplied.
 */
void Param::SetVolume(f32 vol, Fade fade) {
    m_Volume.Set(vol, fade);
}

/** Moves the second volume stage over `fade` milliseconds. */
void Param::SetVolumeEx(f32 vol, f32 fade) {
    m_VolumeEx.Set(vol, fade);
}

/** Moves the third volume stage over `fade` milliseconds. */
void Param::SetVolumeExEx(f32 vol, f32 fade) {
    m_VolumeExEx.Set(vol, fade);
}

/** Moves the volume stage of the element the sound belongs to. */
void Param::SetElementVolume(f32 vol, f32 fade) {
    m_ElementVolume.Set(vol, fade);
}

/** Moves the volume stage left to the user. */
void Param::SetUserVolume(f32 vol, f32 fade) {
    m_UserVolume.Set(vol, fade);
}

/** Moves the volume stage that fades use. */
void Param::SetFadeVolume(f32 vol, Fade fade) {
    m_FadeVolume.Set(vol, fade);
}

/** Moves the sound between left and right. */
void Param::SetPan(f32 pan, f32 fade) {
    m_Pan.Set(pan, fade);
}

/** Moves the sound between front and rear. */
void Param::SetSpan(f32 span, f32 fade) {
    m_Span.Set(span, fade);
}

/** Moves the pitch to `pitch` over `fade`. */
void Param::SetPitch(f32 pitch, Fade fade) {
    m_Pitch.Set(pitch, fade);
}

/** Turns the sound down to `rate` of its volume. */
void Param::Silent(f32 rate, Fade fade) {
    m_Silent.Set(rate, fade);
}

/** Moves the volume stage that muting uses. */
void Param::SetMuteVolume(f32 vol, f32 fade) {
    m_MuteVolume.Set(vol, fade);
}

/** Moves the volume stage that pausing uses. */
void Param::SetPauseVolume(f32 vol, f32 fade) {
    m_PauseVolume.Set(vol, fade);
}

/** Has the sound start `time` milliseconds later. */
void Param::SetDelay(f32 time) {
    m_Delay = ToFrames(time);
}

/** Picks a random volume between `min` and `max`, on top of the sound's own. */
void Param::SetRandomVolume(f32 min, f32 max) {
    m_RandomVolume = RandomIfRange(min, max);
}

/** Picks a random pan between `min` and `max`, on top of the sound's own. */
void Param::SetRandomPan(f32 min, f32 max) {
    m_RandomPan = RandomIfRange(min, max);
}

/** Picks a random front-rear pan between `min` and `max`, on top of the sound's own. */
void Param::SetRandomSpan(f32 min, f32 max) {
    m_RandomSpan = RandomIfRange(min, max);
}

/** Picks a random pitch between `min` and `max`, on top of the sound's own. */
void Param::SetRandomPitch(f32 min, f32 max) {
    m_RandomPitch = RandomIfRange(min, max);
}

/** Picks a random start delay between `min` and `max`, on top of the sound's own. */
void Param::SetRandomDelay(f32 min, f32 max) {
    m_RandomDelay = RandomIfRange(min, max);
}

/**
 * Has the volume swing at random between `min` and `max`, a swing taking `timeMin` to `timeMax`. A
 * `timeMin` of 0 stops it.
 */
void Param::SetVolumeSwing(f32 min, f32 max, f32 timeMin, f32 timeMax) {
    StartSwing(this, &Param::m_VolumeSwing, &Param::m_VolumeSwingParam, min, max, timeMin, timeMax);
}

/**
 * Has the pitch swing at random between `min` and `max`, a swing taking `timeMin` to `timeMax`. A
 * `timeMin` of 0 stops it.
 */
void Param::SetPitchSwing(f32 min, f32 max, f32 timeMin, f32 timeMax) {
    StartSwing(this, &Param::m_PitchSwing, &Param::m_PitchSwingParam, min, max, timeMin, timeMax);
}

/**
 * Has the front-rear pan swing at random between `min` and `max`, a swing taking `timeMin` to
 * `timeMax`. A `timeMin` of 0 stops it.
 */
void Param::SetSpanSwing(f32 min, f32 max, f32 timeMin, f32 timeMax) {
    StartSwing(this, &Param::m_SpanSwing, &Param::m_SpanSwingParam, min, max, timeMin, timeMax);
}

/**
 * Sets how the volume rises, holds, falls to its lasting level and dies away. Times are in
 * milliseconds.
 */
void Param::SetEnvelope(f32 attack, f32 hold, f32 decay, f32 sustain, f32 release) {
    m_Envelope.Set(attack, hold, decay, sustain, release);
}

/** Moves the strength of the extra (biquad) filter. */
void Param::SetBiquad(f32 pow, f32 fade) {
    m_Biquad.Set(pow, fade);
}

/** Moves the high-pass filter. */
void Param::SetHpf(f32 hpf, f32 fade) {
    m_Hpf.Set(hpf, fade);
}

/** Moves the low-pass filter. */
void Param::SetLpf(f32 lpf, f32 fade) {
    m_Lpf.Set(lpf, fade);
}

/** Moves the second low-pass setting, which is added to the first. */
void Param::SetLpfEx(f32 lpf, f32 fade) {
    m_LpfEx.Set(lpf, fade);
}

/** Moves how much of the sound goes to effect bus A. */
void Param::SetSendAuxA(f32 send, f32 fade) {
    m_SendAuxA.Set(send, fade);
}

/** Moves how much of the sound goes to effect bus B. */
void Param::SetSendAuxB(f32 send, f32 fade) {
    m_SendAuxB.Set(send, fade);
}

/** Moves the second setting for effect bus B, which is added to the first. */
void Param::SetSendAuxBEx(f32 send, f32 fade) {
    m_SendAuxBEx.Set(send, fade);
}

/** Moves how much of the sound goes to effect bus C. */
void Param::SetSendAuxC(f32 send, f32 fade) {
    m_SendAuxC.Set(send, fade);
}

/** Moves the first of two values that nothing reads. */
void Param::SetOffsetA(f32 value, f32 fade) {
    m_OffsetA.Set(value, fade);
}

/** Moves the second of two values that nothing reads. */
void Param::SetOffsetB(f32 value, f32 fade) {
    m_OffsetB.Set(value, fade);
}

/** Moves the volume stage that the environment sounds use. */
void Param::SetEnvVolume(f32 vol, f32 fade) {
    m_EnvVolume.Set(vol, fade);
}

/** All volume stages multiplied, plus the random swing. */
f32 Param::CalcVolume() const {
    return m_BaseVolume * m_VolumeRate * m_Volume.GetValue() * m_VolumeEx.GetValue() * m_VolumeExEx.GetValue() *
               m_ElementVolume.GetValue() * m_UserVolume.GetValue() * m_FadeVolume.GetValue() * m_DataVolume *
               m_Envelope.GetValue() * m_DistanceVolume * m_Silent.GetValue() * m_MuteVolume.GetValue() *
               m_PauseVolume.GetValue() * m_EnvVolume.GetValue() +
           m_VolumeSwing.GetValue();
}

/** Whether the sound is in its release, that is dies away. */
bool Param::IsEnvelopeRelease() const {
    return m_Envelope.m_State == Fade::CtrlTypeAHDSR::STATE_RELEASE;
}

/** Whether the envelope has been stopped. */
bool Param::IsEnvelopeStopped() const {
    return m_Envelope.m_State == Fade::CtrlTypeAHDSR::STATE_STOPPED;
}

/** Whether the envelope has run to its end. */
bool Param::IsEnvelopeDone() const {
    return m_Envelope.m_State == Fade::CtrlTypeAHDSR::STATE_DONE;
}

/** Counts the start delay down by `time` milliseconds. */
void Param::UpdateDelay(f32 time) {
    f32 frames = ToFrames(time);
    // FAKE: three empty asms that read `frames` and `zero`; they do nothing.
    FAKE_USE_FP_VOLATILE(frames);
    if (m_Delay > 0.0f) {
        f32 zero = 0.0f;
        f32 d = m_Delay - frames;
        FAKE_USE_FP_VOLATILE(frames);
        m_Delay = std::max(d, zero);
        FAKE_USE_FP_VOLATILE(zero);
    }
}

/** Moves every value by `frames`. */
void Param::Update(f32 frames) {
    m_Volume.Update(frames);
    m_VolumeEx.Update(frames);
    m_VolumeExEx.Update(frames);
    m_ElementVolume.Update(frames);
    m_UserVolume.Update(frames);
    m_FadeVolume.Update(frames);
    m_Pan.Update(frames);
    m_Span.Update(frames);
    m_Pitch.Update(frames);
    m_Silent.Update(frames);
    m_MuteVolume.Update(frames);
    m_PauseVolume.Update(frames);
    m_Biquad.Update(frames);
    m_Hpf.Update(frames);
    m_Lpf.Update(frames);
    m_LpfEx.Update(frames);
    m_SendAuxA.Update(frames);
    m_SendAuxB.Update(frames);
    m_SendAuxBEx.Update(frames);
    m_SendAuxC.Update(frames);
    if (!m_VolumeSwing.Update(frames)) {
        SetVolumeSwing(m_VolumeSwingParam.min, m_VolumeSwingParam.max, m_VolumeSwingParam.timeMin,
                       m_VolumeSwingParam.timeMax);
    }
    if (!m_PitchSwing.Update(frames)) {
        SetPitchSwing(m_PitchSwingParam.min, m_PitchSwingParam.max, m_PitchSwingParam.timeMin,
                      m_PitchSwingParam.timeMax);
    }
    if (!m_SpanSwing.Update(frames)) {
        SetSpanSwing(m_SpanSwingParam.min, m_SpanSwingParam.max, m_SpanSwingParam.timeMin,
                     m_SpanSwingParam.timeMax);
    }
    m_OffsetA.Update(frames);
    m_OffsetB.Update(frames);
    m_EnvVolume.Update(frames);
    if (m_Delay == 0.0f) {
        m_PlayFrames += frames;
    }
    m_TotalFrames += frames;
    m_Envelope.Update(frames);
}

/** Counts the start delay down, then moves the values: by nothing while the delay runs. */
void Param::UpdateAfterDelay(f32 time) {
    f32 frames = ToFrames(time);
    // FAKE: an empty asm that reads `frames`; it does nothing.
    FAKE_USE_FP_VOLATILE(frames);
    if (m_Delay > 0.0f) {
        m_Delay = std::max(m_Delay - frames, 0.0f);
        Update(0.0f);
    } else {
        Update(frames);
    }
}

/** Moves the volume alone by `time` milliseconds. */
void Param::UpdateVolume(f32 time) {
    f32 frames = ToFrames(time);
    m_Volume.Update(frames);
}

}  // namespace snd
