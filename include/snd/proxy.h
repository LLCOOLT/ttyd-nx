#pragma once

// The interfaces through which the sound library reaches the game: memory (snd::IProxyMem) and
// the rest of its services (snd::IProxy). The game implements them (snd::ProxyMemSnd,
// snd::ProxySnd) and installs them with SetProxyMem and SetProxy. The class names are from RTTI.

#include <stddef.h>

#include "types.h"

namespace snd {

class Manager;
class TargetVibration;
class Voice;

namespace target {
class File;
}  // namespace target

class IProxyMem {
public:
    virtual ~IProxyMem() {}

    /** Allocates `size` bytes aligned to `alignment`. */
    virtual void* Alloc(size_t size, s32 alignment) = 0;
    virtual void Free(void* ptr) = 0;

    /**
     * The capacities of the library's pools, in slot order (slots 4-21; ProxyMemSnd's values in
     * its header): the play lists, then the pools snd::Manager's constructor sets up in member
     * order, then those of the event, trigger and action managers. The names of slots 13-17,
     * 20 and 21 follow their callers' order (NAME_PROVENANCE.md); slots 13 and 14 have no caller
     * found yet (ProxyMemSnd returns 0x40 for both).
     */
    virtual s32 GetPlayListCount() = 0;
    virtual s32 GetSlotCount() = 0;
    virtual s32 GetListenerCount() = 0;
    virtual s32 GetActorCount() = 0;
    virtual s32 GetVoiceCount() = 0;
    virtual s32 GetSeqVoiceCount() = 0;
    virtual s32 GetVibVoiceCount() = 0;
    virtual s32 GetSoundSignalCount() = 0;
    virtual s32 GetEffectSignalCount() = 0;
    virtual s32 GetFxCount() = 0;
    virtual s32 GetFxListCount() = 0;
    virtual s32 GetEventCount() = 0;
    virtual s32 GetEventFlagCount() = 0;
    virtual s32 GetScriptCount() = 0;
    virtual s32 GetTriggerCount() = 0;
    virtual s32 GetTriggerSetCount() = 0;
    virtual s32 GetActionCount() = 0;
    virtual s32 GetActionSetCount() = 0;
};

class IProxy {
public:
    virtual ~IProxy() {}

