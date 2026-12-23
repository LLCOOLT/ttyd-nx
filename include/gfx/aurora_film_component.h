#pragma once

// gfx::AuroraFilmComponent (RTTI name): animates the shapes of a model whose material uses a
// given shading model of the aurora film shader ("bubble_blower" for the one the model's
// component factory, 0x7100260558, makes). Member names are invented (NAME_PROVENANCE.md).

#include <string>

#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

class AuroraFilmComponent : public ModelComponent {
public:
    static const u16 KIND = 0x22;

    // Only inlined in main (DefaultObj::_createComponents builds it); declared so that the
    // vtable stays its own unit's.
    AuroraFilmComponent();
    ~AuroraFilmComponent() override;  // 0x71009d50c0
    // Gives each shape of the shading model m_ShadingModel the phase in its effect parameters
    // (0x71009d517c).
    void calc() override;
    // Binds m_Constants to the vertex and pixel stages for type 9 (0x71009d53a8).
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
