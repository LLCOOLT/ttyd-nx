#pragma once

// snd::Param: the parameters every sound object carries (class name from RTTI): volume stages,
// pan, pitch, filters, effect sends, mix volumes, a random variation of some of them, the start
// delay, the volume envelope and the position. The voices, slots, actors, listeners and signals
// derive from snd::Obj, snd::Param and snd::HandlePtr, in that order, so a Param sits at 0x18 of
// each of them. Values that move are snd::Fade objects (moved the way a Fade says) or
// Fade::CtrlTypeTime controllers (moved over a time in milliseconds); the Calc functions combine
// the stages into what is sent to the back end.

#include "snd/fade.h"
#include "snd/fnd/vec3.h"
#include "types.h"

namespace snd {

class Param {
public:
    // The number of output channels of the mix volumes.
    static const s32 MIX_CHANNEL_COUNT = 8;
    // The number of levels in the level table.
    static const s32 LEVEL_COUNT = 32;

    /**
     * A random variation that moves to a new random target between `min` and `max`, over a
     * random time between `timeMin` and `timeMax`, each time it gets there.
     */
    struct Swing {
        f32 min;
        f32 max;
        f32 timeMin;
        f32 timeMax;
    };

    Param();
    virtual ~Param();

    /** Counts the start delay down by `time` milliseconds. */
    virtual void UpdateDelay(f32 time);
    /** Moves every value by `frames`. */
    virtual void Update(f32 frames);
    /** Counts the start delay down, then moves the values: by nothing while the delay runs. */
    virtual void UpdateAfterDelay(f32 time);
    /** Moves the volume alone by `time` milliseconds. */
    virtual void UpdateVolume(f32 time);

