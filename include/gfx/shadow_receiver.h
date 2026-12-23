#pragma once

// gfx::ShadowReceiver (RTTI: `gfx::ShadowReceiver : gfx::ScreenSpaceObj, private
// gfx::UtilMixin`): applies the shadows to the scene with the "receive_shadow"/"receive_shadows"
// shader, one variation per combination of its eleven options. The parameter names come from the
// property set ("receiveShadow"); `_writeDisableSunShadowMask` from a lambda's RTTI; the other
// member names are invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_VectorApi.h"

namespace gfx {

class Camera;
class ColorBuffer;
class SceneObj;

class ShadowReceiver : public ScreenSpaceObj, private UtilMixin {
public:
    // The shader options, one bit each of the variation index (in this order).
    static const s32 OPTION_COUNT = 11;
    static const s32 SHADER_COUNT = 1 << OPTION_COUNT;

    // What the constant buffer holds (0x3c bytes; names invented).
    struct Constants {
        // The visible point lights' positions by slot, w 1 (zero when none).
        nn::util::Float4 m_PointLights[2];  // 0x00
        // x: 1 less m_SunShadowDarkness percent, y: 1 less m_PointLightShadowDarkness percent,
        // z: m_NormalOffsetBias, w: m_SunShadowToOcclusion percent.
        nn::util::Float4 m_Darkness;  // 0x20
        // Half a texel of the "SSAO" object's occlusion.
        nn::util::Float2 m_OcclusionTexel;  // 0x30
        f32 m_OmniShadowBias;    // 0x38
    };

    explicit ShadowReceiver(Manager& manager);  // 0x7100961068
    ~ShadowReceiver() override;                 // 0x71009620c8

    // Finds the visible local lights and writes the constants (0x71009623e0).
    void calc() override;
    void draw(CommandBuffer& buffer) override;                    // 0x71009627dc
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x71009627e8
    // Empty (0x7100962808, 0x7100962804).
    void prepareDraw() override;
    void drawPost(CommandBuffer& buffer) override;
    // Event 10 marks the next draw as the one after the reflection (0x7100963a58).
    bool onEvent(s32 event, const void* arg) override;
    // The "receiveShadow" parameters (0x7100963a78). Three of them are the renderer's.
    void exchangeParams(ParamArchive& archive) override;
    // Draws the receivers' shadows; draw passes -1 and false, drawMain its task index and false,
    // the after-reflection copy -1 and true (0x710096280c; provisional name).
    void drawEx(CommandBuffer& buffer, s32 taskIndex, bool afterReflection);
    // Loads the variation for the lights and settings in use (0x7100963984; provisional name and
    // parameter names).
    void loadShader(CommandBuffer& buffer, bool sunStatic, bool sunDynamic, bool localLights, s32 omniMode,
                    bool usesSsao);
    // Draws the stencil mask of the elements that take no sun shadow; returns whether any were
    // drawn (only inlined copies exist).
    bool _writeDisableSunShadowMask(CommandBuffer& buffer, int taskIndex, bool afterReflection) const;

