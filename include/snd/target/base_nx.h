#pragma once

// snd::target::BaseNX: the sound library's NintendoWare Atk back end, with pools of voices,
// 3D actors and listeners, sound handles and start infos. Only the parts decompiled so far are
// declared.

#include <string.h>

#include "nn/atk/atk_SoundArchivePlayer.h"
#include "nn/audio/audio_Voice.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "nn/atk/atk_SoundHandle.h"
#include "nn/audio/audio_AudioOut.h"
#include "nn/audio/audio_Voice.h"
#include "nn/os/os_SystemEvent.h"
#include "nn/os/os_Thread.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fnd/vec3.h"
#include "snd/target/base.h"
#include "types.h"

namespace snd {
class Manager;

class Listener;
class Manager;
class Voice;

namespace target {

class BaseNX;
class SoundHandle;
class StartInfo;

class Sound3DActorNX;
class SoundHandleNX;

// A 3D listener of the back end (class names from RTTI; vtable 0x7100e97150), 0x60 bytes, from
// BaseNX's pool: a toolkit listener (nn::atk::Sound3DListener) in one of an archive's two 3D
// managers.
class Sound3DListener {
public:
    virtual ~Sound3DListener() {}

    // The toolkit listener's parameters (slots 2-5, read back by 7-9), under the sound thread's
    // lock; slot 6 sets the speed of sound of its 3D manager through the back end (per frame),
    // slot 10 takes a snd::Listener's position and direction.
    virtual void SetMaxBiquadFilterValue(f32 value) = 0;
    virtual void SetInteriorSize(f32 size) = 0;
    virtual void SetMaxVolumeDistance(f32 distance) = 0;
    virtual void SetUnitDistance(f32 distance) = 0;
    virtual void SetSonicVelocity(f32 velocity) = 0;
    virtual f32 GetInteriorSize() = 0;
    virtual f32 GetMaxVolumeDistance() = 0;
    virtual f32 GetUnitDistance() = 0;
    virtual void UpdateMatrix(Listener* listener) = 0;

protected:
    // FAKE: the fields set by a base constructor, so they are stored before the vtable pointer as in
    // main's Sound3DListenerNX ctor (stp of both, then the vptr).
    Sound3DListener(s32 archive, s32 index) : m_Index(index), m_Archive(archive) {}

public:
    // The 3D manager and the archive it is in.
    s32 m_Index;    // 0x08
    s32 m_Archive;  // 0x0c
};
static_assert(sizeof(Sound3DListener) == 0x10, "Sound3DListener layout");
static_assert(offsetof(Sound3DListener, m_Archive) == 0xc, "Sound3DListener layout");

class Sound3DListenerNX : public Sound3DListener {
public:
    // A listener in 3D manager `index` of archive `archive` (0x7100060d48).
    Sound3DListenerNX(s32 archive, s32 index);
    // (0x7100060e58, 0x7100060f30)
    ~Sound3DListenerNX() override;

    // (0x7100060f54-0x7100061168)
    void SetMaxBiquadFilterValue(f32 value) override;
    void SetInteriorSize(f32 size) override;
    void SetMaxVolumeDistance(f32 distance) override;
    void SetUnitDistance(f32 distance) override;
    void SetSonicVelocity(f32 velocity) override;
    f32 GetInteriorSize() override;
    f32 GetMaxVolumeDistance() override;
    f32 GetUnitDistance() override;
    void UpdateMatrix(Listener* listener) override;

    fnd::UniquePtr<nn::atk::Sound3DListener> m_Listener;  // 0x10
    u8 pad_18[0x20 - 0x18];
    // The listener's matrix, as handed to the toolkit.
    f32 m_Matrix[4][4];  // 0x20
};
static_assert(sizeof(Sound3DListenerNX) == 0x60, "Sound3DListenerNX layout");
static_assert(offsetof(Sound3DListenerNX, m_Listener) == 0x10, "Sound3DListenerNX layout");
static_assert(offsetof(Sound3DListenerNX, m_Matrix) == 0x20, "Sound3DListenerNX layout");

// A 3D actor of the back end (class names from RTTI; vtable 0x7100e971b8), 0x18 bytes, from
// BaseNX's pool: the toolkit actor (nn::atk::Sound3DActor) a snd::Actor's voices play through.
class Sound3DActor {
public:
    virtual ~Sound3DActor() {}

    // Starts a voice's sound through the actor (slot 2); 0 or the toolkit's start result.
    virtual s32 StartSound(SoundHandle* handle, StartInfo* info, Voice* voice) = 0;
    virtual fnd::Vec3 GetPosition() = 0;
    virtual void SetPosition(const fnd::Vec3& pos) = 0;
    virtual void SetVelocity(const fnd::Vec3& velocity) = 0;
    virtual fnd::Vec3 GetVelocity() = 0;
    virtual void ResetPosition() = 0;
    virtual void SetUserParam(s32 param) = 0;
};

class Sound3DActorNX : public Sound3DActor {
public:
    // The actor of archive `archive`'s player, in its 3D manager `index` (0x71000613a0).
    Sound3DActorNX(s32 archive, s32 index);
    // (0x710006147c, 0x7100061528)
    ~Sound3DActorNX() override;

    // (0x71000615c8-0x7100061954)
    s32 StartSound(SoundHandle* handle, StartInfo* info, Voice* voice) override;
    fnd::Vec3 GetPosition() override;
    void SetPosition(const fnd::Vec3& pos) override;
    void SetVelocity(const fnd::Vec3& velocity) override;
    fnd::Vec3 GetVelocity() override;
    void ResetPosition() override;
    void SetUserParam(s32 param) override;

    // The 3D manager and the archive it is in.
    s32 m_Index;    // 0x08
    s32 m_Archive;  // 0x0c
    fnd::UniquePtr<nn::atk::Sound3DActor> m_Actor;  // 0x10
};
static_assert(sizeof(Sound3DActorNX) == 0x18, "Sound3DActorNX layout");
static_assert(offsetof(Sound3DActorNX, m_Index) == 0x8, "Sound3DActorNX layout");
static_assert(offsetof(Sound3DActorNX, m_Actor) == 0x10, "Sound3DActorNX layout");

// The back end's 3D engine (class names from RTTI); snd::TargetSound3DEngine derives from the NX
// version.
class Sound3DEngine {
public:
    virtual ~Sound3DEngine() {}
};

class Sound3DEngineNX : public Sound3DEngine {
public:
    // (0x7100061990)
    Sound3DEngineNX(void* owner, s32 index, s32 archive);
    // (0x71000619ac, 0x71000619b0)
    ~Sound3DEngineNX() override;

