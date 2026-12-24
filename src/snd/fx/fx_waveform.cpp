#include "snd/fx/fx_waveform.h"

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_waveform.h"

namespace snd {
namespace fx {

/**
 * A waveform recorder called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxWaveform::FxWaveform(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxWaveform::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** No samples collected yet. */
FxWaveform::FxWaveform() : m_Samples(), m_Count(0) {}

/** Has nothing to free. */
FxWaveform::~FxWaveform() {}

/** Collects one block of sound for display. Sound that no longer fits is dropped. */
void FxWaveform::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    m_Mutex.Lock();
    for (int frame = 0; frame < frameCount; frame++) {
        if (static_cast<uint32_t>(m_Count + arg.sampleCountPerAudioFrame) >= SAMPLE_COUNT) {
            break;
        }
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
        for (int channel = 0; channel < arg.channelCount; channel++) {
            int32_t* channelSamples = frameSamples + arg.sampleCountPerAudioFrame * channel;
            for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                m_Samples[channel][m_Count + i] = channelSamples[i];
            }
        }
        m_Count += arg.sampleCountPerAudioFrame;
    }
    m_Mutex.Unlock();
}

}  // namespace atk
}  // namespace nn
