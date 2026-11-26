#pragma once

// snd::fx::FxSpectrum: the spectrum meter (class name from RTTI); snd::target::FxSpectrumNX is its
// back-end version. It collects the front pair's samples from the user effect in a ring, transforms
// 2048 of them at a time and measures the level of each semitone band from C1 up, in decibels.

#include "snd/fnd/unique_ptr.h"
#include "snd/fx/fft.h"
#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxSpectrum : public FxBase {
public:
    // The band edges (semitones from C1) and the bands between them.
    static const s32 EDGE_COUNT = 114;
    static const s32 BAND_COUNT = EDGE_COUNT - 1;
    // The samples the ring holds.
    static const u32 RING_SIZE = 0x4000;

    FxSpectrum(Manager* owner, const char* name, s32 type, s32 option);
    ~FxSpectrum() override;

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    // Copies the band levels (BAND_COUNT values, in decibels) to `levels`.
    virtual void GetLevels(s32* levels) {}
    // Empty in the front end and the back end.
    virtual void Reset() {}

    // Adds `count` samples to the ring, scaled to -1 - 1; nothing if they do not fit (0x71000adf7c).
    void AddSamples(const s32* samples, size_t count);
    // Transforms the next block of the ring into the spectrum: its maximum with `mode` 1, else the
    // sum divided by the blocks taken; the hold keeps every maximum (0x71000adfe4).
    void Analyze(s32 mode);
    // The level of each band: the spectrum's peak between its edges (0x71000ae1a8).
    void CalcLevels();

    // The frequency of the lowest edge (C1), and each edge as an index into the spectrum.
    f32 m_BaseFrequency;
    u32 m_Edges[EDGE_COUNT];
    s32 m_Levels[EDGE_COUNT];
    fnd::UniquePtr<FFT> m_FFT;
    u32 m_FFTSize;
    f32 m_SampleRate;
    fnd::UniquePtr<f32> m_Ring;
    fnd::UniquePtr<f32> m_Spectrum;
    fnd::UniquePtr<f32> m_Hold;
    // The imaginary part of the transform, and its magnitude.
    fnd::UniquePtr<f32> m_Imag;
    fnd::UniquePtr<f32> m_Magnitude;
    // Not read here.
    s32 m_Unused;
    // The window type passed to the transform.
    s32 m_Window;
    // The ring's read and write positions.
    s32 m_ReadPos;
    s32 m_WritePos;
    // Not read here.
    bool m_UnusedFlags[2];
    // The lowest level, in decibels.
    s32 m_Floor;
};

}  // namespace fx
}  // namespace snd
