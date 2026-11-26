#pragma once

// snd::target::BaseNX: the sound library's NintendoWare Atk back end, with pools of voices,
// 3D actors and listeners, sound handles and start infos. Only the parts decompiled so far are
// declared.

#include "nn/audio/audio_Voice.h"
#include "snd/target/base.h"
#include "types.h"

namespace snd {
namespace target {

class Sound3DActorNX;
class SoundHandleNX;

// A 3D listener of the back end (class names from RTTI; vtable 0x7100e97150). BaseNX holds an
// array of them. Only the parts decompiled so far are declared.
class Sound3DListener {
public:
    virtual ~Sound3DListener() {}
};

class Sound3DListenerNX : public Sound3DListener {
public:
    // (0x7100060e58, 0x7100060f30)
    ~Sound3DListenerNX() override;

    u8 pad_08[0x100 - 0x08];
};

// The back end's 3D engine (class names from RTTI); snd::TargetSound3DEngine derives from the NX
// version.
class Sound3DEngine {
public:
    virtual ~Sound3DEngine() {}
};

class Sound3DEngineNX : public Sound3DEngine {
public:
    // (0x71000619ac, 0x71000619b0)
    ~Sound3DEngineNX() override;
};

// How a sound is to be started (class names from RTTI): the interface the back end's
// StartInfoNX fills in.
class StartInfo {
public:
    virtual ~StartInfo() {}
    virtual void SetFlags(u32 flags) = 0;
    virtual void AddFlags(u32 flags) = 0;
    virtual void SetPriority(s32 priority) = 0;
    virtual void SetActorPlayerId(s32 id) = 0;
    virtual s32 GetActorPlayerId() = 0;
    virtual void SetSoundId(const char* name) = 0;
    virtual s32 GetSoundId() = 0;
    virtual void SetSoundName(s32 index, s32 id, const char* name, bool prepare) = 0;
    virtual void SetUserCallback(void* handle) = 0;
    virtual void SetDelayTime(s32 time) = 0;
    virtual s32 GetDelayTime() = 0;
    virtual void ResetFade() = 0;
    virtual void SetSoundInfo(void* handle) = 0;
    virtual void SetListener(s32 index) = 0;
    virtual void SetParams(void* params) = 0;
};

class StartInfoNX : public StartInfo {
public:
    // (0x710006ddf0, 0x710006ddf4)
    ~StartInfoNX() override;

    void SetFlags(u32 flags) override;
    void AddFlags(u32 flags) override;
    void SetPriority(s32 priority) override;
    void SetActorPlayerId(s32 id) override;
    s32 GetActorPlayerId() override;
    // The id of the item called `name`; kept unchanged if there is none.
    void SetSoundId(const char* name) override;
    s32 GetSoundId() override;
    void SetDelayTime(s32 time) override;
    s32 GetDelayTime() override;
    void ResetFade() override;
    // Plays the sound for the back end's listener `index`.
    void SetListener(s32 index) override;

    u32 m_Flags;
    s32 m_Priority;
    s32 m_ActorPlayerId;
    s32 m_SoundId;
    u8 pad_18[0x1c - 0x18];
    s32 m_DelayTime;
    u8 pad_20[0x138 - 0x20];
    s32 m_FadeMode;
    bool m_FadeHold;
    u8 pad_13d[0x160 - 0x13d];
    Sound3DListenerNX* m_Listener;
};

// A voice of the back end (class names from RTTI): a voice slot of the nn::audio renderer that
// plays queued wave buffers. SoundVoiceNX calls the renderer under the AudioSystem's mutex.
class SoundVoice {
public:
    virtual ~SoundVoice();
    // Takes a slot of the renderer for `channelCount` channels of the format m_Format.
    virtual void Acquire(s32 id, s32 channelCount) {}
    virtual void Release() {}
    virtual bool IsAcquired() const { return m_Acquired; }
    virtual bool IsValid() { return false; }
    // Memory for wave data, aligned to 0x1000 (0x7100061cb4), and giving it back (0x7100061cd0).
    virtual void* AllocBuffer(u32 size) { return nullptr; }
    virtual void FreeBuffer(void* buffer) {}
    virtual bool AppendWaveBuffer(void* waveBuffer) { return false; }
    virtual void* GetReleasedWaveBuffer() { return nullptr; }
    virtual s32 GetWaveBufferCount() { return 0; }
    virtual u64 GetPlayedSampleCount() { return 0; }
    virtual void SetVolume(f32 volume) {}
    virtual void SetPan(f32 pan) {}
    virtual void SetChannelPan(s32 channel, f32 pan) {}
    virtual void Play() {}
    virtual void Stop() {}
    virtual bool IsPlaying() { return false; }