    virtual void SetBaseVolume(f32 vol) { m_BaseVolume = vol; }
    virtual void SetVolumeRate(f32 rate) { m_VolumeRate = rate; }
    virtual f32 GetVolume() const { return m_Volume.GetValue(); }
    virtual void SetVolume(f32 vol, Fade fade);
    virtual f32 GetVolumeEx() const { return m_VolumeEx.GetValue(); }
    virtual void SetVolumeEx(f32 vol, f32 fade);
    virtual f32 GetVolumeExEx() const { return m_VolumeExEx.GetValue(); }
    virtual void SetVolumeExEx(f32 vol, f32 fade);
    virtual f32 GetElementVolume() const { return m_ElementVolume.GetValue(); }
    virtual void SetElementVolume(f32 vol, f32 fade);
    virtual f32 GetUserVolume() const { return m_UserVolume.GetValue(); }
    virtual void SetUserVolume(f32 vol, f32 fade);
    virtual f32 GetFadeVolume() const { return m_FadeVolume.GetValue(); }
    virtual void SetFadeVolume(f32 vol, Fade fade);
    virtual f32 GetDataVolume() const { return m_DataVolume; }
    virtual void SetDataVolume(f32 vol) { m_DataVolume = vol; }
    virtual f32 GetPan() const { return m_Pan.GetValue(); }
    virtual void SetPan(f32 pan, f32 fade);
    virtual f32 GetSpan() const { return m_Span.GetValue(); }
    virtual void SetSpan(f32 span, f32 fade);
    virtual f32 GetPitch() const { return m_Pitch.GetValue(); }
    virtual void SetPitch(f32 pitch, Fade fade);
    virtual f32 GetSilent() const { return m_Silent.GetValue(); }
    virtual void Silent(f32 rate, Fade fade);
    virtual f32 GetMuteVolume() const { return m_MuteVolume.GetValue(); }
    virtual void SetMuteVolume(f32 vol, f32 fade);
    virtual f32 GetPauseVolume() const { return m_PauseVolume.GetValue(); }
    virtual void SetPauseVolume(f32 vol, f32 fade);
    virtual f32 GetAngle() const { return m_Angle; }
    virtual void SetAngle(f32 angle) { m_Angle = angle; }
    /** The start delay, in frames; set in milliseconds. */
    virtual f32 GetDelay() const { return m_Delay; }
    virtual void SetDelay(f32 time);
    virtual s32 GetPriority() const { return m_Priority; }
    virtual void SetPriority(s32 priority) { m_Priority = priority; }
    /** Pick the random variations between `min` and `max`. */
    virtual void SetRandomVolume(f32 min, f32 max);
    virtual void SetRandomPan(f32 min, f32 max);
    virtual void SetRandomSpan(f32 min, f32 max);
    virtual void SetRandomPitch(f32 min, f32 max);
    virtual void SetRandomDelay(f32 min, f32 max);
    /** Start the swings (Swing); a `timeMin` of 0 stops them. */
    virtual void SetVolumeSwing(f32 min, f32 max, f32 timeMin, f32 timeMax);
    virtual void SetPitchSwing(f32 min, f32 max, f32 timeMin, f32 timeMax);
    virtual void SetSpanSwing(f32 min, f32 max, f32 timeMin, f32 timeMax);
    virtual void SetEnvelope(f32 attack, f32 hold, f32 decay, f32 sustain, f32 release);
    virtual f32 GetEnvelope() const { return m_Envelope.GetValue(); }
    virtual f32 GetDistanceVolume() const { return m_DistanceVolume; }
    virtual void SetDistanceVolume(f32 vol) { m_DistanceVolume = vol; }
    virtual f32 GetDistanceLpf() const { return m_DistanceLpf; }
    virtual void SetDistanceLpf(f32 lpf) { m_DistanceLpf = lpf; }
    virtual f32 GetBiquad() const { return m_Biquad.GetValue(); }
    virtual void SetBiquad(f32 pow, f32 fade);
    virtual f32 GetHpf() const { return m_Hpf.GetValue(); }
    virtual void SetHpf(f32 hpf, f32 fade);
    virtual f32 GetLpf() const { return m_Lpf.GetValue(); }
    virtual void SetLpf(f32 lpf, f32 fade);
    virtual f32 GetLpfEx() const { return m_LpfEx.GetValue(); }
    virtual void SetLpfEx(f32 lpf, f32 fade);
    virtual f32 GetSendAuxA() const { return m_SendAuxA.GetValue(); }
    virtual void SetSendAuxA(f32 send, f32 fade);
    virtual f32 GetSendAuxB() const { return m_SendAuxB.GetValue(); }
    virtual void SetSendAuxB(f32 send, f32 fade);
    virtual f32 GetSendAuxBEx() const { return m_SendAuxBEx.GetValue(); }
    virtual void SetSendAuxBEx(f32 send, f32 fade);
    virtual f32 GetSendAuxC() const { return m_SendAuxC.GetValue(); }
    virtual void SetSendAuxC(f32 send, f32 fade);
    virtual f32 GetSubMixSendA() const { return m_SubMixSend[0]; }
    virtual void SetSubMixSendA(f32 send) { m_SubMixSend[0] = send; }
    virtual f32 GetSubMixSendB() const { return m_SubMixSend[1]; }
    virtual void SetSubMixSendB(f32 send) { m_SubMixSend[1] = send; }
    virtual f32 GetSubMixSendC() const { return m_SubMixSend[2]; }
    virtual void SetSubMixSendC(f32 send) { m_SubMixSend[2] = send; }
    virtual f32 GetSubMixSendD() const { return m_SubMixSend[3]; }
    virtual void SetSubMixSendD(f32 send) { m_SubMixSend[3] = send; }
    virtual f32 GetSubMixSendE() const { return m_SubMixSend[4]; }
    virtual void SetSubMixSendE(f32 send) { m_SubMixSend[4] = send; }
    virtual f32 GetSubMixSendF() const { return m_SubMixSend[5]; }
    virtual void SetSubMixSendF(f32 send) { m_SubMixSend[5] = send; }
    virtual f32 GetSubMixSendG() const { return m_SubMixSend[6]; }
    virtual void SetSubMixSendG(f32 send) { m_SubMixSend[6] = send; }
    virtual f32 GetSubMixSendH() const { return m_SubMixSend[7]; }
    virtual void SetSubMixSendH(f32 send) { m_SubMixSend[7] = send; }
    /** Whether the mix volumes below are used, and the volume of output channel `ch`. */
    virtual void SetUseMixVolume(bool use) { m_UseMixVolume = use; }
    virtual bool IsUseMixVolume() const { return m_UseMixVolume; }
    virtual void SetMixVolume(u32 ch, f32 vol) { m_MixVolume[ch] = vol; }
    virtual f32 GetMixVolume(u32 ch) const { return m_MixVolume[ch]; }
    /** Two values that move over time and that nothing reads, and the environment volume. */
    virtual void SetOffsetA(f32 value, f32 fade);
    virtual f32 GetOffsetA() const { return m_OffsetA.GetValue(); }
    virtual void SetOffsetB(f32 value, f32 fade);
    virtual f32 GetOffsetB() const { return m_OffsetB.GetValue(); }
    virtual void SetEnvVolume(f32 vol, f32 fade);
    virtual f32 GetEnvVolume() const { return m_EnvVolume.GetValue(); }
    /**
     * The values sent to the back end: the product of the volume stages plus the swing, the pan,
     * the surround pan and the pitch with their swings, the filters and the sends.
     */
    virtual f32 CalcVolume() const;
    virtual f32 CalcPan() const { return m_Pan.GetValue(); }
    virtual f32 CalcSpan() const { return m_Span.GetValue() + m_SpanSwing.GetValue(); }
    virtual f32 CalcPitch() const { return m_Pitch.GetValue() + m_PitchSwing.GetValue(); }
    virtual f32 CalcLpf() const { return m_Lpf.GetValue() + m_LpfEx.GetValue() + m_DistanceLpf; }
    virtual f32 CalcHpf() const { return m_Hpf.GetValue(); }
    virtual f32 CalcBiquad() const { return m_Biquad.GetValue(); }
    virtual f32 CalcSendAuxA() const { return m_SendAuxA.GetValue(); }
    virtual f32 CalcSendAuxB() const { return m_SendAuxB.GetValue() + m_SendAuxBEx.GetValue(); }
    virtual f32 CalcSendAuxC() const { return m_SendAuxC.GetValue(); }
    virtual f32 CalcSubMixSendA() const { return m_SubMixSend[0]; }
    virtual f32 CalcSubMixSendB() const { return m_SubMixSend[1]; }
    virtual f32 CalcSubMixSendC() const { return m_SubMixSend[2]; }
    virtual f32 CalcSubMixSendD() const { return m_SubMixSend[3]; }
    virtual f32 CalcSubMixSendE() const { return m_SubMixSend[4]; }
    virtual f32 CalcSubMixSendF() const { return m_SubMixSend[5]; }
    virtual f32 CalcSubMixSendG() const { return m_SubMixSend[6]; }
    virtual f32 CalcSubMixSendH() const { return m_SubMixSend[7]; }
    /** The position and the velocity in the world. */
    virtual void SetPos(f32 x, f32 y, f32 z) {
        m_Pos.x = x;
        m_Pos.y = y;
        m_Pos.z = z;
    }
    virtual void GetPos(f32& x, f32& y, f32& z) const {
        x = m_Pos.x;
        y = m_Pos.y;
        z = m_Pos.z;
    }
    virtual void SetPos(const fnd::Vec3& pos) { m_Pos = pos; }
    virtual fnd::Vec3 GetPos() const { return m_Pos; }
    virtual void SetSurroundPos(f32 x, f32 y, f32 z) {
        m_SurroundPos.x = x;
        m_SurroundPos.y = y;
        m_SurroundPos.z = z;
    }
    virtual void GetSurroundPos(f32& x, f32& y, f32& z) const {
        x = m_SurroundPos.x;
        y = m_SurroundPos.y;
        z = m_SurroundPos.z;
    }
    virtual void SetSurroundPos(const fnd::Vec3& pos) { m_SurroundPos = pos; }
    virtual fnd::Vec3 GetSurroundPos() const { return m_SurroundPos; }
    /** The frames played since the delay ran out, and since the start. */
    virtual f32 GetPlayFrames() const { return m_PlayFrames; }
    virtual void SetPlayFrames(f32 frames) { m_PlayFrames = frames; }
    virtual f32 GetTotalFrames() const { return m_TotalFrames; }

