#pragma once

// The parts of the NintendoSDK's audio toolkit (linked into the game) that the sound library's back end
// (snd::target::BaseNX) holds and calls: the sound archives, their player and data manager, the sound
// heap, the 3D managers, the sub mixes and the sound system's effect lists. Only what the back end uses
// is declared; the sizes are the ones BaseNX's layout gives. For the names see docs/NAME_PROVENANCE.md.

#include <stddef.h>
#include <stdint.h>

#include "nn/atk/atk_EffectBase.h"
#include "nn/atk/atk_SoundHandle.h"
#include "nn/audio/audio_Compressor.h"
#include "nn/os/os_Mutex.h"
#include "nn/util/util_IntrusiveList.h"

namespace nn {
namespace atk {

namespace detail {
/**
 * What a sound archive asks for its items' parameters (RTTI: the base of the back end's hook, whose
 * slots it has).
 */
class SoundArchiveParametersHook {
public:
    virtual ~SoundArchiveParametersHook() {}
    virtual bool IsTargetItem(const char* label) = 0;
    virtual const char* GetItemLabel(uint32_t id) = 0;
    virtual uint32_t GetItemId(const char* label) = 0;
    virtual int32_t GetSoundType(const char* label) = 0;
    virtual uint8_t GetVolume(const char* label) = 0;
    virtual uint8_t GetPlayerPriority(const char* label) = 0;
    virtual uint8_t GetChannelPriority(const char* label) = 0;
    virtual uint8_t GetActorPlayerId(const char* label) = 0;
    virtual uint32_t GetPlayerId(const char* label) = 0;
    virtual uint32_t GetUserParam(const char* label) = 0;
    virtual void SetUserParam(const char* label, uint32_t param) = 0;
    virtual int32_t GetPanMode(const char* label) = 0;
    virtual bool ReadSound3DInfo(const char* label, void* info) = 0;
    virtual int32_t GetPanCurve(const char* label) = 0;
    virtual bool GetFrontBypass(const char* label) = 0;
    virtual uint8_t GetRemoteFilter(const char* label) = 0;
    virtual int32_t GetDecodeMode(const char* label) = 0;
    virtual bool GetLoopFlag(const char* label) = 0;
    virtual uint32_t GetStartOffset(const char* label, uint32_t offset) = 0;

    // The toolkit asks the hook only while this is set (SoundArchive's readers check it).
    bool m_IsEnabled = true;  // 0x08
};
static_assert(sizeof(SoundArchiveParametersHook) == 0x10, "SoundArchiveParametersHook layout");
static_assert(offsetof(SoundArchiveParametersHook, m_IsEnabled) == 0x8, "SoundArchiveParametersHook layout");
}  // namespace detail
// SoundHandle is in nn/atk/atk_SoundHandle.h.

class SoundArchive {
public:
    typedef uint32_t ItemId;
    static const ItemId InvalidId = 0xffffffff;

    /** What ReadFileInfo fills in: the file's address once it is loaded. */
    struct FileInfo {
        uint64_t fileSize = 0xffffffffffffffff;
        const void* address = nullptr;
    };
    /** Its 3D parameters (0xc bytes), and the release part of its sound info. */
    struct Sound3DInfo {
        uint32_t flags;
        float decayRatio;
        uint8_t decayCurve;
        uint8_t dopplerFactor;
        uint8_t pad_0a[2];
    };
    struct SoundInfo {
        uint8_t pad_00[0x20];
    };
    /**
     * The envelope release of a sound: `release` is the factor per frame and `isExponential` its
     * curve (1: multiplied, else subtracted).
     */
    struct ReleaseInfo {
        uint32_t pad_00;
        float release;
        uint8_t isExponential;
        uint8_t pad_09[7];
    };

