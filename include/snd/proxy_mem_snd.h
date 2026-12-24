#pragma once

// The game's side of the sound library's proxies (class names from RTTI): snd::ProxyMemSnd
// gives the library memory and the capacities of its pools, snd::ProxySnd its settings, its data
// (the sound data ELF modules) and its back-end files and vibrations. snd::Setup makes both,
// the library's manager and the game's sound manager, and starts the thread that loads the
// sound data. Method names follow what the code does (NAME_PROVENANCE.md).

#include <vector>

#include "snd/handle_ptr.h"
#include "snd/proxy.h"
#include "nn/atk/atk_Sound3DEngine.h"
#include "snd/target/base_nx.h"
#include "types.h"

namespace snd {

class Manager;
class TargetVibration;
class Voice;

namespace target {
class File;
}

class ProxyMemSnd : public IProxyMem {
public:
    ~ProxyMemSnd() override;

    void* Alloc(size_t size, s32 alignment) override;
    void Free(void* ptr) override;

    s32 GetPlayListCount() override;
    s32 GetSlotCount() override;
    s32 GetListenerCount() override;
    s32 GetActorCount() override;
    s32 GetVoiceCount() override;
    s32 GetSeqVoiceCount() override;
    s32 GetVibVoiceCount() override;
    s32 GetSoundSignalCount() override;
    s32 GetEffectSignalCount() override;
    s32 GetFxCount() override;
    s32 GetFxListCount() override;
    s32 GetEventCount() override;
    s32 GetEventFlagCount() override;
    s32 GetScriptCount() override;
    s32 GetTriggerCount() override;
    s32 GetTriggerSetCount() override;
    s32 GetActionCount() override;
    s32 GetActionSetCount() override;
};

class ProxySnd : public IProxy {
public:
    explicit ProxySnd(Manager* manager) : m_Manager(manager) {}
    ~ProxySnd() override;

    size_t GetSoundHeapSize() override;
    size_t GetMemoryPoolSize() override;
    size_t GetDataHeapSize() override;
    s32 GetFrameMicroSeconds() override;
    f32 GetFrameMilliSeconds() override;
    bool IsAudioOutEnabled() override;
    s32 UnusedFlag1() override;
    s32 UnusedFlag2() override;
    s32 GetSoundThreadCoreNumber() override;
    s32 GetTaskThreadCoreNumber() override;
    s32 GetSoundThreadPriority() override;
    s32 GetTaskThreadPriority() override;
    s32 GetSoundThreadCommandQueueCount() override;
    s32 GetTaskThreadCommandQueueCount() override;
    s32 GetTaskThreadFsPriority() override;
    s32 GetLoadThreadCoreNumber() override;
    s32 GetLoadThreadPriority() override;
    s32 GetUpdateThreadCoreNumber() override;
    s32 GetUpdateThreadPriority() override;
    s32 GetUnusedThreadCoreNumber() override;
    s32 GetUnusedThreadPriority() override;
    bool IsLoadThreadEnabled() override;
    bool IsUpdateThreadEnabled() override;
    bool IsObjectUpdateOnThread() override;
    bool IsSlotUpdateOnThread() override;
    bool IsApplyOnThread() override;
    const char* GetSoundDirectory() override;
    const char* GetStreamDirectory() override;
    const char* GetGroupDirectory() override;
    const char* GetVibrationDirectory() override;
    s32 GetRendererSampleRate() override;
    bool IsAuxBusEnabled() override;
    s32 GetFxChannelCount() override;
    bool IsPlayHistoryEnabled() override;
    /** Slots 33-61 and 64 (in brackets; IProxy's comments say what each is for). */
    s32 GetVoiceCountMax() override;
    s32 GetPlayLimit() override;
    bool IsVoiceDropEnabled() override;
    s32 GetSubMixBusCount() override;
    s32 GetSubMixChannelCount() override;
    s32 GetEffectCountMax() override;
    s32 GetListenerNameCount() override;
    bool IsStreamEnabled() override;
    bool IsDebugEnabled() override;
    bool IsVirtualVoiceEnabled() override;
    bool IsCaptureEnabled() override;
    /**
     * The game's output is the headphone jack [47] (Game::m_Headphone), 2 while the final mix's
     * speaker filter is on [48] (Game::m_FinalMixEnabled), the output mode [49] and its
     * channels [50] (2 and 4 while wld::fld::g_BattleEntryPending is set, else 1 and 0).
     */
    bool IsHeadphoneOutput() override;
    s32 GetTvOutputMode() override;
    s32 GetOutputMode() override;
    s32 GetOutputChannelCount() override;
    bool IsMonoOutput() override;
    s32 GetStreamCountMin() override;
    s32 GetStreamBufferKiloBytes() override;
    s32 GetWaveSoundCount() override;
    s32 GetOutputLineCount() override;
    s32 IsLimiterEnabled() override;
    s32 GetLimiterMode() override;
    bool IsPositionVolumeEnabled() override;
    f32 GetPositionVolumeRange() override;
    f32 GetDefaultVolume() override;
    void OnVoiceStart(Voice* voice) override;
    /**
     * How much a voice with option 0x11 is muffled: SND_SILHOUETTE_LPF_RATE times the fade of the player's
     * silhouette, which shows while Mario is behind the map; whether vibration is on.
     */
    f32 GetVoiceOcclusion(Voice* voice) override;
    bool IsVibrationEnabled() override;
    target::File* CreateFile(Manager* owner, const char* path, s32 flags) override;
    target::File* CreateElfFile(Manager* owner, const char* path, s32 flags) override;
    void DestroyFile(target::File* file) override;

