#pragma once

// nn::atk::SoundHandle and the sound objects behind it, from the NintendoSDK's audio toolkit (linked
// into the game), as far as the sound library's back end (snd::target) uses them. The back end calls
// into them under the sound thread's lock (SoundThreadLock). The names follow the SDK's API; the
// functions are library code (quality L) and the addresses are those the back end calls.

#include <stddef.h>
#include <stdint.h>

#include "nn/os/os_Mutex.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_VectorApi.h"

namespace nn {
namespace atk {

/** The volumes of one source channel to the six speakers (OutputMixParameter). */
struct MixParameter {
    float fL = 0.0f;
    float fR = 0.0f;
    float rL = 0.0f;
    float rR = 0.0f;
    float fC = 0.0f;
    float lfe = 0.0f;
};

/** The volumes of a sound's channels to one bus of a sub mix. */
class OutputBusMixVolume {
public:
    OutputBusMixVolume();
    void SetChannelCount(int count);
    void SetChannelVolume(int channel, float volume);

    uint8_t pad_00[0x64];
};

/**
 * One output's part of the computed parameters: its volume and the mix of two wave channels to the
 * six speakers, which starts at 1 (unlike MixParameter, which starts at 0).
 */
struct OutputCalculationValues {
    struct Mix {
        Mix() { fL = fR = rL = rR = fC = lfe = 1.0f; }

        float fL;
        float fR;
        float rL;
        float rR;
        float fC;
        float lfe;
    };

    float volume;
    int mixMode;
    Mix mix[2];
};

/**
 * What the toolkit computed for a sound from its parameters (SoundHandle::
 * CalculateSoundParamCalculationValues). Its constructor sets the two mixes to 1; only the two volumes
 * the back end reads are named.
 */
struct SoundParamCalculationValues {
    uint8_t pad_00[0x9c];
    OutputCalculationValues output9c;
    uint8_t pad_d4[0xf4 - 0xd4];
    float volume;  // 0xf4
    uint8_t pad_f8[0x10c - 0xf8];
    OutputCalculationValues output;  // 0x10c
    uint8_t pad_144[0x170 - 0x144];
};
static_assert(offsetof(SoundParamCalculationValues, output) == 0x10c, "SoundParamCalculationValues layout");

namespace detail {

class BasicSound {
public:
    void StartPrepared();
    void Stop(int fadeFrames);
    void Mute(bool mute, int fadeFrames);
    void Pause(bool pause, int fadeFrames);
    virtual ~BasicSound();
    virtual void vfunc2();
    virtual void vfunc3();
    virtual void vfunc4();
    virtual bool IsPrepared() const;
    /** The sound's id (the u32 0x110 bytes in; inlined in main). */
    uint32_t GetId() const {
        return *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(this) + 0x110);
    }

    /**
     * The parameters the back end sets each frame. Names after the SDK's BasicSound API, guessed
     * from the arguments.
     */
    void SetVolume(float volume, int fadeFrames);
    void SetPitch(float pitch);
    void SetLpfFreq(float lpfFreq);
    void SetBiquadFilter(int type, float value);
    void SetMixMode(int mode);  // 1: mix parameters
    void SetPan(float pan);
    void SetSurroundPan(float pan);
    void SetMainSend(float send);
    void SetFxSend(int bus, float send);
    void SetSend(int bus, float send);
    void SetOutputBusMixVolume(int device, int channel, int bus, OutputBusMixVolume volume);
    void SetOutputMixParameter(int device, int channel, MixParameter param);
    void SetOutputBusMixVolumeEnabled(int device, int bus, bool enabled);
};

class StreamSound;
class WaveSound;

namespace driver {

/**
 * The toolkit's sound thread; its lock is the mutex 0x348 bytes in, which
 * the back end takes around every call.
 */
class SoundThread {
public:
    static SoundThread* GetInstance();