    /**
     * The id of the item `label`; the file of an item and that file's info; the state of an item's
     * group (2: loaded); the item's sound info and release.
     */
    ItemId GetItemId(const char* label) const;
    uint32_t GetItemFileId(ItemId id) const;
    bool detail_ReadFileInfo(uint32_t fileId, FileInfo* info) const;
    int32_t GetGroupState(ItemId id) const;
    bool ReadSoundInfo(SoundInfo* info, ItemId id) const;
    bool ReadReleaseInfo(ReleaseInfo* info, ItemId id) const;
    /**
     * The label of an item; a user parameter of a sound; a stream sound's parameters, from the
     * archive or its parameters hook (the back end's StartInfoNX::Params).
     */
    const char* GetItemLabel(ItemId id) const;
    bool ReadSoundUserParam(uint32_t* value, ItemId id, int index) const;
    struct StreamSoundInfo;
    bool ReadStreamSoundInfo(StreamSoundInfo* info, ItemId id) const;

    /** The slots of its vtable; only the ones the add-on archive overrides are named. */
    virtual ~SoundArchive();
    virtual void Slot2();
    virtual void Slot3();
    virtual void FileAccessBegin();
    virtual void FileAccessEnd();
    virtual bool IsAvailable() const;
    virtual void Slot7();
    virtual void Slot8();

    void* pad_08;
    detail::SoundArchiveParametersHook* m_ParametersHook;  // 0x10
};
static_assert(sizeof(SoundArchive::Sound3DInfo) == 0xc, "SoundArchive::Sound3DInfo layout");

namespace detail {
struct SoundArchiveFile {
    struct FileHeader {
        uint32_t GetHeaderSize() const;
        uint32_t GetStringBlockSize() const;
        uint8_t pad_00[8];
    };
};
}  // namespace detail

/**
 * A sound archive read from a file. Open takes a path; LoadHeader and LoadLabelStringData read those
 * parts into buffers of the sizes the reader gives; Close.
 */
class FsSoundArchive : public SoundArchive {
public:
    /** Its constructor. */
    FsSoundArchive();
    /** Out of line in the library. */
    ~FsSoundArchive() override;
    bool Open(const char* path);
    void Close();
    bool LoadHeader(void* buffer, size_t size);
    bool LoadLabelStringData(void* buffer, size_t size);
    /** The sizes the file header gives, inline in AddArchive. */
    uint32_t GetHeaderSize() const { return m_FileHeader.GetHeaderSize(); }
    uint32_t GetLabelStringDataSize() const { return m_FileHeader.GetStringBlockSize(); }

    uint8_t pad_18[0x2a0 - 0x18];
    detail::SoundArchiveFile::FileHeader m_FileHeader;  // 0x2a0
    uint8_t pad_2a8[0x369 - 0x2a8];
    // Whether the path is read through the user files rather than the content (AddArchive's
    // `content` cleared).
    bool m_IsUserFile;  // 0x369
    uint8_t pad_36a[0x610 - 0x36a];
};

/**
 * A sound archive in memory: Initialize opens it on the data, Finalize closes it, SetExternalFileRoot
 * names the directory of its streams.
 */
class MemorySoundArchive : public SoundArchive {
public:
    /** Its constructor. */
    MemorySoundArchive();
    /** Out of line in the library. */
    ~MemorySoundArchive() override;
    bool Initialize(const void* data);
    void Finalize();
    void SetExternalFileRoot(const char* root);