    /** Sets up the final mix's sub-mix over the audio system's renderer. */
    void SetupSubMix() override;
    /** Debug output, empty in this build [62, 63]. */
    void Print(const char* format, ...) override;
    void PrintError(const char* format, ...) override;
    /** A world position as the screen position the 3D sounds pan by, -1 to 1 [60]; false off screen. */
    bool ProjectToScreen(f32* x, f32* y, f32* z) override;
    /** The data lists of the sound data modules, by their symbols [66-85] (FindDataList). */
    const void* GetSlotDataList() override;
    const void* GetSettingData() override;
    const void* GetCategoryData() override;
    const void* GetVoiceDataList(const void* archive, const void* addon, const char* category) override;
    const void* GetSeqVoiceDataList(const void* archive, const void* addon, const char* category) override;
    const void* GetFinalMixDataList() override;
    const void* GetSurroundDataList() override;
    const void* GetEffectDataList() override;
    const void* GetAuxBusDataList() override;
    const void* GetFadeDataList() override;
    const void* GetVibrationDataList() override;
    const void* GetVibrationGroupDataList() override;
    const void* GetReplaceFlagDataList() override;
    const void* GetEventFlagDataList() override;
    const void* GetEventDataList() override;
    const void* GetTriggerDataList() override;
    const void* GetTriggerSetDataList() override;
    const void* GetActionDataList() override;
    const void* GetActionSetDataList() override;
    const void* GetDefineDataList() override;
    /** A vibration of controller `npad` from the pool of 0x80, and one given back [90, 91]. */
    TargetVibration* CreateVibration(Manager* owner, s32 npad) override;
    void DestroyVibration(TargetVibration* vibration) override;

    Manager* m_Manager;  // 0x08
};
static_assert(sizeof(ProxySnd) == 0x10, "ProxySnd layout");
static_assert(offsetof(ProxySnd, m_Manager) == 0x8, "ProxySnd layout");

/** The voice data module of one sound category (data/voice/data_sound_<category>.elf). */
struct VoiceDataElf {
    Handle m_File;           // the TargetElfFile
    const char* m_Category = nullptr;  // the category's name (the original zeroes it before the file opens)
};

/**
 * The game's 3D sound engines (class names from RTTI): the back end's NX engine over the toolkit
 * engine the game derives. SetupThread makes one for each of the two archives.
 */
class Sound3DEngineGogoS : public nn::atk::Sound3DEngine {
public:
    /** Inline: SetupThread calls the toolkit constructor and stores the vtable itself. */
    Sound3DEngineGogoS() {}
    ~Sound3DEngineGogoS() override {}
    /**
     * The toolkit's calculation, with the distance to the listener scaled by the actor's rate when
     * GogoS::m_ScalesDistance is set.
     */
    void UpdateAmbientParam(nn::atk::SoundAmbientParam* out, const nn::atk::Sound3DManager* manager,
                            const nn::atk::Sound3DParam* actor, u32 soundId,
                            u32 updateFlags) override;
};
static_assert(sizeof(Sound3DEngineGogoS) == 0x18, "Sound3DEngineGogoS layout");

class TargetSound3DEngine : public target::Sound3DEngineNX {
public:
    TargetSound3DEngine(void* owner, s32 index, s32 archive)
        : target::Sound3DEngineNX(owner, index, archive) {}
    /** Destroys the toolkit engine and gives its memory back to the proxy. */
    ~TargetSound3DEngine() override;
};

/**
 * Makes the proxies, the library's manager and the game's sound manager, and starts the "sndSetup"
 * thread.
 */
void Setup();
/** The thread: opens and loads the sound data modules. */
void SetupThread(void* argument);

}  // namespace snd
