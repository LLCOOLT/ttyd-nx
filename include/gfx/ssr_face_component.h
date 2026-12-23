#pragma once

// gfx::SsrFaceComponent (RTTI name): the shapes of a model whose material asks for the
// screen-space reflection ("apply_reflection_face", "apply_ssr_texture" in its user data).
// Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class ReflectionObj;

class SsrFaceComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0x1f;
    // One shape's settings (8 bytes).
    struct Shape {
        s32 m_ShapeIndex;            // 0x0
        bool m_ApplyReflectionFace;  // 0x4
        bool m_ApplySsrTexture;      // 0x5
    };

    ~SsrFaceComponent() override;  // 0x7100a7d1c8

    // Binds the reflection's constants of the shape's kind (0x7100a7d464).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    // Adds shape `shapeIndex` with the options of its material (0x7100a7d27c).
    void addShape(s32 shapeIndex);

    ReflectionObj* m_Renderer = nullptr;    // 0x08: the reflection whose constants beginShape binds
    models::DefaultObj* m_Model = nullptr;  // 0x10
    std::vector<Shape> m_Shapes;  // 0x18
};
static_assert(sizeof(SsrFaceComponent) == 0x30, "SsrFaceComponent layout");
static_assert(offsetof(SsrFaceComponent, m_Renderer) == 0x8, "SsrFaceComponent layout");
static_assert(offsetof(SsrFaceComponent, m_Shapes) == 0x18, "SsrFaceComponent layout");
static_assert(sizeof(SsrFaceComponent::Shape) == 0x8, "SsrFaceComponent::Shape layout");
static_assert(offsetof(SsrFaceComponent::Shape, m_ApplySsrTexture) == 0x5, "SsrFaceComponent::Shape layout");

}  // namespace gfx
