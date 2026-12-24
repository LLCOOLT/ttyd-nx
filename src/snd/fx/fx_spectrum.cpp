#include "snd/fx/fx_spectrum.h"

#include <cmath>
#include <cstring>
#include <new>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_spectrum.h"

namespace snd {
namespace fx {

/**
 * Works out the edges of the bands, a semitone apart from the note C1 (32.7 Hz), and allocates the
 * buffers of a transform over 2048 samples.
 */
FxSpectrum::FxSpectrum(Manager* owner, const char* name, s32 type, s32 option)
    : FxBase(owner, name, type, option), m_BaseFrequency(32.703197f), m_Edges(), m_Levels(), m_FFTSize(0),
      m_SampleRate(0.0f), m_Unused(0), m_Window(0), m_ReadPos(0), m_WritePos(0), m_UnusedFlags(), m_Floor(0) {
    f32 nyquist = g_Proxy->GetRendererSampleRate() * 0.5f;
    for (s32 i = 0; i < EDGE_COUNT; i++) {
        f32 frequency = m_BaseFrequency * std::exp2(i / 12.0f);
        u32 edge = static_cast<s32>(frequency * 2048.0f / nyquist + 1.0f);
        m_Edges[i] = edge < 2047 ? edge : 2047;
    }
    m_FFTSize = 2048;
    m_SampleRate = g_Proxy->GetRendererSampleRate();
    m_Unused = 0;
    m_Window = FFT::WINDOW_HANN;
    m_ReadPos = 0;
    m_WritePos = 0;
    m_UnusedFlags[0] = false;
    m_UnusedFlags[1] = false;
    m_Floor = -100;
    m_FFT.reset(new (snd::Alloc(sizeof(FFT), 0x20)) FFT());
    m_Ring.reset(static_cast<f32*>(snd::Alloc(RING_SIZE * sizeof(f32), 0x20)));
    m_Spectrum.reset(static_cast<f32*>(snd::Alloc(m_FFTSize * sizeof(f32) / 2, 0x20)));
    m_Hold.reset(static_cast<f32*>(snd::Alloc(m_FFTSize * sizeof(f32) / 2, 0x20)));
    std::memset(m_Spectrum.get(), 0, m_FFTSize * sizeof(f32) / 2);
    std::memset(m_Hold.get(), 0, m_FFTSize * sizeof(f32) / 2);
    m_Imag.reset(static_cast<f32*>(snd::Alloc(m_FFTSize * sizeof(f32), 0x20)));
    m_Magnitude.reset(static_cast<f32*>(snd::Alloc(m_FFTSize * sizeof(f32) / 2, 0x20)));
    m_FFT->Initialize(m_FFTSize, m_Window);
}

/** Frees the sample ring, the transform and the spectrum's buffers. */
FxSpectrum::~FxSpectrum() {
    if (m_Magnitude.get() != nullptr) {
        m_Magnitude.reset(nullptr);
        m_Imag.reset(nullptr);
        m_Hold.reset(nullptr);
        m_Spectrum.reset(nullptr);
        m_Ring.reset(nullptr);
        m_FFT.reset(nullptr);
    }
}

/** Gives the effect back to its manager. */
void FxSpectrum::Release() { FxBase::Release(); }

/** Adds `count` samples to the ring, scaled to -1 - 1; nothing if they do not fit. */
void FxSpectrum::AddSamples(const s32* samples, size_t count) {
    if (m_FFTSize == 0) {
        return;
    }
    s32 pos = m_WritePos;
    s32 used = pos - m_ReadPos + (pos < m_ReadPos ? RING_SIZE : 0);
    if (used + count >= RING_SIZE) {
        return;
    }
    f32* ring = m_Ring.get();
    for (size_t i = 0; i < count; i++) {
        ring[pos] = static_cast<f32>(samples[i]) / 32768.0f;
        pos = static_cast<u32>(pos + 1) >= RING_SIZE ? 0 : pos + 1;
    }
    m_WritePos = pos;
}

/**
 * Transforms the next block of the ring into the spectrum: its maximum with `mode` 1, else the
 * sum divided by the blocks taken; the hold keeps every maximum.
 */
void FxSpectrum::Analyze(s32 mode) {
    s32 start = m_ReadPos;
    s32 used = m_WritePos - start + (m_WritePos < start ? RING_SIZE : 0);
    if (static_cast<u32>(used) < m_FFTSize) {
        return;
    }
    f32* spectrum = m_Spectrum.get();
    f32* imag = m_Imag.get();
    f32* magnitude = m_Magnitude.get();
    f32* ring = m_Ring.get();
    f32* hold = m_Hold.get();
    std::memset(spectrum, 0, m_FFTSize * sizeof(f32) / 2);
    f32 blocks = 0.0f;
    if (static_cast<u32>(used) >= m_FFTSize) {
        f32* block = ring + start;
        m_FFT->Transform(block, imag);
        m_FFT->GetMagnitude(magnitude, block, imag);
        if (mode == 1) {
            for (u32 i = 0; i < m_FFTSize / 2; i++) {
                if (spectrum[i] < magnitude[i]) {
                    spectrum[i] = magnitude[i];
                    if (hold[i] < magnitude[i]) {
                        hold[i] = magnitude[i];
                    }
                }
            }
        } else {
            for (u32 i = 0; i < m_FFTSize / 2; i++) {
                spectrum[i] += magnitude[i];
                if (hold[i] < magnitude[i]) {
                    hold[i] = magnitude[i];
                }
            }
        }
        blocks += 1.0f;
        u32 pos = m_FFTSize + m_ReadPos;
        m_ReadPos = pos >= RING_SIZE ? 0 : pos;
    }
    if (mode != 1) {
        for (u32 i = 0; i < m_FFTSize / 2; i++) {
            spectrum[i] /= blocks;
        }
    }
}

/** The level of each band: the spectrum's peak between its edges. */
void FxSpectrum::CalcLevels() {
    for (s32 band = 0; band < BAND_COUNT; band++) {
        s32 low = m_Edges[band];
        s32 high = m_Edges[band + 1];
        f32 peak = 0.0f;
        for (s32 i = low; i < high; i++) {
            f32 value = m_Spectrum.get()[i / 2];
            if (peak < value) {
                peak = value;
            }
        }
        f32 level;
        if (peak > 0.0f) {
            level = 20.0f * std::log10(peak);
            f32 floor = m_Floor;
            if (level < floor) {
                level = floor;
            }
        } else {
            level = m_Floor;
        }
        m_Levels[band] = static_cast<s32>(level);
    }
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** No samples collected yet. */
FxSpectrum::FxSpectrum() : m_Samples(), m_Count(0), m_SampleRate(48000) {}

/** Has nothing to free. */
FxSpectrum::~FxSpectrum() {}

/**
 * Collects one block of sound, mixed down to a single channel, for the spectrum. Sound that no longer fits is
 * dropped.
 */
void FxSpectrum::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    m_Mutex.Lock();
    if (arg.channelCount == 4 || arg.channelCount == 6) {
        for (int frame = 0; frame < frameCount; frame++) {
            if (static_cast<uint32_t>(m_Count + arg.sampleCountPerAudioFrame) >= SAMPLE_COUNT) {
                break;
            }
            int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
            int32_t* channels[4] = {frameSamples, frameSamples + arg.sampleCountPerAudioFrame,
                                    frameSamples + arg.sampleCountPerAudioFrame * 2,
                                    frameSamples + arg.sampleCountPerAudioFrame * 3};
            for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                m_Samples[m_Count + i] =
                    ((channels[0][i] + channels[1][i]) / 2 + (channels[2][i] + channels[3][i]) / 2) / 2;
            }
            m_Count += arg.sampleCountPerAudioFrame;
        }
    } else {
        for (int frame = 0; frame < frameCount; frame++) {
            if (static_cast<uint32_t>(m_Count + arg.sampleCountPerAudioFrame) >= SAMPLE_COUNT) {
                break;
            }
            int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
            int32_t* channels[2] = {frameSamples, frameSamples + arg.sampleCountPerAudioFrame};
            for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                m_Samples[m_Count + i] = channels[0][i] + channels[1][i];
            }
            m_Count += arg.sampleCountPerAudioFrame;
        }
    }
    m_Mutex.Unlock();
}

}  // namespace atk
}  // namespace nn
