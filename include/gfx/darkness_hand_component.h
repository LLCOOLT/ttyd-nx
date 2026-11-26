#pragma once

// gfx::DarknessHandComponent (RTTI: derives from gfx::ModelComponent): draws a model's shapes
// with the "darkness_hand" shader of the "forward" archive (chr::SetupDarknessEvent). Member names
// are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "types.h"

namespace gfx {

class DarknessHandComponent : public ModelComponent {
public:
    static const u16 KIND = 0x3f;

    DarknessHandComponent() {
        m_Shader = std::make_shared<Shader>("forward", "darkness_hand");
        m_Shader->selectProgram();
    }
    ~DarknessHandComponent() override;  // 0x71009f86dc
    void beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) override;  // 0x71009f87c4

    // Nothing to set up (DefaultObj::getComponent).
    void attach(models::DefaultObj* model) {}

    std::shared_ptr<Shader> m_Shader;  // 0x08
    bool m_IsBound = false;            // 0x18
};

}  // namespace gfx