    const Camera* m_Camera = nullptr;                   // 0x630: whose view the lights are tested against
    SceneObj* m_Scene = nullptr;                        // 0x638: whose elements make the sun shadow mask
    std::shared_ptr<Shader> m_Shaders[SHADER_COUNT];    // 0x640: "receive_shadow"/"receive_shadows"
    std::shared_ptr<Shader> m_PassShader;               // 0x8640: "filter"/"pass"
    ColorBuffer* m_ColorTarget = nullptr;               // 0x8650: the manager's "full_r8g8b8a8"
    UniformBuffer m_Constants;                          // 0x8658: a Constants
    util::Sampler m_LinearSampler;                      // 0x86f8
    util::Sampler m_PointSampler;                       // 0x8778
    // The depth-stencil states, each built twice: [0] for the base pass, [1] with stencil bit 3 in the masks.
    nn::gfx::DepthStencilState m_AllRef80States[2];      // 0x87f8: read mask 0xa1, reference 0x80
    nn::gfx::DepthStencilState m_AllRef20States[2];      // 0x8830: read mask 0xa1, reference 0x20
    nn::gfx::DepthStencilState m_AllRef00States[2];      // 0x8868: read mask 0xa1, reference 0
    nn::gfx::DepthStencilState m_SecondBitStates[2];     // 0x88a0: only the second stencil bit
    nn::gfx::DepthStencilState m_LitStates[2];           // 0x88d8: read mask 0x41, reference 0x40
    nn::gfx::DepthStencilState m_BaseStates[2];          // 0x8910: read mask 0x01, reference 0
    nn::gfx::DepthStencilState m_HighRef80States[2];     // 0x8948: read mask 0x81, reference 0x80
    nn::gfx::DepthStencilState m_HighRef00States[2];     // 0x8980: read mask 0x81, reference 0
    nn::gfx::DepthStencilState m_MidRef00States[2];      // 0x89b8: read mask 0x21, reference 0
    nn::gfx::DepthStencilState m_MidRef20States[2];      // 0x89f0: read mask 0x21, reference 0x20
    nn::gfx::DepthStencilState m_MaskWriteState;        // 0x8a28: writes stencil bit 0
    u8 pad_8a44[0x8a48 - 0x8a44];
    nn::gfx::BlendState m_MaskBlend;                    // 0x8a48
    nn::gfx::DepthStencilState m_MaskTestState;         // 0x8a70: tests stencil bit 3
    // What calc found this frame.
    bool m_HasLocalLights;                              // 0x8a8c
    bool m_UsesPointLight[2];                           // 0x8a8d: by the light's slot
    bool m_UsesSpotLight[2];                            // 0x8a8f
    bool m_UsesDisableSunShadowMask;          // 0x8a91
    bool m_IsAfterReflection;                 // 0x8a92: set by event 10, cleared by calc
    s32 m_SunShadowDarkness;                  // 0x8a94
    s32 m_PointLightShadowDarkness;           // 0x8a98
    f32 m_OmniShadowBias;                     // 0x8a9c
    s32 m_SunShadowToOcclusion;               // 0x8aa0
    bool m_ReversesPeraCharaNormalOffset;     // 0x8aa4
    bool m_ReceivesSunDynamicOnBase;          // 0x8aa5
    // "normalOffsetScaleParams": x is 1 to scale, y and z the scales, w the bias less 0.2.
    bool m_ScalesNormalOffset;                // 0x8aa6
    f32 m_NormalOffsetScale[2];               // 0x8aa8
    f32 m_NormalOffsetBias;                   // 0x8ab0
    // Unknown. calc loads m_NormalOffsetBias as 8 bytes (`ldr d`, the vector widened over these 4), so the
    // object's data runs past 0x8ab4 (operator new is given 0x8ac0).
    u8 pad_8ab4[0x8ab8 - 0x8ab4];
};
static_assert(sizeof(ShadowReceiver) == 0x8ac0, "ShadowReceiver layout");
static_assert(offsetof(ShadowReceiver, m_Camera) == 0x630, "ShadowReceiver layout");
static_assert(offsetof(ShadowReceiver, m_AllRef80States) == 0x87f8, "ShadowReceiver layout");
static_assert(offsetof(ShadowReceiver, m_MidRef20States) == 0x89f0, "ShadowReceiver layout");
static_assert(offsetof(ShadowReceiver, m_UsesDisableSunShadowMask) == 0x8a91, "ShadowReceiver layout");
static_assert(offsetof(ShadowReceiver, m_NormalOffsetBias) == 0x8ab0, "ShadowReceiver layout");
static_assert(sizeof(ShadowReceiver::Constants) == 0x3c, "ShadowReceiver::Constants layout");
static_assert(offsetof(ShadowReceiver::Constants, m_OmniShadowBias) == 0x38, "ShadowReceiver::Constants layout");

}  // namespace gfx
