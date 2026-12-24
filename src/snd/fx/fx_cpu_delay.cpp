#include "snd/fx/fx_cpu_delay.h"

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_cpu_delay.h"
#include "snd/target/audio_system.h"

namespace snd {
namespace fx {

/** A delay called `name` for `type` channels; the back end's class adds the toolkit's effect. */
FxCpuDelay::FxCpuDelay(Manager* owner, const char* name, s32 type, const DelayParam* param, s32 option)
    : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxCpuDelay::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

// FAKE: a named zero, so that the members are stored one by one.
static const float DEFAULT_GAIN = 0.0f;

/** A delay with all gains at 0, for two channels at 48000 Hz. */
FxCpuDelay::FxCpuDelay()
    : m_Delay(), m_Param{nn::TimeSpan::FromMilliSeconds(0), DEFAULT_GAIN, DEFAULT_GAIN, DEFAULT_GAIN, DEFAULT_GAIN, DEFAULT_GAIN}, m_Channels(), m_Buffer(nullptr), m_BufferSize(0), m_ChannelCount(2), m_SampleRate(48000), m_DelayTimeMax(5000) {}

/** Has nothing to free. */
FxCpuDelay::~FxCpuDelay() {}

/**
 * Adds the delay to one block of sound, frame by frame. Called by the audio library for the bus the
 * effect is on.
 */
void FxCpuDelay::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (m_Buffer == nullptr) {
        return;
    }
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    for (int i = 0; i < frameCount; i++) {
        int32_t* frame = samples + arg.sampleCountPerAudioFrame * i * arg.channelCount;
        nn::audio::ProcessAuxDelay(&m_Delay, frame, frame, arg.sampleCountPerAudioFrame);
    }
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

/** The size of the work buffer the effect needs for times up to `timeMax` milliseconds. */
size_t FxCpuDelay::GetRequiredBufferSize(int timeMax) {
    m_DelayTimeMax = timeMax;
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    size_t size = nn::audio::GetRequiredBufferSizeForAuxDelay(nn::TimeSpan::FromMilliSeconds(m_DelayTimeMax), m_SampleRate, m_ChannelCount);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    return size;
}

/** Starts the effect on its work buffer. */
void FxCpuDelay::Setup(void* buffer, size_t size) {
    m_Buffer = buffer;
    m_BufferSize = size;
    m_Channels[0] = 0;
    m_Channels[1] = 1;
    m_Channels[2] = 2;
    m_Channels[3] = 3;
    m_Channels[4] = 4;
    m_Channels[5] = 5;
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    nn::audio::InitializeAuxDelay(&m_Delay, m_Buffer, m_BufferSize, nn::TimeSpan::FromMilliSeconds(m_DelayTimeMax), m_SampleRate, m_ChannelCount);
    nn::audio::SetAuxDelayInputOutput(&m_Delay, m_Channels, m_Channels, m_ChannelCount);
    nn::audio::SetAuxDelayParameters(&m_Delay, &m_Param);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

/** Passes m_Param on to the running effect. */
void FxCpuDelay::ApplyParam() {
    if (m_Buffer == nullptr) {
        return;
    }
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    nn::audio::SetAuxDelayParameters(&m_Delay, &m_Param);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

}  // namespace atk
}  // namespace nn