    uint8_t pad_00[0x348];
    os::MutexType m_Mutex;
};

}  // namespace driver

/** Borrowed references to a handle's sound of one kind; null when it is not of that kind. */
class StreamSoundRef {
public:
    explicit StreamSoundRef(void* handle);
    ~StreamSoundRef();
    StreamSound* m_Sound;
};
class WaveSoundRef {
public:
    explicit WaveSoundRef(void* handle);
    ~WaveSoundRef();
    WaveSound* m_Sound;
};
class SequenceSoundRef {
public:
    explicit SequenceSoundRef(void* handle);
    ~SequenceSoundRef();
    class SequenceSound* m_Sound;
};

}  // namespace detail

/**
 * Holds the sound thread's lock while it lives. Not an SDK class: the back end's own helper,
 * written where it locks around a call.
 */
class SoundThreadLock {
public:
    SoundThreadLock() { os::LockMutex(&detail::driver::SoundThread::GetInstance()->m_Mutex); }
    ~SoundThreadLock() { os::UnlockMutex(&detail::driver::SoundThread::GetInstance()->m_Mutex); }
};

/** The loop information a sound reports, and its sample rate. */
struct SoundInfo {
    bool isLoop;
    int32_t sampleRate;
    int64_t loopStart;
    int64_t loopEnd;
    uint8_t pad_18[0x18];
};

// The toolkit's sounds of each kind (detail classes, as the references above name them).
namespace detail {

class StreamSound {
public:
    void SetTrackVolume(float volume, uint32_t trackBitFlag, int fadeFrames);
    bool ReadSoundInfo(SoundInfo* info) const;
    int64_t GetPlaySamplePosition(bool original) const;
};

class SequenceSound {
public:
    void SetChannelPriority(int priority);
};

class WaveSound {
public:
    bool ReadSoundInfo(SoundInfo* info) const;
    int64_t GetPlaySamplePosition(bool original) const;
    void SetChannelPriority(int priority);
};

}  // namespace detail

/** The kinds of sound an archive holds (SoundArchive::GetSoundType). */
enum SoundType {
    SoundType_Invalid,
    SoundType_Sequence,
    SoundType_Stream,
    SoundType_Wave,
};

/** A handle to a playing sound: the sound it points at, or null. */
class SoundHandle {
public:
    SoundHandle() : m_pSound(nullptr) {}

    void DetachSound();
    bool IsAttachedSound() const { return m_pSound != nullptr; }
    /** The id of the sound, or 0xffffffff without one (inlined). */
    uint32_t GetId() const { return IsAttachedSound() ? m_pSound->GetId() : 0xffffffff; }
    void CalculateSoundParamCalculationValues(SoundParamCalculationValues* values) const;

    /** The SDK's inline setters: each reaches the sound only while one is attached. */
    void SetVolume(float volume, int fadeFrames = 0) {
        if (IsAttachedSound()) {
            m_pSound->SetVolume(volume, fadeFrames);
        }
    }
    void SetPitch(float pitch) {
        if (IsAttachedSound()) {
            m_pSound->SetPitch(pitch);
        }
    }
    void SetLpfFreq(float lpfFreq) {
        if (IsAttachedSound()) {
            m_pSound->SetLpfFreq(lpfFreq);
        }
    }
    void SetBiquadFilter(int type, float value) {
        if (IsAttachedSound()) {
            m_pSound->SetBiquadFilter(type, value);
        }
    }
    void SetMixMode(int mode) {
        if (IsAttachedSound()) {
            m_pSound->SetMixMode(mode);
        }
    }
    void SetPan(float pan) {
        if (IsAttachedSound()) {
            m_pSound->SetPan(pan);
        }
    }
    void SetSurroundPan(float pan) {
        if (IsAttachedSound()) {
            m_pSound->SetSurroundPan(pan);
        }
    }
    void SetMainSend(float send) {
        if (IsAttachedSound()) {
            m_pSound->SetMainSend(send);
        }
    }
    void SetFxSend(int bus, float send) {
        if (IsAttachedSound()) {
            m_pSound->SetFxSend(bus, send);
        }
    }
    void SetSend(int bus, float send) {
        if (IsAttachedSound()) {
            m_pSound->SetSend(bus, send);
        }
    }
    void SetOutputBusMixVolume(int device, int bus, const OutputBusMixVolume& volume) {
        if (IsAttachedSound()) {
            for (int channel = 0; channel < 2; channel++) {
                m_pSound->SetOutputBusMixVolume(device, channel, bus, volume);
            }
        }
    }
    void SetOutputMixParameter(int device, const MixParameter& param) {
        if (IsAttachedSound()) {
            for (int channel = 0; channel < 2; channel++) {
                m_pSound->SetOutputMixParameter(device, channel, param);
            }
        }
    }
    void SetOutputBusMixVolumeEnabled(int device, int bus, bool enabled) {
        if (IsAttachedSound()) {
            m_pSound->SetOutputBusMixVolumeEnabled(device, bus, enabled);
        }
    }