    uint8_t pad_18[0x2f0 - 0x18];
};

/** The archive of an add-on: nothing to open or read at its end. */
class AddonSoundArchive : public MemorySoundArchive {
public:
    ~AddonSoundArchive() override {}
    void FileAccessBegin() override {}
    void FileAccessEnd() override {}
    bool IsAvailable() const override { return true; }
};

static_assert(sizeof(SoundArchive) == 0x18, "SoundArchive size");
static_assert(sizeof(FsSoundArchive) == 0x610, "FsSoundArchive size");
static_assert(sizeof(MemorySoundArchive) == 0x2f0, "MemorySoundArchive size");
static_assert(sizeof(AddonSoundArchive) == 0x2f0, "AddonSoundArchive size");

/** The archive's player: its update, the memory it needs and its set-up. */
class SoundArchivePlayer : public SoundStartable {
public:
    /** Its constructor. */
    SoundArchivePlayer();
    /** Out of line in the library. */
    ~SoundArchivePlayer() override;
    int32_t detail_SetupSound(SoundHandle* handle, uint32_t id, bool hold, const char* addon,
                              const StartInfo* startInfo) override;
    struct InitializeParam {
        const SoundArchive* soundArchive = nullptr;
        const void* soundDataManager = nullptr;
        void* setupBuffer = nullptr;
        size_t setupBufferSize = 0;
        void* streamBuffer = nullptr;
        size_t streamBufferSize = 0;
        void* streamCacheBuffer = nullptr;
        size_t streamCacheBufferSize = 0;
        bool isEnableCache = true;
        void* userParamBuffer = nullptr;
        size_t userParamBufferSize = 0;
        void* addonBuffer = nullptr;
        int32_t addonSoundArchiveCount = 0;
    };

    void Update();
    /** The streams the archive plays at once, and a stream's buffer. */
    int32_t GetRequiredStreamBufferTimes(const SoundArchive* archive) const;
    size_t GetRequiredStreamBufferSize(const SoundArchive* archive);
    /** The stream cache (the archive's streams times `size`) and the user parameter buffers. */
    static size_t GetRequiredStreamCacheSize(const SoundArchive* archive, size_t size);
    static size_t GetRequiredUserParamSize(const SoundArchive* archive);
    static size_t GetRequiredWorkSize(const InitializeParam& param);
    bool Initialize(const SoundArchive* archive, void* buffer, size_t size);
    bool Initialize(const InitializeParam& param);
    void Finalize();
    /** Adds an add-on archive and its data manager under `name`. */
    void AddAddonSoundArchive(const char* name, const AddonSoundArchive* archive, const void* dataManager);
    /** Takes it off again. */
    void RemoveAddonSoundArchive(const AddonSoundArchive* archive);

    uint8_t pad_08[0x310 - 0x08];
};


namespace detail {
/** The heap a sound heap keeps its data in. */
class FrameHeap {
public:
    size_t GetFreeSize() const;
    size_t GetSize() const;

    void* m_Handle;
};
}  // namespace detail

/**
 * The sound heap's level and sizes (under its mutex). 0x50 bytes: BaseNX's audio memory pools follow it
 * at 0x7ea0. Its constructor and destructor; Create and Destroy set it up on a buffer and take it down.
 */
class SoundHeap {
public:
    SoundHeap();
    ~SoundHeap();
    bool Create(void* buffer, size_t size);
    void Destroy();
    int32_t SaveState();
    void LoadState(int32_t level);

    uint8_t pad_00[0x08];
    nn::os::MutexType m_Mutex;  // 0x08
    detail::FrameHeap m_FrameHeap;  // 0x28
    uint8_t pad_30[0x50 - 0x30];
};
static_assert(sizeof(SoundHeap) == 0x50, "SoundHeap layout");
static_assert(offsetof(SoundHeap, m_FrameHeap) == 0x28, "SoundHeap layout");

/** The loader part of a data manager: whether an item is loaded and loading it. */
class SoundArchiveLoader {
public:
    bool IsDataLoaded(SoundArchive::ItemId id, uint32_t flags) const;
    bool LoadData(SoundArchive::ItemId id, SoundHeap* heap, uint32_t flags, size_t size);

