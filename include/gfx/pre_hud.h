#pragma once

// gfx::PreHUD (RTTI name): the screen pass drawn before the HUD (its parameter set is "sharpen").
// It corrects the frame ("filter"/"correct", by sharpen variation and gamma type) and, while a
// transition runs (event 14), blurs a copy of it ("pre_hud") step by step and draws it over the
// screen. The parameter names come from the property set; the others are invented
// (NAME_PROVENANCE.md).

#include <cstring>
#include <memory>
#include <vector>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/sharpen_shaders.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class ColorBuffer;

// The static options of a shading model and the values each takes; build makes one shader per
// combination, the first option varying fastest (0x7100a8be74, 0x7100a8bfd0; names invented).
class ShaderVariations {
public:
    // A static option and the number of values it takes (0x18 bytes).
    struct Option {
        const char* m_Name;  // 0x00
        size_t m_Length;     // 0x08
        s32 m_Count;         // 0x10
    };
    // The option values of one combination while build walks them (0x8c bytes).
    struct Combination {
        s32 m_Index = 0;       // 0x00: of the shader in m_Shaders
        s32 m_Stride = 1;      // 0x04: the product of the counts of the options before
        s32 m_Depth = 0;       // 0x08: the number of values set
        s32 m_Values[32] = {};  // 0x0c

        // Gives the next option, which takes `count` values, the value `value`. Only inlined
        // copies exist: transfer_obj.cpp defines it, so a caller inlines it at the link.
        void add(s32 value, s32 count);
    };

    void addOption(const char* name, size_t length, s32 count);
    // Makes a shader of shading model `name` of `archive` for every combination, with its program
    // picked (0x7100a8bfd0).
    std::vector<std::shared_ptr<Shader>>& build(Manager* manager, const char* archive, size_t archiveLength,
                                                const char* name, size_t nameLength);
    std::vector<std::shared_ptr<Shader>>& build(Manager* manager, const char* archive, size_t archiveLength,
                                                const char* name) {
        return build(manager, archive, archiveLength, name, std::strlen(name));
    }
    // Gives every shader of the combinations from option `level` on its option values; at level 0
    // also picks the programs (0x7100a8c1b0).
    void setOptions(const Combination& combination, s32 level);

    std::vector<Option> m_Options;                   // 0x00
    std::vector<std::shared_ptr<Shader>> m_Shaders;  // 0x18: one per combination
    s32 m_Count = 1;                                 // 0x30: the number of combinations
};
static_assert(sizeof(ShaderVariations) == 0x38, "ShaderVariations layout");
static_assert(offsetof(ShaderVariations, m_Count) == 0x30, "ShaderVariations layout");
static_assert(sizeof(ShaderVariations::Option) == 0x18, "ShaderVariations::Option layout");
static_assert(offsetof(ShaderVariations::Option, m_Count) == 0x10, "ShaderVariations::Option layout");
static_assert(sizeof(ShaderVariations::Combination) == 0x8c, "ShaderVariations::Combination layout");
static_assert(offsetof(ShaderVariations::Combination, m_Values) == 0xc, "ShaderVariations::Combination layout");

class PreHUD : public ScreenSpaceObj {
public:
    // The correction's constants (0x20 bytes).
    struct Params {
        f32 m_Brightness;       // 0x00
        f32 m_RoundColorLimit;  // 0x04
        f32 m_Contrast;         // 0x08
        f32 m_Curve;            // 0x0c: from the brightness
        f32 m_InvWidth;         // 0x10
        f32 m_InvHeight;        // 0x14
        f32 m_Sharpen;          // 0x18
        f32 m_SharpenQuarter;   // 0x1c: (sharpen - 1) / 4
    };
    // A step of the blur (8 bytes): one of the two is the texel size.
    struct BlurStep {
        f32 m_X;  // 0x00
        f32 m_Y;  // 0x04
    };

    explicit PreHUD(Manager& manager);  // 0x7100384984
    ~PreHUD() override;                 // 0x7100385728