    void* m_Owner;
    s32 m_Archive;
    s32 m_Index;
    // The toolkit's engine the 3D managers take (BaseNX::SetSound3DEngine).
    nn::atk::Sound3DEngine* m_Engine;
};

// The flags of StartInfo::AddFlags: which of its parts the back end applies.
enum StartFlag {
    START_FLAG_START_OFFSET = 1 << 0,
    START_FLAG_SOUND_ID = 1 << 1,
    START_FLAG_DELAY = 1 << 3,
    START_FLAG_CALLBACK = 1 << 5,
    START_FLAG_SOUND_NAME = 1 << 10,
    START_FLAG_LISTENER = 1 << 16,
    START_FLAG_FADE = 1 << 17,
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
    virtual void SetSoundName(s32 id, s32 archive, const char* addon, bool prepare) = 0;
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
    // The play parameters the start info carries (0x90 bytes at 0x80): a start offset, a rate, a
    // volume and eight tracks of volume and pan.
    struct Params {
        struct Track {
            u8 m_Volume;
            u8 m_Mute[3];
            u8 m_Pan;
            u8 m_Span[3];
            u8 m_Bank[2];
            u8 m_Flags[4];
        };

        // Inline, emitted out of line (0x710006de98): the pool's Alloc calls it without knowing
        // what it writes.
        Params() {
            m_StartOffset = 0.0f;
            m_Rate = 1.0f;
            m_Volume = 0x7f;
            m_Priority[0] = 0;
            m_Priority[1] = 0;
            m_Hold = 0;
            for (s32 i = 0; i < 8; i++) {
                Track& track = m_Tracks[i];
                track.m_Volume = 0x7f;
                track.m_Pan = 0x40;
                track.m_Span[0] = 0;
                track.m_Span[1] = 0;
                track.m_Span[2] = 0;
                memset(track.m_Bank, 0xff, sizeof(track.m_Bank));
                memset(track.m_Mute, 0, sizeof(track.m_Mute));
                track.m_Flags[0] = 0;
                track.m_Flags[1] = 0;
                track.m_Flags[2] = 0;
            }
            m_Tracks[7].m_Flags[3] = 0;
            m_ReadMode = 0;
            m_PlayerId = -1;
            m_UserData = 0;
            m_Flags = 0;
            m_Mute[0] = 0;
            m_Mute[1] = 0;
        }

        f32 m_StartOffset;
        f32 m_Rate;
        u8 m_Volume;
        u8 m_Mute[2];
        u8 m_Flags;
        u8 m_Priority[2];
        u8 m_Hold;
        u8 pad_0f;
        Track m_Tracks[8];
        // How SetSoundName read them: 1, or 2 for a prepared sound.
        s32 m_ReadMode;  // 0x80
        s32 m_PlayerId;
        u64 m_UserData;
    };

    // The pool's constructor clears the start info after building its parameters.
    StartInfoNX() { memset(&m_Flags, 0, sizeof(StartInfoNX) - sizeof(void*)); }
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
    // Reads the parameters of sound `id` of archive `archive` (or its add-on archive `addon`)
    // into m_Params (0x710005fde4).
    void SetSoundName(s32 id, s32 archive, const char* addon, bool prepare) override;
    // Hands the back end the voice's user parameter through GetUserParamCallback
    // (0x710005ff0c), and the cached stream of a voice's sound (0x710005ffa8).
    void SetUserCallback(void* handle) override;
    void SetSoundInfo(void* handle) override;
    // For a stream whose sound user parameter names a localized path ("stream/<a>_<b>..."), builds
    // that path under the sound and stream directories into m_StreamPathBuffer (0x7100060030).
    void SetParams(void* params) override;
    // Hands the back end a voice's pending user parameter once (0x710005ff60).
    static bool GetUserParamCallback(s32* param, void* voice);

    // The toolkit's start info starts here (Sound3DActor::StartSound takes &m_Flags).
    u32 m_Flags = 0;      // 0x08
    s32 m_Priority;       // 0x0c
    s32 m_ActorPlayerId;  // 0x10
    s32 m_SoundId;        // 0x14
    u8 pad_18[0x1c - 0x18];
    s32 m_DelayTime;  // 0x1c
    // The toolkit's defaults before the constructor clears it all (main's inlined constructor
    // stores them first; meaning not traced).
    u64 m_ToolkitDefaults[2] = {};  // 0x20
    s64 m_ToolkitIds[2] = {-1, -1};  // 0x30
    // The external path of the stream (m_StreamPathBuffer once SetParams built one).
    const char* m_StreamPath = nullptr;  // 0x40
    // The cached stream's data and size.
    void* m_StreamData = nullptr;  // 0x48
    u64 m_StreamSize = 0;          // 0x50
    // The user parameter callback and its voice.
    bool (*m_UserCallback)(s32* param, void* voice) = nullptr;  // 0x58
    void* m_UserCallbackArg = nullptr;                          // 0x60
    u64 m_ToolkitData68 = 0;  // 0x68
    bool m_ToolkitFlag70 = false;  // 0x70
    u8 pad_71[0x78 - 0x71];
    u64 m_ToolkitData78 = 0;  // 0x78
    Params m_Params;  // 0x80
    u8 pad_110[0x138 - 0x110];
    s32 m_FadeMode;  // 0x138
    bool m_FadeHold;
    u8 pad_13d[0x160 - 0x13d];
    // The back end's sub mix the sound plays through.
    nn::atk::SubMix* m_Listener;  // 0x160
    u8 pad_168[0x170 - 0x168];
    char m_StreamPathBuffer[0x100];  // 0x170
};
static_assert(sizeof(StartInfoNX::Params) == 0x90, "StartInfoNX::Params layout");
static_assert(offsetof(StartInfoNX::Params, m_ReadMode) == 0x80, "StartInfoNX::Params layout");

// A voice of the back end (class names from RTTI): a voice slot of the nn::audio renderer that
// plays queued wave buffers. SoundVoiceNX calls the renderer under the AudioSystem's mutex.
class SoundVoice {
public:
    SoundVoice()
        : m_SampleRate(48000),
          m_ChannelCount(1),
          m_Format(FORMAT_PCM16),
          m_Priority(-1),
          m_FrameSize(2),
          m_Pan(0.0f),
          m_ChannelPan(),
          m_Acquired(false) {}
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
    SoundVoiceNX() {
        // FAKE: the addresses are taken in a loop of their own: main finds the slots' wave data a slot's size apart from the
        // first one, all four addresses before any clearing, so the voice and the first wave data
        // are cleared with one memset and the other three after it.
        WaveData* data[4];
        data[0] = &m_WaveSlots[0].m_Data;
        for (s32 i = 1; i < 4; i++) {
            data[i] = reinterpret_cast<WaveData*>(reinterpret_cast<u8*>(data[i - 1]) + sizeof(WaveSlot));
        }
        memset(&m_Voice, 0, sizeof(m_Voice));
        for (s32 i = 0; i < 4; i++) {
            memset(data[i], 0, sizeof(WaveData));
        }
        m_ChannelPan[0] = 1.0f;
        m_ChannelPan[1] = 0.0f;
        m_ChannelPan[2] = 0.0f;
        m_ChannelPan[3] = 0.0f;
    }
    // (0x71000619b4, 0x7100061a24)
    ~SoundVoiceNX() override;

