#pragma once

// gfx::post::Bloom (RTTI: `gfx::post::Bloom : gfx::ScreenSpaceObj, private gfx::UtilMixin`), the
// bloom pass. Only the parameters are decompiled so far; their names come from the property set
// ("bloom"), the rest of the members are not mapped yet.

#include "gfx/screen_space_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {
namespace post {

class Bloom : public ScreenSpaceObj, private UtilMixin {
public:
    // How the blur is computed: "expensiveOption" is the expensive quality.
    enum Quality {
        QUALITY_EXPENSIVE = 0,
        QUALITY_CHEAP = 1,
    };

    // The "bloom" parameters (0x7100911a04).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_630[0x1258 - 0x630];
    f32 m_Threshold;              // 0x1258
    f32 m_Power;                  // 0x125c
    f32 m_CustomThreshold;        // 0x1260
    f32 m_CustomPower;            // 0x1264
    f32 m_BlendFactor;            // 0x1268
    bool m_IsMaskBinarization;    // 0x126c
    bool m_EnablesFastMode;       // 0x126d
    bool m_EnablesBloom;          // 0x126e
    bool m_EnablesSmoothFilter;   // 0x126f
    u8 pad_1270[0x12f0 - 0x1270];
    s32 m_Quality;                // 0x12f0: a Quality
    u8 pad_12f4[0x1308 - 0x12f4];
    bool m_UsesMeshBloomMask;     // 0x1308: "meshBloomMask"
};

}  // namespace post
}  // namespace gfx
