#pragma once

// gfx::ModelTranslucentRenderer (RTTI: gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618):
// resolves the translucent models ("forward"/"resolve_translucent" shaders, options "phase" 0 to
// 2) that have a gfx::ModelTranslucentComponent. Only the members that decompiled code uses are
// mapped; their names are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/command_buffer.h"
#include "gfx/finalizer.h"
#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class Camera;
class ColorBuffer;
class DepthBuffer;
class Renderer;
class SceneObj;

// What a ModelTranslucentComponent shares with its copies (RTTI: the shared pointer's control
// block). Only the members its owner's destructor finalizes are mapped.
class ModelTranslucentCtrl {
public:
    ModelTranslucentCtrl();                       // 0x7100a891b8
    // FAKE: always_inline, so that it is inlined at every use, as in main.
    __attribute__((always_inline)) ~ModelTranslucentCtrl() {
        if (m_Memory != nullptr) {
            m_Finalizer.finalize();
            m_Memory->destroy();
            m_Memory = nullptr;
            for (UniformBuffer& uniform : m_Uniforms) {
                uniform.finalize();
            }
        }
    }
    void initialize(models::DefaultObj* model);  // 0x7100a89304
    // Adds a function that may change the opacity (0x7100a89598).
    void addAlphaModifier(const std::function<void(f32*)>& modifier);

    // What ModelTranslucentComponent::attach is given and does not read (names provisional, after
    // ModelReflectionCtrl::InitArg).
    struct InitArg {
        void* m_Target = nullptr;    // 0x00
        s32 m_Counts[2] = {1, 1};    // 0x08
    };

    // m_Alpha with every modifier applied (inlined into its users).
    f32 calcAlpha() const {
        f32 alpha = m_Alpha;
        for (const std::function<void(f32*)>& modifier : m_AlphaModifiers) {
            modifier(&alpha);
        }
        return alpha;
    }

    Finalizer m_Finalizer;        // 0x000
    class ModelTranslucentRenderer* m_Renderer = nullptr;  // 0x018: "ModelTranslucentRenderer"
    // 0: the model's screen rectangle and colours (0x60 bytes), 1: the opacity (0x10 bytes).
    UniformBuffer m_Uniforms[2];  // 0x020
    s32 m_UpdatedFrame = 0;       // 0x160: the frame counter of the last calc
    // The model is drawn opaque: CalcModelAlpha takes 1 instead of m_Alpha.
    bool m_IsOpaque = false;      // 0x164
    // The opacity decides whether the model is drawn translucent.
    bool m_UsesAlpha = true;      // 0x165
    u8 pad_166[0x168 - 0x166];
    // The translucency's opacity (DefaultObj::setTranslucentOpacity sets it as m_Opacity).
    // FIXME: one member under two names.
    union {
        f32 m_Alpha = 1.0f;       // 0x168
        f32 m_Opacity;
    };
    u8 pad_16c[0x170 - 0x16c];
    nn::util::Vector3f m_BlendColor;  // 0x170 (chr::SetTranslucentBlendColor)
    // The colour and its alpha the second chr::SetTranslucentBlendColor sets.
    nn::util::Vector3f m_AlphaBlendColor;  // 0x180
    f32 m_BlendAlpha = 0.0f;               // 0x190
    s32 m_TargetWidth = 0;                 // 0x194: of m_Target
    s32 m_TargetHeight = 0;                // 0x198
    u8 pad_19c[0x1a0 - 0x19c];
    util::TextureSet m_Target;             // 0x1a0: what the model is drawn into
    // The part of the screen the model covers: scale and offset (calc).
    f32 m_ScreenScale[2] = {1.0f, 1.0f};   // 0x238
    f32 m_ScreenOffset[2] = {0.0f, 0.0f};  // 0x240
    GpuMemory* m_Memory = nullptr;          // 0x248: what the texture is in
    // Each draws the model translucent even when it is opaque.
    bool m_ForceTranslucent[2] = {};       // 0x250
    u8 pad_252[0x258 - 0x252];
    // Each may change the opacity CalcModelAlpha computes.
    std::vector<std::function<void(f32*)>> m_AlphaModifiers;  // 0x258
};
static_assert(offsetof(ModelTranslucentCtrl, m_BlendAlpha) == 0x190, "ModelTranslucentCtrl layout");
static_assert(offsetof(ModelTranslucentCtrl, m_AlphaModifiers) == 0x258, "ModelTranslucentCtrl layout");
static_assert(sizeof(ModelTranslucentCtrl::InitArg) == 0x10, "ModelTranslucentCtrl::InitArg layout");
static_assert(offsetof(ModelTranslucentCtrl::InitArg, m_Counts) == 0x8, "ModelTranslucentCtrl::InitArg layout");

