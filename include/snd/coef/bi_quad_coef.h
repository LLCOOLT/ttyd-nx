#pragma once

// Biquad filter coefficients for the sound library's effects. snd::coef::BiQuadCoef owns one
// filter object per filter type; the selected one computes the coefficients (the "Audio EQ
// Cookbook" formulas) from its frequency, Q or bandwidth, and gain. The class names are from RTTI.

#include <cmath>

#include "nn/os/os_Mutex.h"
#include "nn/util/util_MathEst.h"
#include "snd/proxy.h"
#include "types.h"

namespace snd {
namespace coef {

// The filter types, in the order of BiQuadCoef's filter table.
enum FilterType {
    FILTER_TYPE_NONE,
    FILTER_TYPE_LPF,
    FILTER_TYPE_HPF,
    FILTER_TYPE_BPF,
    FILTER_TYPE_NOTCH,
    FILTER_TYPE_APF,
    FILTER_TYPE_PEAKING_EQ,
    FILTER_TYPE_LOW_SHELF,
    FILTER_TYPE_HIGH_SHELF,
    FILTER_TYPE_COUNT,
};

// One biquad section, normalised so that a0 is 1. It starts out passing the signal through.
struct Coefficients {
    f32 a1 = 0.0f;
    f32 a2 = 0.0f;
    f32 b0 = 1.0f;
    f32 b1 = 0.0f;
    f32 b2 = 0.0f;
};

const u16 DEFAULT_SAMPLE_RATE = 48000;
const u16 DEFAULT_FREQUENCY = 500;

// 2 pi as a literal (the code multiplies by the constant, not by nn::util's imported Float2Pi).
const f32 TWO_PI = 6.2831855f;
// ln(2) / 2, the bandwidth term of the cookbook's alpha.
const f32 HALF_LN2 = 0.34657359f;

class BiQuadFilter {
public:
    explicit BiQuadFilter(Coefficients* coef) : m_SampleRate(DEFAULT_SAMPLE_RATE), m_Coef(coef) {
        nn::os::InitializeMutex(&m_Mutex, true, 0);
    }
    virtual ~BiQuadFilter() { nn::os::FinalizeMutex(&m_Mutex); }

    // Computes the coefficients from the filter's parameters.
    virtual void Calc() = 0;

    // Stores the coefficients divided by a0 (0x71000168f4). A result that is not a number
    // clears all five.
    void SetCoef(f32 a0, f32 a1, f32 a2, f32 b0, f32 b1, f32 b2);

    // The angular frequency of `frequency`, in radians per sample.
    f32 GetOmega(u16 frequency) const { return TWO_PI * frequency / m_SampleRate; }

    u16 m_SampleRate;
    Coefficients* m_Coef;
    nn::os::MutexType m_Mutex;
};

class None : public BiQuadFilter {
public:
    explicit None(Coefficients* coef) : BiQuadFilter(coef) {}
    void Calc() override;
};

class Lpf : public BiQuadFilter {
public:
    explicit Lpf(Coefficients* coef)
        : BiQuadFilter(coef), m_Frequency(DEFAULT_FREQUENCY), m_Q(0.001f), m_Bandwidth(1.5f),
          m_UseBandwidth(false) {}
    void Calc() override;

    u16 m_Frequency;
    f32 m_Q;
    f32 m_Bandwidth;
    bool m_UseBandwidth;
};

class Hpf : public BiQuadFilter {
public:
    explicit Hpf(Coefficients* coef)
        : BiQuadFilter(coef), m_Frequency(DEFAULT_FREQUENCY), m_Q(0.5f), m_Bandwidth(10.0f),
          m_UseBandwidth(false) {}
    void Calc() override;

    u16 m_Frequency;
    f32 m_Q;
    f32 m_Bandwidth;
    bool m_UseBandwidth;
};

class Bpf : public BiQuadFilter {
public:
    explicit Bpf(Coefficients* coef)
        : BiQuadFilter(coef), m_Frequency(DEFAULT_FREQUENCY), m_Q(0.5f), m_Bandwidth(10.0f),
          m_UseBandwidth(false), m_ConstantSkirtGain(false) {}
    void Calc() override;