    // The data formats of m_Format.
    enum Format {
        FORMAT_PCM8,
        FORMAT_PCM16,
        FORMAT_ADPCM,
    };

    s32 m_SampleRate;
    s32 m_ChannelCount;
    s32 m_Format;
    s32 m_Priority;
    s32 m_FrameSize;
    f32 m_Pan;
    f32 m_ChannelPan[4];
    bool m_Acquired;
    u8 pad_31[0x38 - 0x31];
};

class SoundVoiceNX : public SoundVoice {
public:
    // (0x71000619b4, 0x7100061a24)
    ~SoundVoiceNX() override;

    void Acquire(s32 id, s32 channelCount) override;
    void Release() override;
    bool IsValid() override;
    s32 GetWaveBufferCount() override;
    u64 GetPlayedSampleCount() override;
    void SetVolume(f32 volume) override;
    void SetPan(f32 pan) override;
    void SetChannelPan(s32 channel, f32 pan) override;
    void Play() override;
    void Stop() override;
    bool IsPlaying() override;

    // Sets the voice's mix volumes from m_Pan (0x71000621ac).
    void UpdateMixVolume();

    nn::audio::VoiceType m_Voice;
};

// The back end's sound handle (class names from RTTI), a weak reference to a sound whose
// accessors lock the AudioSystem's mutex. Only the parts decompiled so far are declared; the
// methods are slots of the vtable at 0x7100e970a8.
class SoundHandle {
public:
    virtual ~SoundHandle() {}
};

class SoundHandleNX : public SoundHandle {
public:
    // Whether m_Duration holds a value (slot 11, 0x71000608dc).
    bool IsDurationKnown();
    // Forgets m_Duration (slot 12, 0x71000608e4).
    void ResetDuration();
    // The milliseconds played so far (slot 18, 0x7100060d40).
    f32 GetPlayTime();

    u8 pad_08[0x48 - 0x08];
    f32 m_PlayTime;
    f32 m_Duration;
    bool m_DurationKnown;
    u8 pad_51[0x58 - 0x51];
};

// The back end proper (class names from RTTI). Its methods are slots of the vtable at
// 0x7100e972d0; only the parts decompiled so far are declared, so they are not virtual here.
class BaseNX : public Base {
public:
    // The back end (0x710005fdd0).
    static BaseNX* GetInstance();

    // Slots 128-142: set, get and address of each of the five switches.
    void SetSwitch0(bool on);
    bool GetSwitch0();
    bool* GetSwitch0Address();
    void SetSwitch1(bool on);
    bool GetSwitch1();
    bool* GetSwitch1Address();
    void SetSwitch2(bool on);
    bool GetSwitch2();
    bool* GetSwitch2Address();
    void SetSwitch3(bool on);
    bool GetSwitch3();
    bool* GetSwitch3Address();
    void SetSwitch4(bool on);
    bool GetSwitch4();
    bool* GetSwitch4Address();

    u8 pad_08[0x12 - 0x08];
    bool m_Switches[5];
    u8 pad_17[0x7a30 - 0x17];
    // Seven fit before the frame time that slot 9 reads at 0x8210.
    Sound3DListenerNX m_Listeners[7];
    u8 pad_8130[0x8320 - 0x8130];
};

}  // namespace target
}  // namespace snd
