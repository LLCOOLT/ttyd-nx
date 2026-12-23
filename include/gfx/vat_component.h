#pragma once

// gfx::VatComponent: plays a vertex animation texture on one shape of a model (RTTI name; the
// shape's "TotalFrame" user data gives the length). Member names are invented
// (NAME_PROVENANCE.md).

#include "gfx/model_component.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "types.h"

namespace gfx {

class VatComponent : public ModelComponent, private UtilMixin {
public:
    // The key of the component in gfx::ModelObj::m_Components.
    static const u16 KIND = 0x32;

    VatComponent();            // 0x71009ed214
    ~VatComponent() override;  // 0x71009ed328

    // Advances the frame while playing and writes the speed, the frame count and the frame to
    // the effect parameters of every shape (0x71009ed4e8).
    void calc() override;
    // Binds the sampler to the "_vp0"/"_vr0" textures of the shape's material (0x71009ed63c).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    // Attaches the component to shape `shapeIndex` of `model` and reads the "TotalFrame" user
    // data of its material (0x71009ed78c; name invented).
    void attach(models::DefaultObj* model, s32 shapeIndex);
    // Whether the animation has reached its end in the direction it plays (name invented).
    bool isEnd() const { return m_Speed < 0.0f ? m_Frame <= 0.0f : m_Frame >= m_LastFrame; }

    models::DefaultObj* m_Model = nullptr;  // 0x20
    util::Sampler m_Sampler;                // 0x28: point sampling, repeating
    f32 m_TotalFrame = 0.0f;                // 0xa8
    f32 m_Speed = 1.0f;                     // 0xac
    f32 m_Frame = 0.0f;                     // 0xb0
    f32 m_LastFrame;                        // 0xb4
    s32 m_ShapeIndex = -1;                  // 0xb8
    bool m_IsPlaying = false;               // 0xbc
    f32 m_Time = 0.0f;                      // 0xc0: seconds played, scaled by the speed
};
static_assert(sizeof(VatComponent) == 0xc8, "VatComponent layout");
static_assert(offsetof(VatComponent, m_Model) == 0x20, "VatComponent layout");
static_assert(offsetof(VatComponent, m_Time) == 0xc0, "VatComponent layout");

}  // namespace gfx
