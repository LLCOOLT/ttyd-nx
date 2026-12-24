#include "snd/fx/fx_mute.h"

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_mute.h"

namespace snd {
namespace fx {

/**
 * A muting effect called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxMute::FxMute(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxMute::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Has no state of its own. */
FxMute::FxMute() {}

/** Has nothing to free. */
FxMute::~FxMute() {}

/** Silences one block of sound. */
void FxMute::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
        for (int channel = 0; channel < arg.channelCount; channel++) {
            int32_t* channelSamples = frameSamples + arg.sampleCountPerAudioFrame * channel;
            for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                channelSamples[i] = 0;
            }
        }
    }
}

}  // namespace atk
}  // namespace nn
