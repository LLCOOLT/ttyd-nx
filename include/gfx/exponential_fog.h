#pragma once

// gfx::ExponentialFog and the objects around it (RTTI names: gfx::ExponentialFog derives from
// gfx::ScreenSpaceObj, gfx::EventFog from gfx::ExponentialFog; gfx::ExponentialFogParamsObj keeps
// the fog parameters in a uniform buffer). Member names are invented (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include <cstddef>
#include <memory>

#include "gfx/render_obj.h"
#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class Camera;
class ExponentialFogParamsObj;

// The screen-space fog (parameter set "expfog"; the member names follow its parameters).
class ExponentialFog : public ScreenSpaceObj {
public:
    ExponentialFog(Manager& manager);  // 0x710038719c
    ~ExponentialFog() override;        // 0x71003887ec

    // Follows the screen size and writes the fog constants (0x71003877dc).
    void calc() override;
    // Draws the fog over the frame buffer with the shader its two switches pick (0x7100387b68).
    void draw(CommandBuffer& buffer) override;

    // Handles no event (0x7100387ed8).
    bool onEvent(s32 event, const void* arg) override;
    // The "expfog" parameters (0x7100387ee0); with "visible" off the others are left alone.
    void exchangeParams(ParamArchive& archive) override;
    // Hands the four rows calc wrote (distance, height, far clip, colour) to the parameter
    // object the model shaders read (new slot 15; 0x7100388218 fills its first four rows).
    virtual void writeParams(const float32x4_t& dist, const float32x4_t& height, const float32x4_t& clip,
                             const float32x4_t& color);

    // What the fog's own constant buffer holds (0x70 bytes, pixel slot 4).
    struct Block {
        float32x4_t m_Dist;       // 0x00: end / range, -1 / range, exponent, m_DistFogW
        float32x4_t m_Height;     // 0x10: the same for the height, then the start height
        float32x4_t m_Clip;       // 0x20: far Z clip
        float32x4_t m_Color;      // 0x30: colour and intensity
        float32x4_t m_Rotation[3];  // 0x40: the rotation from +Y to the fog's direction
    };

    // The fog parameters, as the shaders' constant buffer holds them.
    struct Params {
        f32 m_DistFogStart;            // 0x00
        f32 m_DistFogEnd;              // 0x04
        f32 m_DistFogExp;              // 0x08
        f32 m_DistFogW;                // 0x0c: 2 by default; no parameter sets it
        f32 m_HeightFogStart;          // 0x10
        f32 m_HeightFogEnd;            // 0x14
        f32 m_HeightFogExp;            // 0x18
        f32 m_HeightFogW;              // 0x1c: 2 by default; no parameter sets it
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
    Params m_Params;               // 0x620 (0x50 bytes: m_Color aligns it to 16)
    void* m_Reserved670 = nullptr;  // 0x670: cleared by the constructor; not traced
    Camera* m_Camera = nullptr;              // 0x678: the view the fog is drawn from
    ExponentialFogParamsObj* m_ParamsObj = nullptr;  // 0x680: where writeParams writes
    // The four programs of "exponential_fog", by apply_dist | apply_height << 1.
    std::shared_ptr<Shader> m_Shaders[4];    // 0x688
    UniformBuffer m_Uniform;                 // 0x6c8: a Block
    nn::gfx::Sampler m_Sampler;              // 0x768: of the depth texture
    nn::gfx::DescriptorSlot m_SamplerSlot;   // 0x7e0
    // Blend mode 1, used in place of the screen-space blend while m_Blend is set.
    nn::gfx::BlendState m_BlendState;        // 0x7e8
    bool m_DistFogEnable;          // 0x810
    bool m_HeightFogEnable;        // 0x811: "heightEnable"
};
static_assert(offsetof(ExponentialFog, m_Camera) == 0x678, "ExponentialFog layout");
static_assert(offsetof(ExponentialFog, m_Uniform) == 0x6c8, "ExponentialFog layout");
static_assert(offsetof(ExponentialFog, m_DistFogEnable) == 0x810, "ExponentialFog layout");
static_assert(sizeof(ExponentialFog::Block) == 0x70, "ExponentialFog::Block layout");
static_assert(offsetof(ExponentialFog::Block, m_Rotation) == 0x40, "ExponentialFog::Block layout");
static_assert(sizeof(ExponentialFog::Params) == 0x50, "ExponentialFog::Params layout");
static_assert(offsetof(ExponentialFog::Params, m_HeightFogW) == 0x1c, "ExponentialFog::Params layout");
static_assert(offsetof(ExponentialFog::Params, m_HeightFogAltitude) == 0x44, "ExponentialFog::Params layout");

// The fog the events drive (RTTI; its parameters are not exchanged).
class EventFog : public ExponentialFog {
public:
    // Inlined into wld::GfxObj::initialize: the event fog starts with its distance fog on.
    explicit EventFog(Manager& manager) : ExponentialFog(manager) { m_DistFogEnable = true; }
    ~EventFog() override;  // 0x71003889d4 (deleting)
    // Event 1 hides the fog as a script would (0x71003882a4).
    bool onEvent(s32 event, const void* arg) override;
    // Exchanges nothing (0x71003882c4).
    void exchangeParams(ParamArchive& archive) override;
    // The same as the base's, into the second four rows and the second flag (0x71003882c8).
    void writeParams(const float32x4_t& dist, const float32x4_t& height, const float32x4_t& clip,
                     const float32x4_t& color) override;
};

class ExponentialFogParamsObj : public RenderObj {
public:
    static const s32 PARAM_COUNT = 8;

    // The uniform block, as the pixel shaders read it (slot 6).
    struct Block {
        float32x4_t m_Params[PARAM_COUNT];  // 0x00
        float32x4_t m_Pulses;               // 0x80: the two one-frame flags as 0 or 1
    };

    explicit ExponentialFogParamsObj(Manager& manager);  // 0x7100388354
    ~ExponentialFogParamsObj() override;  // 0x710038856c

    // Finalizes the uniform buffer (0x710038865c).
    bool destroy() override;
    // Writes the parameters and the two flags into the next uniform buffer, then clears the
    // flags (0x71003886b0).
    void calc() override;
    // Binds the uniform buffer to the pixel shaders' slot 6 (0x7100388784).
    void draw(CommandBuffer& buffer) override;

    UniformBuffer m_Uniform;                  // 0x598
    // One-frame flags, cleared by calc: set when the fog (m_Pulse0) or the event fog (m_Pulse1)
    // wrote its rows this frame.
    bool m_Pulse0 = false;                    // 0x638
    bool m_Pulse1 = false;                    // 0x639
    // Rows 0-3 from gfx::ExponentialFog, 4-7 from gfx::EventFog (ExponentialFog::Block's first
    // four rows, with the switches in the third row's y, z and w).
    float32x4_t m_Params[PARAM_COUNT];        // 0x640
};
static_assert(sizeof(ExponentialFogParamsObj) == 0x6c0, "ExponentialFogParamsObj layout");
static_assert(offsetof(ExponentialFogParamsObj, m_Uniform) == 0x598, "ExponentialFogParamsObj layout");
static_assert(offsetof(ExponentialFogParamsObj, m_Params) == 0x640, "ExponentialFogParamsObj layout");
static_assert(sizeof(ExponentialFogParamsObj::Block) == 0x90, "ExponentialFogParamsObj::Block layout");
static_assert(offsetof(ExponentialFogParamsObj::Block, m_Pulses) == 0x80, "ExponentialFogParamsObj::Block layout");

}  // namespace gfx
