#pragma once

// gfx::post::Dof, the depth of field pass, and gfx::post::EventDof, the one the events drive (RTTI
// names). The parameter names come from the property set ("dof"); the other members are only
// mapped where the decompiled code uses them, with invented names (NAME_PROVENANCE.md).

#include "gfx/screen_space_obj.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"

namespace gfx {

class Camera;
namespace post {

class Dof : public ScreenSpaceObj {
public:
    explicit Dof(Manager& manager);  // 0x7100912390

    // The "dof" parameters (0x7100913664).
    void exchangeParams(ParamArchive& archive) override;
    void draw(CommandBuffer& buffer) override;  // 0x7100912d04
    // Writes the constant buffer (0x7100912be4).
    void calc() override;

    // The constant buffer (provisional names).
    struct Params {
        f32 m_NearStart;     // 0x00
        f32 m_NearScale;     // 0x04: one over the near range (at least 0.1)
        f32 m_FarStart;      // 0x08
        f32 m_FarScale;      // 0x0c: one over the far range (at least 0.1)
        f32 m_CameraNear;    // 0x10
        f32 m_CameraFar;     // 0x14
        f32 m_BlurSize;      // 0x18
        f32 m_FarDiagonal;   // 0x1c: the far start times 1.4142
    };

    void setNearRange(f32 start, f32 end) {
        m_NearStart = start;
        m_NearEnd = end;
    }
    void setFarRange(f32 start, f32 end) {
        m_FarStart = start;
        m_FarEnd = end;
    }

    u8 pad_614[0x618 - 0x614];
    Camera* m_Camera;                            // 0x618: whose near and far planes calc passes on
    u8 pad_620[0x660 - 0x620];
    UniformBuffer m_ParamBuffer;                 // 0x660: Params
    u8 pad_700[0x780 - 0x700];
    nn::gfx::DepthStencilState m_StencilWrite;   // 0x780: back faces write 1 where the depth test passes
    nn::gfx::DepthStencilState m_NoDepth;        // 0x79c: no depth or stencil test
    u8 pad_7b8[0x8b8 - 0x7b8];
    f32 m_NearStart;              // 0x8b8
    f32 m_NearEnd;                // 0x8bc
    f32 m_FarStart;               // 0x8c0
    f32 m_FarEnd;                 // 0x8c4
    f32 m_BlurSize;               // 0x8c8
    bool m_OnlyFarOptimization;   // 0x8cc
    u8 pad_8cd[0x8e0 - 0x8cd];
    bool m_IgnoresTranslucent;    // 0x8e0: set by the Dof_SetEnableIgnoreTranslucent native
};

class EventDof : public Dof {
public:
    // Exchanges nothing (0x71009138d8).
    void exchangeParams(ParamArchive& archive) override;
};

}  // namespace post
}  // namespace gfx
