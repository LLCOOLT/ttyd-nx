#pragma once

// gfx::post::Dof, the depth of field pass, and gfx::post::EventDof, the one the events drive (RTTI
// names). The parameter names come from the property set ("dof"); the other members are only
// mapped where the decompiled code uses them, with invented names (NAME_PROVENANCE.md).

#include <stddef.h>
#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"

namespace gfx {

class Camera;
namespace post {

// The targets of the depth of field's blur, at the screen's size (RTTI name, from
// std::shared_ptr<gfx::post::DofBuffer>; wld::GfxObj builds it and hands it to both Dof objects).
// Member names are invented.
struct DofBuffer {
    // Made by wld::GfxObj::initialize (std::make_shared); creates the targets (inlined there).
    explicit DofBuffer(Manager* manager);
    ~DofBuffer() { m_Coc->finalize(); }

    Manager* m_Manager;                   // 0x00
    std::unique_ptr<ColorBuffer> m_Coc;   // 0x08: the CoC pass's target (R16G16 float: depth key, coc)
    ColorBuffer* m_Blur1;                  // 0x10: the first blur's target ("full_r11g11b10")
};
static_assert(sizeof(DofBuffer) == 0x18, "DofBuffer layout");
static_assert(offsetof(DofBuffer, m_Blur1) == 0x10, "DofBuffer layout");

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

    ~Dof() override;  // 0x71009138ec
    // Event 0 (the screen size changed): resizes the blur buffer (0x71009135dc).
    bool onEvent(s32 event, const void* arg) override;

    // The shaders of the passes ("posteft/dof" phases 0 to 3): the far-only stencil mask, the CoC
    // pass, the first blur and the second blur, which also writes the frame.
    static const s32 SHADER_COUNT = 4;
    enum {
        SHADER_MASK,
        SHADER_COC,
        SHADER_BLUR1,
        SHADER_BLUR2,
    };

    u8 pad_614[0x618 - 0x614];
    Camera* m_Camera;                            // 0x618: whose near and far planes calc passes on
    std::shared_ptr<Shader> m_Shaders[SHADER_COUNT];  // 0x620
    UniformBuffer m_ParamBuffer;                 // 0x660: Params
    util::Sampler m_Sampler;                     // 0x700
    nn::gfx::DepthStencilState m_StencilWrite;   // 0x780: back faces write 1 where the depth test passes
    nn::gfx::DepthStencilState m_NoDepth;        // 0x79c: no depth or stencil test
    nn::gfx::RasterizerState m_MaskRasterizer;   // 0x7b8: of the far-only mask's box
    nn::gfx::Buffer m_VertexBuffer;              // 0x7e8: the far-only mask's box (0xc bytes a vertex)
    nn::gfx::Buffer m_IndexBuffer;               // 0x830
    s32 m_VertexCount;                           // 0x878
    s32 m_IndexCount;                            // 0x87c
    util::VertexLayout m_VertexLayout;           // 0x880
    f32 m_NearStart;              // 0x8b8
    f32 m_NearEnd;                // 0x8bc
    f32 m_FarStart;               // 0x8c0
    f32 m_FarEnd;                 // 0x8c4
    f32 m_BlurSize;               // 0x8c8
    bool m_OnlyFarOptimization;   // 0x8cc
    u8 pad_8cd[0x8d0 - 0x8cd];
    std::shared_ptr<DofBuffer> m_Buffer;  // 0x8d0: the blur's targets, shared with wld::GfxObj
};
static_assert(sizeof(Dof) == 0x8e0, "Dof layout");
static_assert(offsetof(Dof, m_Camera) == 0x618, "Dof layout");
static_assert(offsetof(Dof, m_VertexCount) == 0x878, "Dof layout");
static_assert(offsetof(Dof, m_Buffer) == 0x8d0, "Dof layout");
static_assert(sizeof(Dof::Params) == 0x20, "Dof::Params layout");
static_assert(offsetof(Dof::Params, m_FarDiagonal) == 0x1c, "Dof::Params layout");

class EventDof : public Dof {
public:
    // Inlined into wld::GfxObj::initialize ("EventDOF").
    explicit EventDof(Manager& manager) : Dof(manager) { m_IgnoresTranslucent = false; }
    // Exchanges nothing (0x71009138d8).
    void exchangeParams(ParamArchive& archive) override;
    // Event 1 hides the object as the scripts' Disable does (0x71009138b8).
    bool onEvent(s32 event, const void* arg) override;
    // Draws unless the translucent models are to be left sharp (0x71009138dc).
    void draw(CommandBuffer& buffer) override;

    // wld::GfxObj::initialize allocates 0x8e0 bytes for a Dof and 0x8f0 for an EventDof.
    bool m_IgnoresTranslucent;  // 0x8e0: set by the Dof_SetEnableIgnoreTranslucent native
};
static_assert(sizeof(EventDof) == 0x8f0, "EventDof layout");
static_assert(offsetof(EventDof, m_IgnoresTranslucent) == 0x8e0, "EventDof layout");

}  // namespace post
}  // namespace gfx
