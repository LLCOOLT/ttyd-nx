#pragma once

// gfx::ChangeIblComponent (RTTI name): shapes of a model drawn with image-based lighting
// textures of their own. Member names are invented (NAME_PROVENANCE.md).

#include <string>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class EnvObj;

class ChangeIblComponent : public ModelComponent {
public:
    static const u16 KIND = 0x21;

    // Takes the scene's "Environment" render object (inlined into DefaultObj::getComponent).
    inline void attach(models::DefaultObj* model);
    // Gives shape `shapeIndex` the three textures, an empty name for each null one (0x7100a7da7c).
    void addShape(s32 shapeIndex, const char* specular, const char* diffuse, const char* metalSpecular);
    // One shape's textures (0x50 bytes), bound at slots 0xd, 0x1e and 0x1c when named.
    struct Shape {
        s32 m_ShapeIndex;                 // 0x00
        // Three members, not an array: main's copy has no array-copy loop (pos + 0x50 shared
        // with the new vector end in addShape).
        std::string m_SpecularName;       // 0x08
        std::string m_DiffuseName;        // 0x20
        std::string m_MetalSpecularName;  // 0x38
    };

    // FAKE: out of line in src/gfx/change_ibl_component.cpp: main inlines the construction (DefaultObj::getComponent), and a
    // constructor inline in the header gives that unit an available_externally copy of the vtable,
    // which then loses dso_local and the destructors reach it through the GOT instead of directly.
    ChangeIblComponent();
    ~ChangeIblComponent() override;  // 0x7100a7d5ec

    // Binds the shape's textures in place of the environment's (0x7100a7d85c), and the
    // environment's again after it (0x7100a7da64).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    void endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    EnvObj* m_Environment = nullptr;  // 0x08: where the default textures come from
    std::vector<Shape> m_Shapes;  // 0x10
    bool m_IsDisabled = false;    // 0x28: the textures are not bound while set
};
static_assert(sizeof(ChangeIblComponent) == 0x30, "ChangeIblComponent layout");
static_assert(offsetof(ChangeIblComponent, m_Environment) == 0x8, "ChangeIblComponent layout");
static_assert(offsetof(ChangeIblComponent, m_IsDisabled) == 0x28, "ChangeIblComponent layout");
static_assert(sizeof(ChangeIblComponent::Shape) == 0x50, "ChangeIblComponent::Shape layout");
static_assert(offsetof(ChangeIblComponent::Shape, m_MetalSpecularName) == 0x38, "ChangeIblComponent::Shape layout");

}  // namespace gfx
