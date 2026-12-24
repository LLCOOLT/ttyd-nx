#include "snd/fx/fx_cpu_light_limiter.h"

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_cpu_light_limiter.h"
#include "snd/target/audio_system.h"

namespace snd {
namespace fx {

/**
 * A light limiter called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxCpuLightLimiter::FxCpuLightLimiter(Manager* owner, const char* name, s32 type, const LightLimiterParam* param, s32 option)
    : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxCpuLightLimiter::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** A limiter without a work buffer yet, for two channels at 48000 Hz. */
FxCpuLightLimiter::FxCpuLightLimiter()
    : m_LightLimiter(), m_Param(), m_Channels(), m_Buffer(nullptr), m_BufferSize(0), m_ChannelCount(2), m_SampleRate(48000), m_LookAheadTimeMax(1000) {}

/** Has nothing to free. */
FxCpuLightLimiter::~FxCpuLightLimiter() {}

/**
 * Limits the peaks of one block of sound with the simpler of the two limiters. Called by the audio library for the
 * bus the effect is on.
 */
void FxCpuLightLimiter::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (m_Buffer == nullptr) {
        return;
    }
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    for (int i = 0; i < frameCount; i++) {
        int32_t* frame = samples + arg.sampleCountPerAudioFrame * i * arg.channelCount;
        nn::audio::ProcessAuxLightLimiter(&m_LightLimiter, frame, frame, arg.sampleCountPerAudioFrame);
    }
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

/** The size of the work buffer the effect needs for times up to `timeMax` milliseconds. */
size_t FxCpuLightLimiter::GetRequiredBufferSize(int timeMax) {
    m_LookAheadTimeMax = timeMax;
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    size_t size = nn::audio::GetRequiredBufferSizeForAuxLightLimiter(nn::TimeSpan::FromMilliSeconds(m_LookAheadTimeMax), m_SampleRate, m_ChannelCount);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    return size;
}

/** Starts the effect on its work buffer. */
void FxCpuLightLimiter::Setup(void* buffer, size_t size) {
    m_Buffer = buffer;
    m_BufferSize = size;
    m_Channels[0] = 0;
    m_Channels[1] = 1;
    m_Channels[2] = 2;
    m_Channels[3] = 3;
    m_Channels[4] = 4;
    m_Channels[5] = 5;
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    nn::audio::InitializeAuxLightLimiter(&m_LightLimiter, m_Buffer, m_BufferSize, nn::TimeSpan::FromMilliSeconds(m_LookAheadTimeMax), m_SampleRate, m_ChannelCount);
    nn::audio::SetAuxLightLimiterInputOutput(&m_LightLimiter, m_Channels, m_Channels, m_ChannelCount);
    nn::audio::SetAuxLightLimiterParameters(&m_LightLimiter, &m_Param);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

/** Passes m_Param on to the running effect. */
void FxCpuLightLimiter::ApplyParam() {
    if (m_Buffer == nullptr) {
        return;
    }
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    nn::audio::SetAuxLightLimiterParameters(&m_LightLimiter, &m_Param);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

}  // namespace atk
}  // namespace nn
