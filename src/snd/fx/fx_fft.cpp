#include "snd/fx/fx_fft.h"

#include <cmath>
#include <cstring>
#include <new>

#include "nn/diag/diag_Abort.h"
#include "nn/util/util_MathEst.h"
#include "snd/fx/atk/fx_fft.h"
#include "snd/fx/fft.h"

namespace snd {
namespace fx {

/**
 * A frequency analysis called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxFFT::FxFFT(Manager* owner, const char* name, Handle eq, s32 type, s32 option) : FxBase(owner, name, type, option), m_EQ(eq) {}

/** A frequency analysis called `name` for `type` channels that drives the bands of two equalisers. */
FxFFT::FxFFT(Manager* owner, const char* name, Handle eq, Handle eq2, s32 type, s32 option)
    : FxBase(owner, name, type, option), m_EQ(eq), m_EQ2(eq2) {}

/** Gives the effect back to its manager. */
void FxFFT::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Allocates the buffers of a transform over 2048 samples and picks the Hann window. */
FxFFT::FxFFT()
    : m_FFTSize(0), m_SampleRate(0.0f), m_Unused(0), m_Window(0), m_ReadPos(0), m_WritePos(0), m_UnusedFlags(),
      m_Floor(0) {
    m_Samples.reset(static_cast<int32_t*>(snd::Alloc(SAMPLE_COUNT * sizeof(int32_t), 0x20)));
    std::memset(m_Samples.get(), 0, SAMPLE_COUNT * sizeof(int32_t));
    m_FFTSize = 2048;
    m_SampleRate = snd::g_Proxy->GetRendererSampleRate();
    m_Unused = 0;
    m_Window = snd::fx::FFT::WINDOW_HANN;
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

/** Frees the sample ring, the transform and the spectrum's buffers. */
FxFFT::~FxFFT() {
    m_Magnitude.reset(nullptr);
    m_Imag.reset(nullptr);
    m_Hold.reset(nullptr);
    m_Spectrum.reset(nullptr);
    m_Ring.reset(nullptr);
    m_FFT.reset(nullptr);
    m_Samples.reset(nullptr);
}

/** Adds `count` samples to the ring, scaled to -1 - 1; nothing if they do not fit. */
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

/** Mixes one block of sound down to a single channel and adds it to the samples that are analysed. */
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

/**
 * Transforms the next block of the ring into the spectrum: its maximum with `mode` 1, else the
 * sum divided by the blocks taken; the hold keeps every maximum.
 */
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

/** `value` in decibels, no lower than the floor. */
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

namespace snd {
namespace fx {

/** A transform without tables; Initialize makes them. */
// FAKE: noinline: the original calls it.
__attribute__((noinline)) FFT::FFT() : m_Size(0), m_Window(), m_WindowMean(0.0f), m_SinTable(), m_BitReverse() {}

/** Frees the tables. */
FFT::~FFT() {
    m_Size = 0;
    m_Window.reset();
    m_SinTable.reset();
    m_BitReverse.reset();
}

/**
 * Makes the tables for `size` points and the window `window`: the sine of 5/4 of a wave, worked out for an eighth and
 * copied to the rest, and the places to which Transform moves the samples (the index with its bits reversed).
 */
void FFT::Initialize(s32 size, s32 window) {
    m_Size = 0;
    m_Window.reset();
    m_SinTable.reset();
    m_BitReverse.reset();
    m_Size = size;
    m_Window.reset(static_cast<f32*>(snd::Alloc(size * sizeof(f32), 0x20)));
    m_SinTable.reset(static_cast<f32*>(snd::Alloc((m_Size + m_Size / 4) * sizeof(f32), 0x20)));
    m_BitReverse.reset(static_cast<s32*>(snd::Alloc(m_Size * sizeof(s32), 0x20)));
    MakeWindow(window);

    s32 n = m_Size;
    f32* table = m_SinTable.get();
    s32 half = n / 2;
    s32 quarter = n / 4;
    s32 eighth = n / 8;
    // nn::util::SinEst written out here, which only fixes the order of a multiplication.
    f32 t;
    {
        f32 radian = 3.1415927f / n;
        f32 rounding = radian >= 0.0f ? 0.5f : -0.5f;
        f32 turns = static_cast<f32>(static_cast<s32>(radian * nn::util::detail::Float1Divided2Pi + rounding));
        radian -= nn::util::detail::Float2Pi * turns;
        if (radian > nn::util::detail::FloatPiDivided2) {
            radian = nn::util::detail::FloatPi - radian;
        } else if (radian < -nn::util::detail::FloatPiDivided2) {
            radian = -nn::util::detail::FloatPi - radian;
        }
        f32 x2 = radian * radian;
        f32 y = nn::util::detail::SinCoefficients[0];
        y = nn::util::detail::SinCoefficients[1] - y * x2;
        y = x2 * y - nn::util::detail::SinCoefficients[2];
        y = nn::util::detail::SinCoefficients[3] + x2 * y;
        y = x2 * y - nn::util::detail::SinCoefficients[4];
        y = x2 * y + 1.0f;
        t = radian * y;
    }
    f32 dc = 2.0f * t * t;
    f32 s;
    f32 ds = std::sqrt(dc * (2.0f - dc));
    t = 2.0f * dc;
    f32 c = table[quarter] = 1.0f;
    s = table[0] = 0.0f;
    {
        // FAKE: two pointers walk through the table and a 64-bit counter counts, only for the order before the loop.
        f32* up = table;
        f32* down = table + quarter;
        for (s64 i = 1; static_cast<s32>(i) < eighth; i++) {
            c -= dc;
            dc += t * c;
            s += ds;
            ds -= t * s;
            *++up = s;
            *--down = c;
        }
    }
    if (eighth != 0) {
        table[eighth] = 0.70710677f;
    }
    for (s32 i = 0; i < quarter; i++) {
        table[half - i] = table[i];
    }
    for (s32 i = 0; i < half + quarter; i++) {
        table[i + half] = -table[i];
    }

    s32 count = m_Size;
    s32* bitReverse = m_BitReverse.get();
    bitReverse[0] = 0;
    s32 j = 0;
    for (s32 i = 1; i < count; i++) {
        s32 k = count;
        for (;;) {
            k /= 2;
            if (j < k) {
                break;
            }
            j -= k;
        }
        j += k;
        bitReverse[i] = j;
    }
}

const f32 TWO_PI = 6.2831855f;
const f32 FOUR_PI = 12.566371f;
const f32 SIX_PI = 18.849556f;
const f32 EIGHT_PI = 25.132742f;

// FAKE: the five windows as helpers of MakeWindow (the names are invented), for the order of the
// multiplications.

/** The Hann window, which fades the ends of `n` samples before their frequencies are analysed. */
static inline void HannWindow(f32* window, s32 n) {
    for (s32 i = 0; i < n; i++) {
        window[i] = 0.5f - nn::util::CosEst(i * TWO_PI / (n - 1)) * 0.5f;
    }
}

/** The Hamming window for the same purpose. */
static inline void HammingWindow(f32* window, s32 n) {
    for (s32 i = 0; i < n; i++) {
        window[i] = 0.54f - 0.46f * nn::util::CosEst(i * TWO_PI / (n - 1));
    }
}

/** The Blackman window for the same purpose. */
static inline void BlackmanWindow(f32* window, s32 n) {
    for (s32 i = 0; i < n; i++) {
        window[i] = 0.42f - 0.5f * nn::util::CosEst(i * TWO_PI / (n - 1)) +
                    0.08f * nn::util::CosEst(i * FOUR_PI / (n - 1));
    }
}

/** The Blackman-Harris window for the same purpose. */
static inline void BlackmanHarrisWindow(f32* window, s32 n) {
    for (s32 i = 0; i < n; i++) {
        window[i] = 0.35875f - 0.48829f * nn::util::CosEst(i * TWO_PI / (n - 1)) +
                    0.14128f * nn::util::CosEst(i * FOUR_PI / (n - 1)) -
                    0.01168f * nn::util::CosEst(i * SIX_PI / (n - 1));
    }
}

/** The estimated cosine of an angle in radians. */
// FAKE: nn::util::CosEst with the coefficients read first and the polynomial as one expression. The result is the same.
static inline __attribute__((always_inline)) f32 FlatCosEst(f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    const f32* k = nn::util::detail::CosCoefficients;
    f32 k0 = k[0];
    f32 k1 = k[1];
    f32 k2 = k[2];
    f32 k3 = k[3];
    f32 k4 = k[4];
    return sign * (x2 * (x2 * (k3 + x2 * (x2 * (k1 - k0 * x2) - k2)) - k4) + 1.0f);
}

/** The flat top window for the same purpose. */
static inline void FlatTopWindow(f32* window, s32 n) {
    for (s32 i = 0; i < n; i++) {
        window[i] = 1.0f - 1.93f * FlatCosEst(i * TWO_PI / (n - 1)) +
                    1.29f * FlatCosEst(i * FOUR_PI / (n - 1)) -
                    0.388f * FlatCosEst(i * SIX_PI / (n - 1)) +
                    0.032f * FlatCosEst(i * EIGHT_PI / (n - 1));
    }
}

/**
 * Works out the window `type` (a Window), and its mean for Transform. For any other number every sample counts the
 * same.
 */
void FFT::MakeWindow(s32 type) {
    switch (type) {
    case WINDOW_HANN:
        HannWindow(m_Window.get(), m_Size);
        break;
    case WINDOW_HAMMING:
        HammingWindow(m_Window.get(), m_Size);
        break;
    case WINDOW_BLACKMAN:
        BlackmanWindow(m_Window.get(), m_Size);
        break;
    case WINDOW_BLACKMAN_HARRIS:
        BlackmanHarrisWindow(m_Window.get(), m_Size);
        break;
    case WINDOW_FLAT_TOP:
        FlatTopWindow(m_Window.get(), m_Size);
        break;
    default: {
        s32 n = m_Size;
        f32* window = m_Window.get();
        for (s32 i = 0; i < n; i++) {
            window[i] = 1.0f;
        }
        break;
    }
    }
    f32 sum = 0.0f;
    for (s32 i = 0; i < m_Size; i++) {
        sum += m_Window[i];
    }
    m_WindowMean = sum / m_Size;
}

/** Windows `real` and transforms it in place, with `imag` as the imaginary part. */
void FFT::Transform(f32* real, f32* imag) {
    s32 n = m_Size;
    const f32* window = m_Window.get();
    s32 quarter = n / 4;
    const f32* table = m_SinTable.get();
    const s32* bitReverse = m_BitReverse.get();
    for (s32 i = 0; i < n; i++) {
        real[i] *= window[i] / m_WindowMean;
        imag[i] = 0.0f;
    }
    for (s32 i = 0; i < n; i++) {
        s32 j = bitReverse[i];
        if (i < j) {
            f32 tmp = real[i];
            real[i] = real[j];
            real[j] = tmp;
        }
    }
    for (s32 k = 1, k2; k < n; k = k2) {
        k2 = k * 2;
        s32 step = n / k2;
        s32 h = 0;
        for (s32 j = 0; j < k; j++, h += step) {
            f32 c = table[h + quarter];
            f32 s = table[h];
            for (s32 i = j; i < n; i += k2) {
                s32 ik = i + k;
                f32 dx = s * imag[ik] + c * real[ik];
                f32 dy = c * imag[ik] - s * real[ik];
                real[ik] = real[i] - dx;
                real[i] += dx;
                imag[ik] = imag[i] - dy;
                imag[i] += dy;
            }
        }
    }
}

/** The magnitude of the first half of the spectrum, scaled by 2 / size. */
// FAKE: noinline: the original calls it.
__attribute__((noinline)) void FFT::GetMagnitude(f32* out, const f32* real, const f32* imag) {
    for (s32 i = 0; i < m_Size / 2; i++) {
        out[i] = std::sqrt(real[i] * real[i] + imag[i] * imag[i]) / (m_Size / 2);
    }
}

}  // namespace fx
}  // namespace snd
