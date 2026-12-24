#include "snd/fx/fx_cpu_limiter.h"

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_cpu_limiter.h"
#include "snd/target/audio_system.h"

namespace snd {
namespace fx {

/** A limiter called `name` for `type` channels; the back end's class adds the toolkit's effect. */
FxCpuLimiter::FxCpuLimiter(Manager* owner, const char* name, s32 type, const LimiterParam* param, s32 option)
    : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxCpuLimiter::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** A limiter without a work buffer yet, for two channels at 48000 Hz. */
FxCpuLimiter::FxCpuLimiter()
    : m_Limiter(), m_Param{nn::TimeSpan::FromMilliSeconds(0), nn::TimeSpan::FromMilliSeconds(0), 0}, m_Channels(), m_Buffer(nullptr), m_BufferSize(0), m_ChannelCount(2), m_SampleRate(48000), m_AttackTimeMax(1000) {}

/** Has nothing to free. */
FxCpuLimiter::~FxCpuLimiter() {}

/** Limits the peaks of one block of sound. Called by the audio library for the bus the effect is on. */
void FxCpuLimiter::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (m_Buffer == nullptr) {
        return;
    }
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    for (int i = 0; i < frameCount; i++) {
        int32_t* frame = samples + arg.sampleCountPerAudioFrame * i * arg.channelCount;
        nn::audio::ProcessAuxLimiter(&m_Limiter, frame, frame, arg.sampleCountPerAudioFrame);
    }
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

/** The size of the work buffer the effect needs for times up to `timeMax` milliseconds. */
size_t FxCpuLimiter::GetRequiredBufferSize(int timeMax) {
    m_AttackTimeMax = timeMax;
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    size_t size = nn::audio::GetRequiredBufferSizeForAuxLimiter(nn::TimeSpan::FromMilliSeconds(m_AttackTimeMax), m_SampleRate, m_ChannelCount);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    return size;
}

/** Starts the effect on its work buffer. */
void FxCpuLimiter::Setup(void* buffer, size_t size) {
    m_Buffer = buffer;
    m_BufferSize = size;
    m_Channels[0] = 0;
    m_Channels[1] = 1;
    m_Channels[2] = 2;
    m_Channels[3] = 3;
    m_Channels[4] = 4;
    m_Channels[5] = 5;
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    nn::audio::InitializeAuxLimiter(&m_Limiter, m_Buffer, m_BufferSize, nn::TimeSpan::FromMilliSeconds(m_AttackTimeMax), nn::TimeSpan::FromMilliSeconds(m_AttackTimeMax), m_SampleRate, m_ChannelCount);
    nn::audio::SetAuxLimiterInputOutput(&m_Limiter, m_Channels, m_Channels, m_ChannelCount);
    nn::audio::SetAuxLimiterParameters(&m_Limiter, &m_Param);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

/** Passes m_Param on to the running effect. */
void FxCpuLimiter::ApplyParam() {
    if (m_Buffer == nullptr) {
        return;
    }
    nn::os::LockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
    nn::audio::SetAuxLimiterParameters(&m_Limiter, &m_Param);
    nn::os::UnlockMutex(&snd::target::AudioSystem::GetInstance()->m_Mutex);
}

}  // namespace atk
}  // namespace nn