    void Acquire(s32 id, s32 channelCount) override;
    void Release() override;
    bool IsValid() override;
    // Memory for wave data, aligned to 0x1000 (0x7100061cb4), and giving it back (0x7100061cd0).
    void* AllocBuffer(u32 size) override;
    void FreeBuffer(void* buffer) override;
    bool AppendWaveBuffer(void* waveBuffer) override;
    void* GetReleasedWaveBuffer() override;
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

#pragma pack(push, 4)
    // A wave buffer as its owner hands it to AppendWaveBuffer (0x40c bytes, 4-aligned): the
    // samples and their size, and the renderer's wave buffer the voice queues for it.
    struct WaveData {
        const void* m_Data;                  // 0x00
        u32 m_Size;                          // 0x08
        nn::audio::WaveBuffer m_WaveBuffer;  // 0x0c
        u8 pad_4c[0x40c - 0x4c];
    };
#pragma pack(pop)
    // A queued wave buffer: the voice's copy of what it was handed.
    struct WaveSlot {
        WaveData m_Data;
        u8 pad_40c[0x410 - 0x40c];
    };

    nn::audio::VoiceType m_Voice;  // 0x38
    // The four wave buffers that can be queued at once (free while m_Data.m_Data is null).
    WaveSlot m_WaveSlots[4];  // 0x40
};
static_assert(sizeof(SoundVoiceNX::WaveData) == 0x40c, "SoundVoiceNX::WaveData layout");
static_assert(offsetof(SoundVoiceNX::WaveData, m_WaveBuffer) == 0xc, "SoundVoiceNX::WaveData layout");

static_assert(offsetof(SoundVoiceNX, m_Voice) == 0x38, "SoundVoiceNX::m_Voice");
static_assert(offsetof(SoundVoiceNX, m_WaveSlots) == 0x40, "SoundVoiceNX::m_WaveSlots");
static_assert(offsetof(StartInfoNX, m_Listener) == 0x160, "StartInfoNX::m_Listener");

// The back end's sound handle (class names from RTTI), a weak reference to a sound whose
// accessors lock the AudioSystem's mutex. Only the parts decompiled so far are declared; the
// methods are slots of the vtable at 0x7100e970a8.
class SoundHandle {
public:
    virtual ~SoundHandle() {}

    // Lets the sound go (2); whether it has one (3), loaded (4), and starts a prepared one (5).
    virtual void Detach() = 0;
    virtual bool IsAttached() = 0;
    virtual bool IsPrepared() = 0;
    virtual void StartPrepared() = 0;
    // Mute, pause and stop over `frames` frames (6-8).
    virtual void Mute(bool mute, s32 frames) = 0;
    virtual void Pause(bool pause, s32 frames) = 0;
    virtual void Stop(s32 frames) = 0;
    // The volume of the tracks in `tracks` (9).
    virtual void SetTrackVolume(u32 tracks, f32 volume, s32 frames) = 0;
    // The play position in milliseconds, less `offset` frames (10).
    virtual f32 GetPlayPosition(s32 offset) = 0;
    virtual bool IsDurationKnown() = 0;
    virtual void ResetDuration() = 0;
    virtual bool IsLoop() = 0;
    virtual bool IsHandleAttached(SoundHandle* handle) = 0;
    virtual void ApplyPriority(s32 priority) = 0;
    // Counts the play time from now (16), and adds this frame's (17).
    virtual void StartTimer() = 0;
    virtual void Update() = 0;
    virtual f32 GetPlayTime() = 0;

    SoundHandle() : m_Archive(0), m_GroupName(nullptr), m_SoundId(0xffffffff), m_StartInfo(nullptr) {}

    void SetArchive(s32 archive) { m_Archive = archive; }
    void SetGroupName(const char* name) { m_GroupName = name; }
    void SetSoundId(u32 id) { m_SoundId = id; }

    // The back end's item: the archive the sound is in, the add-on archive (group) it names, the
    // item's id, and the start info it was started with.
    s32 m_Archive;            // 0x08
    const char* m_GroupName;  // 0x10
    u32 m_SoundId;            // 0x18
    StartInfo* m_StartInfo;   // 0x20
};
static_assert(offsetof(SoundHandle, m_StartInfo) == 0x20, "SoundHandle layout");

class SoundHandleNX : public SoundHandle {
public:
    SoundHandleNX()
        : m_Lpf(0.0f), m_Biquad(0.0f), m_BiquadType(0), m_Timing(false), m_LastTick(0),
          m_PlayTime(0.0f), m_Duration(0.0f), m_DurationKnown(false) {}
    // (0x7100060440, 0x7100060454)
    ~SoundHandleNX() override;

    void Detach() override;
    bool IsAttached() override;
    bool IsPrepared() override;
    void StartPrepared() override;
    void Mute(bool mute, s32 frames) override;
    void Pause(bool pause, s32 frames) override;
    void Stop(s32 frames) override;
    void SetTrackVolume(u32 tracks, f32 volume, s32 frames) override;
    f32 GetPlayPosition(s32 offset) override;
    // Whether m_Duration holds a value (slot 11, 0x71000608dc).
    bool IsDurationKnown() override;
    // Forgets m_Duration (slot 12, 0x71000608e4).
    void ResetDuration() override;
    bool IsLoop() override;
    bool IsHandleAttached(SoundHandle* handle) override;
    void ApplyPriority(s32 priority) override;
    void StartTimer() override;
    void Update() override;
    // The milliseconds played so far (slot 18, 0x7100060d40).
    f32 GetPlayTime() override;

