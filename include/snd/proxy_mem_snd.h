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
    ~ProxyMemSnd() override;  // 0x71003c0248, deleting 0x71003c024c

    void* Alloc(size_t size, s32 alignment) override;  // 0x71003c0274
    void Free(void* ptr) override;                     // 0x71003c028c

    s32 GetPlayListCount() override;  // 0x71003bf4fc
    s32 GetSlotCount() override;  // 0x71003bf4c4
    s32 GetListenerCount() override;  // 0x71003c02b8
    s32 GetActorCount() override;  // 0x71003bf4e4
    s32 GetVoiceCount() override;  // 0x71003bf4cc
    s32 GetSeqVoiceCount() override;  // 0x71003bf4d4
    s32 GetVibVoiceCount() override;  // 0x71003bf4dc
    s32 GetSoundSignalCount() override;  // 0x71003bf4ec
    s32 GetEffectSignalCount() override;  // 0x71003bf4f4
    s32 GetFxCount() override;  // 0x71003c02c0
    s32 GetFxListCount() override;  // 0x71003c02c8
    s32 GetEventCount() override;  // 0x71003c02d0
    s32 GetEventFlagCount() override;  // 0x71003c02d8
    s32 GetScriptCount() override;  // 0x71003c02e0
    s32 GetTriggerCount() override;  // 0x71003bf504
    s32 GetTriggerSetCount() override;  // 0x71003bf50c
    s32 GetActionCount() override;  // 0x71003bf514
    s32 GetActionSetCount() override;  // 0x71003bf51c
};

class ProxySnd : public IProxy {
public:
    explicit ProxySnd(Manager* manager) : m_Manager(manager) {}
    ~ProxySnd() override;  // 0x71003c02e8, deleting 0x71003c02ec

