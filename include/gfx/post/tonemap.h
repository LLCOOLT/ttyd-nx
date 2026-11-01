#pragma once

// gfx::post::Tonemap (RTTI name): the tone mapping and vignette pass. Only the parameters are
// decompiled so far; their names come from the property sets ("tonemap/triple", "vignette"), the
// rest of the members are not mapped yet.

#include "gfx/screen_space_obj.h"

namespace gfx {
namespace post {

class Tonemap : public ScreenSpaceObj {
public:
    // The curve of the "tonemap/triple" parameters.
    struct Curve {
        f32 m_MaxBrightness;        // 0x00
        f32 m_Contrast;             // 0x04
        f32 m_LinearSectionStart;   // 0x08
        f32 m_LinearSectionLength;  // 0x0c
        f32 m_BlackTightness;       // 0x10
        f32 m_BlackPedestal;        // 0x14
        f32 m_Exponent;             // 0x18
    };

    // The "vignette" parameters.
    struct Vignette {
        bool m_IsVisible = false;       // 0x00: "visible"
        s32 m_Type;                     // 0x04
        f32 m_Radius;                   // 0x08
        f32 m_Falloff;                  // 0x0c
        f32 m_Softness;                 // 0x10
        bool m_IsEllipse;               // 0x14: "ellipse"
        f32 m_DitherIntensity = 0.0f;   // 0x18
    };

    // The parameters (0x71009147fc).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_614[0x718 - 0x614];
    Curve m_Curve;         // 0x718
    Vignette m_Vignette;   // 0x734
};

}  // namespace post
}  // namespace gfx
