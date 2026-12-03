#pragma once

// snd::Manager: the sound library's root object, which owns the pools of slots, voices, actors,
// listeners and signals (snd::fnd::FastAlloc). Only the parts decompiled so far are declared.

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

// FIXME: a stand-in snd::FileManager (Load, Release) was declared here; the class is in
// snd/file_manager.h (OpenFile, CloseFile).
// FIXME: a stand-in snd::Cache (Load, LoadCommon, UnloadFull, IsReady) was declared here; its
// functions are snd::FileStreamManager's CacheLoad* and CacheUnload* (snd/file_stream_manager.h).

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
// The pools of trigger sets and action sets (snd/evt/trigger.h, snd/evt/evt.h). FIXME: stand-ins
// with Release (0x7100095244, 0x710008ad24) were declared here; those are
// TriggerManager::DestroyTriggerSet and ActionManager::DestroyActionSet.
class ActionManager;
class Manager;
class TriggerManager;
}  // namespace evt

// FIXME: data::BusData, data::GetBusData (0x710001b570, data::GetAuxBusData) and a second
// data::GetEffectData were declared here; they are in snd/data/data.h.

class Manager;

// The bus and effect set-ups (RTTI class names). Only the parts the API uses are declared.
class Bus {
public:
    static const s32 MODE_COUNT = 4;
    static const s32 BUS_COUNT = 11;
    static const s32 EFFECT_COUNT = 8;

    explicit Bus(Manager* owner);
    virtual ~Bus();

    // Makes the bus set-up and keeps it in s_Instance (0x7100097dd8).
    static Bus* Create(Manager* owner);
    void Initialize();
    // Switches to the set-up `id` (0x7100098128) or `data` (0x7100097e30): removes the effects of
    // the current data of `mode` and makes the new data's effects on their buses.
    void Change(s32 mode, const char* id);
    void Change(s32 mode, const data::BusData* data);

    // (0x71024f6d30)
    static Bus* s_Instance;

    struct Mode {
        inline __attribute__((always_inline)) Mode() : m_Data(nullptr), m_PrevData(nullptr) {}
        const data::BusData* m_Data;
        const data::BusData* m_PrevData;
        Handle m_Effects[BUS_COUNT][EFFECT_COUNT];
    };

    Manager* m_Owner;
    Mode m_Modes[MODE_COUNT];
};

// The effect set-up of the four buses: for each the Fx its data names and their return volume,
// which moves like a Fade::CtrlTypeTime. The mid/side, equaliser and analysis effects are kept apart
// for the effects that work on them.
class Effect {
public:
    // The kinds of Fx of the effect data (data::EffectEntry::type).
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

    // (0x7100028e54)
    explicit Effect(Manager* owner);
    // (0x710002903c, 0x7100029040)
    virtual ~Effect();

    // Makes the library's instance (0x7100029044).
    static Effect* Create(Manager* owner);
    // Moves the return volumes by the frame's time (0x7100029098).
    void Update();
    // Passes the return volume of `bus` to its Fx on `channel` (0x7100029290).
    void ApplyParam(s32 bus, s32 channel);
    // Puts the set-up `data` on `bus` (0x71000293ac) and takes it off (0x7100029838).
    void SetData(s32 bus, const data::EffectData* data);
    void ReleaseData(s32 bus);
    // Switches to the set-up `id` (0x71000299d4) and sets a parameter of a bus (0x7100029c24), of
    // every bus (0x7100029a08); the return volumes back to 1 (0x7100029d10).
    void Change(s32 mode, const char* id);
    void SetParam(s32 bus, s32 param, f32 value, f32 fade);
    // Sets a parameter of every bus (0x7100029a08).
    void SetParamAll(s32 param, f32 value, f32 fade);
    void ResetParams();
    // Makes the first Fx of `data` on `channel` and `bus` for `parent` (0x7100029d38) and releases
    // the Fx of a channel (0x710002a270).
    Handle CreateFx(s32 channel, u32 bus, const data::EffectData* data, fx::FxBase* parent);
    void ReleaseFx(u32 channel, s32 bus);

