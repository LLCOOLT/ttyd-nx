#pragma once

// snd::fx::FFT: the sound library's fast Fourier transform (a plain class; the name is invented). It
// keeps a window, a sine table and a bit-reversal table for one transform size; the spectrum meter
// (snd::fx::FxSpectrum) and the FFT analysis (nn::atk::FxFFT) use it.

#include "snd/fnd/unique_ptr.h"
#include "types.h"

namespace snd {
namespace fx {

class FFT {
public:
    // (0x71000a9d3c)
    FFT();
    // (0x71000a9d50)
    ~FFT();

    // Makes the tables for `size` points and the window of type `window` (0x71000a9e28).
    void Initialize(s32 size, s32 window);
    // Windows `real` and transforms it in place, with `imag` as the imaginary part (0x71000aad08).
    void Transform(f32* real, f32* imag);
    // The magnitude of the first half of the spectrum, scaled by 2 / size (0x71000aae94).
    void GetMagnitude(f32* out, const f32* real, const f32* imag);
    // Fills the window with type `type` (1 Hann, 2 Hamming, 3 Blackman, 4 Blackman-Harris, 5 flat
    // top, otherwise rectangular) and keeps its mean (0x71000aa288).
    void MakeWindow(s32 type);

    // The number of points.
    s32 m_Size;
    fnd::UniquePtr<f32> m_Window;
    // The sum of the window, which the windowed samples are divided by.
    f32 m_WindowSum;
    fnd::UniquePtr<f32> m_SinTable;
    fnd::UniquePtr<s32> m_BitReverse;
};

}  // namespace fx
}  // namespace snd