    nn::atk::SoundHandle m_Handle;
    // What UpdateVoice last gave the toolkit: the low-pass filter, the biquad value and type.
    f32 m_Lpf;           // 0x30
    f32 m_Biquad;        // 0x34
    u32 m_BiquadType;    // 0x38
    // Whether the play time counts, and the tick it was last counted at.
    bool m_Timing;
    s64 m_LastTick;
    f32 m_PlayTime;
    f32 m_Duration;
    bool m_DurationKnown;
    u8 pad_51[0x58 - 0x51];
};
static_assert(sizeof(SoundHandleNX) == 0x58, "SoundHandleNX layout");
static_assert(offsetof(SoundHandleNX, m_Lpf) == 0x30, "SoundHandleNX layout");
static_assert(offsetof(SoundHandleNX, m_BiquadType) == 0x38, "SoundHandleNX layout");

// The archives' parameters hook (class names from RTTI; vtable 0x7100e979b0), 0x20 bytes. The
// defaults leave every item's parameters alone; each archive record keeps one, set up with its
// archive index and, for an add-on archive, that archive's name.
class SoundArchiveParametersHook : public nn::atk::detail::SoundArchiveParametersHook {
public:
    ~SoundArchiveParametersHook() override {}
    bool IsTargetItem(const char* label) override;
    const char* GetItemLabel(u32 id) override;
    u32 GetItemId(const char* label) override;
    s32 GetSoundType(const char* label) override;
    u8 GetVolume(const char* label) override;
    u8 GetPlayerPriority(const char* label) override;
    u8 GetChannelPriority(const char* label) override;
    u8 GetActorPlayerId(const char* label) override;
    u32 GetPlayerId(const char* label) override;
    u32 GetUserParam(const char* label) override;
    void SetUserParam(const char* label, u32 param) override;
    s32 GetPanMode(const char* label) override;
    // The 3D parameters the hook holds, if any.
    bool ReadSound3DInfo(const char* label, void* info) override;
    s32 GetPanCurve(const char* label) override;
    bool GetFrontBypass(const char* label) override;
    u8 GetRemoteFilter(const char* label) override;
    s32 GetDecodeMode(const char* label) override;
    bool GetLoopFlag(const char* label) override;
    u32 GetStartOffset(const char* label, u32 offset) override;

    s32 m_Archive = 0;        // 0x0c
    const char* m_AddonName = nullptr;
    // Set by Sound3DActorNX::StartSound around its start: the 3D parameters of the voice's data.
    const nn::atk::SoundArchive::Sound3DInfo* m_Sound3DInfo = nullptr;
};
static_assert(sizeof(SoundArchiveParametersHook) == 0x20, "SoundArchiveParametersHook layout");
static_assert(offsetof(SoundArchiveParametersHook, m_Archive) == 0xc, "SoundArchiveParametersHook layout");

// The back end proper (class names from RTTI). Its methods are slots of the vtable at
// 0x7100e972d0: slots 2-127 are Base's, the rest are declared here without virtual.
class BaseNX : public Base {
public:
    // One sound archive (0x3d08 bytes): its file and memory versions, its player, data manager,
    // loader and two 3D managers, the buffers of all of them and up to eight add-on archives.
    struct Archive {
        struct Addon {
            char m_Name[0x40] = {};
            nn::atk::AddonSoundArchive m_Archive = {};  // 0x40
            nn::atk::SoundDataManager m_DataManager;    // 0x330
            fnd::UniquePtr<u8> m_Data;                  // 0x570: the copy of the archive
            fnd::UniquePtr<u8> m_DataManagerBuffer;     // 0x578
            SoundArchiveParametersHook m_Hook = {};     // 0x580
            bool m_IsOpen = false;                      // 0x5a0
        };

        // The archive the items come from: the memory one once one is opened.
        nn::atk::SoundArchive* GetSoundArchive() {
            if (m_UseMemoryArchive) {
                return &m_MemoryArchive;
            }
            return &m_FsArchive;
        }

        // The buffers other than m_StreamBuffer and m_CacheBuffer (in the fx heap) are owned: the
        // archive's destructor (0x7100066790, compiler-generated) frees them.
        char m_Name[0x40] = {};
        s32 m_Index = 0;  // 0x40
        nn::atk::FsSoundArchive m_FsArchive;                // 0x48
        nn::atk::MemorySoundArchive m_MemoryArchive;        // 0x658
        nn::atk::SoundArchivePlayer m_Player;               // 0x948
        nn::atk::SoundDataManager m_DataManager;            // 0xc58
        nn::atk::Sound3DManager m_Sound3DManagers[2];       // 0xe98
        fnd::UniquePtr<u8> m_HeaderBuffer;                  // 0xf58
        fnd::UniquePtr<u8> m_LabelBuffer;                   // 0xf60
        fnd::UniquePtr<u8> m_DataManagerBuffer;             // 0xf68
        fnd::UniquePtr<u8> m_PlayerBuffer;                  // 0xf70
        void* m_StreamBuffer = nullptr;                     // 0xf78
        fnd::UniquePtr<u8> m_SetupBuffer;                   // 0xf80
        void* m_CacheBuffer = nullptr;                      // 0xf88
        fnd::UniquePtr<u8> m_Sound3DBuffers[2];             // 0xf90
        Addon m_Addons[8] = {};                             // 0xfa0
        SoundArchiveParametersHook m_Hook = {};             // 0x3ce0
        bool m_UseMemoryArchive = false;                    // 0x3d00
        bool m_IsOpen = false;                              // 0x3d01
    };