    uint8_t pad_00[0x228];
};

/** What comes before the loader in a SoundDataManager. */
class SoundDataManagerBase {
public:
    void* pad_00[3];
};

/**
 * The data manager of an archive (0x240 bytes; its loader 0x18 bytes in): the memory it needs, its
 * set-up and its end, and the items of a group file that is in memory.
 */
class SoundDataManager : public SoundDataManagerBase, public SoundArchiveLoader {
public:
    /** Its constructor. */
    SoundDataManager();
    /** Out of line in the library. */
    ~SoundDataManager();
    size_t GetRequiredMemSize(const SoundArchive* archive) const;
    bool Initialize(const SoundArchive* archive, void* buffer, size_t size);
    void Finalize();
    bool SetFileAddressInGroupFile(const void* data, size_t size);
    void ClearFileAddressInGroupFile(const void* data, size_t size);
};
static_assert(sizeof(SoundDataManager) == 0x240, "SoundDataManager layout");

class Sound3DEngine;

/** A 3D manager: the memory it needs and its set-up, its biquad filter and its engine. */
class Sound3DManager {
public:
    /** Its constructor. */
    Sound3DManager();
    size_t GetRequiredMemSize(const SoundArchive* archive);
    bool Initialize(const SoundArchive* archive, void* buffer, size_t size);
    void Finalize();
    void SetBiquadFilterType(int type);
    void SetEngine(Sound3DEngine* engine);
    typedef util::IntrusiveList<
        Sound3DListener,
        util::IntrusiveListMemberNodeTraits<Sound3DListener, &Sound3DListener::m_Link>>
        ListenerList;

    /** Links a listener into the manager's list and out of it (inlined). */
    void AddListener(Sound3DListener* listener) { m_ListenerList.push_back(*listener); }
    void RemoveListener(Sound3DListener* listener) { m_ListenerList.erase(*listener); }

    uint8_t pad_00[0x28];
    // The listeners: the ring of their m_Link nodes (Sound3DListener).
    ListenerList m_ListenerList;  // 0x28
    uint8_t pad_38[0x40 - 0x38];
    int32_t m_MaxPriorityReduction;  // 0x40
    float m_PanRange;                // 0x44
    float m_SonicVelocity;           // 0x48
    int32_t m_BiquadFilterType;      // 0x4c
    uint8_t pad_50[0x60 - 0x50];
};
static_assert(sizeof(Sound3DManager) == 0x60, "Sound3DManager layout");
static_assert(offsetof(Sound3DManager, m_BiquadFilterType) == 0x4c, "Sound3DManager layout");

/**
 * What a sub mix mixes into: another sub mix or the final mix (the back end's AudioSystem keeps
 * the final mix 0x558 bytes in).
 */
class OutputReceiver {
public:
    virtual int GetReceiverType() const = 0;
    virtual int GetChannelCount() const = 0;
    virtual int GetBusCount() const = 0;
};

/**
 * The receivers that mix (RTTI: the base of SubMix and FinalMix). Neither has a
 * virtual destructor: the back end's AudioSystem destroys its mixes inline. Effects are added to the
 * renderer mix of either kind (GetReceiverType: 0 a sub mix, 1 the final mix;
 * EffectCompressor::AddEffect).
 */
class OutputMixer : public OutputReceiver {
public:
    nn::os::Mutex m_Mutex;  // 0x08
};
static_assert(sizeof(OutputMixer) == 0x28, "OutputMixer layout");
static_assert(offsetof(OutputMixer, m_Mutex) == 0x8, "OutputMixer layout");

/** The final mix (RTTI; 0x58 bytes in the back end's AudioSystem). */
class FinalMix : public OutputMixer {
public:
    int GetReceiverType() const override;
    int GetChannelCount() const override;
    int GetBusCount() const override;

    uint8_t pad_28[0x48 - 0x28];
    nn::audio::FinalMixType m_FinalMixType;  // 0x48
};
static_assert(sizeof(FinalMix) == 0x58, "FinalMix size");

/** A sub mix: effects on one of its buses, off it and all off, true once done. */
class SubMix : public OutputMixer {
public:
    bool AppendEffect(EffectBase* effect, int bus, void* buffer, size_t size);
    bool AppendEffect(EffectAux* effect, int bus, void* buffer, size_t size);
    bool RemoveEffect(EffectBase* effect, int bus);
    bool RemoveEffect(EffectAux* effect, int bus);
    bool ClearEffect(int bus);

