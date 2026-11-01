#pragma once

// gfx::AuroraFilmRenderer (RTTI names): the aurora film, waterfall, pond and bubble blower
// surfaces. Only the slot 2 override and the parameters are decompiled so far; their names come
// from the property set ("aurora_film"), the rest of the members are not mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class AuroraFilmRenderer : public RenderObj, private UtilMixin {
public:
    // The "aurora_film" parameters.
    struct Params {
        nn::util::Vector3fType m_DiffuseColor;     // 0x00
        nn::util::Vector3fType m_DirLightColor;    // 0x10
        f32 m_Altitude;                            // 0x20
        f32 m_Azimuth;                             // 0x24
        f32 m_SpecularIblIntensity;                // 0x28
        u8 pad_2c[0x30 - 0x2c];
        f32 m_WaterFallDetailParams[2];            // 0x30
        f32 m_BubbleBlowerWaterFallAnmScale;       // 0x38
        bool m_BubbleBlowerEnablesShaderScroll;    // 0x3c
        f32 m_PondDetailParams[2];                 // 0x40
        f32 m_PondAnmScale;                        // 0x48
        f32 m_AuroraRepeat;                        // 0x4c
        f32 m_BubbleBlowerPondStartScrollOffset;   // 0x50
        f32 m_BubbleBlowerColorNoise[2];           // 0x54
        f32 m_BubbleBlowerShapeNoise[3];           // 0x5c
        u8 pad_68[0x6c - 0x68];
        f32 m_BubbleBlowerAnmScale;                // 0x6c
        f32 m_BubbleBlowerRepeat;                  // 0x70
        u8 pad_74[0x90 - 0x74];
        // The light direction from the azimuth and altitude.
        nn::util::Vector3fType m_DirLightDirection;  // 0x90
        bool m_WaterFallUsesUniqueDirLight;        // 0xa0: "waterFall_UseUniqueDirLight"
        bool m_PondUsesUniqueDirLight;             // 0xa1
        bool m_BubbleBlowerUsesUniqueDirLight;     // 0xa2
    };

    // Nothing to wait for: the caller may delete the object at once (0x71009d6458).
    bool destroy() override;
    // The "aurora_film" parameters (0x71009d605c).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_5b0[0x660 - 0x5b0];
    Params m_Params;  // 0x660
};

}  // namespace gfx
