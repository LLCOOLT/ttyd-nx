#pragma once

// gfx::ExponentialFog and the objects around it (RTTI names: gfx::ExponentialFog derives from
// gfx::ScreenSpaceObj, gfx::EventFog from gfx::ExponentialFog; gfx::ExponentialFogParamsObj keeps
// the fog parameters in a uniform buffer). Member names are invented (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include "gfx/render_obj.h"
#include "gfx/screen_space_obj.h"
#include "gfx/uniform_buffer.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

// The screen-space fog (parameter set "expfog"; the member names follow its parameters). Only
// the event and parameter slots are decompiled so far.
class ExponentialFog : public ScreenSpaceObj {
public:
    ExponentialFog(Manager& manager);  // 0x710038719c

    // Handles no event (0x7100387ed8).
    bool onEvent(s32 event, const void* arg) override { return false; }
    // The "expfog" parameters (0x7100387ee0); with "visible" off the others are left alone.
    void exchangeParams(ParamArchive& archive) override;

    // The fog parameters, as the shaders' constant buffer holds them.
    struct Params {
        f32 m_DistFogStart;            // 0x00
        f32 m_DistFogEnd;              // 0x04
        f32 m_DistFogExp;              // 0x08
        u8 pad_0c[0x10 - 0x0c];
        f32 m_HeightFogStart;          // 0x10
        f32 m_HeightFogEnd;            // 0x14
        f32 m_HeightFogExp;            // 0x18
        u8 pad_1c[0x20 - 0x1c];
        f32 m_HeightFogFarZClip;       // 0x20
        s32 m_HeightFogStartType;      // 0x24
        s32 m_Blend;                   // 0x28
        f32 m_Intensity;               // 0x2c
        nn::util::Vector3fType m_Color;  // 0x30
        f32 m_HeightFogAzimuth;        // 0x40
        f32 m_HeightFogAltitude;       // 0x44
    };

    void setDistFogRange(f32 start, f32 end) {
        m_Params.m_DistFogStart = start;
        m_Params.m_DistFogEnd = end;
    }

    u8 pad_614[0x620 - 0x614];
    Params m_Params;               // 0x620
    u8 pad_670[0x810 - 0x670];
    bool m_DistFogEnable;          // 0x810
    bool m_HeightFogEnable;        // 0x811: "heightEnable"
};

// The fog the events drive (RTTI; its parameters are not exchanged).
class EventFog : public ExponentialFog {
public:
    // Exchanges nothing (0x71003882c4).
    void exchangeParams(ParamArchive& archive) override;
};

class ExponentialFogParamsObj : public RenderObj {
public:
    static const s32 PARAM_COUNT = 8;

    // The uniform block, as the pixel shaders read it (slot 6).
    struct Block {
        float32x4_t m_Params[PARAM_COUNT];  // 0x00
        float32x4_t m_Pulses;               // 0x80: the two one-frame flags as 0 or 1
    };

    ~ExponentialFogParamsObj() override;  // 0x710038856c

    // Finalizes the uniform buffer (0x710038865c).
    bool destroy() override;
    // Writes the parameters and the two flags into the next uniform buffer, then clears the
    // flags (0x71003886b0).
    void calc() override;
    // Binds the uniform buffer to the pixel shaders' slot 6 (0x7100388784).
    void draw(CommandBuffer& buffer) override;

    UniformBuffer m_Uniform;                  // 0x598
    bool m_Pulse0;                            // 0x638: one-frame flags, cleared by calc
    bool m_Pulse1;                            // 0x639
    float32x4_t m_Params[PARAM_COUNT];        // 0x640: not traced further
};

}  // namespace gfx
