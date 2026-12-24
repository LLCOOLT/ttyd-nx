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

/** What the game is at (IProxy::GetPlayMode), and where a sound that belongs to one of the two plays. */
enum PlayMode {
    PLAY_MODE_FIELD = 1,
    PLAY_MODE_BATTLE = 2,
};

/** Where the sound comes out, unless it is the headphones (IProxy::GetTvOutputMode). */
enum TvOutputMode {
    TV_OUTPUT_TELEVISION = 1,
    TV_OUTPUT_HANDHELD = 2,
};

class IProxyMem {
public:
    virtual ~IProxyMem() {}

    /** Allocates `size` bytes aligned to `alignment`. */
    virtual void* Alloc(size_t size, s32 alignment) = 0;
    /** Frees memory from Alloc. */
    virtual void Free(void* ptr) = 0;

    /** How many sounds the play list can hold. */
    virtual s32 GetPlayListCount() = 0;
    /** How many mixer slots there can be at once. */
    virtual s32 GetSlotCount() = 0;
    /** How many listeners there can be at once. */
    virtual s32 GetListenerCount() = 0;
    /** How many actors there can be at once. */
    virtual s32 GetActorCount() = 0;
    /** How many plain voices there can be at once. */
    virtual s32 GetVoiceCount() = 0;
    /** How many sequences there can be at once. */
    virtual s32 GetSeqVoiceCount() = 0;
    /** How many vibrations there can be at once. */
    virtual s32 GetVibVoiceCount() = 0;
    /** How many sound signals there can be at once. */
    virtual s32 GetSoundSignalCount() = 0;
    /** How many effect signals there can be at once. */
    virtual s32 GetEffectSignalCount() = 0;
    /** How many effects there can be at once. */
    virtual s32 GetFxCount() = 0;
    /** How many effect lists there can be at once. */
    virtual s32 GetFxListCount() = 0;
    /** How many sound events there can be at once. */
    virtual s32 GetEventCount() = 0;
    /** How many event flags there can be at once. */
    virtual s32 GetEventFlagCount() = 0;
    /** How many sound scripts there can be at once. */
    virtual s32 GetScriptCount() = 0;
    /** How many sound triggers there can be at once. */
    virtual s32 GetTriggerCount() = 0;
    /** How many sets of sound triggers there can be at once. */
    virtual s32 GetTriggerSetCount() = 0;
    /** How many sound actions there can be at once. */
    virtual s32 GetActionCount() = 0;
    /** How many sets of sound actions there can be at once. */
    virtual s32 GetActionSetCount() = 0;
};

class IProxy {
public:
    virtual ~IProxy() {}

