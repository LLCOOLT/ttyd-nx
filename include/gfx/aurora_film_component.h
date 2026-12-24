#pragma once

// gfx::AuroraFilmComponent: animates the shapes of a model whose material uses a given shading
// model of the aurora film shader (DefaultObj::_createComponents makes one for "bubble_blower").

#include <string>

#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

/** Animates the shapes of a model that have the aurora film. */
class AuroraFilmComponent : public ModelComponent {
public:
    static const u16 KIND = 0x22;

    AuroraFilmComponent();
    ~AuroraFilmComponent() override;
    /** Gives each shape of the shading model m_ShadingModel the phase in its effect parameters. */
    void calc() override;
    /** Binds m_Constants to the vertex and pixel stages for COLLECT_TYPE_DEFAULT. */
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    UniformBuffer* m_Constants = nullptr;  // 0x08: read by slot 3
    u8 pad_10[0x20 - 0x10] = {};
    models::DefaultObj* m_Model = nullptr;  // 0x20
    std::string m_ShadingModel;             // 0x28: the shading model of the shapes animated
    f32 m_Phase = 0.0f;                     // 0x40: random, -100 to 100, set by the factory
};
static_assert(sizeof(AuroraFilmComponent) == 0x48, "AuroraFilmComponent layout");
static_assert(offsetof(AuroraFilmComponent, m_Constants) == 0x8, "AuroraFilmComponent layout");
static_assert(offsetof(AuroraFilmComponent, m_Phase) == 0x40, "AuroraFilmComponent layout");

}  // namespace gfx
