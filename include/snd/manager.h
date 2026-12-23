#pragma once

// snd::Manager: the sound library's root object, which owns the pools of slots, voices, actors,
// listeners and signals (snd::fnd::FastAlloc).

#include <stddef.h>
#include <string.h>

#include "nn/os/os_Mutex.h"
#include "snd/data/data.h"
#include "snd/data/voice_buffer.h"
#include "snd/fade.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/fnd/link_list.h"
#include "snd/fnd/list.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Actor;
class Archive;
class EffectSignal;
class IEffectSignal;
class FileManager;
class FileStreamManager;
class Group;
class VibrationGroup;
class Listener;
class SeqVoice;
class Slot;
class SoundSignal;
class SoundSignalTarget;
class VibVoice;
class Voice;
namespace target {
class Sound3DEngineNX;
}  // namespace target

namespace data {
struct EffectData;
class SeqVoiceBuffer;
struct SurroundData;
class VibrationBuffer;
class VoiceBuffer;
class VoiceInfo;
}  // namespace data

class Bus;
class Effect;

namespace fx {
class FxBase;
struct CompressorParam;
struct DelayParam;
struct I3dl2ReverbParam;
struct LightLimiterParam;
struct LimiterParam;
struct ReverbParam;
}  // namespace fx

namespace evt {
// The pools of trigger sets and action sets (snd/evt/trigger.h, snd/evt/evt.h).
class ActionManager;
class Manager;
class TriggerManager;
}  // namespace evt

class Manager;

/** The bus and effect set-ups (RTTI class names). Only the parts the API uses are declared. */
class Bus {
public:
    static const s32 MODE_COUNT = 4;
    static const s32 BUS_COUNT = 11;
    static const s32 EFFECT_COUNT = 8;

    explicit Bus(Manager* owner);
    virtual ~Bus();

    /** Makes the bus set-up and keeps it in s_Instance. */
    static Bus* Create(Manager* owner);
    void Initialize();
    /**
     * Switches to the set-up `id` or `data`: removes the effects of the current data of `mode` and
     * makes the new data's effects on their buses.
     */
    void Change(s32 mode, const char* id);
    void Change(s32 mode, const data::BusData* data);

    // Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
    static __attribute__((visibility("hidden"))) Bus* s_Instance;

    struct Mode {
        inline __attribute__((always_inline)) Mode() : m_Data(nullptr), m_PrevData(nullptr) {}
        const data::BusData* m_Data;
        const data::BusData* m_PrevData;
        Handle m_Effects[BUS_COUNT][EFFECT_COUNT];
    };

    Manager* m_Owner;
    Mode m_Modes[MODE_COUNT];
};

/**
 * The effect set-up of the four buses: for each the Fx its data names and their return volume,
 * which moves like a Fade::CtrlTypeTime. The mid/side, equaliser and analysis effects are kept apart
 * for the effects that work on them.
 */
class Effect {
public:
    /** The kinds of Fx of the effect data (data::EffectEntry::type). */
    enum FxType {
        FX_NONE,
        FX_REVERB,
        FX_I3DL2_REVERB,
        FX_DELAY,
        FX_LIGHT_LIMITER,
        FX_COMPRESSOR,
        FX_CPU_I3DL2_REVERB,
        FX_CPU_REVERB,
        FX_CPU_DELAY,
        FX_CPU_LIMITER,
        FX_CPU_LIGHT_LIMITER,
        FX_WAVEFORM,
        FX_SPECTRUM,
        FX_MUTE,
        FX_MULTI_BRIDGE,
        FX_MS_CTRL,
        FX_MS,
        FX_FFT,
        FX_EQ,
    };
    static const s32 BUS_COUNT = 4;
    static const s32 CHANNEL_COUNT = 11;
    static const s32 FX_MAX = 8;
    // The channel argument that stands for every channel.
    static const s32 CHANNEL_ALL = 11;

    struct Bus {
        Bus() : m_Data(nullptr), m_PrevData(nullptr), m_HasFx(), m_Channel(CHANNEL_ALL) {}
        const data::EffectData* m_Data;
        const data::EffectData* m_PrevData;
        f32 m_Volume;
        f32 m_TargetVolume;
        // Per millisecond.
        f32 m_VolumeStep;
        u32 pad_1c;
        Handle m_Fx[FX_MAX];
        bool m_HasFx[BUS_COUNT][CHANNEL_COUNT];
        // The channel the last volume change was for.
        s32 m_Channel;
    };