// The component of a model drawn by ModelTranslucentRenderer (RTTI name).
class ModelTranslucentComponent : public ModelComponent {
public:
    static const u16 KIND = 7;

    ~ModelTranslucentComponent() override;  // 0x7100a89834

    // Draws the model's translucent pass (0x7100a8a588; the element DefaultObj::collect adds as
    // "modelTranslucent").
    void drawTranslucent(CommandBuffer& buffer);

    // Takes the renderer called "ModelTranslucentRenderer" (inlined into DefaultObj::getComponent).
    // FAKE: out of line in src/gfx/model_translucent_component.cpp: a constructor inline where it
    // is used gives that unit an available_externally copy of the vtable, which then loses
    // dso_local and the destructors reach it through the GOT instead of directly.
    ModelTranslucentComponent();
    // Makes the shared settings for `model` (0x7100a891b8 builds them, 0x7100a89304 sets them up;
    // inlined into DefaultObj::getComponent).
    inline void attach(models::DefaultObj* model);
    // The same, sharing `source`'s settings when there is one (0x7100a89b38).
    void attach(models::DefaultObj* model, const ModelTranslucentComponent* source,
                const ModelTranslucentCtrl::InitArg& arg = ModelTranslucentCtrl::InitArg());

    // Updates the model's screen rectangle and opacity buffers once a frame (slot 2,
    // 0x7100a89d08).
    void calc() override;
    // Binds the opacity buffer for the shader variants 0xb and 0xc (slot 3, 0x7100a8a3cc).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    // Whether the model is drawn translucent this frame (0x7100a89c58).
    bool isTranslucent() const;
    // Binds the screen rectangle buffer to slot 0xb of the vertex and pixel stages (0x7100a8a4f0).
    void bindUniforms(CommandBuffer& buffer);
    // Makes the viewport the size of the texture the model is drawn into (0x7100a8a684).
    void setTargetViewport(CommandBuffer& buffer);

    std::shared_ptr<ModelTranslucentCtrl> m_Ctrl;  // 0x08
    models::DefaultObj* m_Model = nullptr;          // 0x18
    class ModelTranslucentRenderer* m_Renderer = nullptr;  // 0x20
};
static_assert(sizeof(ModelTranslucentComponent) == 0x28, "ModelTranslucentComponent layout");
static_assert(offsetof(ModelTranslucentComponent, m_Ctrl) == 0x8, "ModelTranslucentComponent layout");
static_assert(offsetof(ModelTranslucentComponent, m_Renderer) == 0x20, "ModelTranslucentComponent layout");

class ModelTranslucentRenderer : public ScreenSpaceObj, private UtilMixin {
public:
    static const s32 PHASE_COUNT = 3;

    explicit ModelTranslucentRenderer(Manager& manager);  // 0x7100a87e40
    ~ModelTranslucentRenderer() override;                 // 0x7100a88b54

    void calc() override;                       // 0x7100a885bc (empty)
    void draw(CommandBuffer& buffer) override;  // 0x7100a885c0
    bool onEvent(s32 event, const void* arg) override;  // 0x7100a88b4c (returns false)
    // Finalizes the states and hands the object to the manager's delayed deletion (0x7100a88468).
    bool destroy() override;

    std::shared_ptr<Shader> m_Shaders[PHASE_COUNT];  // 0x630: option "phase" 0, 1 and 2
    nn::gfx::RasterizerState m_Rasterizer;           // 0x660
    nn::gfx::DepthStencilState m_DepthTestWrite;     // 0x690
    nn::gfx::DepthStencilState m_DepthWrite;         // 0x6ac: writes without testing
    nn::gfx::DepthStencilState m_NoDepth;            // 0x6c8
    u8 pad_6e4[0x6e8 - 0x6e4];
    nn::gfx::BlendState m_Blend;                     // 0x6e8
    DepthBuffer* m_DepthTarget = nullptr;            // 0x710: the manager's "full_d24s8"
    // The colour buffer the models are drawn into before they are resolved (set by the owner).
    ColorBuffer** m_ColorTarget = nullptr;           // 0x718
    util::Sampler m_Sampler;                         // 0x720
    Renderer* m_Renderer;                            // 0x7a0: the manager's
    SceneObj* m_Scene = nullptr;                     // 0x7a8: whose models are resolved
    Camera* m_Camera = nullptr;                      // 0x7b0
};
static_assert(sizeof(ModelTranslucentRenderer) == 0x7c0, "ModelTranslucentRenderer layout");
static_assert(offsetof(ModelTranslucentRenderer, m_Shaders) == 0x630, "ModelTranslucentRenderer layout");
static_assert(offsetof(ModelTranslucentRenderer, m_DepthTarget) == 0x710, "ModelTranslucentRenderer layout");
static_assert(offsetof(ModelTranslucentRenderer, m_Camera) == 0x7b0, "ModelTranslucentRenderer layout");

}  // namespace gfx
