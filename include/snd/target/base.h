#pragma once

// snd::target::Base: the interface of the sound library's back end (class name from RTTI);
// snd::target::BaseNX implements it on the NintendoSDK's audio toolkit. The library reaches it
// through snd::g_Target. All 149 slots are declared, in slot order; their names come from what
// BaseNX's versions do. Base has no data members: BaseNX's start at 0x08.

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Manager;
class Voice;

namespace fx {
class FxBase;
class FxReverb;
class FxCpuReverb;
class FxI3dl2Reverb;
class FxCpuI3dl2Reverb;
class FxDelay;
class FxCpuDelay;
class FxCpuLimiter;
class FxLightLimiter;
class FxCpuLightLimiter;
class FxCompressor;
class FxFFT;
class FxEQ;
class FxMS;
class FxMSCtrl;
class FxMSEQ;
class FxSpectrum;
class FxVib;
class FxFinalMix;
class FxMute;
class FxNone;
class FxSurround;
class FxLFE;
class FxSimpleLimiter;
class FxWaveform;
class FxMultiBridge;
class FxSpeaker;
struct ReverbParam;
struct I3dl2ReverbParam;
struct DelayParam;
struct LimiterParam;
struct LightLimiterParam;
struct CompressorParam;
}  // namespace fx

namespace target {

class Base;
class StartInfo;
class SoundHandle;
class SoundHandleNX;
class Sound3DListener;
class Sound3DActor;
class Sound3DEngine;
class SoundVoice;

class Base {
public:
    explicit Base(Manager* owner)
        : m_Manager(owner), m_Initialized(false), m_Finalized(false), m_Switches() {}
    virtual ~Base() {}

