#include "snd/fx/fx_fft.h"

#include <cmath>
#include <cstring>
#include <new>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_fft.h"

namespace snd {
namespace fx {

FxFFT::FxFFT(Manager* owner, const char* name, Handle eq, Handle eq2, s32 type, s32 option)
    : FxBase(owner, name, type, option) {
    m_EQ = eq;
    m_EQ2 = eq2;
}

void FxFFT::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

FxFFT::FxFFT()
    : m_FFTSize(0), m_SampleRate(0.0f), m_Unused(0), m_Window(0), m_ReadPos(0), m_WritePos(0), m_UnusedFlags(),
      m_Floor(0) {
    m_Samples.reset(static_cast<int32_t*>(snd::Alloc(SAMPLE_COUNT * sizeof(int32_t), 0x20)));
    std::memset(m_Samples.get(), 0, SAMPLE_COUNT * sizeof(int32_t));
    m_FFTSize = 2048;
    m_SampleRate = snd::g_Proxy->GetRendererSampleRate();
    m_Unused = 0;
    m_Window = 1;
    m_ReadPos = 0;
    m_WritePos = 0;
    m_UnusedFlags[0] = false;
    m_UnusedFlags[1] = false;
    m_Floor = -100;
    m_FFT.reset(new (snd::Alloc(sizeof(snd::fx::FFT), 0x20)) snd::fx::FFT());
    m_Ring.reset(static_cast<float*>(snd::Alloc(RING_SIZE * sizeof(float), 0x20)));
    m_Spectrum.reset(static_cast<float*>(snd::Alloc(m_FFTSize * sizeof(float) / 2, 0x20)));
    m_Hold.reset(static_cast<float*>(snd::Alloc(m_FFTSize * sizeof(float) / 2, 0x20)));
    std::memset(m_Spectrum.get(), 0, m_FFTSize * sizeof(float) / 2);
    std::memset(m_Hold.get(), 0, m_FFTSize * sizeof(float) / 2);
    m_Imag.reset(static_cast<float*>(snd::Alloc(m_FFTSize * sizeof(float), 0x20)));
    m_Magnitude.reset(static_cast<float*>(snd::Alloc(m_FFTSize * sizeof(float) / 2, 0x20)));
    m_FFT->Initialize(m_FFTSize, m_Window);
}

FxFFT::~FxFFT() {
    m_Magnitude.reset(nullptr);
    m_Imag.reset(nullptr);
    m_Hold.reset(nullptr);
    m_Spectrum.reset(nullptr);
    m_Ring.reset(nullptr);
    m_FFT.reset(nullptr);
    m_Samples.reset(nullptr);
}

inline void FxFFT::AddSamples(const int32_t* samples, size_t count) {
    if (m_FFTSize == 0) {
        return;
    }
    int pos = m_WritePos;
    int used = pos - m_ReadPos + (pos < m_ReadPos ? RING_SIZE : 0);
    if (used + count >= RING_SIZE) {
        return;
    }
    float* ring = m_Ring.get();
    for (size_t i = 0; i < count; i++) {
        ring[pos] = static_cast<float>(samples[i]) / 32768.0f;
        pos = static_cast<uint32_t>(pos + 1) >= RING_SIZE ? 0 : pos + 1;
    }
    m_WritePos = pos;
}

void FxFFT::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    int32_t* buffer = m_Samples.get();
    if (arg.channelCount == 4 || arg.channelCount == 6) {
        uint32_t count = 0;
        for (int frame = 0; frame < frameCount; frame++) {
            int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
            int32_t* channels[4] = {frameSamples, frameSamples + arg.sampleCountPerAudioFrame,
                                    frameSamples + arg.sampleCountPerAudioFrame * 2,
                                    frameSamples + arg.sampleCountPerAudioFrame * 3};
            for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                buffer[count++] =
                    ((channels[0][i] + channels[1][i]) / 2 + (channels[2][i] + channels[3][i]) / 2) / 2;
            }
        }
        AddSamples(buffer, count);
    } else {
        uint32_t count = 0;
        for (int frame = 0; frame < frameCount; frame++) {
            int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
            int32_t* channels[2] = {frameSamples, frameSamples + arg.sampleCountPerAudioFrame};
            for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                buffer[count++] = (channels[0][i] + channels[1][i]) / 2;
            }
        }
        AddSamples(buffer, count);
    }
    Analyze(1);
}

void FxFFT::Analyze(int mode) {
    int start = m_ReadPos;
    int used = m_WritePos - start + (m_WritePos < start ? RING_SIZE : 0);
    if (static_cast<uint32_t>(used) < m_FFTSize) {
        return;
    }
    float* spectrum = m_Spectrum.get();
    float* imag = m_Imag.get();
    float* magnitude = m_Magnitude.get();
    float* hold = m_Hold.get();
    float* ring = m_Ring.get();
    std::memset(spectrum, 0, m_FFTSize * sizeof(float) / 2);
    float blocks = 0.0f;
    if (static_cast<uint32_t>(used) >= m_FFTSize) {
        float* block = ring + start;
        m_FFT->Transform(block, imag);
        m_FFT->GetMagnitude(magnitude, block, imag);
        if (mode == 1) {
            for (uint32_t i = 0; i < m_FFTSize / 2; i++) {
                if (spectrum[i] < magnitude[i]) {
                    spectrum[i] = magnitude[i];
                    if (hold[i] < magnitude[i]) {
                        hold[i] = magnitude[i];
                    }
                }
            }
        } else {
            for (uint32_t i = 0; i < m_FFTSize / 2; i++) {
                spectrum[i] += magnitude[i];
                if (hold[i] < magnitude[i]) {
                    hold[i] = magnitude[i];
                }
            }
        }
        blocks += 1.0f;
        uint32_t pos = m_FFTSize + m_ReadPos;
        m_ReadPos = pos >= RING_SIZE ? 0 : pos;
    }
    if (mode != 1) {
        for (uint32_t i = 0; i < m_FFTSize / 2; i++) {
            spectrum[i] /= blocks;
        }
    }
}

float FxFFT::ToDecibels(float value) {
    if (value > 0.0f) {
        float level = 20.0f * std::log10(value);
        float floor = m_Floor;
        return level < floor ? floor : level;
    }
    return m_Floor;
}

}  // namespace atk
}  // namespace nn