    /**
     * The sizes of the memory the back end sets up: its sound heap, its audio memory pool and the
     * data heap (ProxySnd returns 4 MiB, 8 MiB and 176 MiB).
     */
    virtual size_t GetSoundHeapSize() = 0;
    virtual size_t GetMemoryPoolSize() = 0;
    virtual size_t GetDataHeapSize() = 0;
    /** The length of one audio frame (ProxySnd: 5000 us, 5 ms); fades count time in frames. */
    virtual s32 GetFrameMicroSeconds() = 0;
    virtual f32 GetFrameMilliSeconds() = 0;
    /** Whether the back end may open an audio output of its own (ProxySnd: no). */
    virtual bool IsAudioOutEnabled() = 0;
    /** The library calls neither (ProxySnd returns 1 and 0). */
    virtual s32 UnusedFlag1() = 0;
    virtual s32 UnusedFlag2() = 0;
    /**
     * The parameters of the audio toolkit's sound system: the cores and priorities of its sound
     * and task threads, the lengths of their command queues and the task thread's file system
     * priority (ProxySnd: cores 1 and 2, priorities 0 and 0, 32 and 80 commands, priority 0).
     */
    virtual s32 GetSoundThreadCoreNumber() = 0;
    virtual s32 GetTaskThreadCoreNumber() = 0;
    virtual s32 GetSoundThreadPriority() = 0;
    virtual s32 GetTaskThreadPriority() = 0;
    virtual s32 GetSoundThreadCommandQueueCount() = 0;
    virtual s32 GetTaskThreadCommandQueueCount() = 0;
    virtual s32 GetTaskThreadFsPriority() = 0;
    /**
     * The cores and priorities of the back end's own threads: the one that loads groups and the
     * one that runs the frames (ProxySnd: the current core at priority 30, core 1 at priority 10).
     */
    virtual s32 GetLoadThreadCoreNumber() = 0;
    virtual s32 GetLoadThreadPriority() = 0;
    virtual s32 GetUpdateThreadCoreNumber() = 0;
    virtual s32 GetUpdateThreadPriority() = 0;
    /** A third pair the library never asks for (ProxySnd: core 1, priority 10). */
    virtual s32 GetUnusedThreadCoreNumber() = 0;
    virtual s32 GetUnusedThreadPriority() = 0;
    /**
     * Whether the back end starts its load thread and its update thread; without them its Update
     * does their work (ProxySnd: both).
     */
    virtual bool IsLoadThreadEnabled() = 0;
    virtual bool IsUpdateThreadEnabled() = 0;
    /**
     * What the update thread takes over from the back end's Update: the objects' Update, the
     * slots' update, and the last step that applies the frame to the sound system (ProxySnd: all).
     */
    virtual bool IsObjectUpdateOnThread() = 0;
    virtual bool IsSlotUpdateOnThread() = 0;
    virtual bool IsApplyOnThread() = 0;
    /**
     * The directories of the sound data, its streams, its groups and its vibration files
     * (ProxySnd: "contents:/sound/", an empty string, "userManagementFiles/", "vibration/").
     */
    virtual const char* GetSoundDirectory() = 0;
    virtual const char* GetStreamDirectory() = 0;
    virtual const char* GetGroupDirectory() = 0;
    virtual const char* GetVibrationDirectory() = 0;
    /** The sample rate the sound system renders at (ProxySnd: 48000). */
    virtual s32 GetRendererSampleRate() = 0;
    /**
     * Slots 33-92, in slot order (ProxySnd's vtable). The names are those of ProxySnd's functions
     * in data/functions.csv, invented from what the back end does with them and what ProxySnd
     * returns (in brackets). The most voices and the most sounds that play at once (96, 96);
     * whether a sound over the limit takes the place of a weaker one (1).
     */
    virtual s32 GetVoiceCountMax() = 0;
    virtual s32 GetPlayLimit() = 0;
    virtual bool IsVoiceDropEnabled() = 0;
    /**
     * Whether the back end mixes through its sub mixes and aux buses (36; 1), their buses (9),
     * the number of sub mixes (38; 1), their channels (6) and the most effects on them (24).
     */
    virtual bool IsAuxBusEnabled() = 0;
    virtual s32 GetSubMixBusCount() = 0;
    virtual s32 GetFxChannelCount() = 0;
    virtual s32 GetSubMixChannelCount() = 0;
    virtual s32 GetEffectCountMax() = 0;
    /** Called once the renderer is set up: sets up the sub mixes (41). */
    virtual void SetupSubMix() = 0;
    /** How many add-on archives (listener slots) each sound archive may have (0). */
    virtual s32 GetListenerNameCount() = 0;
    /** Switches the back end reads (1, 0, 1, 0). */
    virtual bool IsStreamEnabled() = 0;
    virtual bool IsDebugEnabled() = 0;
    virtual bool IsVirtualVoiceEnabled() = 0;
    virtual bool IsCaptureEnabled() = 0;
    /**
     * The state of the game's audio output (47-51): headphones, the TV mode, the mode the data's
     * per-mode volumes and decays are chosen by (1 or 2), its channel count and mono.
     */
    virtual bool IsHeadphoneOutput() = 0;
    virtual s32 GetTvOutputMode() = 0;
    virtual s32 GetOutputMode() = 0;
    virtual s32 GetOutputChannelCount() = 0;
    virtual bool IsMonoOutput() = 0;
    /**
     * The sizes of the stream set-up (52-55): the fewest streams (2), the kilobytes of a stream
     * buffer (64), the wave sound channel pool (9) and the output line count (0).
     */
    virtual s32 GetStreamCountMin() = 0;
    virtual s32 GetStreamBufferKiloBytes() = 0;
    virtual s32 GetWaveSoundCount() = 0;
    virtual s32 GetOutputLineCount() = 0;
    /** The limiter (1, 2). */
    virtual s32 IsLimiterEnabled() = 0;
    virtual s32 GetLimiterMode() = 0;
    /**
     * The volume that falls off at the edges of the screen (58-60): whether it applies, the width
     * of the band it falls over, and the screen position of a world position (false if none).
     */
    virtual bool IsPositionVolumeEnabled() = 0;
    virtual f32 GetPositionVolumeRange() = 0;
    virtual bool ProjectToScreen(f32* x, f32* y, f32* z) = 0;
    /** The default volume (1). */
    virtual f32 GetDefaultVolume() = 0;
    /** Prints a message (62) and an error (63) of the library. */
    virtual void Print(const char* format, ...) = 0;
    virtual void PrintError(const char* format, ...) = 0;
    /**
     * Told when a voice starts playing (64), and the occlusion of a voice (65).
     * Unknown: ProxySnd's GetVoiceOcclusion also reads a float argument that no caller is seen to pass.
     */
    virtual void OnVoiceStart(Voice* voice) = 0;
    virtual f32 GetVoiceOcclusion(Voice* voice) = 0;
    /**
     * Slots 66-85: the game's sound data tables, one per name the back end's FindDataList knows
     * ("snd::data::s_slotDataList", ...). The voice lists take FindDataList's arguments.
     */
    virtual const void* GetSlotDataList() = 0;
    virtual const void* GetSettingData() = 0;
    virtual const void* GetCategoryData() = 0;
    virtual const void* GetVoiceDataList(const void* archive, const void* addon, const char* category) = 0;
    virtual const void* GetSeqVoiceDataList(const void* archive, const void* addon, const char* category) = 0;
    virtual const void* GetFinalMixDataList() = 0;
    virtual const void* GetSurroundDataList() = 0;
    virtual const void* GetEffectDataList() = 0;
    virtual const void* GetAuxBusDataList() = 0;
    virtual const void* GetFadeDataList() = 0;
    virtual const void* GetVibrationDataList() = 0;
    virtual const void* GetVibrationGroupDataList() = 0;
    virtual const void* GetReplaceFlagDataList() = 0;
    virtual const void* GetEventFlagDataList() = 0;
    virtual const void* GetEventDataList() = 0;
    virtual const void* GetTriggerDataList() = 0;
    virtual const void* GetTriggerSetDataList() = 0;
    virtual const void* GetActionDataList() = 0;
    virtual const void* GetActionSetDataList() = 0;
    virtual const void* GetDefineDataList() = 0;
    /** Whether the play history is kept (86). */
    virtual bool IsPlayHistoryEnabled() = 0;
    /**
     * A file of the back end for `path` (87; ProxySnd: from its pool of 32 snd::TargetFile), an
     * ELF file (88), and taking either back (89).
     */
    virtual target::File* CreateFile(Manager* owner, const char* path, s32 flags) = 0;
    virtual target::File* CreateElfFile(Manager* owner, const char* path, s32 flags) = 0;
    virtual void DestroyFile(target::File* file) = 0;
    /** The vibration of controller `npad` (90) and taking it back (91). */
    virtual TargetVibration* CreateVibration(Manager* owner, s32 npad) = 0;
    virtual void DestroyVibration(TargetVibration* vibration) = 0;
    /**
     * Slot 92 (ProxySnd: 1). The back end's update thread reads it to wait a whole frame and let
     * late frames go instead of catching up; the name is from its place after the vibrations.
     */
    virtual bool IsVibrationEnabled() = 0;
};

// The installed proxies.
extern IProxyMem* g_ProxyMem;
extern IProxy* g_Proxy;

void SetProxyMem(IProxyMem* proxy);
/** The game's snprintf; it ignores `size`. */
s32 Sprintf(char* buffer, size_t size, const char* format, ...);
void SetProxy(IProxy* proxy);

/** Allocates from the installed IProxyMem. */
inline void* Alloc(size_t size, s32 alignment) { return g_ProxyMem->Alloc(size, alignment); }

/** Frees memory that came from the installed IProxyMem. */
inline void Free(void* ptr) { g_ProxyMem->Free(ptr); }

}  // namespace snd
