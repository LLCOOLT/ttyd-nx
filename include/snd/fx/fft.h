#pragma once

// snd::fx::FFT: the sound library's fast Fourier transform (a plain class). It
// keeps a window, a sine table and a bit-reversal table for one transform size; the spectrum meter
// (snd::fx::FxSpectrum) and the FFT analysis (nn::atk::FxFFT) use it.

#include "snd/fnd/unique_ptr.h"
#include "types.h"

namespace snd {
namespace fx {

class FFT {
public:
    /** The kinds of window: how the ends of a block of samples are faded before their frequencies are analysed. */
    enum Window {
        WINDOW_NONE,
        WINDOW_HANN,
        WINDOW_HAMMING,
        WINDOW_BLACKMAN,
        WINDOW_BLACKMAN_HARRIS,
        WINDOW_FLAT_TOP,
    };

    FFT();
    ~FFT();

    /** Makes the tables for `size` points and the window `window` (a Window). */
    void Initialize(s32 size, s32 window);
    /** Windows `real` and transforms it in place, with `imag` as the imaginary part. */
    void Transform(f32* real, f32* imag);
    /** The magnitude of the first half of the spectrum, scaled by 2 / size. */
    void GetMagnitude(f32* out, const f32* real, const f32* imag);
    /** Works out the window `type` (a Window) and its mean. */
    void MakeWindow(s32 type);

    // The number of points.
    s32 m_Size;
    fnd::UniquePtr<f32> m_Window;
    // The mean of the window, by which the windowed samples are divided.
    f32 m_WindowMean;
    fnd::UniquePtr<f32> m_SinTable;
    fnd::UniquePtr<s32> m_BitReverse;
};

}  // namespace fx
}  // namespace snd
