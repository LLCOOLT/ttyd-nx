#include "snd/fx/fx_cpu_i3dl2_reverb.h"

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_cpu_i3dl2_reverb.h"
#include "snd/target/audio_system.h"

namespace snd {
namespace fx {

/**
 * An I3DL2 reverb called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxCpuI3dl2Reverb::FxCpuI3dl2Reverb(Manager* owner, const char* name, s32 type, const I3dl2ReverbParam* param, s32 option)
    : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxCpuI3dl2Reverb::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** A reverb without a work buffer yet, for two channels at 48000 Hz. */
FxCpuI3dl2Reverb::FxCpuI3dl2Reverb()
    : m_Reverb(), m_Param(), m_Channels(), m_Buffer(nullptr), m_BufferSize(0), m_ChannelCount(2), m_SampleRate(48000) {}

/** Has nothing to free. */
FxCpuI3dl2Reverb::~FxCpuI3dl2Reverb() {}

/**
 * Adds the reverb to one block of sound, frame by frame. Called by the audio library for the bus
 * the effect is on.
 */
void FxCpuI3dl2Reverb::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (m_Buffer == nullptr) {
        return;
    }
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    for (int i = 0; i < frameCount; i++) {
        int32_t* frame = samples + arg.sampleCountPerAudioFrame * i * arg.channelCount;
        nn::audio::ProcessAuxI3dl2Reverb(&m_Reverb, frame, frame, arg.sampleCountPerAudioFrame);
    }
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

/** The size of the work buffer the effect needs. */
size_t FxCpuI3dl2Reverb::GetRequiredBufferSize() {
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    size_t size = nn::audio::GetRequiredBufferSizeForAuxI3dl2Reverb(m_SampleRate, m_ChannelCount);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    return size;
}

/** Starts the effect on its work buffer with the default preset. */
void FxCpuI3dl2Reverb::Setup(void* buffer, size_t size) {
    m_Buffer = buffer;
    m_BufferSize = size;
    m_Channels[0] = 0;
    m_Channels[1] = 1;
    m_Channels[2] = 2;
    m_Channels[3] = 3;
    m_Channels[4] = 4;
    m_Channels[5] = 5;
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    nn::audio::InitializeAuxI3dl2Reverb(&m_Reverb, m_Buffer, m_BufferSize, m_SampleRate, m_ChannelCount);
    nn::audio::SetAuxI3dl2ReverbInputOutput(&m_Reverb, m_Channels, m_Channels, m_ChannelCount);
    nn::audio::LoadI3dl2ReverbPreset(&m_Param, nn::audio::I3dl2ReverbType::Preset_0);
    nn::audio::SetAuxI3dl2ReverbParameters(&m_Reverb, &m_Param);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

/** Passes m_Param on to the running effect. */
void FxCpuI3dl2Reverb::ApplyParam() {
    if (m_Buffer == nullptr) {
        return;
    }
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    nn::audio::SetAuxI3dl2ReverbParameters(&m_Reverb, &m_Param);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

}  // namespace atk
}  // namespace nn
