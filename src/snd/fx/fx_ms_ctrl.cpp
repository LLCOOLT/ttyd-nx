#include "snd/fx/fx_ms_ctrl.h"

#include <cmath>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_ms_ctrl.h"

namespace snd {
namespace fx {

/** The control of the mid-side effect `handle`, on `type` channels. */
FxMSCtrl::FxMSCtrl(Manager* owner, const char* name, Handle handle, s32 type, s32 option)
    : FxBase(owner, name, type, option) {
    m_Handle = handle;
}

/** Gives the effect back to its manager. */
void FxMSCtrl::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

// log10 of the full scale (32768).
static const float FULL_SCALE_LOG = 4.516f;

/** Starts with a level of 0. */
FxMSCtrl::FxMSCtrl() : m_Level(0) {}

/** Has nothing to free. */
FxMSCtrl::~FxMSCtrl() {}

/** Measures the mean level of the front pair in one block of sound. The sound itself is not changed. */
void FxMSCtrl::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (arg.channelCount < 2) {
        return;
    }
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    // The running mean of the sum's magnitude, each sample weighing as much as all before it.
    int sum = 0;
    bool first = true;
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* left = samples + frame * arg.sampleCountPerAudioFrame * arg.channelCount;
        int32_t* right = left + arg.sampleCountPerAudioFrame;
        for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
            sum += static_cast<int>(std::fabs(static_cast<float>(left[i] + right[i])));
            if (!first) {
                sum /= 2;
            }
            first = false;
        }
    }
    float log = std::log10(std::fabs(static_cast<float>(sum)));
    if (log <= 0.0f) {
        m_Level = -100;
        return;
    }
    float level = (log - FULL_SCALE_LOG) / FULL_SCALE_LOG * 100.0f;
    if (level > 0.0f) {
        level = 0.0f;
    } else if (level < -100.0f) {
        level = -100.0f;
    }
    m_Level = static_cast<int>(level);
}

}  // namespace atk
}  // namespace nn