    // The library's instance (0x71024d41e8).
    static Effect* s_Instance;

    // FIXME: CreateEffect and RemoveEffect (0x7100029d38, 0x710002a270) were also declared; they
    // are CreateFx and ReleaseFx. Change(s32, const data::EffectData*) (0x71000293ac) is SetData.

    Manager* m_Manager;       // 0x08
    Bus m_Buses[BUS_COUNT];   // 0x10
    // FIXME: three readings of 0x350. Set by snd::effect::SetUserParam (nothing in the library
    // reads it); the level the environment sounds' ELEMENT_ENV_LEVEL elements set
    // (effect::SetEnvLevel); added to every voice's send to effect A.
    union {
        s32 m_UserParam;
        f32 m_EnvLevel;
        f32 m_MasterSendAuxA;
    };  // 0x350
    Handle m_MS;      // 0x358
    Handle m_EQ;      // 0x368
    Handle m_MSCtrl;  // 0x378
    Handle m_FFT;     // 0x388
};
static_assert(sizeof(Effect::Bus) == 0xd0, "Effect::Bus size");

// How a voice is to be played: its fade-in, delay and volume, the three play parameters of the
// snd::se functions (`mode`, `flags`, `id`) and whether it is only prepared. The fade is copied
// member by member (the plain assignment), not with Fade::Assign.
struct PlayParam {
    PlayParam()
        : m_Fade(0.0f), m_Delay(0.0f), m_Volume(1.0f), m_Restart(false), m_Mode(0), m_Flags(0x10001), m_Id(0),
          m_NoSlot(false), m_NoActor(false), m_Prepare(false), m_Count(0) {}
    // (0x7100055da8)
    PlayParam(f32 fade, f32 delay, f32 volume, bool restart, s32 mode, u32 flags, s32 id);
    PlayParam(Fade fade, f32 delay, f32 volume, s32 mode, u32 flags, s32 id) : m_Fade(0.0f) {
        m_Count = 0;
        m_NoSlot = false;
        m_NoActor = false;
        m_Prepare = false;
        m_Fade = fade;
        m_Delay = delay;
        m_Volume = volume;
        m_Restart = false;
        m_Mode = mode;
        m_Flags = flags;
        m_Id = id;
    }

    Fade m_Fade;
    f32 m_Delay;
    f32 m_Volume;
    bool m_Restart;
    s32 m_Mode;
    u32 m_Flags;
    s32 m_Id;
    bool m_NoSlot;
    bool m_NoActor;
    bool m_Prepare;
    // Counted up by the manager while it plays the voice.
    s32 m_Count;
};