    explicit Effect(Manager* owner);
    virtual ~Effect();

    /** Makes the library's instance. */
    static Effect* Create(Manager* owner);
    /** Moves the return volumes by the frame's time. */
    void Update();
    /** Passes the return volume of `bus` to its Fx on `channel`. */
    void ApplyParam(s32 bus, s32 channel);
    /** Puts the set-up `data` on `bus` and takes it off. */
    void SetData(s32 bus, const data::EffectData* data);
    void ReleaseData(s32 bus);
    /**
     * Switches to the set-up `id` and sets a parameter of a bus, of every bus; the return volumes
     * back to 1.
     */
    void Change(s32 mode, const char* id);
    void SetParam(s32 bus, s32 param, f32 value, f32 fade);
    /** Sets a parameter of every bus. */
    void SetParamAll(s32 param, f32 value, f32 fade);
    void ResetParams();
    /**
     * Makes the first Fx of `data` on `channel` and `bus` for `parent` and releases the Fx of a
     * channel.
     */
    Handle CreateFx(s32 channel, u32 bus, const data::EffectData* data, fx::FxBase* parent);
    void ReleaseFx(u32 channel, s32 bus);

    // The library's instance.
    static __attribute__((visibility("hidden"))) Effect* s_Instance;

    Manager* m_Manager;       // 0x08
    Bus m_Buses[BUS_COUNT];   // 0x10
    // Added to every voice's send to effect A; set by snd::effect::SetEnvLevel and Env, cleared
    // in Effect::Effect and Game.
    f32 m_MasterSendAuxA;  // 0x350
    Handle m_MS;      // 0x358
    Handle m_EQ;      // 0x368
    Handle m_MSCtrl;  // 0x378
    Handle m_FFT;     // 0x388
};
static_assert(sizeof(Effect::Bus) == 0xd0, "Effect::Bus size");
static_assert(sizeof(Effect) == 0x398, "Effect layout");
static_assert(offsetof(Effect, m_FFT) == 0x388, "Effect layout");

/**
 * How a voice is to be played: its fade-in, delay and volume, the three play parameters of the
 * snd::se functions (`mode`, `flags`, `id`) and whether it is only prepared. The fade is copied
 * member by member (the plain assignment), not with Fade::Assign.
 */
struct PlayParam {
    /** Not user-provided: PlayParam() zeroes the whole object before the member initialisers run. */
    PlayParam() = default;
    PlayParam(f32 fade, f32 delay, f32 volume, bool loadData, s32 skipTime, u32 flags, s32 listenerIndex)
        : m_Fade(0.0f), m_Delay(0.0f), m_Volume(1.0f), m_LoadData(false), m_SkipTime(0), m_Flags(0x10001), m_ListenerIndex(0),
          m_NoSlot(false), m_NoActor(false), m_Prepare(false), m_Count(0) {
        m_Fade = Fade(fade);
        m_Delay = delay;
        m_Volume = volume;
        m_LoadData = loadData;
        m_SkipTime = skipTime;
        m_Flags = flags;
        m_ListenerIndex = listenerIndex;
    }
    PlayParam(Fade fade, f32 delay, f32 volume, s32 skipTime, u32 flags, s32 listenerIndex) : m_Fade(0.0f) {
        m_Count = 0;
        m_NoSlot = false;
        m_NoActor = false;
        m_Prepare = false;
        m_Fade = fade;
        m_Delay = delay;
        m_Volume = volume;
        m_LoadData = false;
        m_SkipTime = skipTime;
        m_Flags = flags;
        m_ListenerIndex = listenerIndex;
    }

    Fade m_Fade{0.0f};
    f32 m_Delay = 0.0f;
    f32 m_Volume = 1.0f;
    bool m_LoadData = false;
    s32 m_SkipTime = 0;
    u32 m_Flags = 0x10001;
    s32 m_ListenerIndex = 0;
    bool m_NoSlot = false;
    bool m_NoActor = false;
    bool m_Prepare = false;
    // Counted up by the manager while it plays the voice.
    s32 m_Count = 0;
};

