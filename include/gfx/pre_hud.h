#pragma once

// gfx::PreHUD (RTTI name): the screen pass drawn before the HUD (its parameter set is "sharpen").
// Only the parameters are decompiled so far; the parameter name comes from the property set, the
// rest of the members are not mapped yet.

#include "gfx/screen_space_obj.h"

namespace gfx {

class PreHUD : public ScreenSpaceObj {
public:
    // The "sharpen" parameters (0x7100386f58); the limit is only written when it is not 1.
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_614[0xb28 - 0x614];
    f32 m_SharpenStrength;   // 0xb28: reset to 3 when the parameters are read
    bool m_UsesSharpFilterExMode;  // 0xb2c: set by the SetSharpFilterExMode native
    u8 pad_b2d[0xb3c - 0xb2d];
    f32 m_RoundColorLimit;   // 0xb3c: "round_color_limit"
};

}  // namespace gfx