    /** OutputReceiver's interface: the receiver's kind, its channels and its buses (slots 0-2). */
    int GetReceiverType() const override;
    int GetChannelCount() const override;
    int GetBusCount() const override;

    /**
     * Its constructor; the memory a mix of `srcBusCount` buses of `srcChannelCount` channels into a
     * receiver needs and setting it up in it; where it mixes to; a bus's volume and the send of a
     * source bus to a destination bus; whether it can be taken down yet and taking it down.
     */
    SubMix();
    static size_t GetRequiredMemorySize(int srcBusCount, int srcChannelCount, int dstBusCount,
                                        int dstChannelCount);
    bool Initialize(int srcBusCount, int srcChannelCount, int dstBusCount, int dstChannelCount,
                    void* buffer, size_t size);
    void SetDestination(OutputReceiver* receiver);
    void SetBusVolume(int bus, float volume);
    void SetSend(int srcBus, int dstBus, float send);
    bool IsFinalizable() const;
    void Finalize();

    uint8_t pad_28[0x58 - 0x28];
    nn::audio::SubMixType m_SubMixType;  // 0x58
    uint8_t pad_60[0xb8 - 0x60];
    // Two locks (what each guards is not mapped; the AudioSystem destructor finalises 0xd8 first).
    nn::os::Mutex m_Mutex_b8;  // 0xb8
    nn::os::Mutex m_Mutex_d8;  // 0xd8
    uint8_t pad_f8[0x100 - 0xf8];
};
static_assert(sizeof(SubMix) == 0x100, "SubMix size");


/**
 * A frame's profile of the sound system (0xfa8 bytes), and the reader that keeps the last 32
 * (0x1f518 bytes).
 */
struct SoundProfile {
    // The 0x70 bytes at 0x08 and the 0xc10 at 0x98 start cleared; the rest is left as it is.
    uint8_t pad_00[0x08];
    struct TimeRange {
        uint64_t begin = 0;
        uint64_t end = 0;
    };
    TimeRange m_Time0;
    TimeRange m_Time1;
    TimeRange m_Time2;
    TimeRange m_Time3;
    TimeRange m_Time4;
    TimeRange m_Time5;
    TimeRange m_Time6;
    uint8_t pad_78[0x98 - 0x78];
    uint64_t m_SampleHead = 0;
    uint8_t m_Samples[0xc08] = {};
    uint8_t pad_ca8[0xfa8 - 0xca8];
};
static_assert(sizeof(SoundProfile) == 0xfa8, "SoundProfile layout");

class ProfileReader {
public:
    ProfileReader();

    void* m_Link[2];
    SoundProfile m_Profiles[32];
    int32_t m_RecordIndex;
    int32_t m_ReadIndex;
};

/** The sound system's own aux buses and final mix. */
class SoundSystem {
public:
    static bool AppendEffect(int bus, EffectBase* effect, void* buffer, size_t size);
    static bool AppendEffect(int bus, EffectAux* effect, void* buffer, size_t size);
    static void RemoveEffect(int bus, EffectBase* effect);
    static void RemoveEffect(int bus, EffectAux* effect);
    static void ClearEffect(int bus);
    static bool IsClearEffectFinished(int bus);
    static bool AppendEffectToFinalMix(EffectAux* effect, void* buffer, size_t size);
    static void RemoveEffectFromFinalMix(EffectAux* effect);
    static void ClearEffectFromFinalMix();
    static bool IsClearEffectFromFinalMixFinished();

    /**
     * The set-up of the sound system. The names follow the
     * SDK's SoundSystemParam where the back end's use makes them plain; the flags at 0x68 and
     * 0x81 are invented (always set, and set with the sub mixes).
     */
    struct SoundSystemParam {
        SoundSystemParam();

