#pragma once

// gfx::UseCombineAlbedoComponent (RTTI name): shapes of a model drawn with the albedo that a
// gfx::CombineAlbedoScene combined. Member names are invented (NAME_PROVENANCE.md).

#include <string>
#include <string_view>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class UseCombineAlbedoComponent : public ModelComponent {
public:
    // One shape and the names it uses (0x38 bytes).
    struct Shape {
        s32 m_ShapeIndex;    // 0x00
        std::string m_Name;     // 0x08: the combined albedo's name
        std::string m_SubName;  // 0x20
    };

    static const u16 KIND = 0x30;

    ~UseCombineAlbedoComponent() override;  // 0x7100a841f4
    // Binds the component to `model` and adds the shape `shapeIndex` combining the albedo
    // `name` (0x7100a84934; DefaultObj::_createComponents, from the material's options).
    void addShape(models::DefaultObj* model, s32 shapeIndex, std::string_view name,
                  std::string_view sub);
    // Replaces the first `from` in each shape's first name by `to` (0x7100a84c2c;
    // wld::chr::SlitModelCtrl::useDotTexture).
    void replaceName(const std::string& from, const std::string& to);
    // Follows the combined albedo named by each shape (0x7100a8440c; partly drafted).
    void calc() override;
    // Binds the combined texture of the shape's name at slot 7 of the pixel stage
    // (0x7100a846dc).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<Shape> m_Shapes;  // 0x10
};
static_assert(sizeof(UseCombineAlbedoComponent) == 0x28, "UseCombineAlbedoComponent layout");
static_assert(offsetof(UseCombineAlbedoComponent, m_Model) == 0x8, "UseCombineAlbedoComponent layout");
static_assert(offsetof(UseCombineAlbedoComponent, m_Shapes) == 0x10, "UseCombineAlbedoComponent layout");
static_assert(sizeof(UseCombineAlbedoComponent::Shape) == 0x38, "UseCombineAlbedoComponent::Shape layout");
static_assert(offsetof(UseCombineAlbedoComponent::Shape, m_SubName) == 0x20, "UseCombineAlbedoComponent::Shape layout");

}  // namespace gfx
