#pragma once

// gfx::TracingPaperComponent (RTTI name): lets gfx::TracingPaperObj draw a model's tracing paper
// layers with its own shader. Only the members that decompiled code uses are mapped; their names
// are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/model_component.h"
#include "gfx/shader.h"

namespace gfx {

class TracingPaperComponent : public ModelComponent {
public:
    static const u16 KIND = 0x20;

    ~TracingPaperComponent() override;  // 0x71009d33b8

    // The shader the layers are drawn with while gfx::TracingPaperObj draws them.
    void setShader(std::shared_ptr<Shader> shader) { m_Shader = shader; }

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::shared_ptr<Shader> m_Shader;       // 0x10
};

}  // namespace gfx