        int32_t soundThreadPriority;           // 0x00
        uint8_t pad_04[0x18 - 0x04];
        int32_t soundThreadCommandQueueCount;  // 0x18
        int32_t taskThreadPriority;            // 0x1c
        uint8_t pad_20[0x30 - 0x20];
        int32_t taskThreadCommandQueueCount;   // 0x30
        int32_t taskThreadFsPriority;          // 0x34
        uint8_t pad_38[0x40 - 0x38];
        int32_t rendererSampleRate;            // 0x40
        uint8_t pad_44[0x48 - 0x44];
        int32_t voiceCountMax;                 // 0x48
        bool enableProfiler;                   // 0x4c
        uint8_t pad_4d[0x4f - 0x4d];
        bool enableCircularBufferSink;         // 0x4f
        uint8_t pad_50[0x54 - 0x50];
        int32_t soundThreadCoreNumber;         // 0x54
        int32_t taskThreadCoreNumber;          // 0x58
        uint8_t pad_5c[0x65 - 0x5c];
        bool enableRendererOutput;             // 0x65
        bool enableVoiceDrop;                  // 0x66
        uint8_t pad_67;
        bool enableSoundThread;                // 0x68
        uint8_t pad_69[0x6b - 0x69];
        bool enableUserRendering;              // 0x6b
        bool enableSubMix;                     // 0x6c
        uint8_t pad_6d[0x70 - 0x6d];
        int32_t subMixCount;                   // 0x70
        int32_t effectCountMax;                // 0x74
        uint8_t pad_78[0x7c - 0x78];
        int32_t subMixChannelCount;            // 0x7c
        uint8_t pad_80;
        bool enableSubMixOutput;               // 0x81
        uint8_t pad_82[0x88 - 0x82];
    };
    /** The work memory of Initialize, as one buffer and its size. */
    struct InitializeBufferSet {
        void* workMem;
        size_t workMemSize;
        void* memoryPoolMem;
        size_t memoryPoolMemSize;
        void* circularBufferSinkMem;
        size_t circularBufferSinkMemSize;
    };
    // The memory Initialize needs, the set-up and its end, the callback of every sound frame, one
    // rendering when the application renders, the callback of a wave file a player heap could not
    // load, and the circular buffer sink: reading it, its size, and stopping it before the end.
    typedef void (*SoundFrameUserCallback)(uintptr_t arg);
    typedef void (*PlayerHeapLoadFailedCallback)(int32_t error, uint32_t* id);
    static size_t GetRequiredMemSize(const SoundSystemParam& param);
    static bool Initialize(const SoundSystemParam& param, const InitializeBufferSet& buffers);
    static void Finalize();
    static void SetSoundFrameUserCallback(SoundFrameUserCallback callback, uintptr_t arg);
    static void ExecuteRendering();
    static void SetPlayerHeapLoadFailedCallback(PlayerHeapLoadFailedCallback callback);
    static size_t ReadCircularBufferSink(void* buffer, size_t size);
    static size_t GetCircularBufferSinkBufferSize();
    static void StopCircularBufferSink();
};
static_assert(sizeof(SoundSystem::SoundSystemParam) == 0x88, "SoundSystem::SoundSystemParam layout");
static_assert(offsetof(SoundSystem::SoundSystemParam, voiceCountMax) == 0x48, "SoundSystem::SoundSystemParam layout");
static_assert(offsetof(SoundSystem::SoundSystemParam, enableSoundThread) == 0x68,
              "SoundSystem::SoundSystemParam layout");
static_assert(offsetof(SoundSystem::SoundSystemParam, enableSubMixOutput) == 0x81,
              "SoundSystem::SoundSystemParam layout");

namespace detail {
namespace driver {

// The toolkit's sound thread (SoundThread) is in nn/atk/atk_SoundHandle.h.

// The most voices the toolkit plays at once (96).
extern const int32_t VoiceCountMax;

/** The toolkit's voices: how many are in use. */
class VoiceManager {
public:
    static VoiceManager* GetInstance();
    int32_t GetActiveCount() const;
};

}  // namespace driver
}  // namespace detail

}  // namespace atk
}  // namespace nn