    // Slot 6: the frame's work for the archives' players when the update thread does not do it.
    void Update() override;
    void Sleep(s32 msec) override;
    void UpdateFrameTime() override;
    f32 GetFrameTime() const override;
    f32 GetFrameCount() const override;
    const void* FindDataList(const char* name, const void* arg1, const void* arg2,
                             const void* arg3) override;
    void AddArchive(const void* info, const char* path, bool content) override;
    void OpenArchive(s32* id, const char* name) override;
    void RemoveArchive(const char* name) override;
    void AddAddonArchive(const char* name, const void* data, size_t size,
                              const char* path) override;
    void RemoveAddonArchive(const char* name, const char* addon) override;
    s32 GetItemId(const char* name) override;
    s32 GetItemIdArchive(const char* name, s32* archive, void** data) override;
    void* GetFileAddress(u32 id, s32 archive) override;
    bool IsLoadedInGroup(u32 id, s32 archive, const char* name) override;
    bool IsLoaded(u32 id, s32 archive) override;
    s32 GetHeapLevel() override;
    void LoadHeapLevel(s32 level) override;
    void LoadData(u32 id, s32 archive) override;
    bool LoadDataTo(s32* id, void* heap, s32 archive) override;
    void LoadDataTo(void* heap, void* data, s32 archive) override;
    void* AllocFxBuffer(size_t size, size_t alignment) override;
    void* AllocFxBuffer(const void* data, size_t size, size_t alignment) override;
    void FreeFxBuffer(void* buffer) override;
    void* AllocDataBuffer(size_t size, size_t alignment) override;
    void* AllocDataBuffer(const void* data, size_t size, size_t alignment) override;
    void FreeDataBuffer(void* buffer) override;
    StartInfo* CreateStartInfo() override;
    void DestroyStartInfo(StartInfo* info) override;
    SoundHandle* CreateSoundHandle() override;
    void DestroySoundHandle(SoundHandle* handle) override;
    Sound3DListener* CreateSound3DListener(s32 arg1, s32 arg2) override;
    void DestroySound3DListener(Sound3DListener* listener) override;
    Sound3DActor* CreateSound3DActor(s32 arg1, s32 arg2) override;
    void DestroySound3DActor(Sound3DActor* actor) override;
    SoundVoice* CreateSoundVoice() override;
    void DestroySoundVoice(SoundVoice* voice) override;
    void SetSound3DEngine(Sound3DEngine* engine, s32 archive, s32 index) override;
    void LockSoundThread() override;
    void UnlockSoundThread() override;
    f32 GetReleaseTime(const char* name) override;
    f32 GetReleaseVolume(const char* voice, f32 x, f32 y, f32 z) override;
    void SetSonicVelocity(f32 velocity, s32 archive, s32 index) override;
    s32 StartSound(SoundHandleNX* handle) override;
    s32 HoldSound(SoundHandleNX* handle) override;
    s32 PrepareSound(SoundHandleNX* handle, StartInfo* info, Voice* voice) override;
    void UpdateVoice(Voice* voice) override;
    fx::FxReverb* CreateFxReverb(const char* name, s32 type, const fx::ReverbParam* param) override;
    void DestroyFxReverb(fx::FxReverb* fx) override;
    fx::FxCpuReverb* CreateFxCpuReverb(const char* name, s32 type, const fx::ReverbParam* param,
                                       s32 option) override;
    void DestroyFxCpuReverb(fx::FxCpuReverb* fx) override;
    fx::FxI3dl2Reverb* CreateFxI3dl2Reverb(const char* name, s32 type,
                                           const fx::I3dl2ReverbParam* param) override;
    void DestroyFxI3dl2Reverb(fx::FxI3dl2Reverb* fx) override;
    fx::FxCpuI3dl2Reverb* CreateFxCpuI3dl2Reverb(const char* name, s32 type,
                                                 const fx::I3dl2ReverbParam* param,
                                                 s32 option) override;
    void DestroyFxCpuI3dl2Reverb(fx::FxCpuI3dl2Reverb* fx) override;
    fx::FxDelay* CreateFxDelay(const char* name, s32 type, const fx::DelayParam* param) override;
    void DestroyFxDelay(fx::FxDelay* fx) override;
    fx::FxCpuDelay* CreateFxCpuDelay(const char* name, s32 type, const fx::DelayParam* param,
                                     s32 option) override;
    void DestroyFxCpuDelay(fx::FxCpuDelay* fx) override;
    fx::FxCpuLimiter* CreateFxCpuLimiter(const char* name, s32 type, const fx::LimiterParam* param,
                                         s32 option) override;
    void DestroyFxCpuLimiter(fx::FxCpuLimiter* fx) override;
    fx::FxLightLimiter* CreateFxLightLimiter(const char* name, s32 type,
                                             const fx::LightLimiterParam* param) override;
    void DestroyFxLightLimiter(fx::FxLightLimiter* fx) override;
    fx::FxCpuLightLimiter* CreateFxCpuLightLimiter(const char* name, s32 type,
                                                   const fx::LightLimiterParam* param,
                                                   s32 option) override;
    void DestroyFxCpuLightLimiter(fx::FxCpuLightLimiter* fx) override;
    fx::FxCompressor* CreateFxCompressor(const char* name, s32 type,
                                         const fx::CompressorParam* param) override;
    void DestroyFxCompressor(fx::FxCompressor* fx) override;
    fx::FxFFT* CreateFxFFT(const char* name, Handle eq, s32 type, s32 option) override;
    fx::FxFFT* CreateFxFFT(const char* name, Handle eq, Handle eq2, s32 type, s32 option) override;
    void DestroyFxFFT(fx::FxFFT* fx) override;
    fx::FxEQ* CreateFxEQ(const char* name, s32 type, s32 option) override;
    void DestroyFxEQ(fx::FxEQ* fx) override;
    fx::FxMS* CreateFxMS(const char* name, s32 type, s32 option) override;
    void DestroyFxMS(fx::FxMS* fx) override;
    fx::FxMSCtrl* CreateFxMSCtrl(const char* name, Handle handle, s32 type, s32 option) override;
    void DestroyFxMSCtrl(fx::FxMSCtrl* fx) override;
    fx::FxMSEQ* CreateFxMSEQ(const char* name, s32 type, s32 option) override;
    void DestroyFxMSEQ(fx::FxMSEQ* fx) override;
    fx::FxSpectrum* CreateFxSpectrum(const char* name, s32 type, s32 option) override;
    void DestroyFxSpectrum(fx::FxSpectrum* fx) override;
    fx::FxVib* CreateFxVib(const char* name, s32 type, s32 option) override;
    void DestroyFxVib(fx::FxVib* fx) override;
    fx::FxFinalMix* CreateFxFinalMix(const char* name, s32 type, s32 option) override;
    void DestroyFxFinalMix(fx::FxFinalMix* fx) override;
    fx::FxMute* CreateFxMute(const char* name, s32 type, s32 option) override;
    void DestroyFxMute(fx::FxMute* fx) override;
    fx::FxNone* CreateFxNone(const char* name, s32 type, s32 option) override;
    void DestroyFxNone(fx::FxNone* fx) override;
    fx::FxSurround* CreateFxSurround(const char* name, s32 type, s32 option) override;
    void DestroyFxSurround(fx::FxSurround* fx) override;
    fx::FxLFE* CreateFxLFE(const char* name, s32 type, s32 option) override;
    void DestroyFxLFE(fx::FxLFE* fx) override;
    fx::FxSimpleLimiter* CreateFxSimpleLimiter(const char* name, s32 type, s32 option) override;
    void DestroyFxSimpleLimiter(fx::FxSimpleLimiter* fx) override;
    fx::FxWaveform* CreateFxWaveform(const char* name, s32 type, s32 option) override;
    void DestroyFxWaveform(fx::FxWaveform* fx) override;
    fx::FxMultiBridge* CreateFxMultiBridge(const char* name, s32 type, s32 option,
                                           s32 count) override;
    void DestroyFxMultiBridge(fx::FxMultiBridge* fx) override;
    fx::FxSpeaker* CreateFxSpeaker(const char* name, s32 type, s32 option) override;
    void DestroyFxSpeaker(fx::FxSpeaker* fx) override;
    void AppendEffect(s32 bus, fx::FxBase* fx, s32 subMix) override;
    void ClearEffect(s32 bus, s32 subMix) override;
    void RemoveEffect(s32 bus, fx::FxBase* fx, s32 subMix) override;
    void AppendSubMixEffect(s32 bus, fx::FxBase* fx, s32 subMix) override;
    void ClearSubMixEffect(s32 bus, s32 subMix) override;
    void RemoveSubMixEffect(s32 bus, fx::FxBase* fx, s32 subMix) override;
    void AppendFinalMixEffect(fx::FxBase* fx) override;
    void ClearFinalMixEffect() override;
    void RemoveFinalMixEffect(fx::FxBase* fx) override;
    void SetBiquadFilterCallback(s32 type, void* filter) override;
    void SetOutputMode(s32 mode) override;
    s32 GetOutputMode() override;
    void SetMasterVolume(f32 volume) override;
    size_t GetSoundHeapFreeSize() override;
    size_t GetSoundHeapSize() override;
    size_t GetFxBufferFreeSize() override;
    size_t GetFxBufferSize() override;
    size_t GetDataBufferFreeSize() override;
    size_t GetDataBufferSize() override;
    s32 GetActiveVoiceCount() override;
    s32 GetVoiceCountMax() override;
    s32 GetReleasedMemoryPoolCount() override;