    size_t GetSoundHeapSize() override;  // 0x71003bf86c
    size_t GetMemoryPoolSize() override;  // 0x71003bf874
    size_t GetDataHeapSize() override;  // 0x71003bf87c
    s32 GetFrameMicroSeconds() override;  // 0x71003bf524
    f32 GetFrameMilliSeconds() override;  // 0x71003bf52c
    bool IsAudioOutEnabled() override;  // 0x71003c0314
    s32 UnusedFlag1() override;  // 0x71003c031c
    s32 UnusedFlag2() override;  // 0x71003c0324
    s32 GetSoundThreadCoreNumber() override;  // 0x71003bf5d8
    s32 GetTaskThreadCoreNumber() override;  // 0x71003bf5e0
    s32 GetSoundThreadPriority() override;  // 0x71003bf5e8
    s32 GetTaskThreadPriority() override;  // 0x71003bf5f0
    s32 GetSoundThreadCommandQueueCount() override;  // 0x71003bf5f8
    s32 GetTaskThreadCommandQueueCount() override;  // 0x71003bf600
    s32 GetTaskThreadFsPriority() override;  // 0x71003bf608
    s32 GetLoadThreadCoreNumber() override;                    // 0x71003bf610
    s32 GetLoadThreadPriority() override;  // 0x71003bf614
    s32 GetUpdateThreadCoreNumber() override;  // 0x71003bf61c
    s32 GetUpdateThreadPriority() override;  // 0x71003bf624
    s32 GetUnusedThreadCoreNumber() override;  // 0x71003bf62c
    s32 GetUnusedThreadPriority() override;  // 0x71003bf634
    bool IsLoadThreadEnabled() override;  // 0x71003bf534
    bool IsUpdateThreadEnabled() override;  // 0x71003bf53c
    bool IsObjectUpdateOnThread() override;  // 0x71003bf544
    bool IsSlotUpdateOnThread() override;  // 0x71003bf54c
    bool IsApplyOnThread() override;  // 0x71003bf554
    const char* GetSoundDirectory() override;                  // 0x71003c032c
    const char* GetStreamDirectory() override;                 // 0x71003c0338
    const char* GetGroupDirectory() override;                  // 0x71003c0344
    const char* GetVibrationDirectory() override;              // 0x71003c0350
    s32 GetRendererSampleRate() override;  // 0x71003c035c
    bool IsAuxBusEnabled() override;  // 0x71003bf64c (slot 36)
    s32 GetFxChannelCount() override;  // 0x71003bf65c (slot 38)
    bool IsPlayHistoryEnabled() override;  // 0x71003c03b4 (slot 86)
    // Slots 33-61 and 64 (in brackets; IProxy's comments say what each is for).
    s32 GetVoiceCountMax() override;  // 0x71003bf63c [33]
    s32 GetPlayLimit() override;  // 0x71003bf644 [34]
    bool IsVoiceDropEnabled() override;  // 0x71003c0364 [35]
    s32 GetSubMixBusCount() override;  // 0x71003bf654 [37]
    s32 GetSubMixChannelCount() override;  // 0x71003bf664 [39]
    s32 GetEffectCountMax() override;  // 0x71003bf66c [40]
    s32 GetListenerNameCount() override;  // 0x71003c036c [42]
    bool IsStreamEnabled() override;  // 0x71003c0374 [43]
    bool IsDebugEnabled() override;  // 0x71003c037c [44]
    bool IsVirtualVoiceEnabled() override;  // 0x71003c0384 [45]
    bool IsCaptureEnabled() override;  // 0x71003c038c [46]
    // The game's output is the headphone jack [47] (Game::m_Headphone), 2 while the final mix's
    // speaker filter is on [48] (Game::m_FinalMixEnabled), the output mode [49] and its
    // channels [50] (2 and 4 while the flag at 0x7102545650 is set, else 1 and 0).
    bool IsHeadphoneOutput() override;  // 0x71003bf5b0
    s32 GetTvOutputMode() override;  // 0x71003bf55c
    s32 GetOutputMode() override;  // 0x71003bf580
    s32 GetOutputChannelCount() override;  // 0x71003bf598
    bool IsMonoOutput() override;  // 0x71003bf5a8 [51]
    s32 GetStreamCountMin() override;  // 0x71003bf884 [52]
    s32 GetStreamBufferKiloBytes() override;  // 0x71003bf88c [53]
    s32 GetWaveSoundCount() override;  // 0x71003bf894 [54]
    s32 GetOutputLineCount() override;  // 0x71003bf89c [55]
    s32 IsLimiterEnabled() override;  // 0x71003c0394 [56]
    s32 GetLimiterMode() override;  // 0x71003bf814 [57]
    bool IsPositionVolumeEnabled() override;  // 0x71003bf8a4 [58]
    f32 GetPositionVolumeRange() override;  // 0x71003bf8ac [59]
    f32 GetDefaultVolume() override;  // 0x71003c039c [61]
    void OnVoiceStart(Voice* voice) override;  // 0x71003bf9f0 [64], empty
    // FAKE: not declared by IProxy. How much a voice with option 0x11 is muffled: SND_SILHOUETTE_LPF_RATE times the
    // fade of the player's silhouette, which shows while Mario is behind the map [65] (0x71003bf9f4); whether vibration
    // is on [92] (0x71003c0240).
    virtual f32 GetVoiceOcclusion(Voice* voice);
    virtual bool IsVibrationEnabled();
    target::File* CreateFile(Manager* owner, const char* path, s32 flags) override;     // 0x71003bfea0
    target::File* CreateElfFile(Manager* owner, const char* path, s32 flags) override;  // 0x71003bff8c
    void DestroyFile(target::File* file) override;  // 0x71003c007c