class Manager {
public:
    // An entry of the play history: a voice's name and what happened to it.
    class PlayList {
    public:
        PlayList(const char* name_, bool start_, bool loop_, bool stop_)
            : name(), start(), loop(), stop() {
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

    // A listener's scale and offset for the 3D calculation (CalcListenerParam).
    struct ListenerParam {
        f32 scale;
        f32 offsetY;
        f32 offsetZ;
        f32 flags;
    };

    // Where a signal is (SoundSignal::m_State).
    enum SignalState {
        SIGNAL_NONE = 0,
        SIGNAL_ACTIVE = 1,
        SIGNAL_RELEASED = 2,
        SIGNAL_STOPPED = 3,
    };

    // The kind of data an id from FindData names, in its high bits.
    enum DataType {
        DATA_VOICE = 0x1000000,
        DATA_SEQ_VOICE = 0x2000000,
        DATA_SIGNAL = 0x4000000,
        DATA_VIBRATION = 0x8000000,
    };

    static const s32 PLAY_HISTORY_COUNT = 128;

    // (0x710002db50)
    Manager();
    // Makes the manager (0x7100030a40) and returns it (0x7100030a8c).
    static Manager* Create();
    static Manager* GetInstance();
    // Sets up and takes down the library (0x7100030a98, 0x7100030d30).
    void Initialize();
    void Finalize();
    // Whether the back end runs without sound (0x7100030d1c).
    static bool IsDisabled();
    // The frame's work: the objects' Update (0x7100030f38), the slots' back-end update
    // (0x71000311fc), the parameters by `frames` (0x7100031230) and applying them (0x7100031588).
    void UpdateObjects();
    void UpdateSlots();
    void UpdateParams(f32 frames);
    void Apply();
    // The sound data archives (0x7100031624, 0x7100031c7c, 0x7100033314, 0x71000333bc,
    // 0x710003341c).
    void AddArchive(const void* info, const char* path, bool content);
    void RemoveArchive(const char* name);
    void AddArchiveFromMemory(const char* name, const void* data, size_t size, const char* path);
    void RenameArchive(const char* name, const char* newName);
    void LoadArchive(const char* name, const char* path, bool content);
    // Destroying signals and actors at once (0x7100032228-0x7100032b44).
    void DestroySoundSignal(SoundSignal* signal);
    void DestroyActiveSoundSignal(SoundSignal* signal);
    void DestroyStoppedSoundSignal(SoundSignal* signal);
    void DestroyEffectSignal(EffectSignal* signal);
    void DestroyActiveEffectSignal(EffectSignal* signal);
    void DestroyStoppedEffectSignal(EffectSignal* signal);
    void DestroyActor(Actor* actor, bool now);
    void DestroyReleasedActor(Actor* actor);
    // (0x7100032c58, 0x7100032d4c)
    void ReleaseListener(Listener* listener);
    void ReleaseSlot(Slot* slot);
    // Releases the effects of effect list `list`, and of bus `bus`, on channel `ch`
    // (0x7100032e44, 0x71000330c4).
    void ReleaseFxList(s32 list, s32 ch);
    void ReleaseBusFx(s32 bus, s32 ch);
    // The master volume (0x7100033434, 0x7100033450); resets the back end (0x7100033458).
    void SetMasterVolume(f32 volume);
    f32 GetMasterVolume() const;
    static void ResetTarget();
    // FIXME: 0x7100033458 forwards its arguments to the back end's slot 43; snd::SetupThread
    // calls it with a 3D engine, a 3D manager index and an archive, so ResetTarget is likely this.
    void SetSound3DEngine(target::Sound3DEngineNX* engine, s32 index, s32 archive);
    // The play functions behind PlayVoice and PlayVoicePos (0x710003350c, 0x710003582c,
    // 0x71000360a4, 0x7100036a1c, 0x710003729c).
    VoiceHandle PlayVoice(const Handle& owner, const char* name, const char* flag_name, u32 flag_hash,
                          const char* sub_name, const Handle& actor, const PlayParam& param,
                          const Handle& listener);
    VoiceHandle PlayVoiceIndex(const Handle& owner, const char* name, u32 index, const char* sub_name,
                               const Handle& actor, const PlayParam& param);
    VoiceHandle PlayVoiceData(const Handle& owner, const char* name, const char* flag_name,
                              const data::VoiceInfo* info, const Handle& actor, const PlayParam& param,
                              const Handle& listener);
    VoiceHandle PlayVoicePos(const Handle& owner, f32 x, f32 y, f32 z, const char* name, const char* flag_name,
                             u32 flag_hash, const char* sub_name, const PlayParam& param);
    VoiceHandle PlayVoicePos(const Handle& owner, const char* name, const char* flag_name, const fnd::Vec3& pos,
                             const char* sub_name, const PlayParam& param);
    // Frees the stopped voices when a voice pool is full (0x7100033b60).
    void CheckVoicePools();
    // The id of the data called `label` (with the moon and badge replacements), or of a signal's
    // data (0x7100033c54, 0x710003a4cc, 0x710003a504, 0x710003a53c).
    u32 FindData(const char* label, u32 hash);
    u32 FindData(const char* label);
    u32 FindSoundSignalData(const char* label);
    u32 FindEffectSignalData(const char* label);
    // How many voices called `name` play (0x710003761c).
    s32 CountVoice(const char* name);
    // The listeners: by index, -1 for the current one (0x7100037684, 0x7100031c14), and their
    // switches, position and direction (0x71000376ac-0x71000378a4).
    Listener* GetListener(s32 index);
    Handle GetListenerHandle(s32 index = -1);
    void EnableListener(s32 index);
    void DisableListener(s32 index);
    void SetListenerPos(f32 x, f32 y, f32 z, s32 index);
    void SetListenerFront(f32 x, f32 y, f32 z, s32 index);
    // The offset added to the listeners (0x7100037964, 0x710003797c, 0x7100037984).
    void SetListenerOffset(f32 x, f32 y, f32 z);
    bool IsListenerOffset() const;
    fnd::Vec3 GetListenerOffset() const;
    // Releases an actor now or once its voices end (0x7100037b74), or moves it to the released
    // actors (0x710003a8ec).
    void ReleaseActor(Handle& actor, bool now);
    void ReleaseActor(Actor* actor);
    // The slot called `name` (0x7100037c2c).
    Slot* FindSlot(const char* name);
    // Sets a parameter of every slot but the system slot (0x7100037d84-0x7100037fe8).
    void SetSlotVolume(f32 vol, f32 fade);
    void SetSlotVolumeEx(f32 vol, f32 fade);
    void SetSlotVolumeExEx(f32 vol, f32 fade);
    void SetSlotLpf(f32 lpf, f32 fade);
    void SetSlotSendAuxA(f32 send, f32 fade);
    // Puts an effect in its effect list (0x7100038124).
    void RegisterFx(fx::FxBase* fx);
    // Makes the effects of a bus (0x710003807c-0x7100039444), puts a made one on a bus
    // (0x71000394f4, 0x7100039594) and makes the final mix's (0x7100039cac-0x7100039e7c).
    Handle CreateFxReverb(const char* name, const fx::ReverbParam* param, s32 bus, s32 ch);
    Handle CreateFxCpuReverb(const char* name, const fx::ReverbParam* param, s32 bus, s32 ch);
    Handle CreateFxI3dl2Reverb(const char* name, const fx::I3dl2ReverbParam* param, s32 bus, s32 ch);
    Handle CreateFxCpuI3dl2Reverb(const char* name, const fx::I3dl2ReverbParam* param, s32 bus, s32 ch);
    Handle CreateFxDelay(const char* name, const fx::DelayParam* param, s32 bus, s32 ch);
    Handle CreateFxCpuDelay(const char* name, const fx::DelayParam* param, s32 bus, s32 ch);
    Handle CreateFxCpuLimiter(const char* name, const fx::LimiterParam* param, s32 bus, s32 ch);
    Handle CreateFxLightLimiter(const char* name, const fx::LightLimiterParam* param, s32 bus, s32 ch);
    Handle CreateFxCompressor(const char* name, const fx::CompressorParam* param, s32 bus, s32 ch);
    Handle CreateFxEffectCompressor(const char* name, Handle source, Handle sidechain, s32 bus, s32 ch,
                                    bool detached);
    Handle CreateFxFFT(const char* name, Handle source, Handle sidechain, s32 bus, s32 ch, bool detached);
    Handle CreateFxMSCtrl(const char* name, Handle source, Handle sidechain, s32 bus, s32 ch, bool detached);
    Handle CreateFxEQ(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxMS(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxMSEQ(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxSpectrum(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxMute(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxNone(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxWaveform(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxSpeaker(const char* name, s32 bus, s32 ch, bool detached);
    Handle CreateFxMultiBridge(const char* name, s32 bus, s32 ch, s32 count, bool detached);
    Handle CreateAuxFxMultiBridge(const char* name, s32 bus, s32 ch, s32 count, bool detached);
    Handle AddFx(Handle& fx, s32 bus, s32 ch);
    Handle AddAuxFx(Handle& fx, s32 bus, s32 ch);
    Handle CreateFinalMixFx(const char* name, bool detached);
    Handle CreateFinalMixSimpleLimiter(const char* name, bool detached);
    Handle CreateFinalMixMultiBridge(const char* name, s32 count, bool detached);
    // Takes an effect of the final mix back (0x7100039f60).
    void ReleaseFinalMixFx(fx::FxBase* fx);
    // Effect signals: made (0x710003a2d4) and taken back (0x710003a498).
    Handle CreateEffectSignal(const Handle& target, const char* name, bool loop);
    void ReleaseEffectSignal(Handle& signal);
    // The names of the signals' sounds, printed into static buffers (0x710003a574-0x710003a6ac).
    const char* MakeSoundSignalName(const char* type, const char* name, s32 index);
    const char* MakeSoundSignalLoopName(const char* type, const char* name, s32 index);
    const char* MakeSoundSignalName(const char* name);
    const char* MakeEffectSignalName(const char* name);
    const char* MakeEffectSignalName(const char* type, const char* name, s32 index);
    // The dummy surround data and the listener parameters (0x710003a70c-0x710003a83c).
    void SetDummySurround(const data::SurroundData& data);
    data::SurroundData GetDummySurround();
    ListenerParam GetListenerScale();
    void SetListenerParam(const ListenerParam& param, s32 index);
    // `name`, or its replacement under the badge (type 0) or moon (type 1) mode (0x710003a89c).
    const char* ReplaceName(const char* name, s32 type);
    // Moves a signal between the lists (0x710003a9d4-0x710003b028).
    void StopSoundSignal(SoundSignal* signal);
    void ActivateSoundSignal(SoundSignal* signal);
    void StopEffectSignal(EffectSignal* signal);
    void ActivateEffectSignal(EffectSignal* signal);
    void ReleaseEffectSignal(EffectSignal* signal);
    // The 3D values of `voice` for `listener` (0x710003b13c).
    void CalcListenerParam(Listener* listener, Voice* voice);
    // The play history (0x710003b540, 0x710003b544).
    void UpdatePlayHistory();
    void AddPlayHistory(const char* name, bool start, bool loop, bool stop);
    // Takes the sound data's settings.
    void CopySetting();


    virtual ~Manager();

    // Handles to the voice and the mixer slot called `name` (0x7100037d08, 0x7100037bb0).
    VoiceHandle GetVoiceHandle(const char* name);
    SlotHandle GetSlotHandle(const char* name);
    // A handle to the voice called `name` that `actor` plays (0x7100037c70).
    VoiceHandle GetVoiceHandle(const char* name, Handle& actor);
    // Stops the sound effects of `actor` (0x71000373d0).
    void StopAllSE(Fade fade, Handle actor);
    // Restarts the sequence voice `label` (0x71000375c0).
    void ResetSeqVoice(const char* label);
    // Kills every sound effect (0x71000321f4).
    void KillAllSE();
    // Stops the voice `voice` of `actor` over `fade`, without its release if `noRelease`
    // (0x7100037338); stops every sound effect (0x7100037448); kills a voice at once
    // (0x71000374e4); whether a voice plays (0x7100037550).
    void StopVoice(Handle& voice, Fade fade, Handle actor, bool noRelease);
    void StopAllSE(Fade fade);
    void KillVoice(Handle& voice, Handle actor);
    bool IsActiveVoice(Handle& voice);
    // Takes back an effect it made (0x7100039634), and the effect of `channel` on `bus`
    // (0x71000330c4).
    // Whether the manager is shutting down (0x7100030d1c).
    bool IsFinalizing() const;
    // Takes back an effect it made (0x7100039634).
    void ReleaseFx(fx::FxBase* fx);
    void ReleaseFx(s32 channel, s32 bus);
    // Whether the back end holds off changes to the effects (0x7100030d1c).
    bool IsTargetSuspended();
    // The makers of each kind of Fx, named `name`, on `channel` of `bus`, at `priority`; `child`
    // makes it a part of another effect (0x710003807c-0x7100039394).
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
    Handle CreateFxEQ(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child);
    // A handle to the actor `name` (0x71000379a4); the sound signals take the default one.
    Handle GetActorHandle(const char* name, s32 group, s32 index);
    // Whether a fixed listener position replaces the listener's own, and that position
    // (0x710003797c, 0x7100037984).
    bool IsListenerPosOverridden() const;
    fnd::Vec3 GetListenerPosOverride() const;
    // Makes a sound signal and starts it (0x710003a0d4); takes one back (0x710003ab48).
    Handle CreateSoundSignal(const char* name = nullptr, s32 group = 1, s32 index = 1);
    void ReleaseSoundSignal(SoundSignal* signal);
    // Takes back the sound signal a handle names (0x710003a2a0).
    void ReleaseSoundSignal(Handle& signal);
    // Destroys a sound signal (0x7100032514); takes back one whose sounds have ended
    // (0x710003a9d4); marks one as idle once nothing of it plays (0x710003ac68).
    void DeleteSoundSignal(SoundSignal* signal);
    void FreeSoundSignal(SoundSignal* signal);
    void DeactivateSoundSignal(SoundSignal* signal);
    // The id of the data called `name`, or -1: an id with ID_SIGNAL_DATA set names signal data
    // (0x710003a504); the id of a voice, or -1 (0x710003a4cc).
    static const u32 ID_SIGNAL_DATA = 1 << 26;
    u32 FindDataId(const char* name);
    u32 FindVoiceId(const char* name);
    // The data names of a signal's animes: "SSE_<target>_<anime>[_<index>]" and the like, in
    // static buffers (0x710003a574, 0x710003a5d4, 0x710003a634, 0x710003a670).
    const char* MakeAnimeSignalName(const char* target, const char* anime, s32 index);
    const char* MakeLightSignalName(const char* target, const char* anime, s32 index);
    const char* MakeVoiceSignalName(const char* name);
    // Plays the voice `name` (data `id`) for `actor` (0x710003582c, 0x710003350c).
    VoiceHandle PlayVoice(const Handle& owner, const char* name, u32 id, const char* sub_name, const Handle& actor,
                          const PlayParam& param);
    // Plays the voice `name` with the replace flag `flag_name` (hashed with fnd::CalcCrc32), for
    // `actor`, or at a position (0x7100033470, 0x710003697c).
    VoiceHandle PlayVoice(const Handle& owner, const char* name, const char* flag_name, const char* sub_name,
                          const Handle& actor, const PlayParam& param, const Handle& listener);
    VoiceHandle PlayVoicePos(const Handle& owner, f32 x, f32 y, f32 z, const char* name, const char* flag_name,
                             const char* sub_name, const PlayParam& param);

    // Whether the environment sounds hear from a set position instead of the listener
    // (0x710003797c), and the position (0x7100037984).
    bool HasEnvListenerPos();
    fnd::Vec3 GetEnvListenerPos();
    // Sound archives: closes one with its additional archives (0x7100031c7c) and removes an
    // additional one (0x71000333bc). Each takes the back end's lock.
    void CloseArchive(const char* name);
    void RemoveAdditionalArchive(const char* archive, const char* name);
    // Moves the voices that keep their position (0x710003b540) and those on a velocity path
    // (0x710003b13c).
    void UpdateFixedPosition();
    void UpdateVelocity(Voice* voice);
    // Tells the play list a voice started (0x710003b544).
    void OnVoiceStart(const char* name, s32 group, s32 index, bool invalid);

    // The functions the sound API (src/snd/api.cpp) forwards to, not decompiled yet. The listener
    // ones take the listener's index, -1 for m_ListenerIndex: they release it from and hold it to
    // its position (0x71000376ac, 0x7100037744), set its position (0x71000377dc) and its front
    // (0x71000378a4), and return it (0x7100031c14, 0x7100037684).
    void ResumeListener(s32 index);
    void HoldListener(s32 index);
    // The player's position and the surround set-up (0x7100037964, 0x710003a83c, 0x710003a70c).
    void SetPlayerPos(f32 x, f32 y, f32 z);
    void SetSurroundCenter(const fnd::Vec3& pos, f32 angle, s32 index);
    void SetSurround(const data::SurroundData* data);
    // The volume stages, low-pass and aux A send of every slot but the master's (0x7100037d84,
    // 0x7100037e2c, 0x7100037ec0, 0x7100037f54, 0x7100037fe8).
    void SetVolumeAll(f32 vol, f32 fade);
    void SetLPFAll(f32 lpf, f32 fade);
    void SetSendAuxAAll(f32 send, f32 fade);
    void SetVolumeExAll(f32 vol, f32 fade);
    void SetVolumeExExAll(f32 vol, f32 fade);
    // The effect signals: back to the pool (0x7100032924), released at the end of the frame
    // (0x710003ad88), into and out of the update list (0x710003af14, 0x710003b028).
    void FreeEffectSignal(EffectSignal* signal);
    void DeactivateEffectSignal(EffectSignal* signal);
    // The id of the effect signal data for animation `name` of `target`, -1 if none (0x710003a53c,
    // which looks up the name 0x710003a6ac builds).
    s32 GetEffectSignalId(SoundSignalTarget* target, const char* name);
    // Gives an actor back to its pool (0x7100032b44) and takes it out of the update lists
    // (0x710003a8ec).
    void FreeActor(Actor* actor);
    void UnlinkActor(Actor* actor);
    // The id of the label `label` in the sound data, -1 if there is none (0x710003a4cc).
    s32 GetLabelId(const char* label);

    // Plays an element of a sequence voice as `parent`'s child (0x71000360a4).
    VoiceHandle PlayVoice(const Handle& slot, const char* name, const data::VoiceBuffer* data,
                          data::SeqVoiceInfo::Element* element, const Handle& actor, const PlayParam& param,
                          const Handle& parent);
    // Whether the condition `name` of a select sequence holds (0x710003761c).
    bool CheckCondition(const char* name);

    // The library's manager (0x71024d41d0), set by Initialize.
    static Manager* s_Instance;

    // The number of effect channels and the effect lists of each: one per aux bus and one per
    // bus after the first (fx::FxBase::GetBus, GetAuxBus).
    static const s32 FX_CHANNEL_COUNT = 4;
    static const s32 FX_LIST_COUNT = 12;

    // The back end's frame (snd::target::BaseNX::Update), when no thread does it: the objects'
    // update over `frames` (0x7100031230), the slots' (0x71000311fc), the last step
    // (0x7100030f38) and the work under m_UpdateMutex (0x7100031588).
    void UpdateObjects(f32 frames);
    void UpdateLocked();

    // FIXME: a LoadQueue m_LoadQueue at 0x948 was declared here; its step (0x710002bb24) is
    // Group::Update, and 0x948 is m_Group.

    // The library's frame: the back end, the files, caches, buses, effects, events, groups and
    // objects (0x7100030d30).
    void Update();
    // Whether the back end flags the library as suspended: the group loads are not waited for
    // (0x7100030d1c).
    bool IsSuspended() const;
    // Makes the effect `name` of `type` and `option` (0x7100039cac).
    Handle CreateFx(const char* name, s32 type, s32 option, bool noList);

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
    // The sound signals by state (SoundSignal::m_State): released, active and stopped.
    // FIXME: Game::ExitFieldSE (0x710008653c) walks the first one to keep its signals alive;
    // it was also declared as a LinkList called m_SoundSignals.
    fnd::List<SoundSignal> m_ReleasedSignals;  // 0xb0
    fnd::List<SoundSignal> m_ActiveSignals;    // 0xd8
    fnd::List<SoundSignal> m_StoppedSignals;   // 0x100
    // The effect signals, in the same three states.
    fnd::List<EffectSignal> m_ReleasedEffectSignals;  // 0x128
    fnd::List<EffectSignal> m_ActiveEffectSignals;    // 0x150
    fnd::List<EffectSignal> m_StoppedEffectSignals;   // 0x178
    fnd::List<fx::FxBase> m_Fx[FX_CHANNEL_COUNT][FX_LIST_COUNT];  // 0x1a0
    fnd::List<fx::FxBase> m_FinalMixFx;                          // 0x920
    // The objects Initialize makes (0x7100030a98), in the order of their pointers here. The
    // sound groups, the sound archives, the loaded data files and the streamed files.
    Group* m_Group;      // 0x948
    Archive* m_Archive;  // 0x950
    // FIXME: was also declared as a TargetFileList* m_FileList (Add, Remove: OpenFile, CloseFile).
    FileManager* m_FileManager;  // 0x958
    // FIXME: was also declared as a Cache* m_Cache and a StreamCache* m_StreamCache; their
    // functions are FileStreamManager's.
    FileStreamManager* m_FileStreamManager;  // 0x960
    Effect* m_Effect;  // 0x968
    Bus* m_Bus;        // 0x970
    // FIXME: was also declared as a VibrationList* m_VibrationList (Find: FindVibration).
    VibrationGroup* m_VibrationGroup;  // 0x978
    evt::Manager* m_EvtManager;        // 0x980
    // The managers of the sound triggers and of the sound actions. FIXME: 0x988 was also
    // declared as an evt::ScriptManager* m_ScriptManager, an evt::TriggerSetManager*
    // m_TriggerSetManager and a class EffectSignalList* m_EffectSignalList, and 0x990 as a class
    // EventList* m_EventList; Initialize stores TriggerManager::Create and ActionManager::Create.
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
    // The voices' working copies of their data. FIXME: also declared as m_VoiceBufferPool,
    // m_SeqVoiceBufferPool and m_VibrationBufferPool.
    fnd::FastAlloc<data::VoiceBuffer, 0> m_VoiceBuffers;                 // 0xc18
    fnd::FastAlloc<data::SeqVoiceBuffer, 0> m_SeqVoiceBufferAlloc;       // 0xc68
    fnd::FastAlloc<data::VibrationBuffer, 0> m_VibrationBuffers;         // 0xcb8
    // Guards the object lists; voices join and leave the slots under it, and the back end's
    // frame runs under it (FIXME: also declared as the MutexTypes m_VoiceMutex and
    // m_UpdateMutex). The second guards the play queue and the dummy surround.
    fnd::Mutex m_Mutex;      // 0xd08
    fnd::Mutex m_PlayMutex;  // 0xd28
    // A copy of the sound data's settings (CopySetting, in AddArchive 0x7100031624).
    union {
        data::SettingData m_Setting;
        struct {
            // The volumes of the audio outputs: TV, built-in speaker, headphone jack, USB.
            f32 m_TvVolume;       // 0xd48
            f32 m_SpeakerVolume;  // 0xd4c
            f32 m_JackVolume;     // 0xd50
            f32 m_UsbVolume;      // 0xd54
            // The volumes Voice::CalcOutputVolume0-2 are scaled by for the outputs (UpdateVoice).
            f32 m_OutputVolumes[3];  // 0xd58
            // The vibration voices' volume, and its factors for the output modes 1 and 2.
            f32 m_VibrationVolume;         // 0xd64
            f32 m_VibrationModeVolume[2];  // 0xd68
            // Added to every voice's start delay.
            f32 m_DelayOffset;  // 0xd70
        };
    };  // 0xd48
    // The length a voice that could not play reports.
    f32 m_DefaultLength;  // 0xd74
    // The slot every voice without one plays through. FIXME: also declared as m_DefaultSlot.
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
    ListenerParam m_ListenerParams[2];   // 0xde0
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

// The manager, as kept with the game's other start-up objects (0x7102525000).
extern Manager* g_Manager;

// The library's manager (0x7100030a8c, reading 0x71024f47a8); the environment sounds ask it for
// the listener.
Manager* GetManager();

}  // namespace snd
