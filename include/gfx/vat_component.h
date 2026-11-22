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

    // Not decompiled yet: slot 2 (0x71009ed4e8) advances the frame and writes it to every
    // material, slot 3 (0x71009ed63c) binds the sampler to the "_vp0"/"_vr0" textures, and
    // 0x71009ed78c attaches the component to a model's shape and reads its frame count.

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

}  // namespace gfx
