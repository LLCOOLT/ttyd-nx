#pragma once

// gfx::HologramComponent (RTTI name): draws a model as a hologram, with the "chara"/"hologram"
// shader, at one of six levels with or without noise, and fades it in and out
// (chr::SetHologramEffectLevel, SetHologramEffectShow, SetHologramEffectHide). Member names are
// invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "types.h"

namespace gfx {

class HologramComponent : public ModelComponent {
public:
    static const u16 KIND = 0x2c;
    static const s32 LEVEL_COUNT = 6;
    // The size of the constants of the hologram's draw.
    static const size_t CONSTANTS_SIZE = 0x34;

    // The first eight shader constants of a level (copied whole; calc replaces the last with the
    // hide rate).
    struct ShaderParams {
        f32 m_Values[8];
    };

    // The look of one level, without or with noise (0x28 bytes).
    struct Level {
        f32 m_Values[2];          // 0x00: the constants after the position
        ShaderParams m_Shader;    // 0x08
    };

    // The constants of the hologram's draw (CONSTANTS_SIZE bytes).
    struct Constants {
        ShaderParams m_Shader;  // 0x00: the level's, the last value replaced by the hide rate
        f32 m_Position[3];      // 0x20: the model's translation
        f32 m_Values[2];        // 0x2c: the level's
    };

    HologramComponent();            // 0x7100951280
    ~HologramComponent() override;  // 0x71009514e0
    // Finds the "hologram" texture, advances the fade and writes the constants (0x710095163c).
    void calc() override;
    // Binds the shader, the texture and the constants for the draws of type 9 and 11
    // (0x7100951794).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    // Binds the component to `model` and gives it its constants; the model casts no shadow while
    // it is a hologram (inlined into DefaultObj::getComponent).
    inline void attach(models::DefaultObj* model);

    models::DefaultObj* m_Model = nullptr;      // 0x008
    std::shared_ptr<Shader> m_Shader;           // 0x010
    std::shared_ptr<Shader> m_FadeShader;       // 0x020: with the "modelfade_pass" option
    nn::gfx::DescriptorSlot m_TextureSlot;      // 0x030: the "hologram" texture, once found
    util::Sampler m_Sampler;                    // 0x038: repeating
    UniformBuffer m_UniformBuffer;              // 0x0b8
    s32 m_LevelIndex = 0;                       // 0x158: level * 2, plus 1 with noise
    bool m_UsesFadePass = true;                 // 0x15c
    f32 m_HideRate = 0.0f;                      // 0x160: 0 shown, 1 hidden
    f32 m_FadeElapsed = 0.0f;                   // 0x164: in milliseconds
    f32 m_FadeDuration = 0.0f;                  // 0x168: in milliseconds, 0 for none
    bool m_IsHiding = false;                    // 0x16c
    Level m_Levels[LEVEL_COUNT * 2] = {
        {{0.9f, 0.2f}, {{1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.6f, 0.4f}, {{0.03f, 0.5f, 0.33f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.85f, 0.3f}, {{0.1f, 1.0f, 0.01f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.6f, 0.5f}, {{0.03f, 0.5f, 0.33f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.8f, 0.4f}, {{0.1f, 1.0f, 0.01f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.6f, 0.6f}, {{0.03f, 0.5f, 0.33f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.75f, 0.5f}, {{0.1f, 1.0f, 0.01f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.6f, 0.8f}, {{0.03f, 0.5f, 0.33f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.7f, 0.7f}, {{0.1f, 1.0f, 0.01f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.6f, 1.0f}, {{0.03f, 0.5f, 0.33f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.65f, 0.9f}, {{0.1f, 1.0f, 0.01f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
        {{0.65f, 1.0f}, {{0.03f, 0.3f, 0.33f, 10.0f, 1.0f, 2.0f, 0.05f, 0.0f}}},
    };
};
static_assert(sizeof(HologramComponent) == 0x350, "HologramComponent layout");
static_assert(offsetof(HologramComponent, m_Model) == 0x8, "HologramComponent layout");
static_assert(offsetof(HologramComponent, m_LevelIndex) == 0x158, "HologramComponent layout");
static_assert(offsetof(HologramComponent, m_IsHiding) == 0x16c, "HologramComponent layout");
static_assert(sizeof(HologramComponent::Level) == 0x28, "HologramComponent::Level layout");
static_assert(offsetof(HologramComponent::Level, m_Shader) == 0x8, "HologramComponent::Level layout");
static_assert(sizeof(HologramComponent::Constants) == 0x34, "HologramComponent::Constants layout");
static_assert(offsetof(HologramComponent::Constants, m_Values) == 0x2c, "HologramComponent::Constants layout");

inline void HologramComponent::attach(models::DefaultObj* model) {
    m_Model = model;
    m_UniformBuffer.initialize(model->m_BufferMemory, CONSTANTS_SIZE);
    m_UniformBuffer.zero();
    m_Model->m_CastShadow = false;
}

}  // namespace gfx
