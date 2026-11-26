#pragma once

// nn::atk::FxFFT: the sound library's FFT analysis as a user effect (class name from RTTI; the library
// puts it in the audio toolkit's namespace). Each update it takes the front pair (with four or six
// channels, the mean of the front and rear pairs) into a ring and transforms the next 2048 samples
// into a spectrum, as snd::fx::FxSpectrum does in the front end.

#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"
#include "snd/fx/fft.h"

namespace nn {
namespace atk {

class FxFFT : public FxBase {
public:
    // The samples one update can take, and the samples the ring holds.
    static const int SAMPLE_COUNT = 0x800;
    static const uint32_t RING_SIZE = 0x1000;

    FxFFT();
    ~FxFFT() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // Adds `count` samples to the ring, scaled to -1 - 1; nothing if they do not fit.
    void AddSamples(const int32_t* samples, size_t count);
    // Transforms the next block of the ring into the spectrum: its maximum with `mode` 1, else the
    // sum divided by the blocks taken; the hold keeps every maximum (0x71000a9b30).
    void Analyze(int mode);
    // `value` in decibels, no lower than the floor (0x71000a9ce8).
    float ToDecibels(float value);

    snd::fnd::UniquePtr<int32_t> m_Samples;
    snd::fnd::UniquePtr<snd::fx::FFT> m_FFT;
    uint32_t m_FFTSize;
    float m_SampleRate;
    snd::fnd::UniquePtr<float> m_Ring;
    snd::fnd::UniquePtr<float> m_Spectrum;
    snd::fnd::UniquePtr<float> m_Hold;
    // The imaginary part of the transform, and its magnitude.
    snd::fnd::UniquePtr<float> m_Imag;
    snd::fnd::UniquePtr<float> m_Magnitude;
    snd::fnd::Mutex m_Mutex;
    // Not read here.
    int m_Unused;
    // The window type passed to the transform.
    int m_Window;
    // The ring's read and write positions.
    int m_ReadPos;
    int m_WritePos;
    // Not read here.
    bool m_UnusedFlags[2];
    // The lowest level, in decibels.
    int m_Floor;
};

}  // namespace atk
}  // namespace nn