    /** Where the envelope is. */
    bool IsEnvelopeRelease() const;
    bool IsEnvelopeStopped() const;
    bool IsEnvelopeDone() const;
    /** Whether the envelope is releasing, stopped or done. */
    bool IsEnvelopeEnd() const { return IsEnvelopeRelease() || IsEnvelopeStopped() || IsEnvelopeDone(); }

    // The values are one struct inside the class.
    struct {
        f32 m_BaseVolume;
        f32 m_VolumeRate;
        Fade m_Volume;
        Fade::CtrlTypeTime m_VolumeEx;
        Fade::CtrlTypeTime m_VolumeExEx;
        Fade::CtrlTypeTime m_ElementVolume;
        Fade::CtrlTypeTime m_UserVolume;
        Fade m_FadeVolume;
        f32 m_DataVolume;
        Fade::CtrlTypeTime m_Pan;
        Fade::CtrlTypeTime m_Span;
        Fade m_Pitch;
        Fade m_Silent;
        Fade::CtrlTypeTime m_MuteVolume;
        Fade::CtrlTypeTime m_PauseVolume;
        fnd::Vec3 m_Pos;
        fnd::Vec3 m_SurroundPos;
        // The direction a listener faces, in degrees.
        f32 m_Angle;
        f32 m_Delay;
        s32 m_Priority;
        f32 m_RandomVolume;
        f32 m_RandomPan;
        f32 m_RandomSpan;
        f32 m_RandomPitch;
        f32 m_RandomDelay;
        Fade::CtrlTypeTime m_VolumeSwing;
        Swing m_VolumeSwingParam;
        Fade::CtrlTypeTime m_PitchSwing;
        Swing m_PitchSwingParam;
        Fade::CtrlTypeTime m_SpanSwing;
        Swing m_SpanSwingParam;
        f32 m_PlayFrames;
        f32 m_TotalFrames;
        Fade::CtrlTypeAHDSR m_Envelope;
        f32 m_DistanceVolume;
        f32 m_DistanceLpf;
        Fade::CtrlTypeTime m_Biquad;
        Fade::CtrlTypeTime m_Hpf;
        Fade::CtrlTypeTime m_Lpf;
        Fade::CtrlTypeTime m_LpfEx;
        Fade::CtrlTypeTime m_SendAuxA;
        Fade::CtrlTypeTime m_SendAuxB;
        Fade::CtrlTypeTime m_SendAuxBEx;
        Fade::CtrlTypeTime m_SendAuxC;
        f32 m_SubMixSend[MIX_CHANNEL_COUNT];
        // The volumes of the sound's tracks (the largest of the voice's own, its slot's and its parents' counts); the
        // first is 1.
        f32 m_Levels[LEVEL_COUNT];
        Fade::CtrlTypeTime m_OffsetA;
        Fade::CtrlTypeTime m_OffsetB;
        Fade::CtrlTypeTime m_EnvVolume;
        bool m_UseMixVolume;
        f32 m_MixVolume[MIX_CHANNEL_COUNT];
    };
};

}  // namespace snd