    // Slots 143-148: whether the archive `archive` is open, whether `name` is the second archive
    // and not the first, the number of archives added, an archive's name, and an add-on archive's
    // state and name.
    bool IsArchiveOpen(s32 archive);
    s32 IsSubArchive(const char* name);
    s32 GetArchiveCount();
    const char* GetArchiveName(s32 archive);
    bool IsAddonArchiveOpen(s32 archive, s32 addon);
    const char* GetAddonArchiveName(s32 archive, s32 addon);

    // Sets up an archive's player, data manager and 3D managers on `soundArchive`, and with the
    // first archive the toolkit pools and the output volumes (0x710006830c).
    void SetupArchive(Archive* archive, nn::atk::SoundArchive* soundArchive);
    // Puts a parameters hook on the archive or add-on archive it names, and takes it off
    // (0x7100068898, 0x7100068fb4).
    void AttachParametersHook(SoundArchiveParametersHook* hook);
    void DetachParametersHook(SoundArchiveParametersHook* hook);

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

    // Builds the back end of `owner` (0x7100063858) and takes it down (0x7100065b90,
    // 0x7100066b10).
    explicit BaseNX(Manager* owner);
    ~BaseNX() override;

    // Slots 2-5: opens the audio output and sets up the sound system, the sound heap and the
    // two audio memory pools (0x7100066bd8); starts the audio output and the load and update
    // threads (0x7100067018); stops the threads (0x7100067444); takes the rest down again
    // (0x7100067584).
    void Initialize() override;
    void Start() override;
    void Stop() override;
    void Finalize() override;

    // Makes the back end for `owner` (0x7100066b34) and takes it down (0x7100066b8c).
    static BaseNX* Create(Manager* owner);
    static void Destroy();

    // Sets up the toolkit's sound system and the sub mixes (0x710006240c).
    void InitializeSoundSystem();
    // Sizes and allocates sub mix `index`'s buffer, then initializes it to send to `receiver`.
    void InitializeSubMix(s32 index, s32 busCount, s32 channelCount, nn::atk::OutputReceiver* receiver);
    // The toolkit's sound frame callback while the back end drives the audio output itself:
    // moves the rendered samples from the circular buffer sink to the audio output (0x7100062e3c).
    static void OnSoundFrame(uintptr_t arg);
    // The bodies of the load thread ("SND_Load", 0x71000634d8) and the update thread
    // ("SND_Update", 0x7100063538); `arg` is the back end.
    static void RunLoadThread(void* arg);
    static void RunUpdateThread(void* arg);
    // Reports a wave file a player heap could not load (0x7100066fb0).
    static void OnPlayerHeapLoadFailed(s32 error, u32* id);