class Manager {
public:
    /** An entry of the play history: a voice's name and what happened to it. */
    class PlayList {
    public:
        // FAKE: the name is cleared by a loop: while the loop is there, the
        // flags' bool conversions are sunk to its exit in reverse order, as the original has them.
        PlayList(const char* name_, bool start_, bool loop_, bool stop_) : start(), loop(), stop() {
            for (s32 i = 0; i < 0x80; i++) {
                name[i] = 0;
            }
            strcpy(name, name_);
            start = start_;
            loop = loop_;
            stop = stop_;
        }

        char name[0x80];
        bool start;
        bool loop;
        bool stop;
    };

    /** The point the game measures the distance and the side of a sound from, and the angle it looks at. */
    struct SurroundCenter {
        f32 x;
        f32 y;
        f32 z;
        f32 angle;
    };

    /** Where a signal is (SoundSignal::m_State). */
    enum SignalState {
        SIGNAL_NONE = 0,
        SIGNAL_IDLE = 1,
        SIGNAL_PLAYING = 2,
        SIGNAL_STOPPED = 3,
    };

    /** The kind of data an id from FindData names, in its high bits. */
    enum DataType {
        DATA_VOICE = 0x1000000,
        DATA_SEQ_VOICE = 0x2000000,
        DATA_SIGNAL = 0x4000000,
        DATA_VIBRATION = 0x8000000,
    };

    static const s32 PLAY_HISTORY_COUNT = 128;