    /** The size of the heap the sound groups are loaded into. */
    virtual size_t GetSoundHeapSize() = 0;
    /** The size of the memory for the effects' buffers. */
    virtual size_t GetMemoryPoolSize() = 0;
    /** The size of the memory for the wave data. */
    virtual size_t GetDataHeapSize() = 0;
    /** The length of an audio frame in microseconds. */
    virtual s32 GetFrameMicroSeconds() = 0;
    /** The length of an audio frame in milliseconds. */
    virtual f32 GetFrameMilliSeconds() = 0;
    /** Whether the library feeds the audio output itself. */
    virtual bool IsAudioOutEnabled() = 0;
    /** The library never asks for this. */
    virtual s32 UnusedFlag1() = 0;
    /** The library never asks for this. */
    virtual s32 UnusedFlag2() = 0;
    /** The processor core of the toolkit's sound thread. */
    virtual s32 GetSoundThreadCoreNumber() = 0;
    /** The processor core of the toolkit's task thread, which reads files. */
    virtual s32 GetTaskThreadCoreNumber() = 0;
    /** The priority of the toolkit's sound thread. */
    virtual s32 GetSoundThreadPriority() = 0;
    /** The priority of the toolkit's task thread. */
    virtual s32 GetTaskThreadPriority() = 0;
    /** How many commands can wait for the toolkit's sound thread. */
    virtual s32 GetSoundThreadCommandQueueCount() = 0;
    /** How many commands can wait for the toolkit's task thread. */
    virtual s32 GetTaskThreadCommandQueueCount() = 0;
    /** The priority of the task thread's file accesses. */
    virtual s32 GetTaskThreadFsPriority() = 0;
    /** The processor core of the thread that loads the sound groups. */
    virtual s32 GetLoadThreadCoreNumber() = 0;
    /** The priority of the thread that loads the sound groups. */
    virtual s32 GetLoadThreadPriority() = 0;
    /** The processor core of the thread that runs the library's frames. */
    virtual s32 GetUpdateThreadCoreNumber() = 0;
    /** The priority of the thread that runs the library's frames. */
    virtual s32 GetUpdateThreadPriority() = 0;
    /** The library never asks for this. */
    virtual s32 GetUnusedThreadCoreNumber() = 0;
    /** The library never asks for this. */
    virtual s32 GetUnusedThreadPriority() = 0;
    /** Whether a thread of its own loads the sound groups. */
    virtual bool IsLoadThreadEnabled() = 0;
    /** Whether a thread of its own runs the library's frames. */
    virtual bool IsUpdateThreadEnabled() = 0;
    /** Whether that thread also updates the library's objects. */
    virtual bool IsObjectUpdateOnThread() = 0;
    /** Whether that thread also updates the mixer slots. */
    virtual bool IsSlotUpdateOnThread() = 0;
    /** Whether that thread also hands the values to the toolkit. */
    virtual bool IsApplyOnThread() = 0;
    /** The directory of the sound data. */
    virtual const char* GetSoundDirectory() = 0;
    /** The directory of the streams, inside that of the sound data. */
    virtual const char* GetStreamDirectory() = 0;
    /** The directory of the sound groups, inside that of the sound data. */
    virtual const char* GetGroupDirectory() = 0;
    /** The directory of the vibrations, inside that of the sound data. */
    virtual const char* GetVibrationDirectory() = 0;
    /** The sample rate the sound is mixed at. */
    virtual s32 GetRendererSampleRate() = 0;
    /** The most voices the renderer mixes at once. */
    virtual s32 GetVoiceCountMax() = 0;
    /** The most sounds that play at once. */
    virtual s32 GetPlayLimit() = 0;
    /** Whether a sound above that limit takes the place of a weaker one. */
    virtual bool IsVoiceDropEnabled() = 0;
    /** Whether the sound goes through sub mixes with effect buses. */
    virtual bool IsAuxBusEnabled() = 0;
    /** The number of buses of a sub mix. */
    virtual s32 GetSubMixBusCount() = 0;
    /** The number of sub mixes. */
    virtual s32 GetSubMixCount() = 0;
    /** The number of channels of a sub mix. */
    virtual s32 GetSubMixChannelCount() = 0;
    /** The most effects on the buses. */
    virtual s32 GetEffectCountMax() = 0;
    /** Called when the renderer is set up: sets up the sub mix that everything goes through. */
    virtual void SetupSubMix() = 0;
    /** How many archives can be added to each sound archive. */
    virtual s32 GetAddonArchiveCount() = 0;
    /** Whether the renderer sends the mixed sound to the audio device. */
    virtual bool IsRendererOutputEnabled() = 0;
    /** Whether the mixed sound also goes into a ring buffer, from which it can be recorded. */
    virtual bool IsCircularBufferEnabled() = 0;
    /** The library never asks for this. */
    virtual bool UnusedFlag3() = 0;
    /** Whether the toolkit's capture of the final output is on. */
    virtual bool IsCaptureEnabled() = 0;
    /** Whether headphones are plugged in. */
    virtual bool IsHeadphoneOutput() = 0;
    /** Television or handheld mode: which of the volumes in the sound data counts. */
    virtual s32 GetTvOutputMode() = 0;
    /**
     * PLAY_MODE_FIELD, or PLAY_MODE_BATTLE for the length of a battle: which of the two sets of volumes and
     * ranges in the sound data counts, and which sounds of an animation play.
     */
    virtual s32 GetPlayMode() = 0;
    /** The flags that every new voice and actor starts out with: VOICE_FLAG_BATTLE during a battle. */
    virtual s32 GetDefaultVoiceFlags() = 0;
    /** Whether all sounds play in the field and in battles alike. */
    virtual bool IsPlayModeIgnored() = 0;
    /** The fewest streams that can play at once. */
    virtual s32 GetStreamCountMin() = 0;
    /** The size of a stream's buffer in kilobytes. */
    virtual s32 GetStreamBufferKiloBytes() = 0;
    /** The number of channels for single wave sounds. */
    virtual s32 GetOpusDecoderCount() = 0;
    /** The number of streams the hardware can decode at once. */
    virtual s32 GetHardwareOpusDecoderCount() = 0;
    /**
     * Whether the volume for headphones comes on top of that for the television or the console's speaker,
     * instead of replacing it.
     */
    virtual s32 IsHeadphoneVolumeCombined() = 0;
    /** The output mode the back end sets at the start: 2, surround. */
    virtual s32 GetInitialOutputMode() = 0;
    /** Whether voices get quieter when their place is off the screen. */
    virtual bool IsPositionVolumeEnabled() = 0;
    /** How far off the screen they reach their lowest volume, as a share of half the screen. */
    virtual f32 GetPositionVolumeRange() = 0;
    /**
     * Turns a place in the world into the place on the screen it is seen at, -1 to 1. False if it is off the
     * screen.
     */
    virtual bool ProjectToScreen(f32* x, f32* y, f32* z) = 0;
    /** The speed of the game, for the pitch of the music, the fanfares and the sound effects. */
    virtual f32 GetPlaySpeed() = 0;
    /** Prints a message of the library. */
    virtual void Print(const char* format, ...) = 0;
    /** Prints an error of the library. */
    virtual void PrintError(const char* format, ...) = 0;
    /** Called when a voice starts to play. */
    virtual void OnVoiceStart(Voice* voice) = 0;
    /**
     * How much a voice is muffled while Mario is behind something: the share of the data's low-pass that his
     * silhouette has faded in to.
     */
    virtual f32 GetVoiceOcclusion(Voice* voice) = 0;
    /** The list of the mixer slots' data in the sound data. */
    virtual const void* GetSlotDataList() = 0;
    /** The general settings in the sound data. */
    virtual const void* GetSettingData() = 0;
    /** The list of the names of the voice categories in the sound data. */
    virtual const void* GetCategoryData() = 0;
    /**
     * The list of the voices of a category in the sound data, of an archive and, if `addon` is not null, of an
     * archive added to it.
     */
    virtual const void* GetVoiceDataList(const void* archive, const void* addon, const char* category) = 0;
    /** The same for the sequences of voices. */
    virtual const void* GetSeqVoiceDataList(const void* archive, const void* addon, const char* category) = 0;
    /** The list of the settings for the final mix in the sound data. */
    virtual const void* GetFinalMixDataList() = 0;
    /** The list of the distance settings in the sound data. */
    virtual const void* GetSurroundDataList() = 0;
    /** The list of the effect sets in the sound data. */
    virtual const void* GetEffectDataList() = 0;
    /** The list of the sets for the effect buses in the sound data. */
    virtual const void* GetAuxBusDataList() = 0;
    /** The list of the fades in the sound data. */
    virtual const void* GetFadeDataList() = 0;
    /** The list of the vibrations in the sound data. */
    virtual const void* GetVibrationDataList() = 0;
    /** The list of the vibration groups in the sound data. */
    virtual const void* GetVibrationGroupDataList() = 0;
    /** The list of the sounds replaced under a badge or the moon in the sound data. */
    virtual const void* GetReplaceFlagDataList() = 0;
    /** The list of the event flags in the sound data. */
    virtual const void* GetEventFlagDataList() = 0;
    /** The list of the sound events in the sound data. */
    virtual const void* GetEventDataList() = 0;
    /** The list of the sound triggers in the sound data. */
    virtual const void* GetTriggerDataList() = 0;
    /** The list of the sets of sound triggers in the sound data. */
    virtual const void* GetTriggerSetDataList() = 0;
    /** The list of the sound actions in the sound data. */
    virtual const void* GetActionDataList() = 0;
    /** The list of the sets of sound actions in the sound data. */
    virtual const void* GetActionSetDataList() = 0;
    /** The list of the constants in the sound data. */
    virtual const void* GetDefineDataList() = 0;
    /** Whether the library remembers the sounds it played last. */
    virtual bool IsPlayHistoryEnabled() = 0;
    /** Makes an object for the file `path`. */
    virtual target::File* CreateFile(Manager* owner, const char* path, s32 flags) = 0;
    /** Makes an object for the module file `path`. */
    virtual target::File* CreateElfFile(Manager* owner, const char* path, s32 flags) = 0;
    /** Takes a file or module file back. */
    virtual void DestroyFile(target::File* file) = 0;
    /** Makes the vibration of controller `npad`. */
    virtual TargetVibration* CreateVibration(Manager* owner, s32 npad) = 0;
    /** Takes a vibration back. */
    virtual void DestroyVibration(TargetVibration* vibration) = 0;
    /**
     * Whether the thread that runs the library's frames waits a whole frame after each one and lets late frames
     * go, instead of catching up.
     */
    virtual bool IsLateFrameSkipped() = 0;
};

// The installed proxies.
extern IProxyMem* g_ProxyMem;
extern IProxy* g_Proxy;

void SetProxyMem(IProxyMem* proxy);
/** The game's snprintf; it ignores `size`. */
s32 Sprintf(char* buffer, size_t size, const char* format, ...);
void SetProxy(IProxy* proxy);

/** Allocates from the installed IProxyMem. */
inline void* Alloc(size_t size, s32 alignment) {
    return g_ProxyMem->Alloc(size, alignment);
}

/** Frees memory that came from the installed IProxyMem. */
inline void Free(void* ptr) {
    g_ProxyMem->Free(ptr);
}

}  // namespace snd
