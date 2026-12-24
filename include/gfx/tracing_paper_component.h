#pragma once

// gfx::TracingPaperComponent: lets gfx::TracingPaperObj draw a model's tracing paper layers with
// its own shader. The model's shapes whose material uses the "layerd_tracing_paper" shader archive get a
// shader each. Member names are invented.

#include <memory>
#include <vector>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "types.h"

namespace gfx {

namespace models {
struct CalcViewArg;
}

/** Lets gfx::TracingPaperObj draw the tracing paper layers of a model. */
class TracingPaperComponent : public ModelComponent {
public:
    static const u16 KIND = 0x20;

    ~TracingPaperComponent() override;
    void calc() override;  // (empty)
    /** Loads m_Shader, or in mode 1 the layer shader of shape `shapeIndex`. */
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    /** Gives each layer shape of `model` its shader (called once by the model's component factory). */
    void initialize(models::DefaultObj* model);
    /** Adds the bounding box of every visible layer shape to `arg` (called by TracingPaperObj::calc). */
    void addLayerBounds(models::CalcViewArg* arg);

    /** Sets the shader the layers are drawn with while gfx::TracingPaperObj draws them. */
    void setShader(std::shared_ptr<Shader> shader) { m_Shader = shader; }

    s32 m_Mode = 0;                                  // 0x08: 1 draws the layer shapes with m_Shaders
    std::shared_ptr<Shader> m_Shader;                // 0x10
    std::vector<std::shared_ptr<Shader>> m_Shaders;  // 0x20: by shape, null for the other shapes
    models::DefaultObj* m_Model = nullptr;           // 0x38
    s32 m_Layer = -1;                                // 0x40; use unknown
    std::vector<s32> m_LayerShapes;                  // 0x48: the shapes that have a shader
};
static_assert(sizeof(TracingPaperComponent) == 0x60, "TracingPaperComponent layout");
static_assert(offsetof(TracingPaperComponent, m_Mode) == 0x8, "TracingPaperComponent layout");
static_assert(offsetof(TracingPaperComponent, m_LayerShapes) == 0x48, "TracingPaperComponent layout");

}  // namespace gfx