    Manager();
    /** Makes the manager and returns it. */
    static Manager* Create();
    static Manager* GetInstance();
    /** Sets up and takes down the library. */
    void Initialize();
    /** Whether the back end runs without sound. */
    bool IsDisabled();
    /**
     * The frame's work: the objects' Update, the slots' back-end update, the parameters by `frames`
     * and applying them.
     */
    void UpdateObjects();
    void UpdateSlots();
    void UpdateParams(f32 frames);
    void Apply();
    /** The sound data archives. */
    void AddArchive(const void* info, const char* path, bool content);
    void RemoveArchive(const char* name);
    /** The add-on archive `addon` of the archive `name`. */
    void AddAddonArchive(const char* name, const void* data, size_t size, const char* addon);
    void RemoveAddonArchive(const char* name, const char* addon);
    void LoadArchive(const char* name, const char* path, bool content);
    /** Destroying signals and actors at once. */
    void DestroySoundSignal(SoundSignal* signal);
    void DestroyIdleSoundSignal(SoundSignal* signal);
    void DestroyStoppedSoundSignal(SoundSignal* signal);
    void DestroyEffectSignal(EffectSignal* signal);
    void DestroyIdleEffectSignal(EffectSignal* signal);
    void DestroyStoppedEffectSignal(EffectSignal* signal);
    void DestroyActor(Actor* actor, bool now);
    void DestroyReleasedActor(Actor* actor);
    void ReleaseListener(Listener* listener);
    void ReleaseSlot(Slot* slot);
    /** Releases the effects of effect list `list`, and of bus `bus`, on channel `ch`. */
    void ReleaseFxList(s32 list, s32 ch);
    void ReleaseBusFx(s32 bus, s32 ch);
    /** The master volume; resets the back end. */
    void SetMasterVolume(f32 volume);
    f32 GetMasterVolume() const;
    /** Hands the engine to the back end. */
    void SetSound3DEngine(target::Sound3DEngineNX* engine, s32 archive, s32 index);
    /**
     * Plays the voice data called `flag_name` (or with id `index`, or a copy of voice data) through the
     * slot `owner` as a voice called `name`. `sub` overrides values of the data; `parent` is the voice
     * it plays under.
     */
    VoiceHandle PlayVoice(const Handle& owner, const char* name, const char* flag_name, u32 flag_hash,
                          const data::VoiceBuffer* sub, const Handle& actor, const PlayParam& param,
                          const Handle& parent);
    VoiceHandle PlayVoiceIndex(const Handle& owner, const char* name, u32 index, const data::VoiceBuffer* sub,
                               const Handle& actor, const PlayParam& param);
    VoiceHandle PlayVoiceData(const Handle& owner, const char* name, const data::VoiceBuffer* data,
                              const data::VoiceInfo* info, const Handle& actor, const PlayParam& param,
                              const Handle& parent);
    VoiceHandle PlayVoicePos(const Handle& owner, const char* name, const char* flag_name, u32 flag_hash,
                             f32 x, f32 y, f32 z, const data::VoiceBuffer* sub, const PlayParam& param);
    VoiceHandle PlayVoicePos(const Handle& owner, const char* name, const char* flag_name, const fnd::Vec3& pos,
                             const data::VoiceBuffer* sub, const PlayParam& param);
    /** Frees the stopped voices when a voice pool is full. */
    void CheckVoicePools();
    /**
     * The id of the data called `label` (with the moon and badge replacements), or of a signal's
     * data.
     */
    u32 FindData(const char* label, u32 hash);
    u32 FindData(const char* label);
    u32 FindSoundSignalData(const char* label);
    u32 FindEffectSignalData(const char* label);
    /** How many voices called `name` play. */
    s32 CountVoice(const char* name);
    /** The listeners: by index, -1 for the current one, and their switches, position and direction. */
    Listener* GetListener(s32 index);
    Handle GetListenerHandle(s32 index = -1);
    void EnableListener(s32 index);
    void DisableListener(s32 index);
    void SetListenerPos(f32 x, f32 y, f32 z, s32 index);
    void SetListenerFront(f32 x, f32 y, f32 z, s32 index);
    /** The offset added to the listeners. */
    void SetListenerOffset(f32 x, f32 y, f32 z);
    bool IsListenerOffset() const;
    fnd::Vec3 GetListenerOffset() const;
    /** Releases an actor now or once its voices end, or moves it to the released actors. */
    void ReleaseActor(Handle& actor, bool now);
    void ReleaseActor(Actor* actor);
    /** The slot called `name`. */
    Slot* FindSlot(const char* name);
    /** Sets a parameter of every slot but the system slot. */
    void SetSlotVolume(f32 vol, f32 fade);
    void SetSlotVolumeEx(f32 vol, f32 fade);
    void SetSlotVolumeExEx(f32 vol, f32 fade);
    void SetSlotLpf(f32 lpf, f32 fade);
    void SetSlotSendAuxA(f32 send, f32 fade);
    /** Puts an effect in its effect list. */
    void RegisterFx(fx::FxBase* fx);
    /** Makes the effects of a bus, puts a made one on a bus and makes the final mix's. */
    Handle CreateFxReverb(const char* name, const fx::ReverbParam* param, s32 bus, s32 ch);
    Handle CreateFxCpuReverb(const char* name, const fx::ReverbParam* param, s32 bus, s32 ch);
    Handle CreateFxI3dl2Reverb(const char* name, const fx::I3dl2ReverbParam* param, s32 bus, s32 ch);
    Handle CreateFxCpuI3dl2Reverb(const char* name, const fx::I3dl2ReverbParam* param, s32 bus, s32 ch);
    Handle CreateFxDelay(const char* name, const fx::DelayParam* param, s32 bus, s32 ch);
    Handle CreateFxCpuDelay(const char* name, const fx::DelayParam* param, s32 bus, s32 ch);
    Handle CreateFxCpuLimiter(const char* name, const fx::LimiterParam* param, s32 bus, s32 ch);
    Handle CreateFxLightLimiter(const char* name, const fx::LightLimiterParam* param, s32 bus, s32 ch);
    Handle CreateFxCompressor(const char* name, const fx::CompressorParam* param, s32 bus, s32 ch);
    Handle CreateFxEQ(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxMS(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxMSEQ(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxSpectrum(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxMute(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxNone(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxWaveform(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxSpeaker(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxMultiBridge(const char* name, s32 bus, s32 ch, s32 count, bool detached);
    Handle CreateAuxFxMultiBridge(const char* name, s32 type, s32 bus, s32 ch, s32 option, s32 count);
    /** Puts `fx` on a bus (not in the back end's list when `detached`) and registers it. */
    Handle AddFx(fx::FxBase* fx, s32 bus, s32 ch, bool detached);
    Handle AddAuxFx(fx::FxBase* fx, s32 bus, s32 ch, bool detached);
    Handle CreateFinalMixFx(const char* name, s32 type, s32 option, bool detached);
    Handle CreateFinalMixSimpleLimiter(const char* name, s32 type, s32 option, bool detached);
    /** Always registered in the back end's list. */
    Handle CreateFinalMixMultiBridge(const char* name, s32 type, s32 option, s32 count);
    /** Takes an effect of the final mix back. */
    void ReleaseFinalMixFx(fx::FxBase* fx);
    /**
     * Effect signals: made and taken back. `factory` makes the effects (the effect manager's signal
     * interface); `channelNum` channels.
     */
    Handle CreateEffectSignal(IEffectSignal* factory, const char* name, s32 channelNum);
    void ReleaseEffectSignal(Handle& signal);
    /** The names of the signals' sounds, printed into static buffers. */
    const char* MakeSoundSignalName(const char* type, const char* name, s32 index);
    const char* MakeSoundSignalLoopName(const char* type, const char* name, s32 index);
    const char* MakeSoundSignalName(const char* name);
    const char* MakeEffectSignalName(const char* name);
    const char* MakeEffectSignalName(const char* type, const char* name, s32 index);
    /** How the vibrations fade with the distance, and the point that distance is measured from. */
    void SetDummySurround(const data::SurroundData& data);
    data::SurroundData GetDummySurround();
    SurroundCenter GetSurroundCenter(s32 index = -1);
    void SetSurroundCenter(const SurroundCenter& center, s32 index);
    /** `name`, or its replacement under the badge (type 0) or moon (type 1) mode. */
    const char* ReplaceName(const char* name, s32 type);
    /** Move a signal between the lists of playing, idle and stopped signals. */
    void StopSoundSignal(SoundSignal* signal);
    void IdleSoundSignal(SoundSignal* signal);
    void StopEffectSignal(EffectSignal* signal);
    void PlayEffectSignal(EffectSignal* signal);
    void IdleEffectSignal(EffectSignal* signal);
    /** The play history. */
    void AddPlayHistory(const char* name, bool start, bool loop, bool stop);
    /** Takes the sound data's settings. */
    void CopySetting();

    virtual ~Manager();

    /** Handles to the voice and the mixer slot called `name`. */
    VoiceHandle GetVoiceHandle(const char* name);
    SlotHandle GetSlotHandle(const char* name);
    /** A handle to the voice called `name` that `actor` plays. */
    VoiceHandle GetVoiceHandle(const char* name, Handle& actor);
    /** Stops the sound effects of `actor`. */
    void StopAllSE(Fade fade, Handle actor);
    /** Restarts the sequence voice `label`. */
    void ResetSeqVoice(const char* label);
    /** Kills every sound effect. */
    void KillAllSE();
    /**
     * Stops the voice `voice` of `actor` over `fade`, without its release if `noRelease`; stops
     * every sound effect; kills a voice at once; whether a voice plays.
     */
    void StopVoice(Handle& voice, Fade fade, Handle actor, bool noRelease);
    void StopAllSE(Fade fade);
    void KillVoice(Handle& voice, Handle actor);
    bool IsActiveVoice(Handle& voice);
    /** Takes back an effect it made. */
    void ReleaseFx(fx::FxBase* fx);
    /**
     * The makers of each kind of Fx, named `name`, on `channel` of `bus`, at `priority`; `child`
     * makes it a part of another effect.
     */
    Handle CreateFxNone(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxReverb(const char* name, s32 option, const fx::ReverbParam* param, s32 channel, s32 bus);
    Handle CreateFxI3dl2Reverb(const char* name, s32 option, const fx::I3dl2ReverbParam* param, s32 channel, s32 bus);
    Handle CreateFxDelay(const char* name, s32 option, const fx::DelayParam* param, s32 channel, s32 bus);
    Handle CreateFxCompressor(const char* name, s32 option, const fx::CompressorParam* param, s32 channel, s32 bus);
    Handle CreateFxCpuI3dl2Reverb(const char* name, s32 option, const fx::I3dl2ReverbParam* param, s32 channel, s32 bus,
                                  s32 priority, bool child);
    Handle CreateFxCpuReverb(const char* name, s32 option, const fx::ReverbParam* param, s32 channel, s32 bus,
                             s32 priority, bool child);
    Handle CreateFxCpuDelay(const char* name, s32 option, const fx::DelayParam* param, s32 channel, s32 bus,
                            s32 priority, bool child);
    Handle CreateFxCpuLimiter(const char* name, s32 option, const fx::LimiterParam* param, s32 channel, s32 bus,
                              s32 priority, bool child);
    Handle CreateFxLightLimiter(const char* name, s32 option, const fx::LightLimiterParam* param, s32 channel, s32 bus);
    Handle CreateFxWaveform(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxSpectrum(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxMute(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxMultiBridge(const char* name, s32 option, s32 channel, s32 bus, s32, s32);
    Handle CreateFxMSCtrl(const char* name, Handle ms, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxMS(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxFFT(const char* name, Handle eq, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxFFT(const char* name, Handle eq, Handle eq2, s32 option, s32 channel, s32 bus, s32 priority,
                       bool child);
    Handle CreateFxEQ(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxMSEQ(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    Handle CreateFxSpeaker(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    /** A handle to the actor `name`; the sound signals take the default one. */
    ActorHandle GetActorHandle(const char* name, s32 group, s32 index);
    /** Makes a sound signal; puts one into the list of those that play. */
    Handle CreateSoundSignal(const char* name = nullptr, s32 group = 1, s32 index = 1);
    void PlaySoundSignal(SoundSignal* signal);
    /** Takes back the sound signal a handle names. */
    void ReleaseSoundSignal(Handle& signal);
    /**
     * Plays the voice `name` with the replace flag `flag_name` (hashed with fnd::CalcCrc32), for
     * `actor`, or at a position.
     */
    VoiceHandle PlayVoice(const Handle& owner, const char* name, const char* flag_name, const data::VoiceBuffer* sub,
                          const Handle& actor, const PlayParam& param, const Handle& parent);
    VoiceHandle PlayVoicePos(const Handle& owner, f32 x, f32 y, f32 z, const char* name, const char* flag_name,
                             const data::VoiceBuffer* sub, const PlayParam& param);

    /** For a voice that keeps its position: does nothing. */
    void UpdateFixedPosition(Voice* voice);
    /** Works out the volume and the pan of a voice from its place and the surround center. */
    void UpdateSurround(Voice* voice);

    // The library's manager, set by Initialize.
    static Manager* s_Instance;

    // The number of effect channels and the effect lists of each: one per aux bus and one per
    // bus after the first (fx::FxBase::GetBus, GetAuxBus).
    static const s32 FX_CHANNEL_COUNT = 4;
    static const s32 FX_LIST_COUNT = 12;

    /**
     * The library's frame: the back end, the files, caches, buses, effects, events, groups and
     * objects.
     */
    void Update();

    // While set, CreateSoundSignal hands out empty handles. Set until AddArchive and by
    // RemoveArchive.
    bool m_Finalized;  // 0x08
    // The mixer slots (threaded through Slot's node at 0x8a0, like the lists below).
    fnd::List<Slot> m_Slots;  // 0x10
    // The actors, and the released actors that wait for their voices to end.
    fnd::List<Actor> m_Actors;          // 0x38
    fnd::List<Actor> m_ReleasedActors;  // 0x60
    // The two listeners: listener 0 is the front, listener 1 the back (GetListenerHandle).
    fnd::List<Listener> m_Listeners;  // 0x88
    // The sound signals by state (SoundSignal::m_State): playing, idle and stopped. Game::ExitFieldSE walks
    // the first list to keep its signals alive.
    fnd::List<SoundSignal> m_PlayingSignals;  // 0xb0
    fnd::List<SoundSignal> m_IdleSignals;    // 0xd8
    fnd::List<SoundSignal> m_StoppedSignals;   // 0x100
    // The effect signals in the same three states.
    fnd::List<EffectSignal> m_PlayingEffectSignals;  // 0x128
    fnd::List<EffectSignal> m_IdleEffectSignals;    // 0x150
    fnd::List<EffectSignal> m_StoppedEffectSignals;   // 0x178
    fnd::List<fx::FxBase> m_Fx[FX_CHANNEL_COUNT][FX_LIST_COUNT];  // 0x1a0
    fnd::List<fx::FxBase> m_FinalMixFx;                          // 0x920
    // The objects Initialize makes, in the order of their pointers here. The sound groups, the
    // sound archives, the loaded data files and the streamed files.
    Group* m_Group;      // 0x948
    Archive* m_Archive;  // 0x950
    FileManager* m_FileManager;  // 0x958
    FileStreamManager* m_FileStreamManager;  // 0x960
    Effect* m_Effect;  // 0x968
    Bus* m_Bus;        // 0x970
    VibrationGroup* m_VibrationGroup;  // 0x978
    evt::Manager* m_EvtManager;        // 0x980
    // The managers of the sound triggers and of the sound actions.
    evt::TriggerManager* m_TriggerManager;  // 0x988
    evt::ActionManager* m_ActionManager;    // 0x990
    // The pools of the objects.
    fnd::FastAlloc<Slot, 0> m_SlotPool;                // 0x998
    fnd::FastAlloc<Listener, 0> m_ListenerPool;        // 0x9e8
    fnd::FastAlloc<Actor, 0> m_ActorPool;              // 0xa38
    fnd::FastAlloc<Voice, 0> m_VoicePool;              // 0xa88
    fnd::FastAlloc<SeqVoice, 0> m_SeqVoicePool;        // 0xad8
    fnd::FastAlloc<VibVoice, 0> m_VibVoicePool;        // 0xb28
    fnd::FastAlloc<SoundSignal, 0> m_SoundSignalPool;  // 0xb78
    fnd::FastAlloc<EffectSignal, 0> m_EffectSignalPool;  // 0xbc8
    // The voices' working copies of their data.
    fnd::FastAlloc<data::VoiceBuffer, 0> m_VoiceBuffers;                 // 0xc18
    fnd::FastAlloc<data::SeqVoiceBuffer, 0> m_SeqVoiceBufferAlloc;       // 0xc68
    fnd::FastAlloc<data::VibrationBuffer, 0> m_VibrationBuffers;         // 0xcb8
    // Guards the object lists; voices join and leave the slots under it, and the back end's
    // frame runs under it. The second guards the play queue and the dummy surround.
    fnd::Mutex m_Mutex;      // 0xd08
    fnd::Mutex m_PlayMutex;  // 0xd28
    // A copy of the sound data's settings.
    data::SettingData m_Setting;  // 0xd48
    // The length a voice that could not play reports.
    f32 m_DefaultMaxDistance;  // 0xd74
    // The slot every voice without one plays through.
    Handle m_SystemSlot;  // 0xd78
    // Which of the two listeners the listener functions use when given -1.
    s32 m_ListenerIndex;  // 0xd88
    // Which battle music the badge selects (1: the original game's) and whether the moon
    // variants of the music play (1); set by the snd natives. ReplaceName indexes them by type.
    s32 m_BadgeBGMMode;  // 0xd8c
    s32 m_MoonMode;      // 0xd90
    fnd::Vec3 m_ListenerOffset;  // 0xd98
    bool m_UseListenerOffset;    // 0xdb0
    f32 m_MasterVolume;          // 0xdb4
    // Guarded by m_PlayMutex.
    data::SurroundData m_DummySurround;  // 0xdb8
    SurroundCenter m_SurroundCenters[2];   // 0xde0
    fnd::FastAlloc<PlayList, 0> m_PlayListPool;  // 0xe00
    // The voices played last, the newest first (AddPlayHistory).
    PlayList* m_PlayHistory[PLAY_HISTORY_COUNT];  // 0xe50
};
static_assert(offsetof(Manager, m_Group) == 0x948, "Manager::m_Group");
static_assert(offsetof(Manager, m_SlotPool) == 0x998, "Manager::m_SlotPool");
static_assert(offsetof(Manager, m_VoiceBuffers) == 0xc18, "Manager::m_VoiceBuffers");
static_assert(offsetof(Manager, m_Mutex) == 0xd08, "Manager::m_Mutex");
static_assert(offsetof(Manager, m_SystemSlot) == 0xd78, "Manager::m_SystemSlot");
static_assert(offsetof(Manager, m_ListenerOffset) == 0xd98, "Manager::m_ListenerOffset");
static_assert(offsetof(Manager, m_PlayListPool) == 0xe00, "Manager::m_PlayListPool");
static_assert(sizeof(Manager) == 0x1250, "Manager size");

// The manager, as kept with the game's other start-up objects.
extern Manager* g_Manager;

/** The library's manager, through Manager::GetInstance. */
inline Manager* GetManager() { return Manager::GetInstance(); }

}  // namespace snd