    // FAKE: IProxy does not declare these slots, so they do not sit at their places in the table (in brackets).
    // Sets up the final mix's sub-mix over the audio system's renderer [41] (0x71003bf674).
    virtual void SetupSubMix();
    // Debug output, empty in this build [62, 63] (0x71003bf81c, 0x71003bf844).
    virtual void Print(const char* format, ...);
    virtual void PrintError(const char* format, ...);
    // A world position as the screen position the 3D sounds pan by, -1 to 1 [60]
    // (0x71003bf8bc); false off screen.
    virtual bool ProjectToScreen(f32* x, f32* y, f32* z);
    // The data lists of the sound data modules, by their symbols [66-85] (FindDataList).
    virtual const void* GetSlotDataList();
    virtual const void* GetSettingData();
    virtual const void* GetCategoryData();
    virtual const void* GetVoiceDataList(const void* data, const void* end, const char* category);
    virtual const void* GetSeqVoiceDataList(const void* data, const void* end, const char* category);
    virtual const void* GetFinalMixDataList();
    virtual const void* GetSurroundDataList();
    virtual const void* GetEffectDataList();
    virtual const void* GetAuxBusDataList();  // 0x71003c03a4
    virtual const void* GetFadeDataList();
    virtual const void* GetVibrationDataList();
    virtual const void* GetVibrationGroupDataList();  // 0x71003c03ac
    virtual const void* GetReplaceFlagDataList();
    virtual const void* GetEventFlagDataList();
    virtual const void* GetEventDataList();
    virtual const void* GetTriggerDataList();
    virtual const void* GetTriggerSetDataList();
    virtual const void* GetActionDataList();
    virtual const void* GetActionSetDataList();
    virtual const void* GetDefineDataList();
    // A vibration of controller `npad` from the pool of 0x80, and one given back [90, 91]
    // (0x71003c00fc, 0x71003c01c0).
    virtual TargetVibration* CreateVibration(Manager* owner, s32 npad);
    virtual void DestroyVibration(TargetVibration* vibration);

    Manager* m_Manager;  // 0x08
};
static_assert(sizeof(ProxySnd) == 0x10, "ProxySnd layout");
static_assert(offsetof(ProxySnd, m_Manager) == 0x8, "ProxySnd layout");

// The voice data module of one sound category (data/voice/data_sound_<category>.elf).
struct VoiceDataElf {
    Handle m_File;           // the TargetElfFile
    const char* m_Category = nullptr;  // the category's name (main zeroes it before the file opens)
};

// The game's 3D sound engines (class names from RTTI): the back end's NX engine (methods from
// 0x7100868990) over the toolkit engine the game derives (0x18 bytes, its constructor
// 0x710017edc0). SetupThread makes one for each of the two archives. Only what SetupThread uses
// is declared.
class Sound3DEngineGogoS : public nn::atk::Sound3DEngine {
public:
    // Inline: SetupThread calls the toolkit constructor and stores the vtable itself.
    Sound3DEngineGogoS() {}
    ~Sound3DEngineGogoS() override {}
    // The toolkit's calculation, with the distance to the listener scaled by the actor's rate
    // when GogoS::m_Flag524 is set (0x7100868a78).
    void UpdateAmbientParam(nn::atk::SoundAmbientParam* out, const nn::atk::Sound3DManager* manager,
                            const nn::atk::Sound3DParam* actor, u32 soundId,
                            u32 updateFlags) override;
};
static_assert(sizeof(Sound3DEngineGogoS) == 0x18, "Sound3DEngineGogoS layout");

class TargetSound3DEngine : public target::Sound3DEngineNX {
public:
    TargetSound3DEngine(void* owner, s32 index, s32 archive)
        : target::Sound3DEngineNX(owner, index, archive) {}
    // Destroys the toolkit engine and gives its memory back to the proxy (0x7100868990).
    ~TargetSound3DEngine() override;
};

// Makes the proxies, the library's manager and the game's sound manager, and starts the
// "sndSetup" thread (0x71003bf1e0).
void Setup();
// The thread: opens and loads the sound data modules (0x71003bea30).
void SetupThread(void* argument);

}  // namespace snd