    /**
     * Opens the audio output and sets up the memory pools (2), starts the audio threads (3),
     * stops them (4) and releases everything (5).
     */
    virtual void Initialize();
    virtual void Start();
    virtual void Stop();
    virtual void Finalize();
    /** The back end's work for one frame. */
    virtual void Update();
    /** Waits `msec` milliseconds. */
    virtual void Sleep(s32 msec);
    /**
     * Measures the time since the last frame (8); the result in milliseconds (9) and in frames
     * of 16.67 ms (10).
     */
    virtual void UpdateFrameTime();
    virtual f32 GetFrameTime() const;
    virtual f32 GetFrameCount() const;
    /**
     * The data list called `name` in the loaded data (snd::data::GetFadeData and the others ask
     * for "snd::data::s_fadeDataList", ...). For the voice lists, of the category `category`; the game
     * does not look at the archive and the add-on archive.
     */
    virtual const void* FindDataList(const char* name, const void* archive, const void* addon,
                                     const void* category);
    /**
     * Sound archives: adding one from a file (12), opening one in memory (13), removing (14), and
     * adding and removing an add-on archive `addon` of the archive `name` (15, 16).
     */
    virtual void AddArchive(const void* info, const char* path, bool content);
    virtual void OpenArchive(s32* id, const char* name);
    virtual void RemoveArchive(const char* name);
    virtual void AddAddonArchive(const char* name, const void* data, size_t size,
                                      const char* path);
    virtual void RemoveAddonArchive(const char* name, const char* addon);
    /** The id of the item called `name` (-1 if none), and with the archive that holds it. */
    virtual s32 GetItemId(const char* name);
    virtual s32 GetItemIdArchive(const char* name, s32* archive, void** data);
    /**
     * An item's file: its address once loaded (19), whether `name`'s group has it loaded (20),
     * whether it is loaded (21).
     */
    virtual void* GetFileAddress(u32 id, s32 archive);
    virtual bool IsLoadedInGroup(u32 id, s32 archive, const char* name);
    virtual bool IsLoaded(u32 id, s32 archive);
    /** The sound heap's state level (22, 23). */
    virtual s32 GetHeapLevel();
    virtual void LoadHeapLevel(s32 level);
    /** Loads an item's data into the sound heap. */
    virtual void LoadData(u32 id, s32 archive);
    /** Tells the archive that the items of a group file are loaded at `data`, and that they no longer are. */
    virtual bool AddGroupFile(const void* data, size_t size, s32 archive);
    virtual void RemoveGroupFile(const void* data, size_t size, s32 archive);
    /**
     * The effects' work memory: allocates `size` bytes (alignment 0 means 4 KiB), allocates a copy
     * of `data`, and frees.
     */
    virtual void* AllocFxBuffer(size_t size, size_t alignment);
    virtual void* AllocFxBuffer(const void* data, size_t size, size_t alignment);
    virtual void FreeFxBuffer(void* buffer);
    /**
     * Slots 30-148, in slot order (BaseNX's vtable); what each does is told at BaseNX's
     * declaration. The names are those of BaseNX's functions in data/functions.csv.
     */
    virtual void* AllocDataBuffer(size_t size, size_t alignment);
    virtual void* AllocDataBuffer(const void* data, size_t size, size_t alignment);
    virtual void FreeDataBuffer(void* buffer);
    virtual StartInfo* CreateStartInfo();
    virtual void DestroyStartInfo(StartInfo* info);
    virtual SoundHandle* CreateSoundHandle();
    virtual void DestroySoundHandle(SoundHandle* handle);
    virtual Sound3DListener* CreateSound3DListener(s32 archive, s32 index);
    virtual void DestroySound3DListener(Sound3DListener* listener);
    virtual Sound3DActor* CreateSound3DActor(s32 archive, s32 index);
    virtual void DestroySound3DActor(Sound3DActor* actor);
    virtual SoundVoice* CreateSoundVoice();
    virtual void DestroySoundVoice(SoundVoice* voice);
    virtual void SetSound3DEngine(Sound3DEngine* engine, s32 archive, s32 index);
    virtual void LockSoundThread();
    virtual void UnlockSoundThread();
    virtual f32 GetReleaseTime(const char* name);
    virtual f32 GetReleaseVolume(const char* voice, f32 x, f32 y, f32 z);
    virtual void SetSonicVelocity(f32 velocity, s32 archive, s32 index);
    virtual s32 StartSound(SoundHandleNX* handle);
    virtual s32 HoldSound(SoundHandleNX* handle);
    /** Prepares the sound with the voice's start info (the toolkit's starts at info + 8). */
    virtual s32 PrepareSound(SoundHandleNX* handle, StartInfo* info, Voice* voice);
    virtual void UpdateVoice(Voice* voice);
    virtual fx::FxReverb* CreateFxReverb(const char* name, s32 type, const fx::ReverbParam* param);
    virtual void DestroyFxReverb(fx::FxReverb* fx);
    virtual fx::FxCpuReverb* CreateFxCpuReverb(const char* name, s32 type, const fx::ReverbParam* param, s32 option);
    virtual void DestroyFxCpuReverb(fx::FxCpuReverb* fx);
    virtual fx::FxI3dl2Reverb* CreateFxI3dl2Reverb(const char* name, s32 type, const fx::I3dl2ReverbParam* param);
    virtual void DestroyFxI3dl2Reverb(fx::FxI3dl2Reverb* fx);
    virtual fx::FxCpuI3dl2Reverb* CreateFxCpuI3dl2Reverb(const char* name, s32 type, const fx::I3dl2ReverbParam* param, s32 option);
    virtual void DestroyFxCpuI3dl2Reverb(fx::FxCpuI3dl2Reverb* fx);
    virtual fx::FxDelay* CreateFxDelay(const char* name, s32 type, const fx::DelayParam* param);
    virtual void DestroyFxDelay(fx::FxDelay* fx);
    virtual fx::FxCpuDelay* CreateFxCpuDelay(const char* name, s32 type, const fx::DelayParam* param, s32 option);
    virtual void DestroyFxCpuDelay(fx::FxCpuDelay* fx);
    virtual fx::FxCpuLimiter* CreateFxCpuLimiter(const char* name, s32 type, const fx::LimiterParam* param, s32 option);
    virtual void DestroyFxCpuLimiter(fx::FxCpuLimiter* fx);
    virtual fx::FxLightLimiter* CreateFxLightLimiter(const char* name, s32 type, const fx::LightLimiterParam* param);
    virtual void DestroyFxLightLimiter(fx::FxLightLimiter* fx);
    virtual fx::FxCpuLightLimiter* CreateFxCpuLightLimiter(const char* name, s32 type, const fx::LightLimiterParam* param, s32 option);
    virtual void DestroyFxCpuLightLimiter(fx::FxCpuLightLimiter* fx);
    virtual fx::FxCompressor* CreateFxCompressor(const char* name, s32 type, const fx::CompressorParam* param);
    virtual void DestroyFxCompressor(fx::FxCompressor* fx);
    virtual fx::FxFFT* CreateFxFFT(const char* name, Handle eq, s32 type, s32 option);
    virtual fx::FxFFT* CreateFxFFT(const char* name, Handle eq, Handle eq2, s32 type, s32 option);
    virtual void DestroyFxFFT(fx::FxFFT* fx);
    virtual fx::FxEQ* CreateFxEQ(const char* name, s32 type, s32 option);
    virtual void DestroyFxEQ(fx::FxEQ* fx);
    virtual fx::FxMS* CreateFxMS(const char* name, s32 type, s32 option);
    virtual void DestroyFxMS(fx::FxMS* fx);
    virtual fx::FxMSCtrl* CreateFxMSCtrl(const char* name, Handle handle, s32 type, s32 option);
    virtual void DestroyFxMSCtrl(fx::FxMSCtrl* fx);
    virtual fx::FxMSEQ* CreateFxMSEQ(const char* name, s32 type, s32 option);
    virtual void DestroyFxMSEQ(fx::FxMSEQ* fx);
    virtual fx::FxSpectrum* CreateFxSpectrum(const char* name, s32 type, s32 option);
    virtual void DestroyFxSpectrum(fx::FxSpectrum* fx);
    virtual fx::FxVib* CreateFxVib(const char* name, s32 type, s32 option);
    virtual void DestroyFxVib(fx::FxVib* fx);
    virtual fx::FxFinalMix* CreateFxFinalMix(const char* name, s32 type, s32 option);
    virtual void DestroyFxFinalMix(fx::FxFinalMix* fx);
    virtual fx::FxMute* CreateFxMute(const char* name, s32 type, s32 option);
    virtual void DestroyFxMute(fx::FxMute* fx);
    virtual fx::FxNone* CreateFxNone(const char* name, s32 type, s32 option);
    virtual void DestroyFxNone(fx::FxNone* fx);
    virtual fx::FxSurround* CreateFxSurround(const char* name, s32 type, s32 option);
    virtual void DestroyFxSurround(fx::FxSurround* fx);
    virtual fx::FxLFE* CreateFxLFE(const char* name, s32 type, s32 option);
    virtual void DestroyFxLFE(fx::FxLFE* fx);
    virtual fx::FxSimpleLimiter* CreateFxSimpleLimiter(const char* name, s32 type, s32 option);
    virtual void DestroyFxSimpleLimiter(fx::FxSimpleLimiter* fx);
    virtual fx::FxWaveform* CreateFxWaveform(const char* name, s32 type, s32 option);
    virtual void DestroyFxWaveform(fx::FxWaveform* fx);
    virtual fx::FxMultiBridge* CreateFxMultiBridge(const char* name, s32 type, s32 option, s32 count);
    virtual void DestroyFxMultiBridge(fx::FxMultiBridge* fx);
    virtual fx::FxSpeaker* CreateFxSpeaker(const char* name, s32 type, s32 option);
    virtual void DestroyFxSpeaker(fx::FxSpeaker* fx);
    virtual void AppendEffect(s32 bus, fx::FxBase* fx, s32 subMix);
    virtual void ClearEffect(s32 bus, s32 subMix);
    virtual void RemoveEffect(s32 bus, fx::FxBase* fx, s32 subMix);
    virtual void AppendSubMixEffect(s32 bus, fx::FxBase* fx, s32 subMix);
    virtual void ClearSubMixEffect(s32 bus, s32 subMix);
    virtual void RemoveSubMixEffect(s32 bus, fx::FxBase* fx, s32 subMix);
    virtual void AppendFinalMixEffect(fx::FxBase* fx);
    virtual void ClearFinalMixEffect();
    virtual void RemoveFinalMixEffect(fx::FxBase* fx);
    virtual void SetBiquadFilterCallback(s32 type, void* filter);
    virtual void SetOutputMode(s32 mode);
    virtual s32 GetOutputMode();
    virtual void SetMasterVolume(f32 volume);
    virtual size_t GetSoundHeapFreeSize();
    virtual size_t GetSoundHeapSize();
    virtual size_t GetFxBufferFreeSize();
    virtual size_t GetFxBufferSize();
    virtual size_t GetDataBufferFreeSize();
    virtual size_t GetDataBufferSize();
    virtual s32 GetActiveVoiceCount();
    virtual s32 GetVoiceCountMax();
    virtual s32 GetReleasedMemoryPoolCount();
    virtual void SetSwitch0(bool on);
    virtual bool GetSwitch0();
    virtual bool* GetSwitch0Address();
    virtual void SetSwitch1(bool on);
    virtual bool GetSwitch1();
    virtual bool* GetSwitch1Address();
    virtual void SetSwitch2(bool on);
    virtual bool GetSwitch2();
    virtual bool* GetSwitch2Address();
    virtual void SetSwitch3(bool on);
    virtual bool GetSwitch3();
    virtual bool* GetSwitch3Address();
    virtual void SetSwitch4(bool on);
    virtual bool GetSwitch4();
    virtual bool* GetSwitch4Address();
    virtual bool IsArchiveOpen(s32 archive);
    virtual s32 IsSubArchive(const char* name);
    virtual s32 GetArchiveCount();
    virtual const char* GetArchiveName(s32 archive);
    virtual bool IsAddonArchiveOpen(s32 archive, s32 addon);
    virtual const char* GetAddonArchiveName(s32 archive, s32 addon);

    Manager* m_Manager;  // 0x08
    bool m_Initialized;  // 0x10
    // Set once the back end is shut down, or when the sound system could not be set up: the
    // accessors then return nothing.
    bool m_Finalized;  // 0x11
    bool m_Switches[5];
};
static_assert(sizeof(Base) == 0x18, "Base layout");
static_assert(offsetof(Base, m_Finalized) == 0x11, "Base layout");

}  // namespace target

// The back end the library plays through.
extern target::Base* g_Target;

namespace target {
using snd::g_Target;
}  // namespace target

}  // namespace snd