    u16 m_Frequency;
    f32 m_Q;
    f32 m_Bandwidth;
    bool m_UseBandwidth;
    // Peak gain Q (b0 = Q * alpha) instead of a constant 0 dB peak (b0 = alpha).
    bool m_ConstantSkirtGain;
};

class Notch : public BiQuadFilter {
public:
    explicit Notch(Coefficients* coef)
        : BiQuadFilter(coef), m_Frequency(DEFAULT_FREQUENCY), m_Q(0.5f), m_Bandwidth(10.0f),
          m_UseBandwidth(true) {}
    void Calc() override;

    u16 m_Frequency;
    f32 m_Q;
    f32 m_Bandwidth;
    bool m_UseBandwidth;
};

class Apf : public BiQuadFilter {
public:
    explicit Apf(Coefficients* coef)
        : BiQuadFilter(coef), m_Frequency(DEFAULT_FREQUENCY), m_Q(0.5f), m_Bandwidth(10.0f),
          m_UseBandwidth(false) {}
    void Calc() override;

    u16 m_Frequency;
    f32 m_Q;
    f32 m_Bandwidth;
    bool m_UseBandwidth;
};

class PeakingEQ : public BiQuadFilter {
public:
    explicit PeakingEQ(Coefficients* coef)
        : BiQuadFilter(coef), m_Frequency(DEFAULT_FREQUENCY), m_Q(0.5f), m_Bandwidth(10.0f), m_Gain(-6.0f),
          m_UseBandwidth(false) {}
    void Calc() override;

    u16 m_Frequency;
    f32 m_Q;
    f32 m_Bandwidth;
    // In decibels.
    f32 m_Gain;
    bool m_UseBandwidth;
};

class LowShelf : public BiQuadFilter {
public:
    explicit LowShelf(Coefficients* coef)
        : BiQuadFilter(coef), m_Frequency(DEFAULT_FREQUENCY), m_Q(0.5f), m_Slope(0.6f), m_Gain(-6.0f),
          m_UseSlope(true) {}
    void Calc() override;

    u16 m_Frequency;
    f32 m_Q;
    f32 m_Slope;
    // In decibels.
    f32 m_Gain;
    bool m_UseSlope;
};

class HighShelf : public BiQuadFilter {
public:
    explicit HighShelf(Coefficients* coef)
        : BiQuadFilter(coef), m_Frequency(DEFAULT_FREQUENCY), m_Q(0.5f), m_Slope(0.6f), m_Gain(-6.0f),
          m_UseSlope(true) {}
    void Calc() override;

    u16 m_Frequency;
    f32 m_Q;
    f32 m_Slope;
    // In decibels.
    f32 m_Gain;
    bool m_UseSlope;
};

class BiQuadCoef {
public:
    BiQuadCoef();
    virtual ~BiQuadCoef();

    // Selects the filter and computes its coefficients (0x7100016fac).
    void SetType(FilterType type);

    BiQuadFilter* GetFilter() { return m_Filters[m_Type]; }

    Coefficients m_Coef;
    FilterType m_Type;
    BiQuadFilter* m_Filters[FILTER_TYPE_COUNT];
    // The rest belongs to the effects that run the filter. The share of the filtered signal in the
    // output (0 - 1); the effects skip the filter while it is 0.
    f32 m_Mix;
    // The equaliser's switching envelope (snd::target::FxEQNX), in frames: the fade-in time left
    // (the mix rises over 4 frames), 1 while the band is on, the time left before the fade-out
    // starts, and the fade-out time left.
    f32 m_FadeInTime;
    f32 m_On;
    f32 m_HoldTime;
    f32 m_FadeOutTime;
    // The equaliser band's gain in decibels, and values copied from its data that the library does
    // not read.
    f32 m_Gain;
    f32 m_UserParams[2][8];
    // The lengths of the hold and the fade-out, in frames.
    s32 m_HoldFrames;
    s32 m_FadeOutFrames;
    // The band's gain with the back end's offset added, and a value the back end copies in every
    // frame that the library does not read.
    f32 m_CurrentGain;
    f32 m_UserValue;
};

// The history of one channel through a biquad section: the last two inputs and outputs.
struct BiQuadHistory {
    f32 x1 = 0.0f;
    f32 x2 = 0.0f;
    f32 y1 = 0.0f;
    f32 y2 = 0.0f;
};

}  // namespace coef
}  // namespace snd
