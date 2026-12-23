#pragma once

// gfx::DeferredCoating (RTTI names): draws the coating passes of the scene's elements after the
// deferred lighting: the rainbow coatings (shader types 0x11 and 0x12, nearest first) with the
// "Cmn_Lut_Rainbow2" lookup texture, and the elements of shader type 0x29. Member names are
// invented (NAME_PROVENANCE.md); the parameters have no names in main (exchangeParams only
// resets them), so theirs are provisional.

#include <string>

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class Camera;
class DepthBuffer;
class SceneObj;

class DeferredCoating : public RenderObj {
public:
    // The constants (0x40 bytes, slot 0xc of the pixel stage), filled by calc.
    struct Constants {
        f32 m_Time;              // 0x00
        f32 m_RainbowScale;      // 0x04
        f32 m_UsesRainbow;       // 0x08: 1 or 0
        u8 pad_c[0x10 - 0xc];
        f32 m_UsesSpecular;      // 0x10: 1 or 0
        f32 m_SpecularPower;     // 0x14
        f32 m_Intensity;         // 0x18
        u8 pad_1c[0x20 - 0x1c];
        f32 m_Color[3];          // 0x20
        f32 m_Saturation;        // 0x2c: the percentage, as a fraction
        f32 m_UsesFresnel;       // 0x30: 1 or 0
        f32 m_Fresnel[2];        // 0x34
        f32 m_FresnelBias;       // 0x3c
    };

    explicit DeferredCoating(Manager& manager);  // 0x71003ab3f0
    ~DeferredCoating() override;                 // 0x71003aba14

    // Nothing to wait for: the caller may delete the object at once (0x71003acaa8).
    bool destroy() override;
    // Looks the lookup texture up until it is found, advances the time and writes the constants
    // (0x71003abcac).
    void calc() override;
    void draw(CommandBuffer& buffer) override;          // 0x71003abe20
    bool onEvent(s32 event, const void* arg) override;  // 0x71003aca0c: false
    // Puts the parameters back to their defaults when the archive is read (0x71003aca14).
    void exchangeParams(ParamArchive& archive) override;

    // Puts the parameters (except the time) back to their defaults (inlined into the constructor
    // and exchangeParams).
    void _resetParams();
    void foremostCoating(CommandBuffer& buffer);

    SceneObj* m_Scene = nullptr;                  // 0x598: whose elements are drawn
    Camera* m_Camera = nullptr;                   // 0x5a0
    UniformBuffer m_Constants;                    // 0x5a8
    nn::gfx::DescriptorSlot m_RainbowLut;         // 0x648: "Cmn_Lut_Rainbow2"
    util::Sampler m_Sampler;                      // 0x650
    nn::gfx::BlendState m_Opaque;                 // 0x6d0: blend mode 0
    nn::gfx::BlendState m_Add;                    // 0x6f8: blend mode 2
    nn::gfx::BlendState m_Multiply;               // 0x720: blend mode 3
    nn::gfx::BlendState m_AddTwoTargets;          // 0x748: blend mode 2, two targets, the second blended
    nn::gfx::DepthStencilState m_DepthEqual;      // 0x770: tests equal, does not write
    nn::gfx::DepthStencilState m_DepthLessEqual;  // 0x78c: tests less or equal, writes
    // The coating's parameters (0x7a8-0x870; defaults from _resetParams).
    f32 m_Time = 0.0f;                         // 0x7a8: frames, wrapped at 60
    f32 m_RainbowScale = 0.0f;                 // 0x7ac: 0.3
    bool m_UsesSpecular = false;               // 0x7b0
    u8 pad_7b1[0x7c0 - 0x7b1];
    nn::util::Vector3fType m_Offset;           // 0x7c0: zero
    f32 m_SpecularPower;                       // 0x7d0: 0.04
    u8 pad_7d4[0x7e0 - 0x7d4];
    nn::util::Vector4fType m_Min;              // 0x7e0: -10 each
    f32 m_Intensity;                           // 0x7f0: 1
    u8 pad_7f4[0x800 - 0x7f4];
    nn::util::Vector4fType m_Max;              // 0x800: 10 each
    f32 m_Range[2];                            // 0x810: 0, 1
    u8 pad_818[0x820 - 0x818];
    nn::util::Vector4fType m_Scale;            // 0x820: one
    nn::util::Vector3fType m_Color = {{1.0f, 1.0f, 1.0f, 0.0f}};  // 0x830
    s32 m_Saturation = 0;                      // 0x840: a percentage
    bool m_UsesRainbow = false;                // 0x844
    u8 pad_845[3];
    // The fresnel settings grouped: the constructor stores the factors and the zeroed bias and
    // string (0x854-0x870) each addressed from the object, which a flat member list gives as
    // stores off one base (paired).
    struct {
        bool m_UsesFresnel = false;       // 0x848
        f32 m_Fresnel[2] = {0.7f, 0.8f};  // 0x84c
        f32 m_FresnelBias = 0.0f;         // 0x854
    };
    std::string m_EnvTexture;                  // 0x858: the "Environment" object's texture, if set
    DepthBuffer* m_Depth;                      // 0x870: "full_d24s8"
};
static_assert(sizeof(DeferredCoating) == 0x880, "DeferredCoating layout");
static_assert(offsetof(DeferredCoating, m_Scene) == 0x598, "DeferredCoating layout");
static_assert(offsetof(DeferredCoating, m_DepthEqual) == 0x770, "DeferredCoating layout");
static_assert(offsetof(DeferredCoating, m_Range) == 0x810, "DeferredCoating layout");
static_assert(offsetof(DeferredCoating, m_Depth) == 0x870, "DeferredCoating layout");
static_assert(sizeof(DeferredCoating::Constants) == 0x40, "DeferredCoating::Constants layout");
static_assert(offsetof(DeferredCoating::Constants, m_Saturation) == 0x2c, "DeferredCoating::Constants layout");
static_assert(offsetof(DeferredCoating::Constants, m_FresnelBias) == 0x3c, "DeferredCoating::Constants layout");

}  // namespace gfx
