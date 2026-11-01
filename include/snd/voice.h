#pragma once

// snd::VoiceBase and snd::Voice: a playing sound (class names from RTTI). VoiceBase joins
// snd::Obj, snd::Param and snd::HandlePtr and holds the voice's state; Voice adds the playback
// interface the library calls; snd::SeqVoice (sequences) and snd::VibVoice (vibration) derive
// from Voice. A voice plays its data through a back-end voice (m_Target). It can belong to an
// actor (m_Actor): the members ending in "From" act only when called for that actor. Only the
// parts decompiled so far are defined.

#include "snd/fade.h"
#include "snd/fnd/mutex.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

class Actor;

namespace data {
struct VoiceData;
}  // namespace data

class VoiceBase : public Obj, public Param, public HandlePtr {
public:
    // (0x710005eca0)
    ~VoiceBase() override;

    // The data a voice without its own uses (0x710005ed1c).
    virtual const data::VoiceData* const* GetDefaultData();

    u8 pad_8a0[0x8b0 - 0x8a0];
    const data::VoiceData* m_Data;
    u8 pad_8b8[0x908 - 0x8b8];
    // The mixer slot it plays through and the actor it belongs to.
    Handle m_Slot;
    u8 pad_918[0x938 - 0x918];
    Handle m_Actor;
    u8 pad_948[0x970 - 0x948];
    bool m_Stopped;
    u8 pad_971[0x984 - 0x971];
    bool m_Muted;
    bool m_Paused;
    u8 pad_986[0x9a8 - 0x986];
    u32 m_Flags;
    u8 pad_9ac[0x9b0 - 0x9ac];
    fnd::Mutex m_Mutex;
};

class Voice : public VoiceBase {
public:
    // (0x710005ab60)
    ~Voice() override;

    void Release() override;
    void Update() override;
    const data::VoiceData* const* GetDefaultData() override;

    // Releases the voice once it has stopped.
    virtual void ReleaseIfStopped();
    // Whether the voice can play this frame.
    virtual bool IsPlayable(f32 frames);
    // Asks the back end to update the voice.
    virtual void RequestUpdate();
    // The distance to the listener, as last computed (CalcDistance).
    virtual f32 GetDistance() const;
    // Stops over `fade`; `force` makes the fade's time the release time even if it is shorter.
    virtual void StopFrom(const Fade& fade, Actor* actor, bool force);
    virtual void Stop(const Fade& fade, bool force);
    // Stops at once.
    virtual void KillFrom(Actor* actor);
    virtual void Kill();
    // Mute, pause and the second pause (the one the music's Pause2 uses), each over `fade`
    // milliseconds.
    virtual void MuteFrom(f32 fade, Actor* actor);
    virtual void Mute(f32 fade, bool force);
    virtual void ResumeMuteFrom(f32 fade, Actor* actor);
    virtual void ResumeMute(f32 fade);
    virtual void PauseFrom(f32 fade, Actor* actor);
    virtual void Pause(f32 fade, bool force);
    virtual void ResumePauseFrom(f32 fade, Actor* actor);
    virtual void ResumePause(f32 fade);
    virtual void Pause2From(f32 fade, Actor* actor);
    virtual void Pause2(f32 fade);
    virtual void ResumePause2From(f32 fade, Actor* actor);
    virtual void ResumePause2(f32 fade);
    virtual bool IsActiveFrom(Actor* actor);
    virtual bool IsActive();
    virtual bool IsMuted() const;
    virtual bool IsPaused() const;
    // Sets the volume of `actor`'s Param unless `skip`.
    virtual void SetActorVolume(f32 vol, f32 fade, Actor* actor, bool skip);
    // The volume, 0 if `skip`.
    virtual f32 GetVolume(bool skip);
    // A handle to `actor`, or an empty one if `none`.
    virtual Handle GetActorHandle(Actor* actor, bool none);
    virtual f32 CalcDistance();
    // The play position, in milliseconds.
    virtual f32 GetPlayTime(bool total);
    virtual bool IsPlayStarted();
    virtual void UpdatePlayState();
    virtual bool IsPlayFinished();
    virtual f32 GetStopTime() const;
    // The values sent to the back end: the voice's own, its data's, its slot's and its actor's.
    virtual f32 CalcVolume();
    virtual f32 CalcPan();
    virtual f32 CalcSpan();
    virtual f32 CalcPitch();
    virtual f32 CalcLpf();
    virtual f32 CalcBiquad();
    virtual f32 CalcSendAuxA();
    virtual f32 CalcSendAuxB();
    virtual f32 CalcSendAuxC();
    virtual f32 CalcSubMixSendA();
    virtual f32 CalcSubMixSendB();
    virtual f32 CalcLevel();
    virtual void SetFlags(u32 flags);
    virtual u32 GetFlags() const;
    virtual void OnFlags(u32 flags);
    virtual void OffFlags(u32 flags);
    virtual bool IsFlags(u32 flags) const;
    virtual void SetHold(bool hold);
    virtual bool IsHold() const;
    // Whether the slot plays the voice.
    virtual bool IsSlotActive();
    virtual s32 GetDataType() const;
    virtual s32 GetDataIndex() const;
    // The voice's work for one frame.
    virtual void UpdateVoice(bool force);

    // Whether a prepared voice has loaded (0x710005c260), and starts it (0x710005c558).
    bool IsPrepared();
    void Start();
};

}  // namespace snd