    detail::BasicSound* m_pSound;
};

class Sound3DListener {
public:
    Sound3DListener();
    void SetMatrix(const float matrix[4][4]);
    void SetInteriorSize(float size);
    void SetMaxVolumeDistance(float distance);
    void SetUnitDistance(float distance);
    void SetMaxBiquadFilterValue(float value);

    uint8_t pad_00[0x40];
    float m_Position[4];  // 0x40
    uint8_t pad_50[0x60 - 0x50];
    float m_MaxVolumeDistance;
    float m_InteriorSize;
    float m_UnitDistance;
    uint8_t pad_6c[0x70 - 0x6c];
    float m_MaxBiquadFilterValue;
    uint8_t pad_74[0x78 - 0x74];
    // Bit 0: the listener's volume counts (Sound3DEngine::UpdateAmbientParam).
    uint32_t m_OutputTypeFlags;  // 0x78
    uint8_t pad_7c[0x80 - 0x7c];
    // Links it into its manager's list (Sound3DManager::m_ListenerList).
    util::IntrusiveListNode m_Link;
};
static_assert(sizeof(Sound3DListener) == 0x90, "Sound3DListener layout");
static_assert(offsetof(Sound3DListener, m_OutputTypeFlags) == 0x78, "Sound3DListener layout");

/**
 * What starts a sound by its id (RTTI: the base of SoundArchivePlayer and, through SoundActor, of
 * Sound3DActor). The three ways to start one end in its third virtual function.
 */
class SoundStartable {
public:
    struct StartInfo;

    virtual ~SoundStartable();
    virtual int32_t detail_SetupSound(SoundHandle* handle, uint32_t id, bool hold, const char* addon,
                                      const StartInfo* startInfo) = 0;

    int32_t StartSound(SoundHandle* handle, uint32_t id, const char* addon, const StartInfo* startInfo);
    int32_t HoldSound(SoundHandle* handle, uint32_t id, const char* addon, const StartInfo* startInfo);
    int32_t PrepareSound(SoundHandle* handle, uint32_t id, const char* addon, const StartInfo* startInfo);
};

class Sound3DActor : public SoundStartable {
public:
    Sound3DActor(void* soundArchivePlayer, void* sound3DManager);
    ~Sound3DActor() override;
    int32_t detail_SetupSound(SoundHandle* handle, uint32_t id, bool hold, const char* addon,
                              const StartInfo* startInfo) override;
    void SetVelocity(const nn::util::Vector3fType& velocity);
    /** Moves it, and takes the way it moved as its velocity unless the position was reset. */
    void SetPosition(const nn::util::Vector3fType& position);
    void ResetPosition();

    uint8_t pad_08[0xe8 - 0x08];
    uint32_t m_UserParam;
    uint8_t pad_ec[0xf0 - 0xec];
    nn::util::Vector3fType m_Position;
    nn::util::Vector3fType m_Velocity;
    // 0x120 bytes: Sound3DActorNX allocates that much.
    uint8_t pad_110[0x120 - 0x110];
};

}  // namespace atk
}  // namespace nn