    Archive m_Archives[2] = {};             // 0x18
    s32 m_ArchiveCount;                     // 0x7a28
    nn::atk::SubMix m_Listeners[4];         // 0x7a30: the sub mixes
    fnd::UniquePtr<u8> m_SubMixBuffers[4];  // 0x7e30
    nn::atk::SoundHeap m_SoundHeap;         // 0x7e50
    // The audio memory pools of m_FxHeap and m_DataHeap.
    nn::audio::MemoryPoolType m_FxMemoryPool;    // 0x7ea0
    nn::audio::MemoryPoolType m_DataMemoryPool;  // 0x7ea8
    fnd::UniquePtr<u8> m_SoundSystemBuffer;      // 0x7eb0
    fnd::UniquePtr<u8> m_SoundHeapBuffer;        // 0x7eb8
    // The buffers of the two toolkit pools SetupArchive sets up with the first archive.
    fnd::UniquePtr<u8> m_PoolBuffers[2];                 // 0x7ec0
    fnd::UniquePtr<u8> m_FxHeapBuffer;      // 0x7ed0
    fnd::UniquePtr<u8> m_DataHeapBuffer;    // 0x7ed8
    nn::mem::StandardAllocator m_FxHeap;    // 0x7ee0: in the audio memory pool
    nn::mem::StandardAllocator m_DataHeap;  // 0x7f28
    // The two threads: set to have them return, the thread and its stack.
    bool m_LoadThreadExit;                    // 0x7f70
    nn::os::ThreadType* m_LoadThread;         // 0x7f78
    fnd::UniquePtr<u8> m_LoadThreadStack;     // 0x7f80
    bool m_UpdateThreadExit;                  // 0x7f88
    nn::os::ThreadType* m_UpdateThread;       // 0x7f90
    fnd::UniquePtr<u8> m_UpdateThreadStack;   // 0x7f98
    // The audio output the back end drives when IProxy::IsAudioOutEnabled: three buffers of
    // samples, its parameters, the output and the event of its released buffers.
    nn::audio::AudioOutBuffer m_AudioOutBuffers[3];    // 0x7fa0
    nn::audio::AudioOutParameter m_AudioOutParameter;  // 0x8018
    nn::audio::AudioOut m_AudioOut;                    // 0x8020
    nn::os::SystemEvent m_AudioOutEvent;               // 0x8188
    // Set when no audio output could be opened, and while Finalize takes it down.
    u8 m_AudioOutFailed;      // 0x81b8
    bool m_AudioOutStopping;  // 0x81b9
    // The samples read from the circular buffer sink and not yet sent, in bytes, and the
    // output's channel count (6, or 2 when six would not open).
    fnd::UniquePtr<u8> m_SinkBuffer;  // 0x81c0
    s32 m_SinkBufferUsed;             // 0x81c8
    s32 m_AudioOutChannelCount;       // 0x81cc
    // A copy of the last samples sent (m_CaptureSize bytes, m_CaptureUsed of them filled),
    // under m_CaptureMutex.
    size_t m_CaptureSize;             // 0x81d0
    fnd::UniquePtr<u8> m_CaptureBuffer;  // 0x81d8
    size_t m_CaptureUsed;             // 0x81e0
    fnd::Mutex m_CaptureMutex;        // 0x81e8
    u64 m_LastTick;                         // 0x8208
    f32 m_FrameTime;                        // 0x8210
    f32 m_FrameCount;                       // 0x8214
    fnd::FastAlloc<StartInfoNX, 0> m_StartInfos;              // 0x8218
    fnd::FastAlloc<SoundHandleNX, 0> m_SoundHandles;          // 0x8268
    fnd::FastAlloc<Sound3DListenerNX, 0> m_Sound3DListeners;  // 0x82b8
    fnd::FastAlloc<Sound3DActorNX, 0> m_Sound3DActors;        // 0x8308
    fnd::FastAlloc<SoundVoiceNX, 0> m_SoundVoices;            // 0x8358
    // The toolkit's sound profiles, how many are filled, and the profile reader that fills them.
    // Nothing decompiled so far reads them.
    nn::atk::SoundProfile m_Profiles[32];  // 0x83a8
    s32 m_ProfileCount = 0;                // 0x278a8
    nn::atk::ProfileReader m_ProfileReader;  // 0x278b0
};

static_assert(offsetof(BaseNX::Archive::Addon, m_Archive) == 0x40, "BaseNX::Archive::Addon::m_Archive");
static_assert(offsetof(BaseNX::Archive::Addon, m_DataManager) == 0x330, "BaseNX::Archive::Addon::m_DataManager");
static_assert(offsetof(BaseNX::Archive::Addon, m_Data) == 0x570, "BaseNX::Archive::Addon::m_Data");
static_assert(offsetof(BaseNX::Archive::Addon, m_DataManagerBuffer) == 0x578, "BaseNX::Archive::Addon::m_DataManagerBuffer");
static_assert(offsetof(BaseNX::Archive::Addon, m_Hook) == 0x580, "BaseNX::Archive::Addon::m_Hook");
static_assert(offsetof(BaseNX::Archive::Addon, m_IsOpen) == 0x5a0, "BaseNX::Archive::Addon::m_IsOpen");
static_assert(offsetof(BaseNX::Archive, m_Index) == 0x40, "BaseNX::Archive::m_Index");
static_assert(offsetof(BaseNX::Archive, m_FsArchive) == 0x48, "BaseNX::Archive::m_FsArchive");
static_assert(offsetof(BaseNX::Archive, m_MemoryArchive) == 0x658, "BaseNX::Archive::m_MemoryArchive");
static_assert(offsetof(BaseNX::Archive, m_Player) == 0x948, "BaseNX::Archive::m_Player");
static_assert(offsetof(BaseNX::Archive, m_DataManager) == 0xc58, "BaseNX::Archive::m_DataManager");
static_assert(offsetof(BaseNX::Archive, m_Sound3DManagers) == 0xe98, "BaseNX::Archive::m_Sound3DManagers");
static_assert(offsetof(BaseNX::Archive, m_HeaderBuffer) == 0xf58, "BaseNX::Archive::m_HeaderBuffer");
static_assert(offsetof(BaseNX::Archive, m_LabelBuffer) == 0xf60, "BaseNX::Archive::m_LabelBuffer");
static_assert(offsetof(BaseNX::Archive, m_DataManagerBuffer) == 0xf68, "BaseNX::Archive::m_DataManagerBuffer");
static_assert(offsetof(BaseNX::Archive, m_PlayerBuffer) == 0xf70, "BaseNX::Archive::m_PlayerBuffer");
static_assert(offsetof(BaseNX::Archive, m_StreamBuffer) == 0xf78, "BaseNX::Archive::m_StreamBuffer");
static_assert(offsetof(BaseNX::Archive, m_SetupBuffer) == 0xf80, "BaseNX::Archive::m_SetupBuffer");
static_assert(offsetof(BaseNX::Archive, m_CacheBuffer) == 0xf88, "BaseNX::Archive::m_CacheBuffer");
static_assert(offsetof(BaseNX::Archive, m_Sound3DBuffers) == 0xf90, "BaseNX::Archive::m_Sound3DBuffers");
static_assert(offsetof(BaseNX::Archive, m_Addons) == 0xfa0, "BaseNX::Archive::m_Addons");
static_assert(offsetof(BaseNX::Archive, m_Hook) == 0x3ce0, "BaseNX::Archive::m_Hook");
static_assert(offsetof(BaseNX::Archive, m_UseMemoryArchive) == 0x3d00, "BaseNX::Archive::m_UseMemoryArchive");
static_assert(offsetof(BaseNX::Archive, m_IsOpen) == 0x3d01, "BaseNX::Archive::m_IsOpen");
static_assert(offsetof(BaseNX, m_Manager) == 0x08, "BaseNX::m_Manager");
static_assert(offsetof(BaseNX, m_Initialized) == 0x10, "BaseNX::m_Initialized");
static_assert(offsetof(BaseNX, m_Finalized) == 0x11, "BaseNX::m_Finalized");
static_assert(offsetof(BaseNX, m_Archives) == 0x18, "BaseNX::m_Archives");
static_assert(offsetof(BaseNX, m_ArchiveCount) == 0x7a28, "BaseNX::m_ArchiveCount");
static_assert(offsetof(BaseNX, m_Listeners) == 0x7a30, "BaseNX::m_Listeners");
static_assert(offsetof(BaseNX, m_SubMixBuffers) == 0x7e30, "BaseNX::m_SubMixBuffers");
static_assert(offsetof(BaseNX, m_SoundHeap) == 0x7e50, "BaseNX::m_SoundHeap");
static_assert(offsetof(BaseNX, m_FxMemoryPool) == 0x7ea0, "BaseNX::m_FxMemoryPool");
static_assert(offsetof(BaseNX, m_DataMemoryPool) == 0x7ea8, "BaseNX::m_DataMemoryPool");
static_assert(offsetof(BaseNX, m_SoundSystemBuffer) == 0x7eb0, "BaseNX::m_SoundSystemBuffer");
static_assert(offsetof(BaseNX, m_SoundHeapBuffer) == 0x7eb8, "BaseNX::m_SoundHeapBuffer");
static_assert(offsetof(BaseNX, m_PoolBuffers) == 0x7ec0, "BaseNX::m_PoolBuffers");
static_assert(offsetof(BaseNX, m_FxHeapBuffer) == 0x7ed0, "BaseNX::m_FxHeapBuffer");
static_assert(offsetof(BaseNX, m_DataHeapBuffer) == 0x7ed8, "BaseNX::m_DataHeapBuffer");
static_assert(offsetof(BaseNX, m_FxHeap) == 0x7ee0, "BaseNX::m_FxHeap");
static_assert(offsetof(BaseNX, m_DataHeap) == 0x7f28, "BaseNX::m_DataHeap");
static_assert(offsetof(BaseNX, m_LoadThreadExit) == 0x7f70, "BaseNX::m_LoadThreadExit");
static_assert(offsetof(BaseNX, m_LoadThread) == 0x7f78, "BaseNX::m_LoadThread");
static_assert(offsetof(BaseNX, m_LoadThreadStack) == 0x7f80, "BaseNX::m_LoadThreadStack");
static_assert(offsetof(BaseNX, m_UpdateThreadExit) == 0x7f88, "BaseNX::m_UpdateThreadExit");
static_assert(offsetof(BaseNX, m_UpdateThread) == 0x7f90, "BaseNX::m_UpdateThread");
static_assert(offsetof(BaseNX, m_UpdateThreadStack) == 0x7f98, "BaseNX::m_UpdateThreadStack");
static_assert(offsetof(BaseNX, m_AudioOutBuffers) == 0x7fa0, "BaseNX::m_AudioOutBuffers");
static_assert(offsetof(BaseNX, m_AudioOutParameter) == 0x8018, "BaseNX::m_AudioOutParameter");
static_assert(offsetof(BaseNX, m_AudioOut) == 0x8020, "BaseNX::m_AudioOut");
static_assert(offsetof(BaseNX, m_AudioOutEvent) == 0x8188, "BaseNX::m_AudioOutEvent");
static_assert(offsetof(BaseNX, m_AudioOutFailed) == 0x81b8, "BaseNX::m_AudioOutFailed");
static_assert(offsetof(BaseNX, m_AudioOutStopping) == 0x81b9, "BaseNX::m_AudioOutStopping");
static_assert(offsetof(BaseNX, m_SinkBuffer) == 0x81c0, "BaseNX::m_SinkBuffer");
static_assert(offsetof(BaseNX, m_SinkBufferUsed) == 0x81c8, "BaseNX::m_SinkBufferUsed");
static_assert(offsetof(BaseNX, m_AudioOutChannelCount) == 0x81cc, "BaseNX::m_AudioOutChannelCount");
static_assert(offsetof(BaseNX, m_CaptureSize) == 0x81d0, "BaseNX::m_CaptureSize");
static_assert(offsetof(BaseNX, m_CaptureBuffer) == 0x81d8, "BaseNX::m_CaptureBuffer");
static_assert(offsetof(BaseNX, m_CaptureUsed) == 0x81e0, "BaseNX::m_CaptureUsed");
static_assert(offsetof(BaseNX, m_CaptureMutex) == 0x81e8, "BaseNX::m_CaptureMutex");
static_assert(offsetof(BaseNX, m_LastTick) == 0x8208, "BaseNX::m_LastTick");
static_assert(offsetof(BaseNX, m_FrameTime) == 0x8210, "BaseNX::m_FrameTime");
static_assert(offsetof(BaseNX, m_FrameCount) == 0x8214, "BaseNX::m_FrameCount");
static_assert(offsetof(BaseNX, m_StartInfos) == 0x8218, "BaseNX::m_StartInfos");
static_assert(offsetof(BaseNX, m_SoundHandles) == 0x8268, "BaseNX::m_SoundHandles");
static_assert(offsetof(BaseNX, m_Sound3DListeners) == 0x82b8, "BaseNX::m_Sound3DListeners");
static_assert(offsetof(BaseNX, m_Sound3DActors) == 0x8308, "BaseNX::m_Sound3DActors");
static_assert(offsetof(BaseNX, m_SoundVoices) == 0x8358, "BaseNX::m_SoundVoices");
static_assert(offsetof(BaseNX, m_Profiles) == 0x83a8, "BaseNX::m_Profiles");

}  // namespace target
}  // namespace snd
