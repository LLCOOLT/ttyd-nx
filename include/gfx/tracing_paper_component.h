#pragma once

// gfx::TracingPaperComponent (RTTI name): lets gfx::TracingPaperObj draw a model's tracing paper
// layers with its own shader. The model's shapes whose material uses the "layerd_tracing_paper"
// shader archive get a shader each. Member names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <vector>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "types.h"

namespace gfx {

namespace models {
struct CalcViewArg;
}

class TracingPaperComponent : public ModelComponent {
public:
    static const u16 KIND = 0x20;

    ~TracingPaperComponent() override;  // 0x71009d33b8
    void calc() override;               // 0x71009d3724 (empty)
    // Slot 3 (0x71009d3728) binds the layer shader for a shape; it reads the shape index, a
    // parameter ModelComponent's slot 3 does not declare yet, so it is not written here.

    // Gives each layer shape of `model` its shader (0x71009d3768; called once by the model's
    // component factory).
    void initialize(models::DefaultObj* model);
    // Adds the bounding box of every visible layer shape to `arg` (0x71009d3540; called by
    // TracingPaperObj::calc).
    void addLayerBounds(models::CalcViewArg* arg);

    // The shader the layers are drawn with while gfx::TracingPaperObj draws them.
    void setShader(std::shared_ptr<Shader> shader) { m_Shader = shader; }

    s32 m_Mode = 0;                                  // 0x08: 1 draws the layer shapes with m_Shaders
    std::shared_ptr<Shader> m_Shader;                // 0x10
    std::vector<std::shared_ptr<Shader>> m_Shaders;  // 0x20: by shape, null for the other shapes
    models::DefaultObj* m_Model = nullptr;           // 0x38
    s32 m_Layer = -1;                                // 0x40: not traced
    std::vector<s32> m_LayerShapes;                  // 0x48: the shapes that have a shader
};

}  // namespace gfx