    // Writes the constants and advances the transition (0x7100385c34).
    void calc() override;
    // Draws the pass, and every step of a transition at once when m_DrawsAllSteps (0x7100386040).
    void draw(CommandBuffer& buffer) override;
    // Clears the scene's colours while hidden (0x7100386b3c).
    void drawHidden(CommandBuffer& buffer) override;
    // Event 0 resizes the blur textures; 1 clears the SetSharpFilterExMode switch; 7 sets the fill
    // and brightness; 14 starts or ends a transition (0x7100386cc8).
    bool onEvent(s32 event, const void* arg) override;
    // The "sharpen" parameters (0x7100386f58); the limit is only written when it is not 1.
    void exchangeParams(ParamArchive& archive) override;

    // One pass of draw (0x71003860c0).
    void drawFilter(CommandBuffer& buffer);

    u8 pad_614[0x618 - 0x614];
    std::vector<std::shared_ptr<Shader>> m_CorrectShaders;  // 0x618: by gamma type * 4 + variation
    SharpenShaders m_SharpenShaders;                         // 0x630
    std::shared_ptr<Shader> m_Gauss9Shader;                  // 0x680: "fast_gauss9"
    std::shared_ptr<Shader> m_Gauss13Shader;                 // 0x690: "fast_gauss13"
    std::shared_ptr<Shader> m_FillShader;                    // 0x6a0: "fill_color"
    ColorBuffer* m_PreHudBuffer = nullptr;                   // 0x6b0: the shared "pre_hud" buffer
    util::TextureSet m_BlurTextures[2];                      // 0x6b8
    UniformBuffer m_ParamBuffer;                             // 0x7e8: Params
    UniformBuffer m_HorizontalBuffer;                        // 0x888: BlurStep
    UniformBuffer m_VerticalBuffer;                          // 0x928: BlurStep
    UniformBuffer m_FillBuffer;                              // 0x9c8: the fill colour
    util::Sampler m_Sampler;                                 // 0xa68
    nn::gfx::BlendState m_FillBlend;                         // 0xae8
    bool m_ClearsBlur = false;         // 0xb10: the blur textures are cleared on the next draw
    bool m_IsTransitioning = false;    // 0xb11
    s32 m_TransitionState = 0;         // 0xb14: 0 starting, 1 copying the frame, then blurring
    f32 m_PrevStep = 0.0f;             // 0xb18
    f32 m_Step = 0.0f;                 // 0xb1c
    f32 m_StepRate = 0.0f;             // 0xb20
    s32 m_StepCount = 0;               // 0xb24
    f32 m_SharpenStrength = 3.0f;      // 0xb28: reset to 3 when the parameters are read
    bool m_UsesSharpFilterExMode = false;  // 0xb2c: set by the SetSharpFilterExMode native
    bool m_UsesGamma = true;           // 0xb2d
    bool m_Fills = false;              // 0xb2e: the transition fades to the fill colour
    f32 m_FillAlpha = 0.0f;            // 0xb30
    bool m_HasBrightness = false;      // 0xb34: event 7, cleared by every calc
    f32 m_Brightness = 1.0f;           // 0xb38
    f32 m_RoundColorLimit = 1.0f;      // 0xb3c: "round_color_limit"
    f32 m_Contrast = 1.0f;             // 0xb40
    bool m_DrawsAllSteps = false;      // 0xb44
};
static_assert(sizeof(PreHUD) == 0xb50, "PreHUD layout");
static_assert(offsetof(PreHUD, m_CorrectShaders) == 0x618, "PreHUD layout");
static_assert(offsetof(PreHUD, m_ParamBuffer) == 0x7e8, "PreHUD layout");
static_assert(offsetof(PreHUD, m_ClearsBlur) == 0xb10, "PreHUD layout");
static_assert(offsetof(PreHUD, m_UsesGamma) == 0xb2d, "PreHUD layout");
static_assert(offsetof(PreHUD, m_DrawsAllSteps) == 0xb44, "PreHUD layout");
static_assert(sizeof(PreHUD::Params) == 0x20, "PreHUD::Params layout");
static_assert(offsetof(PreHUD::Params, m_SharpenQuarter) == 0x1c, "PreHUD::Params layout");
static_assert(sizeof(PreHUD::BlurStep) == 0x8, "PreHUD::BlurStep layout");
static_assert(offsetof(PreHUD::BlurStep, m_Y) == 0x4, "PreHUD::BlurStep layout");

}  // namespace gfx
